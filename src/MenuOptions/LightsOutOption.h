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
#ifndef YANCHY_LIGHTSOUTOPTION_H
#define YANCHY_LIGHTSOUTOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"

class ArduinoNvs;

// Lights Out 5x5 pour Watchy (ecran 200x200).
// Appuyer sur une case inverse son etat et celui de ses 4 voisines :
// le but est d'eteindre toutes les lumieres (cases noires = allumees).
//
//   Prev          : curseur a la case precedente (gauche, ligne precedente au bord)
//   Next          : curseur a la case suivante (droite, ligne suivante au bord)
//   Prev + Next   : curseur une ligne plus bas
//   Select        : inverser la case (ou niveau suivant apres victoire)
//   Back          : quitter (la partie est conservee en RTC)
//
// Les puzzles sont generes en partant de la grille eteinte puis en appuyant
// sur quelques cases : ils sont donc toujours solvables, et toute suite
// d'appuis du joueur reste solvable.
class LightsOutOption : public AbstractOption {
public:
    explicit LightsOutOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;
    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected) override;

    // Appui simultane Prev+Next : curseur une ligne plus bas.
    bool onPrevNextPressed();

    static bool isRunning();
    static bool isActive();

    enum : int {
        SIZE  = 5,
        CELLS = SIZE * SIZE
    };

private:
    void newLevel();
    void toggle(int idx);
    bool allOff() const;
    int  litCount() const;
    void loadProgress();
    void saveProgress(uint16_t level);

    void drawPreview(Adafruit_GFX *display, int16_t x, int16_t y);
    void drawHelp(Adafruit_GFX *display);
    void drawGame(Adafruit_GFX *display);

private:
    ArduinoNvs *_nvs;

    RTC_DATA_ATTR static uint8_t  _cells[CELLS];
    RTC_DATA_ATTR static uint8_t  _cursor;
    RTC_DATA_ATTR static uint16_t _level;
    RTC_DATA_ATTR static uint16_t _moves;
    RTC_DATA_ATTR static bool     _started;
    RTC_DATA_ATTR static bool     _won;
    RTC_DATA_ATTR static bool     _active;
    RTC_DATA_ATTR static bool     _showHelp;   // ecran d'aide affiche a l'entree
    RTC_DATA_ATTR static bool     _loaded;
};

#endif // YANCHY_LIGHTSOUTOPTION_H
