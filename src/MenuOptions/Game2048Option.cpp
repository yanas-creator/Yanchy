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
#include "Game2048Option.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    constexpr int SCREEN_W  = 200;
    constexpr int SCREEN_H  = 200;
    constexpr int HEADER_H  = 26;
    constexpr int GRID_PAD  = 4;
    constexpr int CELL_GAP  = 3;
    constexpr int GRID_AREA = SCREEN_H - HEADER_H - GRID_PAD; // 170 px
    constexpr int CELL_SIZE = (GRID_AREA - CELL_GAP * 5) / 4; // 38 px
    constexpr int BOARD_W   = CELL_SIZE * 4 + CELL_GAP * 5;   // 167 px
    constexpr int BOARD_X   = (SCREEN_W - BOARD_W) / 2;       // 16 px
    constexpr int BOARD_Y   = HEADER_H;                       // 26 px

    constexpr const char *NVS_BEST_KEY = "2048_hi";

    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    void printCenteredInBox(Adafruit_GFX *d, const char *s, int16_t bx, int16_t by, int16_t bw, int16_t bh) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        int16_t cx = bx + (bw - static_cast<int16_t>(w)) / 2 - x1;
        int16_t cy = by + (bh - static_cast<int16_t>(h)) / 2 - y1;
        d->setCursor(cx, cy);
        d->print(s);
    }
}

uint16_t Game2048Option::_board[Game2048Option::GRID_SIZE][Game2048Option::GRID_SIZE] = {{0}};
uint32_t Game2048Option::_score = 0;
uint32_t Game2048Option::_best = 0;
bool     Game2048Option::_started = false;
bool     Game2048Option::_over = false;
bool     Game2048Option::_won = false;
bool     Game2048Option::_active = false;
bool Game2048Option::_showHelp = false;
bool     Game2048Option::_bestLoaded = false;

Game2048Option::Game2048Option(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string Game2048Option::getTitle() {
    return ">2048";
}

std::string Game2048Option::getDescription(const StackPage &stackPage) {
    return "";
}

void Game2048Option::onNextButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over) return;
    move(DIR_RIGHT);
}

void Game2048Option::onPrevButtonPressed() {
    if (_active && _showHelp) { _showHelp = false; return; }
    if (!_active || _over) return;
    move(DIR_LEFT);
}

bool Game2048Option::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        loadBest();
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

    move(DIR_UP);
    return false;
}

void Game2048Option::onBackButtonPressed() {
    _active = false;
    saveBest();
}

bool Game2048Option::onPrevNextPressed() {
    if (!isRunning()) return false;
    return move(DIR_DOWN);
}

bool Game2048Option::isRunning() {
    return _active && _started && !_showHelp && !_over;
}

bool Game2048Option::isActive() {
    return _active;
}

void Game2048Option::newGame() {
    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            _board[r][c] = 0;
        }
    }
    _score = 0;
    _over = false;
    _won = false;
    _started = true;
    spawnTile();
    spawnTile();
}

void Game2048Option::spawnTile() {
    int emptyR[GRID_SIZE * GRID_SIZE];
    int emptyC[GRID_SIZE * GRID_SIZE];
    int count = 0;

    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            if (_board[r][c] == 0) {
                emptyR[count] = r;
                emptyC[count] = c;
                count++;
            }
        }
    }

    if (count == 0) return;

    int idx = static_cast<int>(esp_random() % static_cast<uint32_t>(count));
    uint16_t val = ((esp_random() % 10) == 0) ? 4 : 2;
    _board[emptyR[idx]][emptyC[idx]] = val;
}

bool Game2048Option::move(Dir dir) {
    bool changed = false;

    for (int i = 0; i < GRID_SIZE; i++) {
        uint16_t line[GRID_SIZE] = {0};

        // Extract the row or column in move order
        for (int j = 0; j < GRID_SIZE; j++) {
            int r = 0, c = 0;
            switch (dir) {
                case DIR_LEFT:  r = i; c = j; break;
                case DIR_RIGHT: r = i; c = GRID_SIZE - 1 - j; break;
                case DIR_UP:    r = j; c = i; break;
                case DIR_DOWN:  r = GRID_SIZE - 1 - j; c = i; break;
            }
            line[j] = _board[r][c];
        }

        // Compact non-zero cells
        uint16_t compact[GRID_SIZE] = {0};
        int pos = 0;
        for (int j = 0; j < GRID_SIZE; j++) {
            if (line[j] != 0) {
                compact[pos++] = line[j];
            }
        }

        // Merge identical adjacent pairs
        uint16_t merged[GRID_SIZE] = {0};
        int mPos = 0;
        for (int j = 0; j < pos; j++) {
            if (j + 1 < pos && compact[j] == compact[j + 1]) {
                uint16_t val = static_cast<uint16_t>(compact[j] * 2);
                merged[mPos++] = val;
                _score += val;
                if (val == 2048) _won = true;
                j++;
            } else {
                merged[mPos++] = compact[j];
            }
        }

        // Write back to the grid and detect any change
        for (int j = 0; j < GRID_SIZE; j++) {
            int r = 0, c = 0;
            switch (dir) {
                case DIR_LEFT:  r = i; c = j; break;
                case DIR_RIGHT: r = i; c = GRID_SIZE - 1 - j; break;
                case DIR_UP:    r = j; c = i; break;
                case DIR_DOWN:  r = GRID_SIZE - 1 - j; c = i; break;
            }
            if (_board[r][c] != merged[j]) {
                _board[r][c] = merged[j];
                changed = true;
            }
        }
    }

    if (changed) {
        spawnTile();
        saveBest();
        if (!canMove()) {
            _over = true;
        }
    }

    return changed;
}

