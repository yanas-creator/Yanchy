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
#include "SnakeOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    inline void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    constexpr int DX[4] = { 0, 1, 0, -1 };
    constexpr int DY[4] = { -1, 0, 1, 0 };
    constexpr int HEADER_H = 26; // top banner height (black strip, white text)
}

uint8_t  SnakeOption::_body[MAX_LEN] = {0};
uint16_t SnakeOption::_len = 0;
uint16_t SnakeOption::_head = 0;
int8_t   SnakeOption::_dir = RIGHT;
int8_t   SnakeOption::_pendingDir = -1;
uint8_t  SnakeOption::_food = 0;
uint16_t SnakeOption::_score = 0;
uint32_t SnakeOption::_lastStepMs = 0;
bool     SnakeOption::_started = false;
bool     SnakeOption::_over = false;
bool     SnakeOption::_active = false;
bool     SnakeOption::_showHelp = false;
bool     SnakeOption::_waiting = false;

SnakeOption::SnakeOption() {}

std::string SnakeOption::getTitle() {
    return ">Snake";
}

std::string SnakeOption::getDescription(const StackPage &stackPage) {
    return "";
}

void SnakeOption::onNextButtonPressed() {
    if (_active && _showHelp) {
        _showHelp = false;
        _waiting = false;
        _lastStepMs = millis();
        return;
    }
    if (!_active || _over || _waiting) return;
    turnRight();
}

void SnakeOption::onPrevButtonPressed() {
    if (_active && _showHelp) {
        _showHelp = false;
        _waiting = false;
        _lastStepMs = millis();
        return;
    }
    if (!_active || _over || _waiting) return;
    turnLeft();
}

bool SnakeOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        if (!_started) newGame();
        return true;
    }
    if (_showHelp) {
        _showHelp = false;
        _waiting = false;
        _lastStepMs = millis();
        return false;
    }
    if (_over) {
        newGame();
        return false;
    }
    if (_waiting) {
        _waiting = false;
        _lastStepMs = millis();
        return false;
    }
    return false;
}

void SnakeOption::onBackButtonPressed() {
    _active = false;
}

void SnakeOption::turnLeft() {
    // Optimization: if a move is already pending, use the pending
    // direction to chain turns instead of blocking the press.
    int8_t refDir = (_pendingDir >= 0) ? _pendingDir : _dir;
    _pendingDir = static_cast<int8_t>((refDir + 3) & 3);
}

void SnakeOption::turnRight() {
    int8_t refDir = (_pendingDir >= 0) ? _pendingDir : _dir;
    _pendingDir = static_cast<int8_t>((refDir + 1) & 3);
}

void SnakeOption::newGame() {
    _len = START_LEN;
    _head = START_LEN - 1;
    _dir = RIGHT;
    _pendingDir = -1;
    _score = 0;
    _over = false;
    _started = true;
    _waiting = true;
    // Horizontal body at the center: head facing right
    const int cy = GRID / 2;
    const int cx = GRID / 2;
    for (int i = 0; i < START_LEN; i++) {
        _body[i] = static_cast<uint8_t>(pack(cx - (START_LEN - 1 - i), cy));
    }
    placeFood();
    _lastStepMs = millis();
}

void SnakeOption::placeFood() {
    for (int tries = 0; tries < 200; tries++) {
        const int fx = static_cast<int>(esp_random() % GRID);
        const int fy = static_cast<int>(esp_random() % GRID);
        const uint8_t p = static_cast<uint8_t>(pack(fx, fy));
        bool onBody = false;
        for (uint16_t i = 0; i < _len; i++) {
            const uint16_t idx = (_head + MAX_LEN - i) % MAX_LEN;
            if (_body[idx] == p) { onBody = true; break; }
        }
        if (!onBody) {
            _food = p;
            return;
        }
    }
    _food = static_cast<uint8_t>(pack(0, 0));
}

