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
#ifndef YANCHY_TETRISOPTION_H
#define YANCHY_TETRISOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Tetris with real-time gravity (awake mode).
//
//   Right / Left    : move the piece
//   Select          : rotate (or new game after game over)
//   Prev + Next     : instant drop (simultaneous press)
//   Back            : quit (the game is kept in RTC)
//
// During the game, Yanchy stays awake (runTetrisLoop): no deep sleep.
// The game state is in RTC_DATA_ATTR (survives a deep sleep outside the game).
// The high score is stored in NVS.
class TetrisOption : public AbstractOption {
public:
    explicit TetrisOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // Apply gravity for elapsedMs milliseconds.
    // Returns true if the state changed (redraw needed).
    bool tick(uint32_t elapsedMs = 0) override;

    // Simultaneous Prev+Next press: instant drop.
    bool onPrevNextPressed() override;

    // True while a game is in progress (not game over).
    static bool isRunning();

    // True while the Tetris screen is open: Yanchy stays awake.
    static bool isActive();

    enum : int {
        GRID_W = 10,
        GRID_H = 20,
        GRAVITY_MS = 320   // drop interval in ms (real time)
    };

private:
    void newGame();
    void spawn();
    bool tryMove(int dx);
    void rotate();
    bool step();
    void lockPiece();
    void clearLines();
    void saveBest();
    void loadBest();
    static bool collides(uint8_t piece, uint8_t rot, int px, int py);

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint16_t _rows[GRID_H];
    RTC_DATA_ATTR static uint8_t  _cur;
    RTC_DATA_ATTR static uint8_t  _next;
    RTC_DATA_ATTR static uint8_t  _rot;
    RTC_DATA_ATTR static int8_t   _px;
    RTC_DATA_ATTR static int8_t   _py;
    RTC_DATA_ATTR static uint32_t _score;
    RTC_DATA_ATTR static uint32_t _best;
    RTC_DATA_ATTR static uint32_t _gravityElapsedMs;
    RTC_DATA_ATTR static uint16_t _lines;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _over;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _bestLoaded;
};

#endif // YANCHY_TETRISOPTION_H
