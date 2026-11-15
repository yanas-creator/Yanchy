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
#ifndef YANCHY_ANALOGFACE_H
#define YANCHY_ANALOGFACE_H

#include "AbstractFace.h"
#include "GreyStyle.h"
#include <memory>

// Horloge à aiguilles : cadran blanc sur fond noir, chiffres 12-3-6-9,
// date et cloche d'alarme au centre. Podomètre (en bas à gauche) et batterie (en bas à droite)
// sont les mêmes que sur DefaultFace, l'horloge est donc un peu réduite et remontée.
// Quand le menu est ouvert, l'horloge est réduite dans la moitié haute de l'écran.
class AnalogFace : public AbstractFace {
public:
    explicit AnalogFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display);

    void draw(const ScreenInfo &screenInfo) override;

    std::string getName() override { return "Analog"; };

private:
    void drawClock(const ScreenInfo &screenInfo, int16_t cx, int16_t cy, int16_t r, bool compact);
    void drawDial(int16_t cx, int16_t cy, int16_t r, bool compact);
    void drawNumeral(const char *text, int16_t x, int16_t y);
    void drawDate(const DateTime &time, int16_t cx, int16_t cy);
    void drawSteps(uint32_t steps);
    void drawBattery(uint8_t battery);
    void drawHand(int16_t cx, int16_t cy, float angleDeg, float tail, float length, float width, uint16_t color);
    void drawMenu(const ScreenInfo &screenInfo);

    static int weekdayOf(int year, int month, int day);

    std::unique_ptr<GreyStyle> _styledDisplay;   // pour le gris de la jauge de batterie
};

#endif //YANCHY_ANALOGFACE_H
