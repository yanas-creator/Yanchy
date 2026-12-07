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
#include "BreakoutOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    constexpr int COURT_LEFT   = BreakoutOption::COURT_MARGIN;
    constexpr int COURT_RIGHT  = BreakoutOption::SCREEN_W - BreakoutOption::COURT_MARGIN;
    constexpr int COURT_TOP    = 16;
    constexpr int COURT_BOTTOM = BreakoutOption::SCREEN_H - 3;

    constexpr int PADDLE_Y = COURT_BOTTOM - BreakoutOption::PADDLE_H - 1;
    constexpr int BALL_HALF = BreakoutOption::BALL_SIZE / 2;

    // Zone briques
    constexpr int BRICK_AREA_TOP = COURT_TOP + 4;
    constexpr int BRICK_W =
        (COURT_RIGHT - COURT_LEFT - BreakoutOption::BRICK_GAP * (BreakoutOption::BRICK_COLS - 1))
        / BreakoutOption::BRICK_COLS;
    constexpr int BRICK_H = 8;
    constexpr int BRICK_AREA_LEFT = COURT_LEFT +
        ((COURT_RIGHT - COURT_LEFT) -
         (BreakoutOption::BRICK_COLS * BRICK_W +
          (BreakoutOption::BRICK_COLS - 1) * BreakoutOption::BRICK_GAP)) / 2;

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
}

uint8_t  BreakoutOption::_bricks[BRICK_ROWS] = {0};
int16_t  BreakoutOption::_paddleX = 100;
int16_t  BreakoutOption::_ballX = 100;
int16_t  BreakoutOption::_ballY = 100;
int8_t   BreakoutOption::_ballVX = 0;
int8_t   BreakoutOption::_ballVY = 0;
uint16_t BreakoutOption::_score = 0;
uint8_t  BreakoutOption::_lives = START_LIVES;
uint8_t  BreakoutOption::_bricksLeft = 0;
bool     BreakoutOption::_started = false;
bool     BreakoutOption::_over = false;
bool     BreakoutOption::_won = false;
bool     BreakoutOption::_active = false;
bool BreakoutOption::_showHelp = false;
bool     BreakoutOption::_waiting = false;

BreakoutOption::BreakoutOption() {}

std::string BreakoutOption::getTitle() {
    return ">Breakout";
}

std::string BreakoutOption::getDescription(const StackPage &stackPage) {
    return "";
}

void BreakoutOption::onNextButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over || _waiting) return;
    movePaddle(+PADDLE_STEP);
}

void BreakoutOption::onPrevButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over || _waiting) return;
    movePaddle(-PADDLE_STEP);
}

bool BreakoutOption::onSelectButtonPressed(const StackPage &stackPage) {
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
        serve();
        _waiting = false;
        return false;
    }

    return false;
}

void BreakoutOption::onBackButtonPressed() {
    _active = false;
}

void BreakoutOption::newGame() {
    const uint8_t full = static_cast<uint8_t>((1u << BRICK_COLS) - 1u);
    for (int r = 0; r < BRICK_ROWS; r++) _bricks[r] = full;
    _bricksLeft = static_cast<uint8_t>(BRICK_COLS * BRICK_ROWS);
    _score = 0;
    _lives = START_LIVES;
    _paddleX = SCREEN_W / 2;
    _over = false;
    _won = false;
    _started = true;
    _waiting = true;
    _ballVX = 0;
    _ballVY = 0;
    _ballX = _paddleX;
    _ballY = PADDLE_Y - BALL_HALF - 2;
}

void BreakoutOption::serve() {
    _ballX = _paddleX;
    _ballY = PADDLE_Y - BALL_HALF - 2;
    int vx = 2 + static_cast<int>(esp_random() % 3); // 2..4
    if (esp_random() & 1) vx = -vx;
    _ballVX = static_cast<int8_t>(vx);
    _ballVY = static_cast<int8_t>(-BALL_SPEED);
}

void BreakoutOption::movePaddle(int dx) {
    const int half = PADDLE_W / 2;
    _paddleX = static_cast<int16_t>(
        clamp(_paddleX + dx, COURT_LEFT + half, COURT_RIGHT - half));
}

