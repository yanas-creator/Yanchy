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
    constexpr int HEADER_H     = 26;  // top banner height (black strip, white text)
    constexpr int COURT_LEFT   = PongOption::COURT_MARGIN;
    constexpr int COURT_RIGHT  = PongOption::SCREEN_W - PongOption::COURT_MARGIN;
    constexpr int COURT_TOP    = HEADER_H + 2;  // court starts below the banner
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
        d->fillRect(x, y, PongOption::PADDLE_W, PongOption::PADDLE_H, themeFg());
    }

    inline void drawBall(Adafruit_GFX *d, int cx, int cy) {
        d->fillRect(cx - BALL_HALF, cy - BALL_HALF,
                    PongOption::BALL_SIZE, PongOption::BALL_SIZE, themeFg());
    }
}

// === Persistent variables (survive deep sleep) ===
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

// === Menu interface ===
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
        // Restart the serve after a point
        const bool towardPlayer = (_scoreAI > _scorePlayer); // favors the loser
        serve(towardPlayer);
        _waiting = false;
        return false;
    }

    // During the game: no special action on Select
    return false;
}

void PongOption::onBackButtonPressed() {
    _active = false;
}

// === Engine ===
void PongOption::newGame() {
    _scorePlayer = 0;
    _scoreAI = 0;
    _playerX = SCREEN_W / 2;
    _aiX = SCREEN_W / 2;
    _over = false;
    _started = true;
    _waiting = false;
    serve(true);  // first ball toward the player
}

void PongOption::serve(bool towardPlayer) {
    _ballX = SCREEN_W / 2;
    _ballY = SCREEN_H / 2;
    // Slightly random angle (non-zero VX)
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
    // Follows the ball with a limited speed (and a bit of "lag" to stay playable)
    const int target = _ballX;
    int dx = target - _aiX;
    if (dx > AI_SPEED) dx = AI_SPEED;
    else if (dx < -AI_SPEED) dx = -AI_SPEED;

    // Occasional small random error so it is not perfect
    if ((esp_random() % 8) == 0) {
        dx += (esp_random() & 1) ? 1 : -1;
    }

    const int half = PADDLE_W / 2;
    _aiX = static_cast<int16_t>(
        clamp(_aiX + dx, COURT_LEFT + half, COURT_RIGHT - half));
}

void PongOption::updateBall() {
    // Movement in 1 px sub-steps to avoid tunneling
    // (ball passing through the paddle when |V| is large).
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

        // Left / right walls
        if (_ballX - BALL_HALF <= COURT_LEFT) {
            _ballX = static_cast<int16_t>(COURT_LEFT + BALL_HALF);
            _ballVX = static_cast<int8_t>(abs(static_cast<int>(_ballVX)));
        } else if (_ballX + BALL_HALF >= COURT_RIGHT) {
            _ballX = static_cast<int16_t>(COURT_RIGHT - BALL_HALF);
            _ballVX = static_cast<int8_t>(-abs(static_cast<int>(_ballVX)));
        }

        // AI paddle (top) — only when moving up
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

        // Player paddle (bottom) — only when moving down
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

        // Point scored → exit right away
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

// === Drawing ===
void PongOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void PongOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    char buf[32];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    if (_started && !_over) {
        snprintf(buf, sizeof(buf), "%u - %u", _scorePlayer, _scoreAI);
        printCentered(display, buf, 100, y + 40);
        printCentered(display, "Select: continue", 100, y + 60);
    } else {
        printCentered(display, "Select: play", 100, y + 60);
    }
}

void PongOption::drawGame(Adafruit_GFX *display) {
    char buf[24];

    display->fillScreen(themeBg());

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("PONG");

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "%u - %u", static_cast<unsigned>(_scorePlayer),
             static_cast<unsigned>(_scoreAI));
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(static_cast<int16_t>(SCREEN_W - static_cast<int16_t>(tw) - 6), 14);
    display->print(buf);

    display->setTextColor(themeFg());

    // Court border
    display->drawRect(COURT_LEFT - 1, COURT_TOP - 1,
                      COURT_RIGHT - COURT_LEFT + 2,
                      COURT_BOTTOM - COURT_TOP + 2, themeFg());

    // Dashed center line
    for (int y = COURT_TOP + 4; y < COURT_BOTTOM - 4; y += 10) {
        display->drawFastVLine(SCREEN_W / 2, y, 5, themeFg());
    }

    // Paddles + ball
    drawPaddle(display, _aiX, AI_Y);
    drawPaddle(display, _playerX, PLAYER_Y);
    if (!_waiting && !_over) {
        drawBall(display, _ballX, _ballY);
    }

    // Message between points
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
        display->fillRect(bx, by, bw, bh, themeBg());
        display->drawRect(bx, by, bw, bh, themeFg());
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
