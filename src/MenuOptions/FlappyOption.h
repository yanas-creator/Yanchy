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
#ifndef YANCHY_FLAPPYOPTION_H
#define YANCHY_FLAPPYOPTION_H

#include <string>

#include "AbstractOption.h"

class Adafruit_GFX;

class FlappyOption : public AbstractOption {
public:
    FlappyOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display,
                       int16_t x,
                       int16_t y,
                       bool selected, uint16_t fg, uint16_t bg) override;

    bool tick(uint32_t elapsedMs = 0) override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        SCREEN_W = 200,
        SCREEN_H = 200,

        BIRD_X = 48,

        // Collision hitbox, matched to the 34x24 flap sprites.
        BIRD_W = 34,
        BIRD_H = 24,

        PIPE_W = 22,
        PIPE_GAP = 76,
        PIPE_SPACING = 92,

        GROUND_Y = 188
    };

private:
    void newGame();
    void flap();
    void updateGame();

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);
    void drawGround(Adafruit_GFX *display);
    void drawPipes(Adafruit_GFX *display);
    void drawScore(Adafruit_GFX *display);
    void drawBird(Adafruit_GFX *display);
    void drawGameOver(Adafruit_GFX *display);

    RTC_DATA_ATTR static int16_t _birdY;
    RTC_DATA_ATTR static int16_t _birdVY;

    RTC_DATA_ATTR static int16_t _pipeX[2];
    RTC_DATA_ATTR static int16_t _gapY[2];

    RTC_DATA_ATTR static uint16_t _score;
    RTC_DATA_ATTR static uint16_t _bestScore;

    RTC_DATA_ATTR static bool _started;
    RTC_DATA_ATTR static bool _over;
    RTC_DATA_ATTR static bool _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry

    RTC_DATA_ATTR static uint32_t _lastStep;
    RTC_DATA_ATTR static uint32_t _flapAnimUntil;  // wing-beat window (millis), set on flap
};

#endif
