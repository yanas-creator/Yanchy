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
#include <cmath>

// Compile-time fallback (optional)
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
static const char *NVS_KEY_OWM   = "set_owm";    // OpenWeatherMap API key
static const char *NVS_KEY_FLAG  = "set_ok";   // 1 if the portal has already stored something

static ArduinoNvs *s_nvs = nullptr;

void SettingsHelper::setNvs(ArduinoNvs *nvs) {
    s_nvs = nvs;
}

bool SettingsHelper::hasStoredSettings() {
    if (!s_nvs) return false;
    return s_nvs->getInt(NVS_KEY_FLAG, 0) != 0;
}

// Parse a stored coordinate; reject NaN and out-of-range values so a corrupt
// NVS entry can never poison the solar/tide computations. Falls back to the
// compile-time define when invalid.
static float parseCoordinate(const char *key, float fallback,
                             float minV, float maxV) {
    if (s_nvs && SettingsHelper::hasStoredSettings()) {
        std::string s = s_nvs->getString(key).c_str();
        if (!s.empty()) {
            char *end = nullptr;
            float v = strtof(s.c_str(), &end);
            if (end != s.c_str() && std::isfinite(v) && v >= minV && v <= maxV) {
                return v;
            }
            ESP_LOGW(TAG, "Invalid %s value '%s', using fallback", key, s.c_str());
        }
    }
    return fallback;
}

float SettingsHelper::getLatitude() {
    return parseCoordinate(NVS_KEY_LAT, static_cast<float>(LATITUDE), -90.0f, 90.0f);
}

float SettingsHelper::getLongitude() {
    return parseCoordinate(NVS_KEY_LON, static_cast<float>(LONGITUDE), -180.0f, 180.0f);
}

std::string SettingsHelper::getTimezone() {
    if (s_nvs && hasStoredSettings()) {
        std::string s = s_nvs->getString(NVS_KEY_TZ).c_str();
        if (!s.empty()) return s;
    }
    return std::string(TIMEZONE);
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

bool SettingsHelper::isBeforeSleepEnd(int hour) {
    const int end = getSleepEnd();
    return end < 24 && hour < end;
}

std::string SettingsHelper::getOWMKey() {
    if (s_nvs) {
        std::string s = s_nvs->getString(NVS_KEY_OWM).c_str();
        if (!s.empty()) return s;
    }
    return std::string();
}

bool SettingsHelper::saveOWMKey(const std::string &key) {
    if (!s_nvs) return false;
    if (key.empty() || key.length() > 40) return false;
    bool ok = s_nvs->setString(NVS_KEY_OWM, key.c_str());
    ESP_LOGI(TAG, "OWM key saved : %s", ok ? "OK" : "FAIL");
    return ok;
}

void SettingsHelper::applyTimezone() {
    std::string tz = getTimezone();
    setenv("TZ", tz.c_str(), 1);
    tzset();
    ESP_LOGI(TAG, "Timezone applied: %s", tz.c_str());
}

bool SettingsHelper::saveSettings(float latitude, float longitude,
                                  const std::string &timezone,
                                  int sleepStart, int sleepEnd) {
    if (!s_nvs) return false;
    if (latitude < -90.0f || latitude > 90.0f) return false;
    if (longitude < -180.0f || longitude > 180.0f) return false;
    if (timezone.empty() || timezone.length() > 63) return false;
    if (sleepStart < 0 || sleepStart > 23) return false;
    if (sleepEnd < 0 || sleepEnd > 24) return false;

    char latBuf[24], lonBuf[24];
    snprintf(latBuf, sizeof(latBuf), "%.5f", latitude);
    snprintf(lonBuf, sizeof(lonBuf), "%.5f", longitude);

    bool ok = s_nvs->setString(NVS_KEY_LAT, latBuf);
    ok = s_nvs->setString(NVS_KEY_LON, lonBuf) && ok;
    ok = s_nvs->setString(NVS_KEY_TZ, timezone.c_str()) && ok;
    ok = s_nvs->setInt(NVS_KEY_SLEEP_S,(int32_t) sleepStart) && ok;
    ok = s_nvs->setInt(NVS_KEY_SLEEP_E,(int32_t) sleepEnd) && ok;
    // Only mark settings complete if every write succeeded; a partial save
    // must fall back to defines_private.h instead of half-loaded NVS values.
    if (ok) {
        ok = s_nvs->setInt(NVS_KEY_FLAG,(int32_t) 1);
    }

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
    s_nvs->setString(NVS_KEY_OWM, "");
    s_nvs->setInt(NVS_KEY_FLAG,(int32_t) 0);
    ESP_LOGI(TAG, "Settings cleared (fallback to defines_private.h)");
}

time_t SettingsHelper::utcMktime(const struct tm *tm_utc) {
    int year = tm_utc->tm_year + 1900;      // e.g. 126 for 2026
    int month = tm_utc->tm_mon + 1;         // 0-based -> 1..12
    int day = tm_utc->tm_mday;
    int hour = tm_utc->tm_hour;
    int min = tm_utc->tm_min;
    int sec = tm_utc->tm_sec;

    // Month adjustment per Howard Hinnant's spec (Jan/Feb belong to the prior year).
    year -= (month <= 2);
    int32_t era = (year >= 0 ? year : year - 399) / 400;
    unsigned yoe = static_cast<unsigned>(year - era * 400);          // [0, 399]
    unsigned m_adj = static_cast<unsigned>(month + (month > 2 ? -3 : 9)); // [0, 11]
    unsigned doy = (153U * m_adj + 2U) / 5U + static_cast<unsigned>(day - 1); // [0, 365]
    unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;         // [0, 146096]
    int64_t days = era * 146097LL + static_cast<int64_t>(doe) - 719468LL;

    return days * 86400LL + hour * 3600LL + min * 60LL + sec;
}
