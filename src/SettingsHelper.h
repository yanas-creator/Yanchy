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

#ifndef YANCHY_SETTINGSHELPER_H
#define YANCHY_SETTINGSHELPER_H

#include <Arduino.h>
#include <ArduinoNvs.h>
#include <string>
#include <time.h>
#include "defines.h"
#include "defines_private.h"

// "Local" settings (GPS, timezone, sleep window):
// values stored via the Settings portal (NVS), otherwise fallback
// to the #defines in defines_private.h.
class SettingsHelper {
public:
    // Call once, right after _nvs.begin()
    static void setNvs(ArduinoNvs *nvs);

    // Apply the current timezone (NVS or define) via setenv/tzset
    static void applyTimezone();

    static float getLatitude();
    static float getLongitude();
    static std::string getTimezone();

    // UTC calendar fields -> seconds since epoch, ignoring the system timezone
    // (Howard Hinnant days_from_civil). Linearizes a wall-clock time so a
    // local-vs-UTC difference yields the timezone offset (DST included).
    static time_t utcMktime(const struct tm *tm_utc);

    static int getSleepStart();   // hour 0..23
    static int getSleepEnd();     // hour 0..24 (exclusive)

    // True while the local clock is still inside the sleep window. The BMA423
    // step counter belongs to the previous day until sleep end (it resets on
    // the first wake at/after sleep end), so step-history consumers use this
    // to tell "yesterday is still counting" from "today has started".
    // sleepEnd=24 puts the boundary at midnight: never before sleep end.
    static bool isBeforeSleepEnd(int hour);

    // OpenWeatherMap API key: stored via the Settings portal (NVS) only.
    // No compile-time fallback — the key lives exclusively in NVS.
    static std::string getOWMKey();
    static bool saveOWMKey(const std::string &key);

    // True if at least one value was stored via the portal
    static bool hasStoredSettings();

    static bool saveSettings(float latitude, float longitude,
                             const std::string &timezone,
                             int sleepStart, int sleepEnd);
    static void clearSettings();
};

#endif // YANCHY_SETTINGSHELPER_H
