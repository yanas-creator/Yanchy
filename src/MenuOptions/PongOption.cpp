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
#include "PongOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    constexpr int COURT_LEFT   = PongOption::COURT_MARGIN;
    constexpr int COURT_RIGHT  = PongOption::SCREEN_W - PongOption::COURT_MARGIN;
    constexpr int COURT_TOP    = 18;   // place pour le score
    constexpr int COURT_BOTTOM = PongOption::SCREEN_H - 4;

    constexpr int PLAYER_Y = COURT_BOTTOM - PongOption::PADDLE_H - 2;
    constexpr int AI_Y     = COURT_TOP + 2;

    constexpr int BALL_HALF = PongOption::BALL_SIZE / 2;

    inline int clamp(int v, int lo, int hi) {
        if (v < lo) return lo;
        if (v > hi) return hi;
        return v;
    }

    inline void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    inline void drawPaddle(Adafruit_GFX *d, int cx, int y) {
        const int x = cx - PongOption::PADDLE_W / 2;
        d->fillRect(x, y, PongOption::PADDLE_W, PongOption::PADDLE_H, GxEPD_BLACK);
    }

    inline void drawBall(Adafruit_GFX *d, int cx, int cy) {
        d->fillRect(cx - BALL_HALF, cy - BALL_HALF,
                    PongOption::BALL_SIZE, PongOption::BALL_SIZE, GxEPD_BLACK);
    }
}

// === Variables persistantes (survivent au deep sleep) ===
int16_t  PongOption::_playerX = 100;
int16_t  PongOption::_aiX = 100;
int16_t  PongOption::_ballX = 100;
int16_t  PongOption::_ballY = 100;
int8_t   PongOption::_ballVX = 0;
int8_t   PongOption::_ballVY = 0;
uint8_t  PongOption::_scorePlayer = 0;
uint8_t  PongOption::_scoreAI = 0;
bool     PongOption::_started = false;
bool     PongOption::_over = false;
bool     PongOption::_active = false;
bool PongOption::_showHelp = false;
bool     PongOption::_waiting = false;

PongOption::PongOption() {}

// === Interface menu ===
std::string PongOption::getTitle() {
    return ">Pong";
}

std::string PongOption::getDescription(const StackPage &stackPage) {
    return "";
}

void PongOption::onNextButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over || _waiting) return;
    movePlayer(+PADDLE_STEP);
}

void PongOption::onPrevButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over || _waiting) return;
    movePlayer(-PADDLE_STEP);
}

bool PongOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        if (!_started) newGame();
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        return false;
    }

    if (_over) {
        newGame();
        return false;
    }

    if (_waiting) {
        // Relancer le service apres un point
        const bool towardPlayer = (_scoreAI > _scorePlayer); // avantage le perdant
        serve(towardPlayer);
        _waiting = false;
        return false;
    }

    // Pendant le jeu : pas d'action speciale sur Select
    return false;
}

void PongOption::onBackButtonPressed() {
    _active = false;
}

// === Moteur ===
void PongOption::newGame() {
    _scorePlayer = 0;
    _scoreAI = 0;
    _playerX = SCREEN_W / 2;
    _aiX = SCREEN_W / 2;
    _over = false;
    _started = true;
    _waiting = false;
    serve(true);  // premiere balle vers le joueur
}

void PongOption::serve(bool towardPlayer) {
    _ballX = SCREEN_W / 2;
    _ballY = SCREEN_H / 2;
    // Angle legerement aleatoire (VX non nul)
    int vx = 3 + static_cast<int>(esp_random() % 4);  // 3..6
    if (esp_random() & 1) vx = -vx;
    _ballVX = static_cast<int8_t>(vx);
    _ballVY = static_cast<int8_t>(towardPlayer ? BALL_SPEED : -BALL_SPEED);
}

void PongOption::movePlayer(int dx) {
    const int half = PADDLE_W / 2;
    _playerX = static_cast<int16_t>(
        clamp(_playerX + dx, COURT_LEFT + half, COURT_RIGHT - half));
}

void PongOption::updateAI() {
    // Suit la balle avec une vitesse limitee (et un peu de "retard" pour rester jouable)
    const int target = _ballX;
    int dx = target - _aiX;
    if (dx > AI_SPEED) dx = AI_SPEED;
    else if (dx < -AI_SPEED) dx = -AI_SPEED;

    // Petite erreur aleatoire occasionnelle pour ne pas etre parfait
    if ((esp_random() % 8) == 0) {
        dx += (esp_random() & 1) ? 1 : -1;
    }

    const int half = PADDLE_W / 2;
    _aiX = static_cast<int16_t>(
        clamp(_aiX + dx, COURT_LEFT + half, COURT_RIGHT - half));
}

