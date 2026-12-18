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
#ifndef YANCHY_SOKOBANOPTION_H
#define YANCHY_SOKOBANOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Sokoban for Watchy (200x200 screen), turn-based like 2048.
//
//   Prev          : move left
//   Next          : move right
//   Select        : move up (or next level once solved)
//   Prev + Next   : move down (simultaneous press)
//   Prev + Select : undo the last move
//   Next + Select : restart the level (if already at start: go to the next one)
//   Back          : quit (the game is kept in RTC)
class SokobanOption : public AbstractOption {
public:
    explicit SokobanOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Simultaneous Prev+Next press: move down.
    bool onPrevNextPressed() override;

    // Simultaneous presses with Select: CHORD_UNDO = Prev+Select, CHORD_RESTART = Next+Select.
    enum Chord : uint8_t {
        CHORD_UNDO    = 1,
        CHORD_RESTART = 2
    };
    bool onSelectChord(uint8_t chord) override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        MAX_W    = 12,
        MAX_H    = 10,
        HIST_MAX = 96
    };

    enum Dir : uint8_t {
        DIR_UP    = 0,
        DIR_RIGHT = 1,
        DIR_DOWN  = 2,
        DIR_LEFT  = 3
    };

private:
    // Grid cell bits
    enum : uint8_t {
        CELL_WALL = 1,
        CELL_GOAL = 2,
        CELL_BOX  = 4
    };

    void loadProgress();
    void saveProgress();
    void loadLevel(int level);
    void nextLevel();
    bool tryMove(Dir dir);
    bool undo();
    bool checkWon() const;
    bool wallVisible(int r, int c) const;

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);
    void drawPlayer(Adafruit_GFX *display, int16_t mx, int16_t my, int cs);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint8_t  _grid[MAX_H][MAX_W];
    RTC_DATA_ATTR static uint8_t  _hist[HIST_MAX];   // dir | (poussee << 2)
    RTC_DATA_ATTR static uint8_t  _histLen;
    RTC_DATA_ATTR static uint8_t  _w;
    RTC_DATA_ATTR static uint8_t  _h;
    RTC_DATA_ATTR static uint8_t  _px;
    RTC_DATA_ATTR static uint8_t  _py;
    RTC_DATA_ATTR static uint8_t  _level;
    RTC_DATA_ATTR static uint16_t _moves;
    RTC_DATA_ATTR static uint16_t _pushes;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _won;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _progLoaded;
};

#endif // YANCHY_SOKOBANOPTION_H
