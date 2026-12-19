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
#include "MinesweeperOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    constexpr int SCREEN_W = 200;
    constexpr int HEADER_H = 21;
    constexpr int W = MinesweeperOption::W;
    constexpr int H = MinesweeperOption::H;
    constexpr int CELL = 19;
    constexpr int BOARD_W = CELL * W;                  // 171
    constexpr int BOARD_H = CELL * H;                  // 171
    constexpr int BOARD_X = (SCREEN_W - BOARD_W) / 2;  // 14
    constexpr int BOARD_Y = 25;

    constexpr const char *NVS_WINS = "ms_wins";
    constexpr const char *NVS_LOSS = "ms_loss";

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
        d->setCursor(static_cast<int16_t>(bx + (bw - static_cast<int16_t>(w)) / 2 - x1),
                     static_cast<int16_t>(by + (bh - static_cast<int16_t>(h)) / 2 - y1));
        d->print(s);
    }

    // Mine: disc + 4 spikes
    void drawMine(Adafruit_GFX *d, int16_t mx, int16_t my, uint16_t color) {
        d->fillCircle(mx, my, 4, color);
        d->drawFastHLine(mx - 7, my, 15, color);
        d->drawFastVLine(mx, my - 7, 15, color);
        d->drawLine(mx - 5, my - 5, mx + 5, my + 5, color);
        d->drawLine(mx - 5, my + 5, mx + 5, my - 5, color);
    }

    // Flag (drawn on black background: white triangle + pole)
    void drawFlag(Adafruit_GFX *d, int16_t cx, int16_t cy, uint16_t color) {
        d->fillTriangle(cx + 5, cy + 4, cx + 5, cy + 11, cx + 13, cy + 7, color);
        d->drawFastVLine(cx + 5, cy + 4, 12, color);
        d->drawFastHLine(cx + 4, cy + 15, 7, color);
    }
}

uint8_t  MinesweeperOption::_cells[MinesweeperOption::CELLS] = {0};
uint8_t  MinesweeperOption::_cursor = MinesweeperOption::CELLS / 2;
uint8_t  MinesweeperOption::_state = MinesweeperOption::ST_PLAYING;
uint8_t  MinesweeperOption::_flags = 0;
uint8_t  MinesweeperOption::_opened = 0;
uint16_t MinesweeperOption::_wins = 0;
uint16_t MinesweeperOption::_losses = 0;
bool     MinesweeperOption::_minesPlaced = false;
bool     MinesweeperOption::_started = false;
bool     MinesweeperOption::_active = false;
bool     MinesweeperOption::_showHelp = false;
bool     MinesweeperOption::_loaded = false;

MinesweeperOption::MinesweeperOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string MinesweeperOption::getTitle() {
    return ">Minesweeper";
}

std::string MinesweeperOption::getDescription(const StackPage &stackPage) {
    return "";
}

// ---------------------------------------------------------------- buttons

void MinesweeperOption::onNextButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + 1) % CELLS);
}

void MinesweeperOption::onPrevButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + CELLS - 1) % CELLS);
}

bool MinesweeperOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        loadStats();
        if (!_started) newGame();
        return true;
    }

    if (_showHelp) {
        _showHelp = false;
        return false;
    }

    if (_state != ST_PLAYING) {
        newGame();
        return false;
    }

    reveal(_cursor);
    return false;
}

void MinesweeperOption::onBackButtonPressed() {
    _active = false;
}

bool MinesweeperOption::onPrevNextPressed() {
    if (!isRunning()) return false;
    _cursor = static_cast<uint8_t>((_cursor + W) % CELLS);
    return true;
}

bool MinesweeperOption::onSelectChord(uint8_t chord) {
    if (!isRunning()) return false;

    if (chord == CHORD_FLAG) {
        toggleFlag(_cursor);
        return true;
    }
    if (chord == CHORD_UP) {
        _cursor = static_cast<uint8_t>((_cursor + CELLS - W) % CELLS);
        return true;
    }
    return false;
}

bool MinesweeperOption::isRunning() {
    return _active && _started && !_showHelp && _state == ST_PLAYING;
}

bool MinesweeperOption::isActive() {
    return _active;
}

// ------------------------------------------------------------------ game

void MinesweeperOption::loadStats() {
    if (_loaded) return;
    if (_nvs) {
        _wins   = static_cast<uint16_t>(_nvs->getInt(NVS_WINS, 0));
        _losses = static_cast<uint16_t>(_nvs->getInt(NVS_LOSS, 0));
    }
    _loaded = true;
}

