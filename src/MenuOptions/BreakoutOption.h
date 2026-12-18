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
#ifndef YANCHY_BREAKOUTOPTION_H
#define YANCHY_BREAKOUTOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

// Breakout on a 200x200 screen.
//
//   Next / Prev : move the paddle
//   Select      : start / serve / replay
//   Back        : quit (return to deep sleep)
//
// During the game, Yanchy stays awake (runBreakoutLoop).
class BreakoutOption : public AbstractOption {
public:
    BreakoutOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

    // One physics step. Returns true if the state changed.
    bool tick(uint32_t elapsedMs = 0) override;

    static bool isRunning();
    static bool isActive();

    enum : int {
        SCREEN_W = 200,
        SCREEN_H = 200,
        PADDLE_W = 40,
        PADDLE_H = 5,
        BALL_SIZE = 5,
        COURT_MARGIN = 3,
        BRICK_COLS = 8,
        BRICK_ROWS = 5,
        BRICK_GAP = 2,
        BALL_SPEED = 12,
        PADDLE_STEP = 12,
        START_LIVES = 3,
        MAX_BALLS = 4,     // multi-ball cap
        MAX_BULLETS = 6,   // simultaneous shots (continuous fire)
        MAX_PICKUPS = 3,   // falling power-ups on screen
        WIDE_MULT = 2,     // elongated paddle width multiplier
        FIRE_INTERVAL = 6, // ticks between shots while firing
        POWER_TICKS = 90   // duration of a timed power-up (ticks)
    };

    // Hidden power-up types carried by bricks; the falling pickup is drawn with
    // the matching shape (rectangle / triangle / circle).
    enum PowerUp : uint8_t {
        PU_NONE = 0,
        PU_WIDE = 1,   // rectangle: elongate the paddle
        PU_FIRE = 2,   // triangle : continuous fire (bullets destroy bricks)
        PU_MULTI = 3   // circle   : multi-ball (split into extra balls)
    };

private:
    void newGame();
    void serve();
    void movePaddle(int dx);
    void updateBall();
    void updateBullets();
    void updatePickups();
    void fireBullet();
    void spawnPickup(int16_t x, int16_t y, PowerUp type);
    void applyPowerUp(PowerUp type);
    void splitBalls();
    bool destroyBrick(int bx, int by);
    bool hitBrickAt(int bx, int by, int b);
    int paddleHalf() const;
    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y, uint16_t fg);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);
    void drawPickup(Adafruit_GFX *display, int16_t x, int16_t y, PowerUp type);
    void drawToughBrick(Adafruit_GFX *display, int x, int y, bool damaged);

private:
    RTC_DATA_ATTR static uint8_t  _bricks[BRICK_ROWS]; // bit c = brick in column c
    RTC_DATA_ATTR static uint8_t  _brickTough[BRICK_ROWS];   // bit c = brick needs 2 hits
    RTC_DATA_ATTR static uint8_t  _brickDamaged[BRICK_ROWS]; // bit c = tough brick hit once
    RTC_DATA_ATTR static uint8_t  _brickBonus[BRICK_ROWS][BRICK_COLS]; // hidden PowerUp per brick
    RTC_DATA_ATTR static int16_t  _paddleX;
    RTC_DATA_ATTR static int16_t  _ballX[MAX_BALLS];
    RTC_DATA_ATTR static int16_t  _ballY[MAX_BALLS];
    RTC_DATA_ATTR static int8_t   _ballVX[MAX_BALLS];
    RTC_DATA_ATTR static int8_t   _ballVY[MAX_BALLS];
    RTC_DATA_ATTR static uint8_t  _ballCount;   // active balls (multi-ball)
    RTC_DATA_ATTR static int16_t  _bulletX[MAX_BULLETS];
    RTC_DATA_ATTR static int16_t  _bulletY[MAX_BULLETS];
    RTC_DATA_ATTR static bool     _bulletAlive[MAX_BULLETS];
    RTC_DATA_ATTR static uint8_t  _fireCooldown;
    RTC_DATA_ATTR static int16_t  _pickupX[MAX_PICKUPS];
    RTC_DATA_ATTR static int16_t  _pickupY[MAX_PICKUPS];
    RTC_DATA_ATTR static uint8_t  _pickupType[MAX_PICKUPS];
    RTC_DATA_ATTR static uint8_t  _pickupCount;
    RTC_DATA_ATTR static uint16_t _score;
    RTC_DATA_ATTR static uint8_t  _lives;
    RTC_DATA_ATTR static uint8_t  _bricksLeft;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _over;
    RTC_DATA_ATTR static bool     _won;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // help screen shown on entry
    RTC_DATA_ATTR static bool     _waiting; // waits for Select to serve
    RTC_DATA_ATTR static uint16_t _wideUntil;  // ticks of elongation left
    RTC_DATA_ATTR static uint16_t _fireUntil;  // ticks of continuous fire left
};

#endif // YANCHY_BREAKOUTOPTION_H
