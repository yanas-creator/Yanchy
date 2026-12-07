/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If not, see <http://www.gnu.org/licenses/>.

*/
#include <Arduino.h>
#include <esp_system.h>
#include <GxEPD2_BW.h>
#include <stdio.h>
#include "ArduinoNvs.h"
#include "TetrisOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    // --- Geometrie (ecran 200x200) ---
    constexpr int CELL    = 9;     // 10 colonnes x 9 px = 90 px, 20 lignes x 9 px = 180 px
    constexpr int GRID_X  = 5;
    constexpr int GRID_Y  = 9;
    constexpr int PANEL_X = 108;   // panneau score a droite de la grille

    // --- Regles ---
    constexpr uint16_t FULL_ROW = 0x3FF;   // 10 colonnes pleines
    constexpr int SPAWN_X = 3;

    // Rattrapage maximal de la gravite en un seul tick : evite qu'une piece
    // s'ecrase d'un coup apres une longue pause (reveil tardif, etc.).
    constexpr int MAX_CATCHUP_STEPS = 4;

    constexpr const char *NVS_BEST_KEY = "tetris_hi";

    // Points pour 0..4 lignes completees, multiplies par (niveau + 1)
    constexpr uint16_t LINE_POINTS[5] = {0, 40, 100, 300, 1200};

    // 7 pieces x 4 rotations, chacune dans une grille 4x4 codee sur 16 bits.
    // Le nibble de poids fort = ligne 0 (haut) ; dans un nibble, bit 3 = colonne 0.
    // Ordre : I, O, T, S, Z, J, L
    constexpr uint16_t SHAPES[7][4] = {
        {0x0F00, 0x2222, 0x00F0, 0x4444},   // I
        {0x6600, 0x6600, 0x6600, 0x6600},   // O
        {0x4E00, 0x4640, 0x0E40, 0x4C40},   // T
        {0x6C00, 0x4620, 0x06C0, 0x8C40},   // S
        {0xC600, 0x2640, 0x0C60, 0x4C80},   // Z
        {0x8E00, 0x6440, 0x0E20, 0x44C0},   // J
        {0x2E00, 0x4460, 0x0E80, 0xC440},   // L
    };

    inline bool shapeCell(uint8_t piece, uint8_t rot, int r, int c) {
        return (SHAPES[piece][rot & 3] & (0x8000 >> (r * 4 + c))) != 0;
    }


    inline void drawBlock(Adafruit_GFX *d, int px, int py, uint16_t color = GxEPD_BLACK) {
        d->fillRect(px, py, CELL - 1, CELL - 1, color);   // 1 px d'écart entre les blocs
    }


    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }
}

// === Variables persistantes (survivent au deep sleep) ===
uint16_t TetrisOption::_rows[TetrisOption::GRID_H] = {0};
uint8_t  TetrisOption::_cur = 0;
uint8_t  TetrisOption::_next = 0;
uint8_t  TetrisOption::_rot = 0;
int8_t   TetrisOption::_px = SPAWN_X;
int8_t   TetrisOption::_py = 0;
uint32_t TetrisOption::_score = 0;
uint32_t TetrisOption::_best = 0;
uint32_t TetrisOption::_gravityElapsedMs = 0;
uint16_t TetrisOption::_lines = 0;
bool     TetrisOption::_started = false;
bool     TetrisOption::_over = false;
bool     TetrisOption::_active = false;
bool TetrisOption::_showHelp = false;
bool     TetrisOption::_bestLoaded = false;

TetrisOption::TetrisOption(ArduinoNvs *nvs) : _nvs(nvs) {}

// === Interface menu ===
std::string TetrisOption::getTitle() {
    return ">Tetris";
}

std::string TetrisOption::getDescription(const StackPage &stackPage) {
    return "";   // vide : l'option dessine tout elle-meme
}

void TetrisOption::onNextButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over) return;
    tryMove(+1);   // la gravite est geree par tick()
}

void TetrisOption::onPrevButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over) return;
    tryMove(-1);
}

bool TetrisOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // 1er appui sur Select : on entre dans le jeu (et Menu passe selected = true)
        _active = true;
        _showHelp = true;
        loadBest();
        if (!_started) newGame();
        _gravityElapsedMs = 0;     // reprise : repartir avec une periode complete
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        _gravityElapsedMs = 0;   // la chute repart avec une periode complete
        return false;
    }

    if (_over) {
        newGame();
        return false;
    }

    rotate();
    return false;
}

