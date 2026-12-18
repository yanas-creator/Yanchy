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
#ifndef YANCHY_CONNECT4OPTION_H
#define YANCHY_CONNECT4OPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Connect 4 against the watch (200x200 screen), turn-based.
//
//   Prev          : column to the left
//   Next          : column to the right
//   Select        : drop the token (or new game after the end)
//   Prev + Next   : change difficulty (Easy / Medium / Hard)
//   Back          : quit (the game is kept in RTC)
//
// The player is the filled token, the watch the hollow one.
// The first player alternates each game.
class Connect4Option : public AbstractOption {
public:
    explicit Connect4Option(ArduinoNvs *nvs);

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
        COLS = 7,
        ROWS = 6
    };

    enum Cell : uint8_t { EMPTY = 0, HUMAN = 1, AI = 2 };
    enum State : uint8_t { ST_PLAYING = 0, ST_HUMAN_WON = 1, ST_AI_WON = 2, ST_DRAW = 3 };
    enum Level : uint8_t { EASY = 0, MEDIUM = 1, HARD = 2 };

private:
    void newGame();
    void humanMove();
    void aiMove();
    void finishIfOver(uint8_t lastWho);
    void loadSettings();
    void saveSettings();

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint8_t  _board[ROWS][COLS];
    RTC_DATA_ATTR static uint8_t  _cursor;
    RTC_DATA_ATTR static uint8_t  _state;
    RTC_DATA_ATTR static uint8_t  _level;
    RTC_DATA_ATTR static uint16_t _wins;
    RTC_DATA_ATTR static uint16_t _losses;
    RTC_DATA_ATTR static uint16_t _draws;
    RTC_DATA_ATTR static bool     _humanStarts;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _loaded;
};

#endif // YANCHY_CONNECT4OPTION_H
