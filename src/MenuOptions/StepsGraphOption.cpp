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
#include "StepsGraphOption.h"
#include "Yanchy.h"
#include "resources.h"

extern Yanchy yanchy;

// Renvoie l'initiale française du jour de la semaine (0 = dim, 1 = lun, ..., 6 = sam)
const char* getDayInitialFR(uint8_t wday) {
    // wday = 0 → dim, 1 → lun, ..., 6 → sam
    static const char* initials[7] = {"D", "L", "M", "M", "J", "V", "S"};
    return initials[wday];
}

void StepsGraphOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) {
    const int WIDTH = 100;
    const int HEIGHT = 20;
    const int BAR_WIDTH = WIDTH / 7 - 2; // espace entre barres
    x+=50;
    y+=32;
    const int LABEL_Y = y + HEIGHT + 12;
    
    // --- 1. Trouver le max des 7 derniers jours ---
    uint32_t maxSteps = 1;
    for (int i = 0; i < 7; ++i) {
        if (yanchy.getStepHistory().steps[i] > maxSteps)
            maxSteps = yanchy.getStepHistory().steps[i];
    }

    // --- 2. S'assurer que l'échelle montre au moins 10 000 pas ---
    if (maxSteps < 10000) {
        maxSteps = 10000;
    }

    // --- 3. Calculer la position de la ligne à 10 000 pas ---
    int targetY = y + HEIGHT - (10000 * HEIGHT) / maxSteps;
    if (targetY < y) targetY = y; // évite de dépasser le haut (au cas où maxSteps < 10000, mais on l'a empêché)

    // --- 4. Dessiner la ligne ---
    display->drawFastHLine(x-5, targetY, WIDTH+5, GxEPD_BLACK);
    
    // --- Jour de la semaine d'aujourd'hui (0 = dim, 1 = lun, ...) ---
    int todayWday = yanchy.getScreenInfo().time.dayOfTheWeek;

    // --- 5. Dessiner les barres (normalisées avec le même maxSteps) ---
    for (int i = 0; i < 7; ++i) {
        int daysAgo = 6 - i; // du plus ancien au plus récent
        uint32_t steps = yanchy.getStepHistory().steps[daysAgo];
        int barHeight = (steps * HEIGHT) / maxSteps;
        if (barHeight > HEIGHT) barHeight = HEIGHT;

        int barX = x + i * (BAR_WIDTH + 2);
        int barY = y + HEIGHT - barHeight;
        display->drawRect(barX, barY, BAR_WIDTH, barHeight, GxEPD_BLACK);
        
        // Calcul du jour de la semaine pour "il y a i jours"
        int wday = (todayWday - daysAgo + 700) % 7; // +700 pour éviter les négatifs

        const char* initial = getDayInitialFR(wday);

        // Centrer l'initiale sous la barre
        int textX = barX + BAR_WIDTH / 2 - 3; // -2 pour centrer le caractère
        if (i == 6) {
           display->fillRect(x + 6 * (BAR_WIDTH + 2), y + HEIGHT + 2 , BAR_WIDTH, 14, GxEPD_BLACK);
           display->setCursor(textX, LABEL_Y);
           display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
           display->setTextColor(GxEPD_WHITE);
           display->print(initial); 
        }
        else {
           display->setCursor(textX, LABEL_Y);
           display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
           display->setTextColor(GxEPD_BLACK);
           display->print(initial);
         }
    }

    

    display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
    display->setTextColor(GxEPD_BLACK);
    display->setCursor(x - 20, targetY - 3);
    display->print("10k");
    // Optionnel : afficher le titre en dessous
    // display->setCursor(x, y + HEIGHT + 5);
    // display->print(getTitle().c_str());
}
