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
#ifndef YANCHY_SNAKEOPTION_H
#define YANCHY_SNAKEOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

// Impossible Snake (200x200 screen).
//
//   Prev  : turn left (90°)
//   Next  : turn right (90°)
//   Select: start / replay
//   Back  : quit
class SnakeOption : public AbstractOption {
public:
    SnakeOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Advance the snake if the interval elapsed. True if redraw needed.
    bool tick(uint32_t elapsedMs = 0) override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        SCREEN_W = 200,
        SCREEN_H = 200,
        GRID = 16,            // 16x16 cells
        CELL = 10,            // pixels per cell (16x10=160, fits under the 26px banner)
        ORIGIN_X = (SCREEN_W - GRID * CELL) / 2,  // 20
        ORIGIN_Y = 27,        // below the 26px top banner
        MAX_LEN = GRID * GRID,  // 256
        STEP_MS = 180,        // base speed
        START_LEN = 3
    };

    // Directions: 0=up, 1=right, 2=down, 3=left
    enum Dir : int8_t { UP = 0, RIGHT = 1, DOWN = 2, LEFT = 3 };

private:
    void newGame();
    void placeFood();
    void turnLeft();
    void turnRight();
    bool stepOnce();
    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

    static int pack(int x, int y) { return (y << 4) | x; } // GRID=16 → 4 bits
    static void unpack(int p, int &x, int &y) { x = p & 15; y = (p >> 4) & 15; }

private:
    RTC_DATA_ATTR static uint8_t  _body[MAX_LEN]; // packed positions
    RTC_DATA_ATTR static uint16_t _len;
    RTC_DATA_ATTR static uint16_t _head;          // head index in the ring
    RTC_DATA_ATTR static int8_t   _dir;
    RTC_DATA_ATTR static int8_t   _pendingDir;    // -1 = none
    RTC_DATA_ATTR static uint8_t  _food;          // packed position
    RTC_DATA_ATTR static uint16_t _score;
    RTC_DATA_ATTR static uint32_t _lastStepMs;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _over;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;      // help screen shown on entry
    RTC_DATA_ATTR static bool     _waiting;       // ready to serve (Select)
};

#endif // YANCHY_SNAKEOPTION_H