void TetrisOption::onBackButtonPressed() {
    // Pause : la partie reste en RTC et sera reprise au prochain Select.
    // Menu::backOption() appelle aussi ceci quand on parcourt simplement le menu.
    _active = false;
    saveBest();
}

// === Moteur de jeu ===
bool TetrisOption::collides(uint8_t piece, uint8_t rot, int px, int py) {
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (!shapeCell(piece, rot, r, c)) continue;
            const int x = px + c;
            const int y = py + r;
            if (x < 0 || x >= GRID_W || y >= GRID_H) return true;
            if (y < 0) continue;
            if (_rows[y] & (1u << x)) return true;
        }
    }
    return false;
}

void TetrisOption::newGame() {
    for (int y = 0; y < GRID_H; y++) _rows[y] = 0;
    _score = 0;
    _lines = 0;
    _over = false;
    _started = true;
    _gravityElapsedMs = 0;
    _next = static_cast<uint8_t>(esp_random() % 7);
    spawn();
}

void TetrisOption::spawn() {
    _cur = _next;
    _next = static_cast<uint8_t>(esp_random() % 7);
    _rot = 0;
    _px = SPAWN_X;
    _py = 0;
    if (collides(_cur, _rot, _px, _py)) {
        _over = true;
        saveBest();
    }
}

bool TetrisOption::tryMove(int dx) {
    if (collides(_cur, _rot, _px + dx, _py)) return false;
    _px = static_cast<int8_t>(_px + dx);
    return true;
}

void TetrisOption::rotate() {
    const uint8_t nr = (_rot + 1) & 3;
    // Wall kick simple : on tente la rotation sur place, puis decalee de 1 ou 2 colonnes
    static const int8_t KICKS[] = {0, -1, 1, -2, 2};
    for (size_t i = 0; i < sizeof(KICKS); i++) {
        if (!collides(_cur, nr, _px + KICKS[i], _py)) {
            _rot = nr;
            _px = static_cast<int8_t>(_px + KICKS[i]);
            return;
        }
    }
}

bool TetrisOption::step() {
    if (!collides(_cur, _rot, _px, _py + 1)) {
        _py++;
        return false;
    }
    lockPiece();
    clearLines();
    spawn();
    return true;
}


bool TetrisOption::onPrevNextPressed() {
    if (!isRunning()) return false;

    // Chute instantanee : step() retourne true des que la piece se verrouille
    // (au plus GRID_H pas), la piece suivante est alors deja apparue.
    while (!step()) {}

    _gravityElapsedMs = 0;     // la nouvelle piece repart avec une periode complete
    return true;
}

bool TetrisOption::isRunning() {
    return _active && _started && !_showHelp && !_over;
}

bool TetrisOption::isActive() {
    return _active;
}

bool TetrisOption::tick(uint32_t elapsedMs) {
    if (!isRunning()) return false;

    _gravityElapsedMs += elapsedMs;
    int steps = static_cast<int>(_gravityElapsedMs / GRAVITY_MS);
    if (steps <= 0) return false;

    if (steps > MAX_CATCHUP_STEPS) {
        steps = MAX_CATCHUP_STEPS;
        _gravityElapsedMs = 0;
    } else {
        _gravityElapsedMs -= static_cast<uint32_t>(steps * GRAVITY_MS);
    }

    for (int i = 0; i < steps && !_over; i++) {
        step();
    }
    return true;
}

void TetrisOption::lockPiece() {
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (!shapeCell(_cur, _rot, r, c)) continue;
            const int x = _px + c;
            const int y = _py + r;
            if (y >= 0 && y < GRID_H && x >= 0 && x < GRID_W) {
                _rows[y] |= static_cast<uint16_t>(1u << x);
            }
        }
    }
}

void TetrisOption::clearLines() {
    uint8_t cleared = 0;
    int dst = GRID_H - 1;
    for (int src = GRID_H - 1; src >= 0; src--) {
        if (_rows[src] == FULL_ROW) {
            cleared++;
            continue;
        }
        _rows[dst--] = _rows[src];
    }
    while (dst >= 0) _rows[dst--] = 0;

    if (cleared == 0) return;
    const uint32_t level = _lines / 10;
    _score += static_cast<uint32_t>(LINE_POINTS[cleared]) * (level + 1);
    _lines = static_cast<uint16_t>(_lines + cleared);
}

