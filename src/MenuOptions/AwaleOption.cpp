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
#include "AwaleOption.h"
#include "HelpScreen.h"
#include "resources.h"

namespace {
    using Side = AwaleOption::Side;

    constexpr int SCREEN_W = 200;
    constexpr int SCREEN_H = 200;
    constexpr int HEADER_H = 26;
    constexpr int SLOTS    = AwaleOption::SLOTS;      // 14
    constexpr int PITS     = AwaleOption::PITS_PER_SIDE; // 6

    constexpr int PLAYER_STORE = AwaleOption::PLAYER_STORE; // 6
    constexpr int WATCH_STORE  = AwaleOption::WATCH_STORE;  // 13

    // Drawing geometry
    constexpr int PIT_R     = 10;
    constexpr int COL_X0    = 40;                    // first pit center
    constexpr int COL_DX    = 23;                    // pit spacing
    constexpr int WATCH_CY  = 75;                    // watch row center
    constexpr int HUMAN_CY  = 135;                   // player row center
    constexpr int STORE_X_W = 2;                     // watch store (left)
    constexpr int STORE_X_H = 176;                   // player store (right)
    constexpr int STORE_Y   = 55;
    constexpr int STORE_W   = 22;
    constexpr int STORE_H   = 100;

    constexpr int WIN_SCORE = 100000;

    // Game-over dialog. Two lines: the result (font 12) and the "Select: new
    // game" prompt (font 8). The top edge (y=82) stays clear of the watch pit
    // numbers and the bottom (y=126) clear of the player ones, so the box sits
    // slightly below the screen centre; the text is centred inside it.
    constexpr int DIALOG_W = 122;
    constexpr int DIALOG_H = 55;
    constexpr int DIALOG_X = (SCREEN_W - DIALOG_W) / 2;  // 44
    constexpr int DIALOG_Y = 82;   // clear of the watch pit numbers
    constexpr int DIALOG_TEXT_Y = 104;   // result message baseline
    constexpr int DIALOG_SUB_Y = 125;   // prompt baseline

    constexpr const char *NVS_LEVEL = "aw_level";
    constexpr const char *NVS_WINS  = "aw_wins";
    constexpr const char *NVS_LOSS  = "aw_loss";
    constexpr const char *NVS_DRAWS = "aw_draws";

    const char *const LEVEL_NAMES[] = { "Easy", "Medium", "Hard" };
    const int LEVEL_DEPTH[]         = { 0, 2, 6 };   // Easy is pure random

    void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    Side otherSide(Side s) {
        return (s == Side::HUMAN) ? Side::WATCH : Side::HUMAN;
    }

    bool isHumanPit(int i) { return i >= 0 && i < PITS; }
    bool isWatchPit(int i) { return i >= 7 && i < 13; }

    // Opposite pit of a pit index (valid for 0..5 and 7..12).
    int opposite(int i) { return 12 - i; }

    // Sow the seeds of `from` counter-clockwise around the ring, skipping
    // the opponent store. Returns the slot where the last seed landed.
    int sow(uint8_t p[SLOTS], int from, Side side) {
        int seeds = p[from];
        p[from] = 0;
        const int skip = (side == Side::HUMAN) ? WATCH_STORE : PLAYER_STORE;
        int i = from;
        while (seeds > 0) {
            i = (i + 1) % SLOTS;
            if (i == skip) continue;
            p[i]++;
            seeds--;
        }
        return i;
    }

    // Apply a full move (sow + capture rule). Returns the side to play next
    // (the mover keeps the turn when the last seed lands in its own store).
    Side applyMove(uint8_t p[SLOTS], int from, Side side) {
        const int last = sow(p, from, side);

        // Capture: last seed in an empty pit of your own side takes that
        // seed plus the whole opposite pit.
        const bool ownPit = (side == Side::HUMAN) ? isHumanPit(last) : isWatchPit(last);
        if (ownPit && p[last] == 1) {
            const int opp = opposite(last);
            if (p[opp] > 0) {
                if (side == Side::HUMAN) p[PLAYER_STORE] += p[opp] + 1;
                else                     p[WATCH_STORE]  += p[opp] + 1;
                p[opp]  = 0;
                p[last] = 0;
            }
        }

        const bool ownStore = (side == Side::HUMAN) ? (last == PLAYER_STORE)
                                                    : (last == WATCH_STORE);
        return ownStore ? side : otherSide(side);
    }

