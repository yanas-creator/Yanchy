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
#ifndef YANCHY_HELPSCREEN_H
#define YANCHY_HELPSCREEN_H

#include <Arduino.h>
#include <cstdint>
#include <GxEPD2_BW.h>
#include "resources.h"

// Ecran d'aide affiche a l'entree d'un jeu : rappelle le but et les commandes.
// Un appui sur n'importe quel bouton (sauf Back, qui quitte) le ferme.
struct HelpRow {
    const char *keys;
    const char *action;
};

namespace HelpScreen {

    inline void printCentered(Adafruit_GFX *d, const char *s, int16_t cx, int16_t baseline) {
        int16_t x1, y1;
        uint16_t w, h;
        d->getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
        d->setCursor(static_cast<int16_t>(cx - static_cast<int16_t>(w / 2)), baseline);
        d->print(s);
    }

    inline void draw(Adafruit_GFX *d, const char *title, const char *goal, const HelpRow *rows, int count) {
        d->fillScreen(GxEPD_WHITE);
        d->setTextWrap(false);

        // Bandeau : titre a gauche, "Controls" a droite
        d->fillRect(0, 0, 200, 21, GxEPD_BLACK);
        d->setTextColor(GxEPD_WHITE);
        d->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
        d->setCursor(6, 15);
        d->print(title);

        d->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        const char *tag = "Controls";
        int16_t x1, y1;
        uint16_t tw, th;
        d->getTextBounds(tag, 0, 0, &x1, &y1, &tw, &th);
        d->setCursor(200 - static_cast<int16_t>(tw) - 6, 14);
        d->print(tag);

        // But du jeu
        d->setTextColor(GxEPD_BLACK);
        d->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
        printCentered(d, goal, 100, 40);
        d->drawFastHLine(10, 48, 180, GxEPD_BLACK);

        // Commandes : touches a gauche, action a droite
        for (int i = 0; i < count; i++) {
            const int16_t y = static_cast<int16_t>(66 + i * 17);
            d->setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
            d->setCursor(10, y);
            d->print(rows[i].keys);
            d->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
            d->setCursor(60, y);
            d->print(rows[i].action);
        }

        // Pied de page
        d->drawFastHLine(10, 178, 180, GxEPD_BLACK);
        d->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        printCentered(d, "Press any button to start", 100, 192);
    }
}

#endif // YANCHY_HELPSCREEN_H
