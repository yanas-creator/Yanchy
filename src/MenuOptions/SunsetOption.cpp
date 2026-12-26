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

extern Yanchy yanchy;  // global instance declaration

std::string SunsetOption::getTitle() {
    return ">Sunrise/Sunset";
}

std::string SunsetOption::getDescription(const StackPage& stackPage) {
    const auto& localTime = yanchy.getScreenInfo().time;

    int year  = 2000 + localTime.year;
    int month = localTime.month;
    int day   = localTime.day;

    // Local UTC offset for the target date, honoring the configured TZ (set via
    // SettingsHelper::applyTimezone -> setenv/tzset). Linearize the local and UTC
    // wall-clocks of the same instant with utcMktime; the difference is the
    // offset (DST included). tm_gmtoff/timegm are unavailable on this toolchain.
    struct tm noonUtc = {};
    noonUtc.tm_year = year - 1900;
    noonUtc.tm_mon  = month - 1;
    noonUtc.tm_mday = day;
    noonUtc.tm_hour = 12;                 // noon UTC, clear of DST transitions
    const time_t t = SettingsHelper::utcMktime(&noonUtc);
    struct tm loc = {};
    localtime_r(&t, &loc);
    const float offHours = static_cast<float>(SettingsHelper::utcMktime(&loc) - t) / 3600.0f;

    // offHours already includes DST, so isDST stays false.
    Dusk2Dawn myloc(SettingsHelper::getLatitude(), SettingsHelper::getLongitude(), offHours);
    int sunrise = myloc.sunrise(year, month, day, false);
    int sunset  = myloc.sunset(year, month, day, false);

    char time1[6], time2[6];
    Dusk2Dawn::min2str(time1, sunrise);
    Dusk2Dawn::min2str(time2, sunset);

    char buffer[18];
    snprintf(buffer, sizeof(buffer), "%s       %s", time1, time2);
    return std::string(buffer);
}

// ... empty implementations ...
void SunsetOption::onNextButtonPressed() {}
void SunsetOption::onPrevButtonPressed() {}
bool SunsetOption::onSelectButtonPressed(const StackPage&) { return false; }
void SunsetOption::onBackButtonPressed() {}
