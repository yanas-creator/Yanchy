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
    // --- Geometry (200x200 screen) ---
    constexpr int HEADER_H = 26;  // top banner height (black strip, white text)
    constexpr int CELL    = 8;     // 10 columns x 8 px = 80 px, 20 rows x 8 px = 160 px (fits under banner)
    constexpr int GRID_X  = 5;
    constexpr int GRID_Y  = 28;    // below the 26px banner
    constexpr int PANEL_X = 108;   // score panel to the right of the grid

    // --- Rules ---
    constexpr uint16_t FULL_ROW = 0x3FF;   // 10 full columns
    constexpr int SPAWN_X = 3;

    // Maximum gravity catch-up in a single tick: prevents a piece from
    // dropping all at once after a long pause (late wake-up, etc.).
    constexpr int MAX_CATCHUP_STEPS = 4;

    constexpr const char *NVS_BEST_KEY = "tetris_hi";

    // Points for 0..4 completed lines, multiplied by (level + 1)
    constexpr uint16_t LINE_POINTS[5] = {0, 40, 100, 300, 1200};

    // 7 pieces x 4 rotations, each in a 4x4 grid encoded in 16 bits.
    // The most significant nibble = row 0 (top); within a nibble, bit 3 = column 0.
    // Order: I, O, T, S, Z, J, L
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


    inline void drawBlock(Adafruit_GFX *d, int px, int py, uint16_t color = themeFg()) {
        d->fillRect(px, py, CELL - 1, CELL - 1, color);   // 1 px gap between blocks
    }


    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }
}

// === Persistent variables (survive deep sleep) ===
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

// === Menu interface ===
std::string TetrisOption::getTitle() {
    return ">Tetris";
}

std::string TetrisOption::getDescription(const StackPage &stackPage) {
    return "";   // empty: the option draws everything itself
}

void TetrisOption::onNextButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over) return;
    tryMove(+1);   // gravity is handled by tick()
}

void TetrisOption::onPrevButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over) return;
    tryMove(-1);
}

bool TetrisOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // First Select press: enter the game (and Menu sets selected = true)
        _active = true;
        _showHelp = true;
        loadBest();
        if (!_started) newGame();
        _gravityElapsedMs = 0;     // resume: start with a full period
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        _gravityElapsedMs = 0;   // the drop restarts with a full period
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
    // Pause: the game stays in RTC and will resume on the next Select.
    // Menu::backOption() also calls this when simply browsing the menu.
    _active = false;
    saveBest();
}

// === Game engine ===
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
    // Simple wall kick: try rotating in place, then offset by 1 or 2 columns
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

    // Instant drop: step() returns true as soon as the piece locks
    // (at most GRID_H steps); the next piece has then already appeared.
    while (!step()) {}

    _gravityElapsedMs = 0;     // the new piece starts with a full period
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

// === Drawing ===
void TetrisOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    // Note: 'selected' is always true with DefaultFace (see TimerOption),
    // hence the _active flag to distinguish "browsed option" from "in game".
    if (_active) {
        if (_showHelp) {
            drawHelp(display);
        } else {
            drawGame(display);
        }
    } else {
        drawPreview(display, x, y, fg);
    }
}

// Preview in the menu box (option just browsed)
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

void TetrisOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadBest();
    char buf[24];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    snprintf(buf, sizeof(buf), "High Score: %lu", static_cast<unsigned long>(_best));
    printCentered(display, buf, 100, y + 40);
    printCentered(display, _started && !_over ? "Select: continue" : "Select: play", 100, y + 60);
}

// Full-screen game view (covers the time and title drawn before)
void TetrisOption::drawGame(Adafruit_GFX *display) {
    loadBest();
    char buf[24];

    // Global white background (grid)
    display->fillScreen(themeBg());

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, 200, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("TETRIS");

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(_score));
    int16_t bx1, by1;
    uint16_t bw, bh;
    display->getTextBounds(buf, 0, 0, &bx1, &by1, &bw, &bh);
    display->setCursor(static_cast<int16_t>(200 - static_cast<int16_t>(bw) - 6), 14);
    display->print(buf);

    // --- Right panel: below the banner ---
    display->fillRect(PANEL_X - 6, HEADER_H, 200 - (PANEL_X - 6), 200 - HEADER_H, themeFg());

    // --- Grid (white background, black border) ---
    display->drawRect(GRID_X - 2, GRID_Y - 2, GRID_W * CELL + 3, GRID_H * CELL + 3, themeFg());

    // Already-placed blocks (black)
    for (int r = 0; r < GRID_H; r++) {
        if (_rows[r] == 0) continue;
        for (int c = 0; c < GRID_W; c++) {
            if (_rows[r] & (1u << c))
                drawBlock(display, GRID_X + c * CELL, GRID_Y + r * CELL, themeFg());
        }
    }

    // Current piece (black)
    if (!_over) {
        for (int r = 0; r < 4; r++) {
            for (int c = 0; c < 4; c++) {
                if (!shapeCell(_cur, _rot, r, c)) continue;
                const int gy = _py + r;
                if (gy < 0) continue;
                drawBlock(display, GRID_X + (_px + c) * CELL, GRID_Y + gy * CELL, themeFg());
            }
        }
    }

    // --- Right panel text (white on black) ---
    display->setTextColor(themeBg());
    display->setTextWrap(false);

    const uint32_t best = (_score > _best) ? _score : _best;
    const struct { const char *label; uint32_t value; int16_t y; } stats[2] = {
        {"Line(s)", _lines, 40},
        {"High Score", best,   76},
    };
    for (int i = 0; i < 2; i++) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        display->setCursor(PANEL_X, stats[i].y);
        display->print(stats[i].label);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        snprintf(buf, sizeof(buf), "%lu", static_cast<unsigned long>(stats[i].value));
        display->setCursor(PANEL_X, stats[i].y + 16);
        display->print(buf);
    }

    // --- Next piece (white blocks on black background) ---
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    display->setCursor(PANEL_X, 120);
    display->print("Next");
    for (int r = 0; r < 4; r++) {
        for (int c = 0; c < 4; c++) {
            if (shapeCell(_next, 0, r, c))
                drawBlock(display, PANEL_X + c * CELL, 136 + r * CELL, themeBg());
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

        display->fillRect(bx, by, bw, bh, themeBg());
        display->drawRect(bx, by, bw, bh, themeFg());
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, "GAME OVER", cx, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select : replay", cx, by + 42);
    }
}
