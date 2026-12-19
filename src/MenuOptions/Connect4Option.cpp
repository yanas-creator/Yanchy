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
#include "Connect4Option.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    constexpr int SCREEN_W = 200;
    constexpr int SCREEN_H = 200;
    constexpr int HEADER_H = 26;
    constexpr int ROWS = Connect4Option::ROWS;
    constexpr int COLS = Connect4Option::COLS;

    constexpr int CELL     = 25;
    constexpr int BOARD_W  = CELL * COLS;             // 175
    constexpr int BOARD_H  = CELL * ROWS;             // 150
    constexpr int BOARD_X  = (SCREEN_W - BOARD_W) / 2; // 12
    constexpr int BOARD_Y  = 44;

    constexpr int WIN_SCORE = 100000;

    // Game-over dialog, centered on the screen. Two lines: the result
    // (font 12) and the "Select: new game" prompt (font 8). Drawn last, on
    // top of the board, so it stays readable over the grid.
    constexpr int DIALOG_W = 122;
    constexpr int DIALOG_H = 56;
    constexpr int DIALOG_X = (SCREEN_W - DIALOG_W) / 2;  // 44
    constexpr int DIALOG_Y = (SCREEN_H - DIALOG_H) / 2;  // 77
    constexpr int DIALOG_TEXT_Y = 100;   // result message baseline
    constexpr int DIALOG_SUB_Y = 120;   // prompt baseline

    constexpr const char *NVS_LEVEL = "c4_level";
    constexpr const char *NVS_WINS  = "c4_wins";
    constexpr const char *NVS_LOSS  = "c4_loss";
    constexpr const char *NVS_DRAWS = "c4_draws";

    const char *const LEVEL_NAMES[] = { "Easy", "Medium", "Hard" };
    const int LEVEL_DEPTH[]         = { 2, 4, 7 };

    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    // Lowest free row of a column (ROWS-1 = bottom), -1 if full.
    int topRow(const uint8_t b[ROWS][COLS], int col) {
        for (int r = ROWS - 1; r >= 0; r--) {
            if (b[r][col] == Connect4Option::EMPTY) return r;
        }
        return -1;
    }

    // Does the token placed at (r,c) form a line of 4?
    bool winsAt(const uint8_t b[ROWS][COLS], int r, int c, uint8_t who) {
        static const int DR[4] = { 0, 1, 1, 1 };
        static const int DC[4] = { 1, 0, 1, -1 };
        for (int d = 0; d < 4; d++) {
            int n = 1;
            for (int s = 1; s < 4; s++) {
                const int rr = r + DR[d] * s, cc = c + DC[d] * s;
                if (rr < 0 || rr >= ROWS || cc < 0 || cc >= COLS || b[rr][cc] != who) break;
                n++;
            }
            for (int s = 1; s < 4; s++) {
                const int rr = r - DR[d] * s, cc = c - DC[d] * s;
                if (rr < 0 || rr >= ROWS || cc < 0 || cc >= COLS || b[rr][cc] != who) break;
                n++;
            }
            if (n >= 4) return true;
        }
        return false;
    }

    // Find a complete winning line for display. Fills cells[4][2] (r,c).
    bool findWinLine(const uint8_t b[ROWS][COLS], uint8_t who, int cells[4][2]) {
        static const int DR[4] = { 0, 1, 1, 1 };
        static const int DC[4] = { 1, 0, 1, -1 };
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                for (int d = 0; d < 4; d++) {
                    bool ok = true;
                    for (int s = 0; s < 4 && ok; s++) {
                        const int rr = r + DR[d] * s, cc = c + DC[d] * s;
                        if (rr < 0 || rr >= ROWS || cc < 0 || cc >= COLS || b[rr][cc] != who) ok = false;
                    }
                    if (ok) {
                        for (int s = 0; s < 4; s++) {
                            cells[s][0] = r + DR[d] * s;
                            cells[s][1] = c + DC[d] * s;
                        }
                        return true;
                    }
                }
            }
        }
        return false;
    }

    // Heuristic from 'side's point of view (windows of 4 + center bonus).
    int evaluate(const uint8_t b[ROWS][COLS], uint8_t side) {
        static const int DR[4] = { 0, 1, 1, 1 };
        static const int DC[4] = { 1, 0, 1, -1 };
        const uint8_t other = (side == Connect4Option::HUMAN) ? Connect4Option::AI : Connect4Option::HUMAN;
        int score = 0;

        for (int r = 0; r < ROWS; r++) {
            if (b[r][COLS / 2] == side) score += 3;
            else if (b[r][COLS / 2] == other) score -= 3;
        }

        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                for (int d = 0; d < 4; d++) {
                    const int er = r + DR[d] * 3, ec = c + DC[d] * 3;
                    if (er < 0 || er >= ROWS || ec < 0 || ec >= COLS) continue;
                    int mine = 0, theirs = 0;
                    for (int s = 0; s < 4; s++) {
                        const uint8_t v = b[r + DR[d] * s][c + DC[d] * s];
                        if (v == side) mine++;
                        else if (v == other) theirs++;
                    }
                    if (mine > 0 && theirs > 0) continue;
                    if (mine == 3) score += 5;
                    else if (mine == 2) score += 2;
                    else if (theirs == 3) score -= 6;
                    else if (theirs == 2) score -= 2;
                }
            }
        }
        return score;
    }

    int negamax(uint8_t b[ROWS][COLS], int depth, int alpha, int beta, uint8_t side, int empties) {
        if (empties == 0) return 0;
        if (depth == 0) return evaluate(b, side);

        static const int ORDER[COLS] = { 3, 2, 4, 1, 5, 0, 6 };
        const uint8_t other = (side == Connect4Option::HUMAN) ? Connect4Option::AI : Connect4Option::HUMAN;
        int best = -WIN_SCORE * 2;

        for (int k = 0; k < COLS; k++) {
            const int c = ORDER[k];
            const int r = topRow(b, c);
            if (r < 0) continue;

            b[r][c] = side;
            int score;
            if (winsAt(b, r, c, side)) {
                score = WIN_SCORE + depth;
            } else {
                score = -negamax(b, depth - 1, -beta, -alpha, other, empties - 1);
            }
            b[r][c] = Connect4Option::EMPTY;

            if (score > best) best = score;
            if (best > alpha) alpha = best;
            if (alpha >= beta) break;
        }
        return best;
    }

    int countEmpty(const uint8_t b[ROWS][COLS]) {
        int n = 0;
        for (int r = 0; r < ROWS; r++)
            for (int c = 0; c < COLS; c++)
                if (b[r][c] == Connect4Option::EMPTY) n++;
        return n;
    }

    // Choose the AI column.
    int chooseAiColumn(const uint8_t board[ROWS][COLS], uint8_t level) {
        uint8_t b[ROWS][COLS];
        memcpy(b, board, sizeof(b));

        int valid[COLS];
        int nValid = 0;
        for (int c = 0; c < COLS; c++) {
            if (topRow(b, c) >= 0) valid[nValid++] = c;
        }
        if (nValid == 0) return -1;

        // Win immediately if possible, always.
        for (int i = 0; i < nValid; i++) {
            const int c = valid[i], r = topRow(b, c);
            b[r][c] = Connect4Option::AI;
            const bool w = winsAt(b, r, c, Connect4Option::AI);
            b[r][c] = Connect4Option::EMPTY;
            if (w) return c;
        }

        // Easy: 30% of the time, a random valid move.
        if (level == Connect4Option::EASY && (esp_random() % 100) < 30) {
            return valid[esp_random() % static_cast<uint32_t>(nValid)];
        }

        const int depth = LEVEL_DEPTH[level];
        const int empties = countEmpty(b);
        static const int ORDER[COLS] = { 3, 2, 4, 1, 5, 0, 6 };

        int bestScore = -WIN_SCORE * 4;
        int bestCols[COLS];
        int nBest = 0;

        for (int k = 0; k < COLS; k++) {
            const int c = ORDER[k];
            const int r = topRow(b, c);
            if (r < 0) continue;

            b[r][c] = Connect4Option::AI;
            const int score = -negamax(b, depth - 1, -WIN_SCORE * 4, WIN_SCORE * 4,
                                       Connect4Option::HUMAN, empties - 1);
            b[r][c] = Connect4Option::EMPTY;

            if (score > bestScore) {
                bestScore = score;
                nBest = 0;
                bestCols[nBest++] = c;
            } else if (score == bestScore) {
                bestCols[nBest++] = c;
            }
        }

        if (nBest == 0) return valid[0];
        return bestCols[esp_random() % static_cast<uint32_t>(nBest)];
    }
}

