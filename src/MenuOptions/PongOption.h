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
#ifndef YANCHY_PONGOPTION_H
#define YANCHY_PONGOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

// Vertical Pong (200x200 screen).
// Player at the bottom, AI at the top.
//
//   Next / Prev : move the player paddle
//   Select      : start / serve / replay
//   Back        : quit (return to deep sleep)
//
// During the game, Yanchy stays awake (runPongLoop): no deep sleep.
class PongOption : public AbstractOption {
public:
    PongOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // One physics step (ball + AI). Returns true if the state changed.
    bool tick(uint32_t elapsedMs = 0) override;

    // True while the ball is in play (not waiting for a serve / game over).
    static bool isRunning();

    // True while the Pong screen is open: Yanchy stays awake.
    static bool isActive();

    enum : int {
        SCREEN_W = 200,
        SCREEN_H = 200,
        PADDLE_W = 48,
        PADDLE_H = 6,
        BALL_SIZE = 6,
        COURT_MARGIN = 4,
        BALL_SPEED = 12,
        PADDLE_STEP = 12,
        AI_SPEED = 5,
        WIN_SCORE = 5
    };

private:
    void newGame();
    void serve(bool towardPlayer);
    void movePlayer(int dx);
    void updateAI();
    void updateBall();
    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    RTC_DATA_ATTR static int16_t  _playerX;
    RTC_DATA_ATTR static int16_t  _aiX;
    RTC_DATA_ATTR static int16_t  _ballX;
    RTC_DATA_ATTR static int16_t  _ballY;
    RTC_DATA_ATTR static int8_t   _ballVX;
    RTC_DATA_ATTR static int8_t   _ballVY;
    RTC_DATA_ATTR static uint8_t  _scorePlayer;
    RTC_DATA_ATTR static uint8_t  _scoreAI;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _over;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _waiting;   // between points, waits for Select
};

#endif // YANCHY_PONGOPTION_H