bool Game2048Option::canMove() const {
    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            if (_board[r][c] == 0) return true;
            if (c + 1 < GRID_SIZE && _board[r][c] == _board[r][c + 1]) return true;
            if (r + 1 < GRID_SIZE && _board[r][c] == _board[r + 1][c]) return true;
        }
    }
    return false;
}

void Game2048Option::loadBest() {
    if (_bestLoaded) return;
    if (_nvs) _best = static_cast<uint32_t>(_nvs->getInt(NVS_BEST_KEY, 0));
    _bestLoaded = true;
}

void Game2048Option::saveBest() {
    loadBest();
    if (_score <= _best) return;
    _best = _score;
    if (_nvs) _nvs->setInt(NVS_BEST_KEY, static_cast<int32_t>(_best));
}

void Game2048Option::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void Game2048Option::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Slide left" },
        { "N", "Slide right" },
        { "S", "Slide up" },
        { "P+N", "Slide down" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "2048", "Merge tiles to reach 2048", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void Game2048Option::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadBest();
    char buf[28];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    snprintf(buf, sizeof(buf), "Best: %lu", static_cast<unsigned long>(_best));
    printCentered(display, buf, 100, y + 40);
    printCentered(display, _started && !_over ? "Select: continue" : "Select: play", 100, y + 60);
}

void Game2048Option::drawGame(Adafruit_GFX *display) {
    loadBest();
    char buf[24];

    display->fillScreen(themeBg());
    display->setTextWrap(false);

    // --- Top banner (fixed black background, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("2048");

    const uint32_t best = (_score > _best) ? _score : _best;
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "S:%lu  B:%lu", static_cast<unsigned long>(_score), static_cast<unsigned long>(best));
    int16_t x1, y1;
    uint16_t w, h;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &w, &h);
    display->setCursor(SCREEN_W - static_cast<int16_t>(w) - 6, 14);
    display->print(buf);

    // --- 4x4 grid frame ---
    display->drawRect(BOARD_X, BOARD_Y, BOARD_W, BOARD_W, themeFg());

    for (int r = 0; r < GRID_SIZE; r++) {
        for (int c = 0; c < GRID_SIZE; c++) {
            const uint16_t val = _board[r][c];
            const int16_t cx = BOARD_X + CELL_GAP + c * (CELL_SIZE + CELL_GAP);
            const int16_t cy = BOARD_Y + CELL_GAP + r * (CELL_SIZE + CELL_GAP);

            if (val == 0) {
                // Empty cell: subtle center dot
                display->drawPixel(cx + CELL_SIZE / 2, cy + CELL_SIZE / 2, themeFg());
                continue;
            }

            // Tiles >= 128 on inverted black background for better visual contrast
            const bool inverted = (val >= 128);
            if (inverted) {
                display->fillRoundRect(cx, cy, CELL_SIZE, CELL_SIZE, 3, themeFg());
                display->setTextColor(themeBg());
            } else {
                display->drawRoundRect(cx, cy, CELL_SIZE, CELL_SIZE, 3, themeFg());
                if (val >= 16) {
                    display->drawRoundRect(cx + 1, cy + 1, CELL_SIZE - 2, CELL_SIZE - 2, 2, themeFg());
                }
                display->setTextColor(themeFg());
            }

            snprintf(buf, sizeof(buf), "%u", val);
            if (val >= 1000) {
                display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
            } else if (val >= 100) {
                display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
            } else {
                display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
            }
            printCenteredInBox(display, buf, cx, cy, CELL_SIZE, CELL_SIZE);
        }
    }

    // --- Game Over ---
    if (_over) {
        constexpr int bw = 160;
        constexpr int bh = 56;
        const int bx = (SCREEN_W - bw) / 2;
        const int by = (SCREEN_H - bh) / 2;
        const int cx = SCREEN_W / 2;

        display->fillRect(bx, by, bw, bh, themeBg());
        display->drawRect(bx, by, bw, bh, themeFg());
        display->setTextColor(themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        printCentered(display, _won ? "2048 ! GAME OVER" : "GAME OVER", cx, by + 22);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select : replay", cx, by + 42);
    }
}