uint8_t  Connect4Option::_board[Connect4Option::ROWS][Connect4Option::COLS] = {{0}};
uint8_t  Connect4Option::_cursor = 3;
uint8_t  Connect4Option::_state = Connect4Option::ST_PLAYING;
uint8_t  Connect4Option::_level = Connect4Option::MEDIUM;
uint16_t Connect4Option::_wins = 0;
uint16_t Connect4Option::_losses = 0;
uint16_t Connect4Option::_draws = 0;
bool     Connect4Option::_humanStarts = false;   // toggled by newGame(): the player starts the first game
bool     Connect4Option::_started = false;
bool     Connect4Option::_active = false;
bool     Connect4Option::_showHelp = false;
bool     Connect4Option::_loaded = false;

Connect4Option::Connect4Option(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string Connect4Option::getTitle() {
    return ">Connect 4";
}

std::string Connect4Option::getDescription(const StackPage &stackPage) {
    return "";
}

// ---------------------------------------------------------------- buttons

void Connect4Option::onNextButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + 1) % COLS);
}

void Connect4Option::onPrevButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + COLS - 1) % COLS);
}

bool Connect4Option::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        _active = true;
        _showHelp = true;
        loadSettings();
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

    humanMove();
    return false;
}

void Connect4Option::onBackButtonPressed() {
    _active = false;
}

