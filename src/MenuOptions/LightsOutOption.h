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
#ifndef YANCHY_LIGHTSOUTOPTION_H
#define YANCHY_LIGHTSOUTOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Lights Out 5x5 for Watchy (200x200 screen).
// Pressing a cell toggles its state and that of its 4 neighbors:
// the goal is to turn all lights off (black cells = on).
//
//   Prev          : cursor to the previous cell (left, previous row at the edge)
//   Next          : cursor to the next cell (right, next row at the edge)
//   Prev + Next   : cursor one row down
//   Select        : toggle the cell (or next level after winning)
//   Back          : quit (the game is kept in RTC)
//
// Puzzles are generated from the all-off grid by pressing a few cells:
// they are therefore always solvable, and any sequence of player
// presses keeps them solvable.
class LightsOutOption : public AbstractOption {
public:
    explicit LightsOutOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Simultaneous Prev+Next press: cursor one row down.
    bool onPrevNextPressed() override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        SIZE  = 5,
        CELLS = SIZE * SIZE
    };

private:
    void newLevel();
    void toggle(int idx);
    bool allOff() const;
    int  litCount() const;
    void loadProgress();
    void saveProgress(uint16_t level);

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint8_t  _cells[CELLS];
    RTC_DATA_ATTR static uint8_t  _cursor;
    RTC_DATA_ATTR static uint16_t _level;
    RTC_DATA_ATTR static uint16_t _moves;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _won;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _loaded;
};

#endif // YANCHY_LIGHTSOUTOPTION_H
