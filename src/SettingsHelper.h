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
#include "defines.h"
#include "defines_private.h"

// Paramètres "locaux" (GPS, fuseau, plage de sommeil) :
// valeurs enregistrées via le portail Settings (NVS), sinon repli
// sur les #define de defines_private.h.
class SettingsHelper {
public:
    // À appeler une fois, juste après _nvs.begin()
    static void setNvs(ArduinoNvs *nvs);

    // Applique le fuseau horaire courant (NVS ou define) via setenv/tzset
    static void applyTimezone();

    static float getLatitude();
    static float getLongitude();
    static String getTimezone();
    static int getSleepStart();   // heure 0..23
    static int getSleepEnd();     // heure 0..24 (exclusive)

    // true si au moins une valeur a été enregistrée via le portail
    static bool hasStoredSettings();

    static bool saveSettings(float latitude, float longitude,
                             const String &timezone,
                             int sleepStart, int sleepEnd);
    static void clearSettings();
};

#endif // YANCHY_SETTINGSHELPER_H
