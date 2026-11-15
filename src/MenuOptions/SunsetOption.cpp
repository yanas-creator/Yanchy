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
#include "SunsetOption.h"
#include "Yanchy.h"
#include "SettingsHelper.h"
#include "defines_private.h"

extern Yanchy yanchy;  // déclaration de l'instance globale

std::string SunsetOption::getTitle() {
    return ">Sunrise/Sunset";
}

std::string SunsetOption::getDescription(const StackPage& stackPage) {
    const auto& localTime = yanchy.getScreenInfo().time;

    int year  = 2000 + localTime.year;
    int month = localTime.month;
    int day   = localTime.day;
    Dusk2Dawn myloc(SettingsHelper::getLatitude(), SettingsHelper::getLongitude(), +1);
    int sunrise = myloc.sunrise(year, month, day, false);
    int sunset  = myloc.sunset(year, month, day, false);

    char time1[6], time2[6];
    Dusk2Dawn::min2str(time1, sunrise);
    Dusk2Dawn::min2str(time2, sunset);

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%s       %s", time1, time2);
    return std::string(buffer);
}

// ... implémentations vides ...
void SunsetOption::onNextButtonPressed() {}
void SunsetOption::onPrevButtonPressed() {}
bool SunsetOption::onSelectButtonPressed(const StackPage&) { return false; }
void SunsetOption::onBackButtonPressed() {}
