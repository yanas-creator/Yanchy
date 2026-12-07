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

// Casse-briques (Breakout) sur ecran 200x200.
//
//   Next / Prev : deplacer la raquette
//   Select      : demarrer / servir / rejouer
//   Back        : quitter (retour deep-sleep)
//
// Pendant la partie, Yanchy reste eveille (runBreakoutLoop).
class BreakoutOption : public AbstractOption {
public:
    BreakoutOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

    // 1 pas de physique. Retourne true si l'etat a change.
    bool tick(uint32_t elapsedMs = 0);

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
        START_LIVES = 3
    };

private:
    void newGame();
    void serve();
    void movePaddle(int dx);
    void updateBall();
    bool hitBrickAt(int bx, int by);
    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    RTC_DATA_ATTR static uint8_t  _bricks[BRICK_ROWS]; // bit c = brique colonne c
    RTC_DATA_ATTR static int16_t  _paddleX;
    RTC_DATA_ATTR static int16_t  _ballX;
    RTC_DATA_ATTR static int16_t  _ballY;
    RTC_DATA_ATTR static int8_t   _ballVX;
    RTC_DATA_ATTR static int8_t   _ballVY;
    RTC_DATA_ATTR static uint16_t _score;
    RTC_DATA_ATTR static uint8_t  _lives;
    RTC_DATA_ATTR static uint8_t  _bricksLeft;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _over;
    RTC_DATA_ATTR static bool     _won;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // ecran d'aide affiche a l'entree
    RTC_DATA_ATTR static bool     _waiting; // attend Select pour servir
};

#endif // YANCHY_BREAKOUTOPTION_H
