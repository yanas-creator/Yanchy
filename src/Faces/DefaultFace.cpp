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

#include "DefaultFace.h"
#include "resources.h"
#include "Watchy/icons.h"
#include "GreyStyle.h"
#include "MenuOptions/AbstractOption.h"

DefaultFace::DefaultFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display) : AbstractFace(display), _styledDisplay(new GreyStyle(display)) {

}

/*
void DefaultFace::draw(const ScreenInfo &screenInfo) {
    drawTime(screenInfo.time, screenInfo.hasAlarm);
    drawBattery(screenInfo.battery);
    drawSteps(screenInfo.steps);

    if (screenInfo.menuVisible) {
        // 1. Fond du menu
        _styledDisplay->fillRect(0, 122, 200, 78, GxEPD_BLACK);
        _styledDisplay->fillRoundRect(3, 125, 194, 72, 5, GxEPD_WHITE);

        // 2. Dessin des éléments graphiques de l'option EN PREMIER (ex: jauge du timer, icônes)
        if (screenInfo.currentOption != nullptr && !screenInfo.title.empty()) {
            _styledDisplay->setTextColor(GxEPD_BLACK);
            screenInfo.currentOption->drawMenuEntry(_display, 3, 125, true);
        }

        // 3. Dessin du titre et de la description EN DERNIER pour garantir qu'ils restent visibles
        drawMenuTitle(screenInfo.title);
        drawMenuDescription(screenInfo.description);
    }
}
*/

void DefaultFace::draw(const ScreenInfo &screenInfo) {
    drawTime(screenInfo.time, screenInfo.hasAlarm);
    drawBattery(screenInfo.battery);
    drawSteps(screenInfo.steps);

    if (screenInfo.menuVisible) {
        // 1. Fond du menu principal
        _styledDisplay->fillRect(0, 122, 200, 78, GxEPD_BLACK);
        _styledDisplay->fillRoundRect(3, 125, 194, 72, 5, GxEPD_WHITE);

        // 2. Dessin du titre général du menu en haut de la boîte
        drawMenuTitle(screenInfo.title);

        // 3. Dessin de l'option spécifique (qui dessine ses propres infos/graphismes)
        if (screenInfo.currentOption != nullptr && !screenInfo.title.empty()) {
            _styledDisplay->setTextColor(GxEPD_BLACK);
            screenInfo.currentOption->drawMenuEntry(_display, 3, 125, true);
        }
 
        std::string desc = screenInfo.description;
        if (!desc.empty()) {
            drawMenuDescription(desc);
        }
    }
}