bool BreakoutOption::hitBrickAt(int bx, int by) {
    // bx, by = centre balle
    if (by < BRICK_AREA_TOP || by > BRICK_AREA_TOP + BRICK_ROWS * (BRICK_H + BRICK_GAP)) {
        return false;
    }
    if (bx < BRICK_AREA_LEFT || bx >= BRICK_AREA_LEFT + BRICK_COLS * (BRICK_W + BRICK_GAP)) {
        return false;
    }

    const int col = (bx - BRICK_AREA_LEFT) / (BRICK_W + BRICK_GAP);
    const int row = (by - BRICK_AREA_TOP) / (BRICK_H + BRICK_GAP);
    if (col < 0 || col >= BRICK_COLS || row < 0 || row >= BRICK_ROWS) return false;

    // Verifier que le point est bien dans la brique (pas dans le gap)
    const int localX = (bx - BRICK_AREA_LEFT) % (BRICK_W + BRICK_GAP);
    const int localY = (by - BRICK_AREA_TOP) % (BRICK_H + BRICK_GAP);
    if (localX >= BRICK_W || localY >= BRICK_H) return false;

    if ((_bricks[row] & (1u << col)) == 0) return false;

    _bricks[row] = static_cast<uint8_t>(_bricks[row] & ~(1u << col));
    if (_bricksLeft > 0) _bricksLeft--;
    _score += static_cast<uint16_t>(10 * (BRICK_ROWS - row)); // rangées hautes = plus de points

    // Rebond : privilégier l'axe de pénétration
    const int brickLeft = BRICK_AREA_LEFT + col * (BRICK_W + BRICK_GAP);
    const int brickTop  = BRICK_AREA_TOP  + row * (BRICK_H + BRICK_GAP);
    const int brickRight  = brickLeft + BRICK_W;
    const int brickBottom = brickTop + BRICK_H;

    const int distL = abs(bx - brickLeft);
    const int distR = abs(bx - brickRight);
    const int distT = abs(by - brickTop);
    const int distB = abs(by - brickBottom);
    const int minH = distL < distR ? distL : distR;
    const int minV = distT < distB ? distT : distB;

    if (minH < minV) {
        _ballVX = static_cast<int8_t>(-_ballVX);
        _ballX = static_cast<int16_t>(distL < distR ? brickLeft - BALL_HALF : brickRight + BALL_HALF);
    } else {
        _ballVY = static_cast<int8_t>(-_ballVY);
        _ballY = static_cast<int16_t>(distT < distB ? brickTop - BALL_HALF : brickBottom + BALL_HALF);
    }

    if (_bricksLeft == 0) {
        _won = true;
        _over = true;
        _ballVX = 0;
        _ballVY = 0;
    }
    return true;
}

void BreakoutOption::updateBall() {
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

        // Murs
        if (_ballX - BALL_HALF <= COURT_LEFT) {
            _ballX = static_cast<int16_t>(COURT_LEFT + BALL_HALF);
            _ballVX = static_cast<int8_t>(abs(static_cast<int>(_ballVX)));
        } else if (_ballX + BALL_HALF >= COURT_RIGHT) {
            _ballX = static_cast<int16_t>(COURT_RIGHT - BALL_HALF);
            _ballVX = static_cast<int8_t>(-abs(static_cast<int>(_ballVX)));
        }
        if (_ballY - BALL_HALF <= COURT_TOP) {
            _ballY = static_cast<int16_t>(COURT_TOP + BALL_HALF);
            _ballVY = static_cast<int8_t>(abs(static_cast<int>(_ballVY)));
        }

        // Briques (test centre + coins approx via centre)
        if (hitBrickAt(_ballX, _ballY)) {
            if (_over) return;
            // un seul rebond brique par sous-pas
        }

        // Raquette
        if (_ballVY > 0 &&
            _ballY + BALL_HALF >= PADDLE_Y &&
            _ballY - BALL_HALF <= PADDLE_Y + PADDLE_H &&
            _ballX >= _paddleX - halfPad && _ballX <= _paddleX + halfPad) {
            _ballY = static_cast<int16_t>(PADDLE_Y - BALL_HALF);
            _ballVY = static_cast<int8_t>(-abs(static_cast<int>(_ballVY)));
            const int offset = _ballX - _paddleX;
            _ballVX = static_cast<int8_t>(clamp(_ballVX + offset / 6, -8, 8));
            if (_ballVX == 0) _ballVX = (esp_random() & 1) ? 2 : -2;
        }

        // Perte de balle
        if (_ballY > COURT_BOTTOM) {
            if (_lives > 0) _lives--;
            if (_lives == 0) {
                _over = true;
                _won = false;
                _ballVX = 0;
                _ballVY = 0;
            } else {
                _waiting = true;
                _ballVX = 0;
                _ballVY = 0;
                _ballX = _paddleX;
                _ballY = PADDLE_Y - BALL_HALF - 2;
            }
            return;
        }
    }
}