void TetrisOption::loadBest() {
    if (_bestLoaded) return;
    if (_nvs) _best = static_cast<uint32_t>(_nvs->getInt(NVS_BEST_KEY, 0));
    _bestLoaded = true;
}

void TetrisOption::saveBest() {
    loadBest();
    if (_score <= _best) return;
    _best = _score;
    if (_nvs) _nvs->setInt(NVS_BEST_KEY, static_cast<int32_t>(_best));
}

// === Partie graphique ===
void TetrisOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) {
    // Note : 'selected' vaut toujours true avec DefaultFace (cf. TimerOption),
    // d'ou le drapeau _active pour distinguer "option parcourue" et "en jeu".
    if (_active) {
        if (_showHelp) {
            drawHelp(display);
        } else {
            drawGame(display);
        }
    } else {
        drawPreview(display, x, y);
    }
}

// Apercu dans la boite du menu (option simplement parcourue)
void TetrisOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Move left" },
        { "N", "Move right" },
        { "S", "Rotate" },
        { "P+N", "Hard drop" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "TETRIS", "Complete lines", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void TetrisOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y) {
    loadBest();
    char buf[24];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(GxEPD_BLACK);
    display->setTextWrap(false);

    snprintf(buf, sizeof(buf), "High Score: %lu", static_cast<unsigned long>(_best));
    printCentered(display, buf, 100, y + 40);
    printCentered(display, _started && !_over ? "Select: continue" : "Select: play", 100, y + 60);
}

// Ecran de jeu plein ecran (recouvre l'heure et le titre dessines avant)
void TetrisOption::drawGame(Adafruit_GFX *display) {
    loadBest();
    char buf[24];

    // Fond global blanc (grille)
    display->fillScreen(GxEPD_WHITE);

    // --- Panneau de droite : fond noir ---
    display->fillRect(PANEL_X - 6, 0, 200 - (PANEL_X - 6), 200, GxEPD_BLACK);

    // --- Grille (fond blanc, bordure noire) ---
    display->drawRect(GRID_X - 2, GRID_Y - 2, GRID_W * CELL + 3, GRID_H * CELL + 3, GxEPD_BLACK);

    // Blocs déjà posés (noirs)
    for (int r = 0; r < GRID_H; r++) {
        if (_rows[r] == 0) continue;
        for (int c = 0; c < GRID_W; c++) {
            if (_rows[r] & (1u << c))
                drawBlock(display, GRID_X + c * CELL, GRID_Y + r * CELL, GxEPD_BLACK);
        }
    }

    // Pièce courante (noire)
    if (!_over) {
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                if (!shapeCell(_cur, _rot, r, c)) continue;
                const int gy = _py + r;
                if (gy < 0) continue;
                drawBlock(display, GRID_X + (_px + c) * CELL, GRID_Y + gy * CELL, GxEPD_BLACK);
            }
        }
    }

    // --- Texte du panneau de droite (blanc sur noir) ---
    display->setTextColor(GxEPD_WHITE);
    display->setTextWrap(false);

    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    display->setCursor(PANEL_X, 22);
    display->print("TETRIS");

    const uint32_t best = (_score > _best) ? _score : _best;
    const struct { const char *label; uint32_t value; int16_t y; } stats[3] = {
        {"Score",  _score, 44},
        {"Line(s)", _lines, 78},
        {"High Score", best,   112},
    };
    for (int i = 0; i < 3; i++) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        display->setCursor(PANEL_X, stats[i].y);
        display->print(stats[i].label);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(stats[i].value));
        display->setCursor(PANEL_X, stats[i].y + 14);
        display->print(buf);
    }

    // --- Pièce suivante (blocs blancs sur fond noir) ---
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    display->setCursor(PANEL_X, 146);
    display->print("Next");
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (shapeCell(_next, 0, r, c))
                drawBlock(display, PANEL_X + c * CELL, 152 + r * CELL, GxEPD_WHITE);
        }
    }

    // --- Game over ---
    if (_over) {
        constexpr int SCREEN_W = 200;
        constexpr int SCREEN_H = 200;
        constexpr int bw = 160;
        constexpr int bh = 56;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_H - bh) / 2;
        const int cx = SCREEN_W / 2;

        display->fillRect(bx, by, bw, bh, GxEPD_WHITE);
        display->drawRect(bx, by, bw, bh, GxEPD_BLACK);
        display->setTextColor(GxEPD_BLACK);
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, "GAME OVER", cx, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select : replay", cx, by + 42);
    }
}
