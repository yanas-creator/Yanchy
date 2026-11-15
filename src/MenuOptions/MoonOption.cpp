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
#include "MoonOption.h"
#include "Yanchy.h" // ← Inclure la définition complète
#include "resources.h"
#include "MoonIcons32.h"
#include "moonPhaser.h"

extern Yanchy yanchy; // ← Déclaration ici, après l'inclusion
MoonPhaser moonP;

std::string MoonOption::getDescription(const StackPage& stackPage) {
    return ""; // ou "Current moon phase" si tu veux un texte
}

void MoonOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    int moonPhase;
    const char *moonPhaseText[] = {
        "New",
        "Wax. Cres.",
        "1st Quarter",
        "Wax. Gibbous",
        "Full",
        "Wan. Gibbous",
        "Last Quarter",
        "Wan. Cres."
    };

    int year = 2000 + yanchy.getScreenInfo().time.year;
    int32_t month = yanchy.getScreenInfo().time.month;
    int32_t day = yanchy.getScreenInfo().time.day;
    int32_t hour = yanchy.getScreenInfo().time.hour;
    int32_t minute = yanchy.getScreenInfo().time.minute + 30;
    int32_t second = yanchy.getScreenInfo().time.second;

    moonPhase = moonP.moonPhase(year, month, day, hour, minute, second);
    if (moonPhase < 0 || moonPhase > 7) moonPhase = 0; // Sécurité anti-débordement

    const uint8_t* icon = (const uint8_t*)pgm_read_ptr(&MOON_ICONS_32[moonPhase]);

    // Ajustement des positions relatives par rapport au coin supérieur gauche de la boîte (x=3, y=125)
    // On centre l'icône sur la gauche de la boîte et le texte sur la droite.
    int16_t iconX = x + 15;
    int16_t iconY = y + (72 - 32) / 2; // Centré verticalement dans la hauteur de 72px

    // Cercle de fond pour l'icône de la lune
    display->fillCircle(iconX + 16, iconY + 16, 18, GxEPD_BLACK);
    // Icône 32x32 de la lune
    display->drawBitmap(iconX, iconY, icon, 32, 32, GxEPD_WHITE);

    // Texte de la phase de lune positionné proprement à droite de l'icône
    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    display->setTextColor(GxEPD_BLACK);
    display->setCursor(iconX + 50, iconY + 30); // Aligné verticalement au milieu de l'icône
    display->print(moonPhaseText[moonPhase]);
}
