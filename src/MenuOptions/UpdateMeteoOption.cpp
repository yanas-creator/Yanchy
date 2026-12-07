/*
This file is part of Yanchy.
Copyright 2026, Yanas [sebastien.motala@gmail.com]
*/
#include "UpdateMeteoOption.h"
#include "Yanchy.h"
#include "WiFiHelper.h"
#include "SettingsHelper.h"
#include "defines_private.h"
#include "log.h"
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <cstdio>
#include <cstring>
#include <ctime>

extern Yanchy yanchy;
static const char* TAG = "MeteoUpd";

std::string UpdateMeteoOption::getTitle() {
    return ">Fetch Weather";
}

std::string UpdateMeteoOption::getDescription(const StackPage& stackPage) {
    if (_fetching) return "Fetching data...";
    if (_error) return _errorMsg[0] ? _errorMsg : "Network error";
    if (_ok) return _statusMsg[0] ? _statusMsg : "OK";
    if (MeteoCache::hasData()) {
        MeteoCacheData d;
        if (MeteoCache::load(d)) {
            char ts[24];
            MeteoCache::formatTimestamp(d.fetchedAt, ts, sizeof(ts));
            char buf[40];
            snprintf(buf, sizeof(buf), "Update (%s)", ts);
            return std::string(buf);
        }
    }
    return "Via OpenWeatherMap";
}

bool UpdateMeteoOption::onSelectButtonPressed(const StackPage& stackPage) {
    if (stackPage.selected) return false;
    _fetching = true;
    _error = false;
    _ok = false;
    _errorMsg[0] = '\0';
    _statusMsg[0] = '\0';
    yanchy.updateMenu();
    yanchy.getScreen().update(true);

    bool ok = fetchAndSave();
    _fetching = false;
    if (ok) {
        _ok = true;
        _error = false;
    } else {
        _ok = false;
        _error = true;
        if (_errorMsg[0] == '\0') {
            strncpy(_errorMsg, "Fetch fail", sizeof(_errorMsg) - 1);
        }
    }
    yanchy.updateMenu();
    yanchy.getScreen().update(true);
    return false;
}

const char* UpdateMeteoOption::weatherLabel(int id) {
    if (id >= 200 && id < 300) return "Orage";
    if (id >= 300 && id < 400) return "Bruine";
    if (id >= 500 && id < 510) return "Pluie";
    if (id >= 511 && id < 520) return "Pluie g.";
    if (id >= 520 && id < 600) return "Averses";
    if (id >= 600 && id < 700) return "Neige";
    if (id >= 700 && id < 800) return "Brouillard";
    if (id == 800) return "Clair";
    if (id == 801) return "Peu nuag.";
    if (id == 802) return "Nuageux";
    if (id == 803 || id == 804) return "Couvert";
    return "Meteo";
}

