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
#ifndef YANCHY_MINESWEEPEROPTION_H
#define YANCHY_MINESWEEPEROPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Minesweeper 9x9 / 10 mines for Watchy (200x200 screen).
//
//   Prev          : cursor left (previous cell, previous row at the edge)
//   Next          : cursor right (next cell, next row at the edge)
//   Prev + Next   : cursor one row down
//   Next + Select : cursor one row up
//   Select        : reveal the cell (on an already revealed number whose
//                   flags are correct: reveal the neighbors)
//   Prev + Select : place / remove a flag
//   Back          : quit (the game is kept in RTC)
//
// The first move is always safe: mines are placed afterwards, avoiding
// the chosen cell and its neighbors.
class MinesweeperOption : public AbstractOption {
public:
    explicit MinesweeperOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Simultaneous Prev+Next press: cursor one row down.
    bool onPrevNextPressed() override;

    // Simultaneous presses with Select. Same values as SokobanOption::Chord
    // (Prev+Select = 1, Next+Select = 2): dispatch happens in Menu.
    enum Chord : uint8_t {
        CHORD_FLAG = 1,   // Prev + Select
        CHORD_UP   = 2    // Next + Select
    };
    bool onSelectChord(uint8_t chord) override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        W     = 9,
        H     = 9,
        CELLS = W * H,
        MINES = 10
    };

    enum State : uint8_t { ST_PLAYING = 0, ST_WON = 1, ST_LOST = 2 };

private:
    // Cell bits; the number of neighboring mines is stored in bits 4..7.
    enum : uint8_t {
        F_MINE = 1,
        F_OPEN = 2,
        F_FLAG = 4
    };

    void newGame();
    void placeMines(int safeIdx);
    int  neighbors(int idx, int out[8]) const;
    void openCell(int idx, int *stack, int &sp);
    void floodFrom(int idx);
    void reveal(int idx);
    void chordOpen(int idx);
    void toggleFlag(int idx);
    void finish(bool won);
    void loadStats();
    void saveStats();

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint8_t  _cells[CELLS];
    RTC_DATA_ATTR static uint8_t  _cursor;
    RTC_DATA_ATTR static uint8_t  _state;
    RTC_DATA_ATTR static uint8_t  _flags;
    RTC_DATA_ATTR static uint8_t  _opened;
    RTC_DATA_ATTR static uint16_t _wins;
    RTC_DATA_ATTR static uint16_t _losses;
    RTC_DATA_ATTR static bool     _minesPlaced;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _loaded;
};

#endif // YANCHY_MINESWEEPEROPTION_H
