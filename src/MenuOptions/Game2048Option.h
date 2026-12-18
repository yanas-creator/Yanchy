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
#ifndef YANCHY_GAME2048OPTION_H
#define YANCHY_GAME2048OPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// 2048 game for Watchy (200x200 screen).
//
//   Prev          : slide left
//   Next          : slide right
//   Select        : slide up (or new game after game over)
//   Prev + Next   : slide down (simultaneous press)
//   Back          : quit (the game is kept in RTC)
class Game2048Option : public AbstractOption {
public:
    explicit Game2048Option(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Simultaneous Prev+Next press: slide down.
    bool onPrevNextPressed() override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        GRID_SIZE = 4
    };

    enum Dir : uint8_t {
        DIR_LEFT  = 0,
        DIR_RIGHT = 1,
        DIR_UP    = 2,
        DIR_DOWN  = 3
    };

private:
    void newGame();
    void spawnTile();
    bool move(Dir dir);
    bool canMove() const;
    void saveBest();
    void loadBest();

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint16_t _board[GRID_SIZE][GRID_SIZE];
    RTC_DATA_ATTR static uint32_t _score;
    RTC_DATA_ATTR static uint32_t _best;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _over;
    RTC_DATA_ATTR static bool     _won;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _bestLoaded;
};

#endif // YANCHY_GAME2048OPTION_H