bool Connect4Option::onPrevNextPressed() {
    if (!isRunning()) return false;
    _level = static_cast<uint8_t>((_level + 1) % 3);
    saveSettings();
    return true;
}

bool Connect4Option::isRunning() {
    return _active && _started && !_showHelp;
}

bool Connect4Option::isActive() {
    return _active;
}

// ------------------------------------------------------------------ game

void Connect4Option::loadSettings() {
    if (_loaded) return;
    if (_nvs) {
        int32_t lvl = _nvs->getInt(NVS_LEVEL, static_cast<int32_t>(MEDIUM));
        _level = static_cast<uint8_t>((lvl >= 0 && lvl <= 2) ? lvl : static_cast<int32_t>(MEDIUM));
        _wins   = static_cast<uint16_t>(_nvs->getInt(NVS_WINS, 0));
        _losses = static_cast<uint16_t>(_nvs->getInt(NVS_LOSS, 0));
        _draws  = static_cast<uint16_t>(_nvs->getInt(NVS_DRAWS, 0));
    }
    _loaded = true;
}

void Connect4Option::saveSettings() {
    if (!_nvs) return;
    _nvs->setInt(NVS_LEVEL, static_cast<int32_t>(_level));
    _nvs->setInt(NVS_WINS, static_cast<int32_t>(_wins));
    _nvs->setInt(NVS_LOSS, static_cast<int32_t>(_losses));
    _nvs->setInt(NVS_DRAWS, static_cast<int32_t>(_draws));
}

void Connect4Option::newGame() {
    memset(_board, 0, sizeof(_board));
    _state = ST_PLAYING;
    _started = true;
    _cursor = COLS / 2;
    _humanStarts = !_humanStarts;

    if (!_humanStarts) {
        aiMove();
    }
}

void Connect4Option::finishIfOver(uint8_t lastWho) {
    // Called after each token drop
    int cells[4][2];
    if (findWinLine(_board, lastWho, cells)) {
        if (lastWho == HUMAN) { _state = ST_HUMAN_WON; _wins++; }
        else                  { _state = ST_AI_WON;    _losses++; }
        saveSettings();
        return;
    }
    if (countEmpty(_board) == 0) {
        _state = ST_DRAW;
        _draws++;
        saveSettings();
    }
}

void Connect4Option::humanMove() {
    const int r = topRow(_board, _cursor);
    if (r < 0) return;   // full column: nothing happens

    _board[r][_cursor] = HUMAN;
    finishIfOver(HUMAN);
    if (_state != ST_PLAYING) return;

    aiMove();
}

void Connect4Option::aiMove() {
    const int c = chooseAiColumn(_board, _level);
    if (c < 0) return;
    const int r = topRow(_board, c);
    _board[r][c] = AI;
    finishIfOver(AI);
}