void PongOption::updateBall() {
    // Deplacement en sous-pas de 1 px pour eviter le tunneling
    // (balle qui traverse la raquette quand |V| est grand).
    int leftX = abs(static_cast<int>(_ballVX));
    int leftY = abs(static_cast<int>(_ballVY));
    if (leftX == 0 && leftY == 0) return;

    const int halfPad = PADDLE_W / 2;

    while (leftX > 0 || leftY > 0) {
        const int sx = (_ballVX > 0) - (_ballVX < 0);
        const int sy = (_ballVY > 0) - (_ballVY < 0);

        if (leftX > 0) {
            _ballX = static_cast<int16_t>(_ballX + sx);
            leftX--;
        }
        if (leftY > 0) {
            _ballY = static_cast<int16_t>(_ballY + sy);
            leftY--;
        }

        // Murs gauche / droite
        if (_ballX - BALL_HALF <= COURT_LEFT) {
            _ballX = static_cast<int16_t>(COURT_LEFT + BALL_HALF);
            _ballVX = static_cast<int8_t>(abs(static_cast<int>(_ballVX)));
        } else if (_ballX + BALL_HALF >= COURT_RIGHT) {
            _ballX = static_cast<int16_t>(COURT_RIGHT - BALL_HALF);
            _ballVX = static_cast<int8_t>(-abs(static_cast<int>(_ballVX)));
        }

        // Raquette IA (haut) — uniquement si on monte
        if (_ballVY < 0 &&
            _ballY - BALL_HALF <= AI_Y + PADDLE_H &&
            _ballY + BALL_HALF >= AI_Y &&
            _ballX >= _aiX - halfPad && _ballX <= _aiX + halfPad) {
            _ballY = static_cast<int16_t>(AI_Y + PADDLE_H + BALL_HALF);
            _ballVY = static_cast<int8_t>(abs(static_cast<int>(_ballVY)));
            const int offset = _ballX - _aiX;
            _ballVX = static_cast<int8_t>(clamp(_ballVX + offset / 5, -12, 12));
            if (_ballVX == 0) _ballVX = (esp_random() & 1) ? 3 : -3;
        }

        // Raquette joueur (bas) — uniquement si on descend
        if (_ballVY > 0 &&
            _ballY + BALL_HALF >= PLAYER_Y &&
            _ballY - BALL_HALF <= PLAYER_Y + PADDLE_H &&
            _ballX >= _playerX - halfPad && _ballX <= _playerX + halfPad) {
            _ballY = static_cast<int16_t>(PLAYER_Y - BALL_HALF);
            _ballVY = static_cast<int8_t>(-abs(static_cast<int>(_ballVY)));
            const int offset = _ballX - _playerX;
            _ballVX = static_cast<int8_t>(clamp(_ballVX + offset / 5, -12, 12));
            if (_ballVX == 0) _ballVX = (esp_random() & 1) ? 3 : -3;
        }

        // Point marque → on sort tout de suite
        if (_ballY < COURT_TOP) {
            _scorePlayer++;
            if (_scorePlayer >= WIN_SCORE) {
                _over = true;
            } else {
                _waiting = true;
                _ballVX = 0;
                _ballVY = 0;
                _ballX = SCREEN_W / 2;
                _ballY = SCREEN_H / 2;
            }
            return;
        }
        if (_ballY > COURT_BOTTOM) {
            _scoreAI++;
            if (_scoreAI >= WIN_SCORE) {
                _over = true;
            } else {
                _waiting = true;
                _ballVX = 0;
                _ballVY = 0;
                _ballX = SCREEN_W / 2;
                _ballY = SCREEN_H / 2;
            }
            return;
        }
    }
}

bool PongOption::isRunning() {
    return _active && _started && !_showHelp && !_over && !_waiting;
}

bool PongOption::isActive() {
    return _active;
}

bool PongOption::tick(uint32_t /*elapsedMs*/) {
    if (!isRunning()) return false;
    updateAI();
    updateBall();
    return true;
}

// === Dessin ===
void PongOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) {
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

void PongOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Paddle left" },
        { "N", "Paddle right" },
        { "S", "Serve / new game" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "PONG", "Beat the watch paddle", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void PongOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y) {
    char buf[32];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(GxEPD_BLACK);
    display->setTextWrap(false);

    if (_started && !_over) {
        snprintf(buf, sizeof(buf), "%u - %u", _scorePlayer, _scoreAI);
        printCentered(display, buf, 100, y + 48);
        printCentered(display, "Select: continue", 100, y + 68);
    } else {
        printCentered(display, "Select: play", 100, y + 52);
    }
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    printCentered(display, "Prev/Next: move", 100, y + 88);
}

void PongOption::drawGame(Adafruit_GFX *display) {
    char buf[24];

    display->fillScreen(GxEPD_WHITE);

    // Bordure du terrain
    display->drawRect(COURT_LEFT - 1, COURT_TOP - 1,
                      COURT_RIGHT - COURT_LEFT + 2,
                      COURT_BOTTOM - COURT_TOP + 2, GxEPD_BLACK);

    // Ligne centrale pointillee
    for (int y = COURT_TOP + 4; y < COURT_BOTTOM - 4; y += 10) {
        display->drawFastVLine(SCREEN_W / 2, y, 5, GxEPD_BLACK);
    }

    // Score
    display->setTextColor(GxEPD_BLACK);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    snprintf(buf, sizeof(buf), "%u", _scoreAI);
    printCentered(display, buf, SCREEN_W / 4, 14);
    snprintf(buf, sizeof(buf), "%u", _scorePlayer);
    printCentered(display, buf, 3 * SCREEN_W / 4, 14);

    // Raquettes + balle
    drawPaddle(display, _aiX, AI_Y);
    drawPaddle(display, _playerX, PLAYER_Y);
    if (!_waiting && !_over) {
        drawBall(display, _ballX, _ballY);
    }

    // Message entre deux points
    if (_waiting && !_over) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        printCentered(display, "Select : serve", SCREEN_W / 2, SCREEN_H / 2 + 4);
    }

    // Game over
    if (_over) {
        constexpr int bw = 160;
        constexpr int bh = 56;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_H - bh) / 2;
        display->fillRect(bx, by, bw, bh, GxEPD_WHITE);
        display->drawRect(bx, by, bw, bh, GxEPD_BLACK);
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        if (_scorePlayer >= WIN_SCORE) {
            printCentered(display, "YOU WIN!", SCREEN_W / 2, by + 22);
        } else {
            printCentered(display, "YOU LOSE", SCREEN_W / 2, by + 22);
        }
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select : replay", SCREEN_W / 2, by + 42);
    }
}