bool SnakeOption::stepOnce() {
    if (_pendingDir >= 0) {
        // Direct U-turn forbidden
        if (((_pendingDir + 2) & 3) != (_dir & 3)) {
            _dir = _pendingDir;
        }
        _pendingDir = -1;
    }

    int hx, hy;
    unpack(_body[_head], hx, hy);
    int nx = hx + DX[_dir];
    int ny = hy + DY[_dir];

    // Walls = game over
    if (nx < 0 || nx >= GRID || ny < 0 || ny >= GRID) {
        _over = true;
        return true;
    }

    const uint8_t np = static_cast<uint8_t>(pack(nx, ny));

    // Body collision (ignore the tail cell that will move if not growing)
    const bool grow = (np == _food);
    for (uint16_t i = 0; i < _len; i++) {
        // Skip tail cell if not growing
        if (!grow && i == _len - 1) continue;
        const uint16_t idx = (_head + MAX_LEN - i) % MAX_LEN;
        if (_body[idx] == np) {
            _over = true;
            return true;
        }
    }

    _head = static_cast<uint16_t>((_head + 1) % MAX_LEN);
    _body[_head] = np;

    if (grow) {
        if (_len < MAX_LEN) _len++;
        _score++;
        placeFood();
    }

    return true;
}

bool SnakeOption::isRunning() {
    return _active && _started && !_showHelp && !_over && !_waiting;
}

bool SnakeOption::isActive() {
    return _active;
}

bool SnakeOption::tick(uint32_t /*elapsedMs*/) {
    if (!isRunning()) return false;

    const uint32_t now = millis();
    // Speed: slightly faster as the score grows
    int interval = STEP_MS - static_cast<int>(_score / 5) * 10;
    if (interval < 90) interval = 90;

    if (now - _lastStepMs < static_cast<uint32_t>(interval)) {
        return false;
    }
    _lastStepMs = now;
    return stepOnce();
}

void SnakeOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void SnakeOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Turn left" },
        { "N", "Turn right" },
        { "S", "Start / replay" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "SNAKE", "Eat food, avoid walls", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void SnakeOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    char buf[32];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    if (_started && !_over) {
        snprintf(buf, sizeof(buf), "Score %u", _score);
        printCentered(display, buf, 100, y + 40);
        printCentered(display, "Select: continue", 100, y + 60);
    } else {
        printCentered(display, "Select: play", 100, y + 60);
    }
}

void SnakeOption::drawGame(Adafruit_GFX *display) {
    char buf[24];
    display->fillScreen(themeBg());

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("SNAKE");

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "S:%u", static_cast<unsigned>(_score));
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(static_cast<int16_t>(SCREEN_W - static_cast<int16_t>(tw) - 6), 14);
    display->print(buf);

    display->setTextColor(themeFg());

    // Frame
    display->drawRect(ORIGIN_X - 1, ORIGIN_Y - 1,
                      GRID * CELL + 2, GRID * CELL + 2, themeFg());

    // Body
    for (uint16_t i = 0; i < _len; i++) {
        const uint16_t idx = (_head + MAX_LEN - i) % MAX_LEN;
        int x, y;
        unpack(_body[idx], x, y);
        const int px = ORIGIN_X + x * CELL;
        const int py = ORIGIN_Y + y * CELL;
        if (i == 0) {
            display->fillRect(px + 1, py + 1, CELL - 2, CELL - 2, themeFg());
        } else {
            display->fillRect(px + 2, py + 2, CELL - 4, CELL - 4, themeFg());
        }
    }

    // Food
    {
        int fx, fy;
        unpack(_food, fx, fy);
        const int px = ORIGIN_X + fx * CELL;
        const int py = ORIGIN_Y + fy * CELL;
        display->drawRect(px + 2, py + 2, CELL - 4, CELL - 4, themeFg());
        display->drawLine(px + 2, py + 2, px + CELL - 3, py + CELL - 3, themeFg());
        display->drawLine(px + CELL - 3, py + 2, px + 2, py + CELL - 3, themeFg());
    }

    if (_waiting && !_over) {
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        printCentered(display, "Select : start", SCREEN_W / 2, SCREEN_H - 8);
    }

    if (_over) {
        constexpr int bw = 160;
        constexpr int bh = 56;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_H - bh) / 2;
        display->fillRect(bx, by, bw, bh, themeBg());
        display->drawRect(bx, by, bw, bh, themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, "GAME OVER", SCREEN_W / 2, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        snprintf(buf, sizeof(buf), "Score %u — Select", _score);
        printCentered(display, buf, SCREEN_W / 2, by + 42);
    }
}
