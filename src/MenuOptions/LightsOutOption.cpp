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
#include <string.h>
#include "ArduinoNvs.h"
#include "LightsOutOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    constexpr int SCREEN_W = 200;
    constexpr int HEADER_H = 21;
    constexpr int SIZE     = LightsOutOption::SIZE;
    constexpr int CELL     = 32;
    constexpr int BOARD_W  = CELL * SIZE;              // 160
    constexpr int BOARD_X  = (SCREEN_W - BOARD_W) / 2; // 20
    constexpr int BOARD_Y  = 28;

    constexpr const char *NVS_LEVEL_KEY = "lo_level";

    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }
}

uint8_t  LightsOutOption::_cells[LightsOutOption::CELLS] = {0};
uint8_t  LightsOutOption::_cursor = LightsOutOption::CELLS / 2;
uint16_t LightsOutOption::_level = 1;
uint16_t LightsOutOption::_moves = 0;
bool     LightsOutOption::_started = false;
bool     LightsOutOption::_won = false;
bool     LightsOutOption::_active = false;
bool     LightsOutOption::_showHelp = false;
bool     LightsOutOption::_loaded = false;

LightsOutOption::LightsOutOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string LightsOutOption::getTitle() {
    return ">Lights Out";
}

std::string LightsOutOption::getDescription(const StackPage &stackPage) {
    return "";
}

// ---------------------------------------------------------------- buttons

void LightsOutOption::onNextButtonPressed() {
    if (!_active || _won) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + 1) % CELLS);
}

void LightsOutOption::onPrevButtonPressed() {
    if (!_active || _won) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + CELLS - 1) % CELLS);
}

bool LightsOutOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        loadProgress();
        if (!_started) newLevel();
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        return false;
    }

    if (_won) {
        _level++;
        saveProgress(_level);
        newLevel();
        return false;
    }

    toggle(_cursor);
    _moves++;
    if (allOff()) {
        _won = true;
        saveProgress(static_cast<uint16_t>(_level + 1));
    }
    return false;
}

void LightsOutOption::onBackButtonPressed() {
    _active = false;
}

bool LightsOutOption::onPrevNextPressed() {
    if (!isRunning()) return false;
    _cursor = static_cast<uint8_t>((_cursor + SIZE) % CELLS);
    return true;
}

bool LightsOutOption::isRunning() {
    return _active && _started && !_showHelp && !_won;
}

bool LightsOutOption::isActive() {
    return _active;
}

// ------------------------------------------------------------------ game

void LightsOutOption::loadProgress() {
    if (_loaded) return;
    int32_t lvl = 1;
    if (_nvs) lvl = _nvs->getInt(NVS_LEVEL_KEY, 1);
    if (lvl < 1 || lvl > 9999) lvl = 1;
    _level = static_cast<uint16_t>(lvl);
    _loaded = true;
}

void LightsOutOption::saveProgress(uint16_t level) {
    if (_nvs) _nvs->setInt(NVS_LEVEL_KEY, static_cast<int32_t>(level));
}

void LightsOutOption::toggle(int idx) {
    const int r = idx / SIZE;
    const int c = idx % SIZE;
    _cells[idx] ^= 1;
    if (r > 0)        _cells[idx - SIZE] ^= 1;
    if (r < SIZE - 1) _cells[idx + SIZE] ^= 1;
    if (c > 0)        _cells[idx - 1] ^= 1;
    if (c < SIZE - 1) _cells[idx + 1] ^= 1;
}

bool LightsOutOption::allOff() const {
    for (int i = 0; i < CELLS; i++) {
        if (_cells[i]) return false;
    }
    return true;
}

int LightsOutOption::litCount() const {
    int n = 0;
    for (int i = 0; i < CELLS; i++) n += _cells[i] ? 1 : 0;
    return n;
}