    bool sideEmpty(const uint8_t p[SLOTS], Side side) {
        const int lo = (side == Side::HUMAN) ? 0 : 7;
        for (int i = lo; i < lo + PITS; i++) {
            if (p[i] != 0) return false;
        }
        return true;
    }

    // Game over: collect the remaining seeds into their owner's store.
    void collectRemainder(uint8_t p[SLOTS]) {
        int h = 0, w = 0;
        for (int i = 0; i < PITS; i++) h += p[i];
        for (int i = 7; i < 13; i++) w += p[i];
        p[PLAYER_STORE] += static_cast<uint8_t>(h);
        p[WATCH_STORE]  += static_cast<uint8_t>(w);
        for (int i = 0; i < PITS; i++) p[i] = 0;
        for (int i = 7; i < 13; i++) p[i] = 0;
    }

    // Heuristic from 'side's point of view (store gap dominates, pit gap
    // is a small tiebreaker).
    int evaluate(const uint8_t p[SLOTS], Side side) {
        int myStore, theirStore, myPits = 0, theirPits = 0;
        if (side == Side::HUMAN) {
            myStore = p[PLAYER_STORE]; theirStore = p[WATCH_STORE];
            for (int i = 0; i < PITS; i++) myPits += p[i];
            for (int i = 7; i < 13; i++) theirPits += p[i];
        } else {
            myStore = p[WATCH_STORE]; theirStore = p[PLAYER_STORE];
            for (int i = 7; i < 13; i++) myPits += p[i];
            for (int i = 0; i < PITS; i++) theirPits += p[i];
        }
        return 10 * (myStore - theirStore) + (myPits - theirPits);
    }

    int negamax(uint8_t p[SLOTS], int depth, int alpha, int beta, Side side) {
        if (sideEmpty(p, Side::HUMAN) || sideEmpty(p, Side::WATCH)) {
            collectRemainder(p);
            return evaluate(p, side);
        }
        if (depth == 0) return evaluate(p, side);

        const int lo = (side == Side::HUMAN) ? 0 : 7;
        int best = -WIN_SCORE * 2;

        for (int i = lo; i < lo + PITS; i++) {
            if (p[i] == 0) continue;
            uint8_t tmp[SLOTS];
            memcpy(tmp, p, sizeof(tmp));
            const Side next = applyMove(tmp, i, side);
            const int score = -negamax(tmp, depth - 1, -beta, -alpha, next);
            if (score > best) best = score;
            if (best > alpha) alpha = best;
            if (alpha >= beta) break;
        }
        return best;
    }

    // Choose the watch pit. Easy plays randomly, Medium/Hard search ahead.
    int chooseWatchPit(const uint8_t board[SLOTS], uint8_t level) {
        uint8_t b[SLOTS];
        memcpy(b, board, sizeof(b));

        int valid[PITS];
        int nValid = 0;
        for (int i = 7; i < 13; i++) {
            if (b[i] > 0) valid[nValid++] = i;
        }
        if (nValid == 0) return -1;

        if (level == AwaleOption::EASY) {
            return valid[esp_random() % static_cast<uint32_t>(nValid)];
        }

        const int depth = LEVEL_DEPTH[level];
        int bestScore = -WIN_SCORE * 4;
        int bestPits[PITS];
        int nBest = 0;

        for (int k = 0; k < nValid; k++) {
            const int i = valid[k];
            uint8_t tmp[SLOTS];
            memcpy(tmp, b, sizeof(tmp));
            const Side next = applyMove(tmp, i, Side::WATCH);
            const int score = -negamax(tmp, depth - 1, -WIN_SCORE * 4, WIN_SCORE * 4, next);
            if (score > bestScore) {
                bestScore = score;
                nBest = 0;
                bestPits[nBest++] = i;
            } else if (score == bestScore) {
                bestPits[nBest++] = i;
            }
        }

        if (nBest == 0) return valid[0];
        return bestPits[esp_random() % static_cast<uint32_t>(nBest)];
    }
}