void MinesweeperOption::saveStats() {
    if (!_nvs) return;
    _nvs->setInt(NVS_WINS, static_cast<int32_t>(_wins));
    _nvs->setInt(NVS_LOSS, static_cast<int32_t>(_losses));
}

void MinesweeperOption::newGame() {
    memset(_cells, 0, sizeof(_cells));
    _cursor = CELLS / 2;
    _state = ST_PLAYING;
    _flags = 0;
    _opened = 0;
    _minesPlaced = false;
    _started = true;
}

int MinesweeperOption::neighbors(int idx, int out[8]) const {
    const int r = idx / W;
    const int c = idx % W;
    int n = 0;
    for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0) continue;
            const int rr = r + dr, cc = c + dc;
            if (rr < 0 || rr >= H || cc < 0 || cc >= W) continue;
            out[n++] = rr * W + cc;
        }
    }
    return n;
}

void MinesweeperOption::placeMines(int safeIdx) {
    // Candidate cells: everything except the played cell and its neighbors
    bool excluded[CELLS] = {false};
    excluded[safeIdx] = true;
    int nb[8];
    const int nn = neighbors(safeIdx, nb);
    for (int i = 0; i < nn; i++) excluded[nb[i]] = true;

    uint8_t cand[CELLS];
    int nc = 0;
    for (int i = 0; i < CELLS; i++) {
        if (!excluded[i]) cand[nc++] = static_cast<uint8_t>(i);
    }

    // Partial Fisher-Yates shuffle: first MINES cells
    for (int i = 0; i < MINES && i < nc; i++) {
        const int j = i + static_cast<int>(esp_random() % static_cast<uint32_t>(nc - i));
        const uint8_t t = cand[i];
        cand[i] = cand[j];
        cand[j] = t;
        _cells[cand[i]] |= F_MINE;
    }

    // Number of neighboring mines
    for (int i = 0; i < CELLS; i++) {
        if (_cells[i] & F_MINE) continue;
        const int n = neighbors(i, nb);
        int count = 0;
        for (int k = 0; k < n; k++) {
            if (_cells[nb[k]] & F_MINE) count++;
        }
        _cells[i] = static_cast<uint8_t>((_cells[i] & 0x0F) | (count << 4));
    }

    _minesPlaced = true;
}

// Open a cell; if it has no neighboring mine, push it on the stack to propagate.
void MinesweeperOption::openCell(int idx, int *stack, int &sp) {
    if (_cells[idx] & (F_OPEN | F_FLAG | F_MINE)) return;
    _cells[idx] |= F_OPEN;
    _opened++;
    if ((_cells[idx] >> 4) == 0) stack[sp++] = idx;
}

void MinesweeperOption::floodFrom(int idx) {
    int stack[CELLS];
    int sp = 0;
    openCell(idx, stack, sp);
    while (sp > 0) {
        const int cur = stack[--sp];
        int nb[8];
        const int n = neighbors(cur, nb);
        for (int k = 0; k < n; k++) openCell(nb[k], stack, sp);
    }
}

void MinesweeperOption::reveal(int idx) {
    const uint8_t c = _cells[idx];

    if (c & F_FLAG) return;                       // the flag must be removed first
    if (c & F_OPEN) { chordOpen(idx); return; }   // already opened number

    if (!_minesPlaced) placeMines(idx);

    if (_cells[idx] & F_MINE) {
        _cells[idx] |= F_OPEN;
        finish(false);
        return;
    }

    floodFrom(idx);
    if (_opened >= CELLS - MINES) finish(true);
}

// On a number whose neighboring flag count is correct: open the other neighbors.
void MinesweeperOption::chordOpen(int idx) {
    const int count = _cells[idx] >> 4;
    if (count == 0) return;

    int nb[8];
    const int n = neighbors(idx, nb);
    int flagged = 0;
    for (int k = 0; k < n; k++) {
        if (_cells[nb[k]] & F_FLAG) flagged++;
    }
    if (flagged != count) return;

    bool hitMine = false;
    for (int k = 0; k < n; k++) {
        const int j = nb[k];
        if (_cells[j] & (F_FLAG | F_OPEN)) continue;
        if (_cells[j] & F_MINE) {
            _cells[j] |= F_OPEN;
            hitMine = true;
        } else {
            floodFrom(j);
        }
    }

    if (hitMine) {
        finish(false);
    } else if (_opened >= CELLS - MINES) {
        finish(true);
    }
}

