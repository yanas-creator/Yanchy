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
#include "SettingsHelper.h"
#include "log.h"

// Repli compile-time (facultatif)
#ifndef LATITUDE
#define LATITUDE 0.0
#endif
#ifndef LONGITUDE
#define LONGITUDE 0.0
#endif
#ifndef TIMEZONE
#define TIMEZONE "GMT"
#endif
#ifndef SLEEP_START
#define SLEEP_START 1
#endif
#ifndef SLEEP_END
#define SLEEP_END 8
#endif

static const char *TAG = "Settings";
static const char *NVS_KEY_LAT   = "set_lat";
static const char *NVS_KEY_LON   = "set_lon";
static const char *NVS_KEY_TZ    = "set_tz";
static const char *NVS_KEY_SLEEP_S = "set_sleep_s";
static const char *NVS_KEY_SLEEP_E = "set_sleep_e";
static const char *NVS_KEY_FLAG  = "set_ok";   // 1 si le portail a déjà enregistré quelque chose

static ArduinoNvs *s_nvs = nullptr;

void SettingsHelper::setNvs(ArduinoNvs *nvs) {
    s_nvs = nvs;
}

bool SettingsHelper::hasStoredSettings() {
    if (!s_nvs) return false;
    return s_nvs->getInt(NVS_KEY_FLAG, 0) != 0;
}

float SettingsHelper::getLatitude() {
    if (s_nvs && hasStoredSettings()) {
        String s = s_nvs->getString(NVS_KEY_LAT);
        if (s.length() > 0) return s.toFloat();
    }
    return static_cast<float>(LATITUDE);
}

float SettingsHelper::getLongitude() {
    if (s_nvs && hasStoredSettings()) {
        String s = s_nvs->getString(NVS_KEY_LON);
        if (s.length() > 0) return s.toFloat();
    }
    return static_cast<float>(LONGITUDE);
}

String SettingsHelper::getTimezone() {
    if (s_nvs && hasStoredSettings()) {
        String s = s_nvs->getString(NVS_KEY_TZ);
        if (s.length() > 0) return s;
    }
    return String(TIMEZONE);
}

int SettingsHelper::getSleepStart() {
    if (s_nvs && hasStoredSettings()) {
        int v = s_nvs->getInt(NVS_KEY_SLEEP_S, -1);
        if (v >= 0 && v <= 23) return v;
    }
    return SLEEP_START;
}

int SettingsHelper::getSleepEnd() {
    if (s_nvs && hasStoredSettings()) {
        int v = s_nvs->getInt(NVS_KEY_SLEEP_E, -1);
        if (v >= 0 && v <= 24) return v;
    }
    return SLEEP_END;
}

void SettingsHelper::applyTimezone() {
    String tz = getTimezone();
    setenv("TZ", tz.c_str(), 1);
    tzset();
    ESP_LOGI(TAG, "Timezone applied: %s", tz.c_str());
}

bool SettingsHelper::saveSettings(float latitude, float longitude,
                                  const String &timezone,
                                  int sleepStart, int sleepEnd) {
    if (!s_nvs) return false;
    if (latitude < -90.0f || latitude > 90.0f) return false;
    if (longitude < -180.0f || longitude > 180.0f) return false;
    if (timezone.length() == 0 || timezone.length() > 63) return false;
    if (sleepStart < 0 || sleepStart > 23) return false;
    if (sleepEnd < 0 || sleepEnd > 24) return false;

    char latBuf[24], lonBuf[24];
    snprintf(latBuf, sizeof(latBuf), "%.5f", latitude);
    snprintf(lonBuf, sizeof(lonBuf), "%.5f", longitude);

    bool ok = s_nvs->setString(NVS_KEY_LAT, latBuf);
    ok = s_nvs->setString(NVS_KEY_LON, lonBuf) && ok;
    ok = s_nvs->setString(NVS_KEY_TZ, timezone) && ok;
    ok = s_nvs->setInt(NVS_KEY_SLEEP_S,(int32_t) sleepStart) && ok;
    ok = s_nvs->setInt(NVS_KEY_SLEEP_E,(int32_t) sleepEnd) && ok;
    ok = s_nvs->setInt(NVS_KEY_FLAG,(int32_t) 1) && ok;

    ESP_LOGI(TAG, "Settings saved lat=%.5f lon=%.5f tz=%s sleep=%d-%d : %s",
             latitude, longitude, timezone.c_str(), sleepStart, sleepEnd,
             ok ? "OK" : "FAIL");
    return ok;
}

void SettingsHelper::clearSettings() {
    if (!s_nvs) return;
    s_nvs->setString(NVS_KEY_LAT, "");
    s_nvs->setString(NVS_KEY_LON, "");
    s_nvs->setString(NVS_KEY_TZ, "");
    s_nvs->setInt(NVS_KEY_SLEEP_S,(int32_t) -1);
    s_nvs->setInt(NVS_KEY_SLEEP_E,(int32_t) -1);
    s_nvs->setInt(NVS_KEY_FLAG,(int32_t) 0);
    ESP_LOGI(TAG, "Settings cleared (fallback to defines_private.h)");
}