// ----------------------------------------------------------------- drawing

void Connect4Option::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void Connect4Option::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Column left" },
        { "N", "Column right" },
        { "S", "Drop / new game" },
        { "P+N", "Change level" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "CONNECT 4", "Line up 4 discs first", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void Connect4Option::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadSettings();
    char buf[40];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

/*
    snprintf(buf, sizeof(buf), "W:%u  L:%u  D:%u",
             static_cast<unsigned>(_wins), static_cast<unsigned>(_losses), static_cast<unsigned>(_draws));
    printCentered(display, buf, 100, y + 32);
*/
    snprintf(buf, sizeof(buf), "Level: %s", LEVEL_NAMES[_level]);
    printCentered(display, buf, 100, y + 40);
    printCentered(display, (_started && _state == ST_PLAYING) ? "Select: continue" : "Select: play", 100, y + 60);

}

void Connect4Option::drawGame(Adafruit_GFX *display) {
    char buf[40];

    display->fillScreen(themeBg());
    display->setTextWrap(false);

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("CONNECT 4");

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    snprintf(buf, sizeof(buf), "%s  %u-%u-%u", LEVEL_NAMES[_level],
             static_cast<unsigned>(_wins), static_cast<unsigned>(_losses), static_cast<unsigned>(_draws));
    int16_t x1, y1;
    uint16_t tw, th;
    display->getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
    display->setCursor(SCREEN_W - static_cast<int16_t>(tw) - 6, 14);
    display->print(buf);

    display->setTextColor(themeFg());

    // --- Cursor (during play) ---
    if (_state == ST_PLAYING) {
        const int16_t cx = static_cast<int16_t>(BOARD_X + _cursor * CELL + CELL / 2);
        display->fillTriangle(cx - 8, 27, cx + 8, 27, cx, 40, themeFg());
    }

    // --- Board ---
    display->drawRect(BOARD_X - 2, BOARD_Y - 2, BOARD_W + 4, BOARD_H + 4, themeFg());

    int win[4][2];
    bool hasWin = false;
    if (_state == ST_HUMAN_WON) hasWin = findWinLine(_board, HUMAN, win);
    else if (_state == ST_AI_WON) hasWin = findWinLine(_board, AI, win);

    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            const int16_t mx = static_cast<int16_t>(BOARD_X + c * CELL + CELL / 2);
            const int16_t my = static_cast<int16_t>(BOARD_Y + r * CELL + CELL / 2);
            const uint8_t v = _board[r][c];

            if (v == EMPTY) {
                display->drawPixel(mx, my, themeFg());
                display->drawPixel(mx - 1, my, themeFg());
                display->drawPixel(mx + 1, my, themeFg());
                display->drawPixel(mx, my - 1, themeFg());
                display->drawPixel(mx, my + 1, themeFg());
            } else if (v == HUMAN) {
                display->fillCircle(mx, my, 10, themeFg());
            } else {
                display->drawCircle(mx, my, 10, themeFg());
                display->drawCircle(mx, my, 9, themeFg());
                display->fillCircle(mx, my, 3, themeFg());
            }
        }
    }

    // Winning line: square around each token
    if (hasWin) {
        for (int i = 0; i < 4; i++) {
            const int16_t cx = static_cast<int16_t>(BOARD_X + win[i][1] * CELL);
            const int16_t cy = static_cast<int16_t>(BOARD_Y + win[i][0] * CELL);
            display->drawRect(cx + 1, cy + 1, CELL - 2, CELL - 2, themeFg());
        }
    }

    // --- Game-over dialog, centered on the screen (drawn last, on top) ---
    if (_state != ST_PLAYING) {
        display->fillRect(DIALOG_X, DIALOG_Y, DIALOG_W, DIALOG_H, themeBg());
        display->drawRect(DIALOG_X, DIALOG_Y, DIALOG_W, DIALOG_H, themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        const char *msg = (_state == ST_HUMAN_WON) ? "YOU WIN !"
                        : (_state == ST_AI_WON)    ? "YOU LOSE"
                                                   : "DRAW";
        printCentered(display, msg, SCREEN_W / 2, DIALOG_TEXT_Y);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select: new game", SCREEN_W / 2, DIALOG_SUB_Y);
    }
}
