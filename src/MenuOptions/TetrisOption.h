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

// Tetris avec gravite temporelle (mode eveille).
//
//   Droite / Gauche : deplacer la piece
//   Select          : rotation (ou nouvelle partie apres un game over)
//   Prev + Next     : chute instantanee (appui simultane)
//   Back            : quitter (la partie est conservee en RTC)
//
// Pendant la partie, Yanchy reste eveille (runTetrisLoop) : pas de deep-sleep.
// L'etat de la partie est en RTC_DATA_ATTR (survit a un deep sleep hors jeu).
// Le record est en NVS.
class TetrisOption : public AbstractOption {
public:
    explicit TetrisOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

    // Applique la gravite pour elapsedMs millisecondes.
    // Retourne true si l'etat a change (il faut redessiner).
    bool tick(uint32_t elapsedMs = 0);

    // Appui simultane Prev+Next : chute instantanee.
    bool onPrevNextPressed();

    // true tant qu'une partie est en cours (pas game over).
    static bool isRunning();

    // true tant que l'ecran Tetris est ouvert : Yanchy reste eveille.
    static bool isActive();

    enum : int {
        GRID_W = 10,
        GRID_H = 20,
        GRAVITY_MS = 320   // intervalle de chute en ms (temps reel)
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

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y);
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
    RTC_DATA_ATTR static bool     _showHelp;   // ecran d'aide affiche a l'entree
    RTC_DATA_ATTR static bool     _bestLoaded;
};

#endif // YANCHY_TETRISOPTION_H
