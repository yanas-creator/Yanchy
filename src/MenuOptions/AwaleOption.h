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
#ifndef YANCHY_AWALEOPTION_H
#define YANCHY_AWALEOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Awale (Kalah rules) against the watch, on a 200x200 screen.
//
//   Prev          : pit to the left
//   Next          : pit to the right
//   Select        : sow the seeds of the selected pit
//   Prev + Next   : change difficulty (Easy / Medium / Hard)
//   Back          : quit (the game is kept in RTC)
//
// Board: 6 pits per side with 4 seeds each. The player sows the bottom
// row (left to right) into the right store; the watch sows the top row
// into the left store. Landing the last seed in your own store grants
// another turn; landing it in an empty pit on your side captures the
// opposite pit. The game ends when a side is empty; the highest store
// wins. The first player alternates each game.
class AwaleOption : public AbstractOption {
public:
    explicit AwaleOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Simultaneous Prev+Next press: change difficulty.
    bool onPrevNextPressed() override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        PITS_PER_SIDE = 6,
        SEEDS_PER_PIT = 4
    };

    // Ring layout (sowing goes 0 -> 13 -> 0, skipping the opponent store):
    //   0..5   player pits (left to right)
    //   6      player store (right)
    //   7..12  watch pits (right to left from the player's view)
    //   13     watch store (left)
    enum Slot : int {
        PLAYER_STORE = 6,
        WATCH_STORE  = 13,
        SLOTS        = 14
    };

    enum Side : uint8_t { HUMAN = 0, WATCH = 1 };
    enum State : uint8_t { ST_PLAYING = 0, ST_HUMAN_WON = 1, ST_WATCH_WON = 2, ST_DRAW = 3 };
    enum Level : uint8_t { EASY = 0, MEDIUM = 1, HARD = 2 };

private:
    void newGame();
    void humanMove();
    void watchTurn();
    void finishIfOver();
    void loadSettings();
    void saveSettings();

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint8_t  _pits[SLOTS];
    RTC_DATA_ATTR static uint8_t  _cursor;      // selected player pit (0..5)
    RTC_DATA_ATTR static uint8_t  _state;
    RTC_DATA_ATTR static uint8_t  _level;
    RTC_DATA_ATTR static uint16_t _wins;
    RTC_DATA_ATTR static uint16_t _losses;
    RTC_DATA_ATTR static uint16_t _draws;
    RTC_DATA_ATTR static bool     _humanStarts;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;    // help screen shown on entry
    RTC_DATA_ATTR static bool     _loaded;
};

#endif // YANCHY_AWALEOPTION_H