void LightsOutOption::newLevel() {
    // Level 1: 3 presses, +1 press per level, capped at 16.
    int presses = 2 + static_cast<int>(_level);
    if (presses > 16) presses = 16;

    do {
        memset(_cells, 0, sizeof(_cells));

        // Pick 'presses' distinct cells (partial Fisher-Yates shuffle)
        uint8_t order[CELLS];
        for (int i = 0; i < CELLS; i++) order[i] = static_cast<uint8_t>(i);
        for (int i = 0; i < presses; i++) {
            const int j = i + static_cast<int>(esp_random() % static_cast<uint32_t>(CELLS - i));
            const uint8_t t = order[i];
            order[i] = order[j];
            order[j] = t;
            toggle(order[i]);
        }
    } while (allOff());   // unlikely ("silent" patterns): retry

    _cursor = CELLS / 2;
    _moves = 0;
    _won = false;
    _started = true;
}

// ----------------------------------------------------------------- drawing

void LightsOutOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void LightsOutOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Previous cell" },
        { "N", "Next cell" },
        { "P+N", "Row down" },
        { "S", "Flip the cross (+)" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "LIGHTS OUT", "Turn all the lights off", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void LightsOutOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadProgress();
    char buf[32];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    snprintf(buf, sizeof(buf), "Level %u", static_cast<unsigned>(_level));
    printCentered(display, buf, 100, y + 40);
    printCentered(display, (_started && !_won) ? "Select: continue" : "Select: play", 100, y + 60);
}

void LightsOutOption::drawGame(Adafruit_GFX *display) {
    char buf[32];

    display->fillScreen(themeBg());
    display->setTextWrap(false);

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);

    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    snprintf(buf, sizeof(buf), "LIGHTS OUT %u", static_cast<unsigned>(_level));
    display->print(buf);

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "M:%u  On:%d", static_cast<unsigned>(_moves), litCount());
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(SCREEN_W - static_cast<int16_t>(tw) - 6, 14);
    display->print(buf);

    // --- Grid ---
    for (int r = 0; r < SIZE; r++) {
        for (int c = 0; c < SIZE; c++) {
            const int idx = r * SIZE + c;
            const bool lit = _cells[idx] != 0;
            const int16_t cx = static_cast<int16_t>(BOARD_X + c * CELL);
            const int16_t cy = static_cast<int16_t>(BOARD_Y + r * CELL);
            const bool isCursor = (!_won && idx == _cursor);

            if (lit) {
                display->fillRoundRect(cx + 2, cy + 2, CELL - 4, CELL - 4, 4, themeFg());
                // "bulb": small white disc at the center
                display->fillCircle(cx + CELL / 2, cy + CELL / 2, 4, themeBg());
            } else {
                display->drawRoundRect(cx + 3, cy + 3, CELL - 6, CELL - 6, 4, themeFg());
            }

            if (isCursor) {
                if (lit) {
                    display->drawRoundRect(cx + 5, cy + 5, CELL - 10, CELL - 10, 3, themeBg());
                } else {
                    display->drawRoundRect(cx + 1, cy + 1, CELL - 2, CELL - 2, 5, themeFg());
                    display->drawRoundRect(cx + 5, cy + 5, CELL - 10, CELL - 10, 3, themeFg());
                }
            }
        }
    }

    // --- Level solved ---
    if (_won) {
        constexpr int bw = 150;
        constexpr int bh = 56;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_W - bh) / 2;
        const int cx = SCREEN_W / 2;

        display->fillRect(bx, by, bw, bh, themeBg());
        display->drawRect(bx, by, bw, bh, themeFg());
        display->drawRect(bx + 1, by + 1, bw - 2, bh - 2, themeFg());
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, "ALL OFF !", cx, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        snprintf(buf, sizeof(buf), "%u moves", static_cast<unsigned>(_moves));
        printCentered(display, buf, cx, by + 35);
        printCentered(display, "Select: next level", cx, by + 48);
    }
}