bool BreakoutOption::isRunning() {
    return _active && _started && !_showHelp && !_over && !_waiting;
}

bool BreakoutOption::isActive() {
    return _active;
}

bool BreakoutOption::tick(uint32_t /*elapsedMs*/) {
    if (!isRunning()) return false;
    updateBall();
    return true;
}

void BreakoutOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) {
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

void BreakoutOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Paddle left" },
        { "N", "Paddle right" },
        { "S", "Serve / new game" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "BREAKOUT", "Break all the bricks", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void BreakoutOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y) {
    char buf[32];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(GxEPD_BLACK);
    display->setTextWrap(false);

    if (_started && !_over) {
        snprintf(buf, sizeof(buf), "Score %u  Lives %u", _score, _lives);
        printCentered(display, buf, 100, y + 48);
        printCentered(display, "Select: continue", 100, y + 68);
    } else {
        printCentered(display, "Select: play", 100, y + 52);
    }
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    printCentered(display, "Prev/Next: move", 100, y + 88);
}

void BreakoutOption::drawGame(Adafruit_GFX *display) {
    char buf[24];
    display->fillScreen(GxEPD_WHITE);

    // Bordure
    display->drawRect(COURT_LEFT - 1, COURT_TOP - 1,
                      COURT_RIGHT - COURT_LEFT + 2,
                      COURT_BOTTOM - COURT_TOP + 2, GxEPD_BLACK);

    // Score / vies
    display->setTextColor(GxEPD_BLACK);
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "S:%u", _score);
    display->setCursor(COURT_LEFT, 12);
    display->print(buf);
    snprintf(buf, sizeof(buf), "L:%u", _lives);
    display->setCursor(COURT_RIGHT - 28, 12);
    display->print(buf);

    // Briques
    for (int r = 0; r < BRICK_ROWS; r++) {
        if (_bricks[r] == 0) continue;
        for (int c = 0; c < BRICK_COLS; c++) {
            if ((_bricks[r] & (1u << c)) == 0) continue;
            const int x = BRICK_AREA_LEFT + c * (BRICK_W + BRICK_GAP);
            const int y = BRICK_AREA_TOP + r * (BRICK_H + BRICK_GAP);
            display->fillRect(x, y, BRICK_W, BRICK_H, GxEPD_BLACK);
        }
    }

    // Raquette
    display->fillRect(_paddleX - PADDLE_W / 2, PADDLE_Y, PADDLE_W, PADDLE_H, GxEPD_BLACK);

    // Balle
    if (!_waiting || _over) {
        // en waiting on montre quand même la balle sur la raquette
    }
    display->fillRect(_ballX - BALL_HALF, _ballY - BALL_HALF, BALL_SIZE, BALL_SIZE, GxEPD_BLACK);

    if (_waiting && !_over) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        printCentered(display, "Select : serve", SCREEN_W / 2, SCREEN_H / 2 + 20);
    }

    if (_over) {
        constexpr int bw = 160;
        constexpr int bh = 56;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_H - bh) / 2;
        display->fillRect(bx, by, bw, bh, GxEPD_WHITE);
        display->drawRect(bx, by, bw, bh, GxEPD_BLACK);
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, _won ? "YOU WIN!" : "GAME OVER", SCREEN_W / 2, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select : replay", SCREEN_W / 2, by + 42);
    }
}
