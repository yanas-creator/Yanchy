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

// Impossible Snake (ecran 200x200).
//
//   Prev  : tourner a gauche (90°)
//   Next  : tourner a droite (90°)
//   Select: demarrer / rejouer
//   Back  : quitter
class SnakeOption : public AbstractOption {
public:
    SnakeOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

    // Avance le serpent si l'intervalle est ecoule. true si redessiner.
    bool tick(uint32_t elapsedMs = 0);

    static bool isRunning();
    static bool isActive();

    enum : int {
        SCREEN_W = 200,
        SCREEN_H = 200,
        GRID = 16,            // 16x16 cases
        CELL = 11,            // pixels par case
        ORIGIN_X = (SCREEN_W - GRID * CELL) / 2,  // 12
        ORIGIN_Y = 18,
        MAX_LEN = GRID * GRID,  // 256
        STEP_MS = 180,        // vitesse de base
        START_LEN = 3
    };

    // Directions : 0=haut, 1=droite, 2=bas, 3=gauche
    enum Dir : int8_t { UP = 0, RIGHT = 1, DOWN = 2, LEFT = 3 };

private:
    void newGame();
    void placeFood();
    void turnLeft();
    void turnRight();
    bool stepOnce();
    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

    static int pack(int x, int y) { return (y << 4) | x; } // GRID=16 → 4 bits
    static void unpack(int p, int &x, int &y) { x = p & 15; y = (p >> 4) & 15; }

private:
    RTC_DATA_ATTR static uint8_t  _body[MAX_LEN]; // positions packees
    RTC_DATA_ATTR static uint16_t _len;
    RTC_DATA_ATTR static uint16_t _head;          // index tete dans le ring
    RTC_DATA_ATTR static int8_t   _dir;
    RTC_DATA_ATTR static int8_t   _pendingDir;    // -1 = aucun
    RTC_DATA_ATTR static uint8_t  _food;          // position packee
    RTC_DATA_ATTR static uint16_t _score;
    RTC_DATA_ATTR static uint32_t _lastStepMs;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _over;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;      // ecran d'aide affiche a l'entree
    RTC_DATA_ATTR static bool     _waiting;       // pret a servir (Select)
};

#endif // YANCHY_SNAKEOPTION_H