void DefaultFace::drawTime(const DateTime &time, bool hasAlarm) {
    static const char* days[] = {"Dimanche", "Lundi", "Mardi", "Mercredi", "Jeudi", "Vendredi", "Samedi"};
    static const char* months[] = {"Jan.","Fev.","Mar.","Avr.","Mai","Jun.","Jui.","Aou.","Sep.","Oct.","Nov.","Dec."};
    char buffer[32];

    int16_t x, y;
    uint16_t w, h;

    int year  = 2000 + time.year;
    int month = time.month - 1;
    int day   = time.day;
    int wday  = time.dayOfTheWeek;

    // --- SÉCURISATION CONTRE LES VALEURS CORROMPUES (Anti-Crash) ---
    if (month < 0 || month > 11) {
        month = 0; // Par défaut Janvier si la RTC renvoie n'importe quoi
    }
    if (wday < 0 || wday > 6) {
        wday = 0;  // Par défaut Dimanche
    }
    if (day < 1 || day > 31) {
        day = 1;   // Évite le jour 0 qui fait paniquer mktime
    }
    // ----------------------------------------------------------------

    _styledDisplay->setFont(&resources::ROBOTO_CONDENSED_EXTRABOLD_42);
    _styledDisplay->setTextColor(GxEPD_WHITE);

    sprintf(buffer,"%02d:%02d",time.hour,time.minute);
    _styledDisplay->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
    _styledDisplay->setCursor(static_cast<int16_t>(100-(w/2)), 66);
    _styledDisplay->setTextWrap(false);
    _styledDisplay->print(buffer);

    _styledDisplay->setFont(&resources::ROBOTO_CONDENSED_BOLD_22);
    sprintf(buffer, "%s", days[wday]);
    _styledDisplay->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
    _styledDisplay->setCursor(static_cast<int16_t>(100-(w/2)), 105);
    _styledDisplay->setTextWrap(false);
    _styledDisplay->setTextColor(GREY);
    _styledDisplay->print(buffer);

    _styledDisplay->setFont(&resources::ROBOTO_CONDENSED_LIGHT_36);
    sprintf(buffer, "%02d", day);
    _styledDisplay->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
    _styledDisplay->setCursor(95-w, 163);
    _styledDisplay->setTextColor(GxEPD_WHITE);
    _styledDisplay->print(buffer);

    _styledDisplay->setFont(&resources::ROBOTO_CONDENSED_REGULAR_16);
    sprintf(buffer, "%s", months[month]);
    _styledDisplay->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
    _styledDisplay->setCursor(110, 135);
    _styledDisplay->setTextWrap(false);
    _styledDisplay->setTextColor(GxEPD_WHITE);
    _styledDisplay->print(buffer);

    // --- BLINDAGE DU CALCUL DU NUMÉRO DE SEMAINE ISO ---
    struct tm tm_time = {0};
    tm_time.tm_year  = year - 1900;
    tm_time.tm_mon   = month;
    tm_time.tm_mday  = day;
    tm_time.tm_hour  = time.hour;
    tm_time.tm_min   = time.minute;
    tm_time.tm_sec   = time.second;
    tm_time.tm_isdst = -1; // Laisse le système calculer l'heure d'été locale

    char weekStr[4] = "00"; // Valeur par défaut en cas d'échec
    
    // On n'appelle strftime QUE si mktime valide la structure avec succès
    if (mktime(&tm_time) != (time_t)-1) {
        strftime(weekStr, sizeof(weekStr), "%V", &tm_time); // %V = semaine ISO (01-53)
    }

    _styledDisplay->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
    _styledDisplay->setCursor(125+w, 120);
    _styledDisplay->setTextWrap(false);
    _styledDisplay->setTextColor(GxEPD_WHITE); 
    _styledDisplay->print("Sem.");

    _styledDisplay->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    _styledDisplay->setCursor(125+w, 136);
    _styledDisplay->setTextWrap(false);
    _styledDisplay->setTextColor(GREY); 
    _styledDisplay->print(weekStr);

    _styledDisplay->setFont(&resources::ROBOTO_CONDENSED_EXTRABOLD_16);
    sprintf(buffer, "%04d", year);
    _styledDisplay->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
    _styledDisplay->setCursor(110, 163);
    _styledDisplay->setTextWrap(false);
    _styledDisplay->setTextColor(GREY);
    _styledDisplay->print(buffer);

    if (hasAlarm) {
        _styledDisplay->drawBitmap(115+w, 142, resources::BELL_IMAGE, BELL_IMAGE_WIDTH, BELL_IMAGE_HEIGHT, GxEPD_WHITE);
    }
}

void DefaultFace::drawBattery(const uint8_t &battery) {
    char buffer[32];
    int16_t x, y;
    uint16_t w, h;

    drawBatteryIcon(155, 173, battery, _display);
    _styledDisplay->fillRect(155+5, 173+5, static_cast<int16_t>(std::round(static_cast<float>(battery) / 4)), 11, GREY);
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
    _display->setTextColor(GxEPD_WHITE);
    sprintf(buffer, "%d%%", battery);
    _display->getTextBounds(buffer, 0, 0, &x, &y, &w, &h);
    _display->setCursor(151-w, 188);
    _display->print(buffer);
}

void DefaultFace::drawSteps(const unsigned int &steps) {
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    _display->drawBitmap(10, 172, ICON_STEPS, 19, 23, GxEPD_WHITE);
    _display->setCursor(35, 187);
    _display->setTextColor(GxEPD_WHITE);
    _display->println(steps);
    _display->drawRect(35,192,50,5,GxEPD_WHITE);
    unsigned int barSteps = steps;
    if (barSteps > 10000) barSteps = 10000;
    _display->fillRect(35,192,barSteps*50/10000,5,GxEPD_WHITE);
}

void DefaultFace::drawMenuTitle(const std::string &title) {
    int16_t x, y;
    uint16_t w, h;
    String text(title.c_str());
    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_12);
    _display->getTextBounds(text, 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>(100-(w/2)), 147);
    _display->setTextColor(GxEPD_BLACK);
    _display->print(title.c_str());
}

void DefaultFace::drawMenuDescription(const std::string &description) {
    int16_t x, y;
    uint16_t w, h;
    String text(description.c_str());
    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    _display->getTextBounds(text, 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>(100-(w/2)), 175);
    _display->setTextColor(GxEPD_BLACK);
    _display->print(description.c_str());
}