bool UpdateMeteoOption::fetchAndSave() {
#ifndef OPENWEATHERMAP_API_KEY
    strncpy(_errorMsg, "No API Key", sizeof(_errorMsg) - 1);
    return false;
#else
    if (strcmp(OPENWEATHERMAP_API_KEY, "VOTRE_CLE_API_ICI") == 0 ||
        OPENWEATHERMAP_API_KEY[0] == '\0') {
        strncpy(_errorMsg, "API key to be defined", sizeof(_errorMsg) - 1);
        return false;
    }
    if (!WiFiHelper::hasCredentials()) {
        strncpy(_errorMsg, "WiFi not setup", sizeof(_errorMsg) - 1);
        return false;
    }
    if (!WiFiHelper::connect()) {
        strncpy(_errorMsg, "WiFi fail", sizeof(_errorMsg) - 1);
        WiFiHelper::disconnect();
        return false;
    }

    unsigned long start = millis();
    while (WiFi.localIP() == INADDR_NONE && (millis() - start) < 5000) {
        delay(100);
    }
    if (WiFi.localIP() == INADDR_NONE) {
        strncpy(_errorMsg, "No IP", sizeof(_errorMsg) - 1);
        WiFiHelper::disconnect();
        return false;
    }
    delay(500);

    IPAddress owmIp;
    if (!WiFi.hostByName("api.openweathermap.org", owmIp)) {
        strncpy(_errorMsg, "DNS fail", sizeof(_errorMsg) - 1);
        WiFiHelper::disconnect();
        return false;
    }

    const float lat = SettingsHelper::getLatitude();
    const float lon = SettingsHelper::getLongitude();
    char path[180];
    // cnt=40 pour récupérer 5 jours (40 créneaux de 3h)
    // Cela permet d'exclure le jour courant et de garder 4 jours complets
    snprintf(path, sizeof(path),
             "/data/2.5/forecast?lat=%.5f&lon=%.5f&appid=%s&units=metric&lang=fr&cnt=40",
             lat, lon, OPENWEATHERMAP_API_KEY);

    String payload;
    int code = -1;
    {
        char url[220];
        snprintf(url, sizeof(url), "https://api.openweathermap.org%s", path);
        ESP_LOGI(TAG, "TRY HTTPS");
        WiFiClientSecure client;
        client.setInsecure();
        client.setTimeout(20);
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 2)
        client.setHandshakeTimeout(30);
#endif
        HTTPClient http;
        http.setTimeout(20000);
        http.setConnectTimeout(15000);
        http.setReuse(false);
        http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
        if (http.begin(client, url)) {
            code = http.GET();
            if (code == HTTP_CODE_OK) payload = http.getString();
            http.end();
        }
    }

    if (code != HTTP_CODE_OK || payload.length() < 50) {
        delay(200);
        char url[220];
        snprintf(url, sizeof(url), "http://api.openweathermap.org%s", path);
        ESP_LOGI(TAG, "TRY HTTP");
        HTTPClient http;
        http.setTimeout(15000);
        http.setConnectTimeout(10000);
        http.setReuse(false);
        if (http.begin(url)) {
            code = http.GET();
            if (code == HTTP_CODE_OK) payload = http.getString();
            http.end();
        }
    }
    WiFiHelper::disconnect();

    if (code != HTTP_CODE_OK || payload.length() < 50) {
        snprintf(_errorMsg, sizeof(_errorMsg), "HTTP %d", code);
        return false;
    }

    const size_t docCap = payload.length() * 2 + 4096;
    DynamicJsonDocument doc(docCap);
    DeserializationError err = deserializeJson(doc, payload);
    if (err) {
        strncpy(_errorMsg, "JSON invalid", sizeof(_errorMsg) - 1);
        return false;
    }

    JsonArray list = doc["list"].as<JsonArray>();
    if (list.isNull() || list.size() == 0) {
        strncpy(_errorMsg, "No list", sizeof(_errorMsg) - 1);
        return false;
    }

    time_t nowUtc = time(nullptr);
    if (nowUtc < 1000000000L) {
        const auto& local = yanchy.getScreenInfo().time;
        struct tm t = {};
        t.tm_year = 2000 + local.year - 1900;
        t.tm_mon  = local.month - 1;
        t.tm_mday = local.day;
        t.tm_hour = local.hour;
        t.tm_min  = local.minute;
        t.tm_sec  = 0;
        t.tm_isdst = -1;
        nowUtc = mktime(&t);
    }

    // Calcul de la clé du jour courant pour l'exclure des prévisions 4j
    struct tm tm_now = {};
    localtime_r(&nowUtc, &tm_now);
    int todayKey = tm_now.tm_mon * 32 + tm_now.tm_mday;

    MeteoCacheData cache{};
    cache.fetchedAt = nowUtc;
    cache.currentTemp = -999.0f;
    cache.numHourly = 0;
    cache.numDaily = 0;

    const char* cityName = doc["city"]["name"] | "";
    strncpy(cache.city, cityName, sizeof(cache.city) - 1);
    cache.city[sizeof(cache.city) - 1] = '\0';

    struct DayAcc {
        int yday;
        float tMin, tMax;
        int weatherId;
        char desc[28];
    };
    DayAcc days[8] = {};
    int nDays = 0;
    int hourlyTaken = 0;
    const size_t nList = list.size();

    for (size_t idx = 0; idx < nList; idx++) {
        JsonObject item = list[idx];
        if (item.isNull()) continue;

        long dt = 0;
        JsonVariant vdt = item["dt"];
        if (!vdt.isNull()) {
            if (vdt.is<long>()) dt = vdt.as<long>();
            else if (vdt.is<unsigned long>()) dt = (long)vdt.as<unsigned long>();
            else if (vdt.is<int>()) dt = vdt.as<int>();
            else dt = (long)vdt.as<long long>();
        }
        if (dt == 0) continue;

        time_t t = (time_t)dt;
        struct tm tm_local = {};
        localtime_r(&t, &tm_local);

        float temp = item["main"]["temp"] | -999.0f;
        float tMin = item["main"]["temp_min"] | temp;
        float tMax = item["main"]["temp_max"] | temp;
        int weatherId = item["weather"][0]["id"] | 800;

        if (dt + 5400 < (long)nowUtc) continue;

        // Gestion température actuelle et prévisions horaires (inclut le jour courant)
        if (cache.currentTemp < -900.0f && temp > -900.0f) {
            cache.currentTemp = temp;
            strncpy(cache.currentDesc, weatherLabel(weatherId), sizeof(cache.currentDesc) - 1);
        }
        if (hourlyTaken < 4 && temp > -900.0f) {
            MeteoHourlySlot& s = cache.hourly[hourlyTaken];
            snprintf(s.timeStr, sizeof(s.timeStr), "%02d:%02d", tm_local.tm_hour, tm_local.tm_min);
            s.temp = temp;
            s.weatherId = weatherId;
            strncpy(s.desc, weatherLabel(weatherId), sizeof(s.desc) - 1);
            hourlyTaken++;
        }

        // Gestion prévisions journalières (EXCLUT le jour courant)
        int key = tm_local.tm_mon * 32 + tm_local.tm_mday;
        if (key == todayKey) continue;

        int di = -1;
        for (int i = 0; i < nDays; i++) {
            if (days[i].yday == key) { di = i; break; }
        }
        if (di < 0) {
            if (nDays >= 4) continue; // On limite strictement à 4 jours futurs
            di = nDays++;
            days[di].yday = key;
            days[di].tMin = tMin;
            days[di].tMax = tMax;
            days[di].weatherId = weatherId;
            static const char* wd[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
            snprintf(days[di].desc, sizeof(days[di].desc), "%s %02d",
                     wd[tm_local.tm_wday], tm_local.tm_mday);
            if (tm_local.tm_hour >= 11 && tm_local.tm_hour <= 15) {
                days[di].weatherId = weatherId;
            }
        } else {
            if (tMin < days[di].tMin) days[di].tMin = tMin;
            if (tMax > days[di].tMax) days[di].tMax = tMax;
            if (tm_local.tm_hour >= 11 && tm_local.tm_hour <= 15) {
                days[di].weatherId = weatherId;
            }
        }
    }

    cache.numHourly = hourlyTaken;
    for (int i = 0; i < nDays && cache.numDaily < 4; i++) {
        MeteoDailySlot& d = cache.daily[cache.numDaily];
        strncpy(d.dayName, days[i].desc, sizeof(d.dayName) - 1);
        d.tempMin = days[i].tMin;
        d.tempMax = days[i].tMax;
        d.weatherId = days[i].weatherId;
        strncpy(d.desc, weatherLabel(days[i].weatherId), sizeof(d.desc) - 1);
        cache.numDaily++;
    }

    if (cache.numHourly == 0 && cache.numDaily == 0) {
        strncpy(_errorMsg, "No data", sizeof(_errorMsg) - 1);
        return false;
    }

    if (!MeteoCache::save(cache)) {
        strncpy(_errorMsg, "NVS fail", sizeof(_errorMsg) - 1);
        return false;
    }

    char ts[24];
    MeteoCache::formatTimestamp(cache.fetchedAt, ts, sizeof(ts));
    if (cache.currentTemp > -900.0f) {
        snprintf(_statusMsg, sizeof(_statusMsg), "%.0fC @ %s", cache.currentTemp, ts);
    } else {
        snprintf(_statusMsg, sizeof(_statusMsg), "OK %s", ts);
    }

    ESP_LOGI(TAG, "Saved: %d hourly, %d daily, current=%.1f at %s",
             cache.numHourly, cache.numDaily, cache.currentTemp, ts);
    return true;
#endif
}