uint8_t AwaleOption::_pits[SLOTS] = {0};
uint8_t AwaleOption::_cursor = 2;
uint8_t AwaleOption::_state = AwaleOption::ST_PLAYING;
uint8_t AwaleOption::_level = AwaleOption::MEDIUM;
uint16_t AwaleOption::_wins = 0;
uint16_t AwaleOption::_losses = 0;
uint16_t AwaleOption::_draws = 0;
bool     AwaleOption::_humanStarts = false;   // toggled by newGame(): the player starts the first game
bool     AwaleOption::_started = false;
bool     AwaleOption::_active = false;
bool     AwaleOption::_showHelp = false;
bool     AwaleOption::_loaded = false;

AwaleOption::AwaleOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string AwaleOption::getTitle() {
    return ">Awale";
}

std::string AwaleOption::getDescription(const StackPage &stackPage) {
    return "";
}

// ---------------------------------------------------------------- buttons

void AwaleOption::onNextButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + 1) % PITS);
}

void AwaleOption::onPrevButtonPressed() {
    if (!_active) return;
    if (_showHelp) { _showHelp = false; return; }
    _cursor = static_cast<uint8_t>((_cursor + PITS - 1) % PITS);
}

bool AwaleOption::onSelectButtonPressed(const StackPage &stackPage) {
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

void AwaleOption::onBackButtonPressed() {
    _active = false;
}

bool AwaleOption::onPrevNextPressed() {
    if (!isRunning()) return false;
    _level = static_cast<uint8_t>((_level + 1) % 3);
    saveSettings();
    return true;
}

bool AwaleOption::isRunning() {
    return _active && _started && !_showHelp;
}

bool AwaleOption::isActive() {
    return _active;
}

// ------------------------------------------------------------------ game

void AwaleOption::loadSettings() {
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

void AwaleOption::saveSettings() {
    if (!_nvs) return;
    _nvs->setInt(NVS_LEVEL, static_cast<int32_t>(_level));
    _nvs->setInt(NVS_WINS, static_cast<int32_t>(_wins));
    _nvs->setInt(NVS_LOSS, static_cast<int32_t>(_losses));
    _nvs->setInt(NVS_DRAWS, static_cast<int32_t>(_draws));
}

void AwaleOption::newGame() {
    for (int i = 0; i < PITS; i++) _pits[i] = SEEDS_PER_PIT;
    for (int i = 7; i < 13; i++) _pits[i] = SEEDS_PER_PIT;
    _pits[PLAYER_STORE] = 0;
    _pits[WATCH_STORE] = 0;
    _state = ST_PLAYING;
    _started = true;
    _cursor = PITS / 2;
    _humanStarts = !_humanStarts;

    if (!_humanStarts) {
        watchTurn();
    }
}

void AwaleOption::finishIfOver() {
    if (!sideEmpty(_pits, Side::HUMAN) && !sideEmpty(_pits, Side::WATCH)) return;

    collectRemainder(_pits);
    if (_pits[PLAYER_STORE] > _pits[WATCH_STORE]) {
        _state = ST_HUMAN_WON;
        _wins++;
    } else if (_pits[PLAYER_STORE] < _pits[WATCH_STORE]) {
        _state = ST_WATCH_WON;
        _losses++;
    } else {
        _state = ST_DRAW;
        _draws++;
    }
    saveSettings();
}

void AwaleOption::humanMove() {
    if (_pits[_cursor] == 0) return;   // empty pit: nothing happens

    const Side next = applyMove(_pits, _cursor, Side::HUMAN);
    finishIfOver();
    if (_state != ST_PLAYING) return;

    if (next == Side::WATCH) watchTurn();
}

void AwaleOption::watchTurn() {
    Side side = Side::WATCH;
    while (_state == ST_PLAYING && side == Side::WATCH) {
        const int from = chooseWatchPit(_pits, _level);
        if (from < 0) break;
        side = applyMove(_pits, from, Side::WATCH);
        finishIfOver();
    }
}

// ----------------------------------------------------------------- drawing

void AwaleOption::drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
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

void AwaleOption::drawHelp(Adafruit_GFX *display) {
    static const HelpRow ROWS_HELP[] = {
        { "P", "Pit left" },
        { "N", "Pit right" },
        { "S", "Sow seeds" },
        { "P+N", "Change level" },
        { "B", "Quit" }
    };
    HelpScreen::draw(display, "AWALE", "Most seeds in your store wins", ROWS_HELP,
                     static_cast<int>(sizeof(ROWS_HELP) / sizeof(ROWS_HELP[0])));
}

void AwaleOption::drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg) {
    loadSettings();
    char buf[40];
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(fg);
    display->setTextWrap(false);

    snprintf(buf, sizeof(buf), "Level: %s", LEVEL_NAMES[_level]);
    printCentered(display, buf, 100, y + 40);
    printCentered(display, (_started && _state == ST_PLAYING) ? "Select: continue" : "Select: play", 100, y + 60);
}

void AwaleOption::drawGame(Adafruit_GFX *display) {
    char buf[40];

    display->fillScreen(themeBg());
    display->setTextWrap(false);

    // --- Top banner (fixed black strip, white text) ---
    display->fillRect(0, 0, SCREEN_W, HEADER_H, GAME_BANNER_BG);
    display->setTextColor(GAME_BANNER_FG);
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    display->setCursor(22, 15); // x=22: leave the FastWave badge zone (2..19) clear
    display->print("AWALE");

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
        const int16_t cx = static_cast<int16_t>(COL_X0 + _cursor * COL_DX);
        display->fillTriangle(cx - 7, 162, cx + 7, 162, cx, 150, themeFg());
    }

    // --- Stores: watch on the left, player on the right ---
    display->drawRoundRect(STORE_X_W, STORE_Y, STORE_W, STORE_H, 8, themeFg());
    display->drawRoundRect(STORE_X_H, STORE_Y, STORE_W, STORE_H, 8, themeFg());

    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(_pits[WATCH_STORE]));
    printCentered(display, buf, STORE_X_W + STORE_W / 2, STORE_Y + STORE_H / 2 + 5);
    snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(_pits[PLAYER_STORE]));
    printCentered(display, buf, STORE_X_H + STORE_W / 2, STORE_Y + STORE_H / 2 + 5);

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    printCentered(display, "WATCH", STORE_X_W + STORE_W / 2, STORE_Y + STORE_H + 14);
    printCentered(display, "YOU", STORE_X_H + STORE_W / 2, STORE_Y + STORE_H + 14);

    // --- Pits ---
    // Watch row: pit 12 (leftmost from the player's view) down to pit 7.
    // Player row: pit 0 (leftmost) up to pit 5.
    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
    for (int c = 0; c < PITS; c++) {
        const int16_t cx = static_cast<int16_t>(COL_X0 + c * COL_DX);

        display->drawCircle(cx, WATCH_CY, PIT_R, themeFg());
        snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(_pits[12 - c]));
        printCentered(display, buf, cx, WATCH_CY + 5);

        display->drawCircle(cx, HUMAN_CY, PIT_R, themeFg());
        snprintf(buf, sizeof(buf), "%u", static_cast<unsigned>(_pits[c]));
        printCentered(display, buf, cx, HUMAN_CY + 5);
    }

    // --- Game-over dialog, centered on the screen (drawn last, on top) ---
    if (_state != ST_PLAYING) {
        display->fillRect(DIALOG_X, DIALOG_Y, DIALOG_W, DIALOG_H, themeBg());
        display->drawRect(DIALOG_X, DIALOG_Y, DIALOG_W, DIALOG_H, themeFg());
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
        const char *msg = (_state == ST_HUMAN_WON) ? "YOU WIN !"
                        : (_state == ST_WATCH_WON) ? "YOU LOSE"
                                                   : "DRAW";
        printCentered(display, msg, SCREEN_W / 2, DIALOG_TEXT_Y);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(display, "Select: new game", SCREEN_W / 2, DIALOG_SUB_Y);
    }
}
