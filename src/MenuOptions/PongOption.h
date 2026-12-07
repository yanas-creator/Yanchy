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

// Pong vertical (ecran 200x200).
// Joueur en bas, IA en haut.
//
//   Next / Prev : deplacer la raquette du joueur
//   Select      : demarrer / servir / rejouer
//   Back        : quitter (retour deep-sleep)
//
// Pendant la partie, Yanchy reste eveille (runPongLoop) : pas de deep-sleep.
class PongOption : public AbstractOption {
public:
    PongOption();

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

    // 1 pas de physique (balle + IA). Retourne true si l'etat a change.
    bool tick(uint32_t elapsedMs = 0);

    // true tant que la balle est en jeu (pas en attente de service / game over).
    static bool isRunning();

    // true tant que l'ecran Pong est ouvert : Yanchy reste eveille.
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
    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y);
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
    RTC_DATA_ATTR static bool     _showHelp;   // ecran d'aide affiche a l'entree
    RTC_DATA_ATTR static bool     _waiting;   // entre deux points, attend Select
};

#endif // YANCHY_PONGOPTION_H