void MinesweeperOption::toggleFlag(int idx) {
    if (_cells[idx] & F_OPEN) return;
    if (_cells[idx] & F_FLAG) {
        _cells[idx] &= static_cast<uint8_t>(~F_FLAG);
        if (_flags > 0) _flags--;
    } else {
        _cells[idx] |= F_FLAG;
        _flags++;
    }
}

void MinesweeperOption::finish(bool won) {
    loadStats();
    if (won) {
        _state = ST_WON;
        _wins++;
        // Place the remaining flags on the mines
        for (int i = 0; i < CELLS; i++) {
            if ((_cells[i] & F_MINE) && !(_cells[i] & F_FLAG)) _cells[i] |= F_FLAG;
        }
        _flags = MINES;
    } else {
        _state = ST_LOST;
        _losses++;
    }
    saveStats();
}

// ----------------------------------------------------------------- drawing

void MinesweeperOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void MinesweeperOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Cursor left" },
        { "N", "Cursor right" },
        { "S", "Open square / chord" },
        { "P+N", "Cursor down" },
        { "N+S", "Cursor up" },
        { "P+S", "Flag / unflag" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "MINESWEEPER", "Open every safe square", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void MinesweeperOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadStats();
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    printCentered(display, "9x9 - 10 mines", 100, y + 40);
    printCentered(display, (_started && _state == ST_PLAYING) ? "Select: continue" : "Select: play", 100, y + 60);
}

void MinesweeperOption::drawGame(Adafruit_GFX *display) {
    char buf[32];

    display->fillScreen(themeBg());
    display->setTextWrap(false);

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print(_state == ST_WON ? "YOU WIN !" : (_state == ST_LOST ? "BOOM !" : "MINES"));

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    if (_state == ST_PLAYING) {
        snprintf(buf, sizeof(buf), "Left: %d", static_cast<int>(MINES) - static_cast<int>(_flags));
    } else {
        snprintf(buf, sizeof(buf), "Select: new game");
    }
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(SCREEN_W - static_cast<int16_t>(tw) - 6, 14);
    display->print(buf);

    // --- Board ---
    display->drawRect(BOARD_X - 1, BOARD_Y - 1, BOARD_W + 2, BOARD_H + 2, themeFg());

    for (int r = 0; r < H; r++) {
        for (int c = 0; c < W; c++) {
            const int idx = r * W + c;
            const uint8_t cell = _cells[idx];
            const int16_t cx = static_cast<int16_t>(BOARD_X + c * CELL);
            const int16_t cy = static_cast<int16_t>(BOARD_Y + r * CELL);
            const bool open = (cell & F_OPEN) != 0;
            const bool flag = (cell & F_FLAG) != 0;
            const bool mine = (cell & F_MINE) != 0;
            const bool lostReveal = (_state == ST_LOST) && mine && !flag;
            const bool isCursor = (_state == ST_PLAYING) && idx == _cursor;

            if (open && mine) {
                // Triggered mine: black cell, white mine
                display->fillRect(cx + 1, cy + 1, CELL - 2, CELL - 2, themeFg());
                drawMine(display, cx + CELL / 2, cy + CELL / 2, themeBg());
            } else if (open) {
                const int n = cell >> 4;
                if (n > 0) {
                    snprintf(buf, sizeof(buf), "%d", n);
                    display->setTextColor(themeFg());
                    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
                    printCenteredInBox(display, buf, cx, cy, CELL, CELL);
                }
            } else if (lostReveal) {
                // Lost game: reveal the other mines
                drawMine(display, cx + CELL / 2, cy + CELL / 2, themeFg());
            } else {
                // Closed cell: black square (+ possible white flag)
                display->fillRect(cx + 1, cy + 1, CELL - 2, CELL - 2, themeFg());
                if (flag) drawFlag(display, cx, cy, themeBg());
            }

            if (isCursor) {
                if (open) {
                    display->drawRect(cx, cy, CELL, CELL, themeFg());
                    display->drawRect(cx + 1, cy + 1, CELL - 2, CELL - 2, themeFg());
                } else {
                    display->drawRect(cx + 3, cy + 3, CELL - 6, CELL - 6, themeBg());
                }
            }
        }
    }
}
