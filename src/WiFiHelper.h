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

#ifndef YANCHY_WIFIHELPER_H
#define YANCHY_WIFIHELPER_H

#include <WiFi.h>
#include <ArduinoNvs.h>
#include "defines.h"
#include "defines_private.h"


class WiFiHelper {
public:
    // A appeler une fois, juste après _nvs.begin()
    static void setNvs(ArduinoNvs *nvs);

    // Identifiants enregistrés via le portail (NVS), sinon repli sur
    // WIFI_SSID / WIFI_PASS de defines_private.h s'ils sont définis.
    static bool hasCredentials();
    static String getSsid();                       // SSID effectivement utilisé ("" si aucun)
    static bool hasStoredCredentials();            // true si des identifiants sont dans la NVS
    static bool saveCredentials(const String &ssid, const String &pass);
    static void clearCredentials();

    static bool connect();
    static void disconnect(); 
    static bool isConnected();
};


#endif // YANCHY_WIFIHELPER_H
