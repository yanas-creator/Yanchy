/*
This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>
*/
#ifndef YANCHY_METEOCACHE_H
#define YANCHY_METEOCACHE_H

#include <Arduino.h>
#include <ArduinoNvs.h>
#include <cstdio>
#include <vector>
#include <cstring>
#include <ctime>

// Shared weather cache (offline View + OpenWeatherMap Fetch).
// Invalid temperature sentinel: INVALID_TEMP (isnan broken with -ffast-math on ESP32).

struct MeteoHourlySlot {
    char timeStr[6];
    float temp;
    char desc[28];
    int weatherId;
};

struct MeteoDailySlot {
    char dayName[8];
    float tempMin;
    float tempMax;
    char desc[28];
    int weatherId;
};

struct MeteoCacheData {
    uint32_t magic;          // 0x4D45544F "METO"
    uint32_t version;        // 2
    time_t   fetchedAt;      // UTC epoch of the fetch
    float    currentTemp;
    char     currentDesc[28];
    char     city[24];       // city.name OpenWeatherMap
    int      numHourly;
    int      numDaily;
    MeteoHourlySlot hourly[4];
    MeteoDailySlot  daily[4];
};

class MeteoCache {
public:
    static constexpr uint32_t MAGIC = 0x4D45544Fu; // METO
    static constexpr uint32_t VERSION = 2;
    static constexpr const char* NVS_KEY = "meteo";
    // Sentinel for an invalid/unknown temperature (single source of truth).
    static constexpr float INVALID_TEMP = -900.0f;

    static void setNvs(ArduinoNvs* nvs) { s_nvs = nvs; }

    static bool load(MeteoCacheData& out) {
        out = {};
        if (!s_nvs) return false;
        std::vector<uint8_t> blob = s_nvs->getBlob(NVS_KEY);
        if (blob.size() != sizeof(MeteoCacheData)) {
            // Wrong-sized blob: stale or corrupt entry, drop it so NVS stays clean.
            s_nvs->erase(NVS_KEY);
            return false;
        }
        memcpy(&out, blob.data(), sizeof(MeteoCacheData));
        if (out.magic != MAGIC || out.version != VERSION) {
            out = {};
            s_nvs->erase(NVS_KEY);
            return false;
        }
        if (out.numHourly < 0 || out.numHourly > 4) out.numHourly = 0;
        if (out.numDaily < 0 || out.numDaily > 4) out.numDaily = 0;
        return out.numHourly > 0 || out.numDaily > 0 || out.currentTemp > INVALID_TEMP;
    }

    static bool save(const MeteoCacheData& data) {
        if (!s_nvs) return false;
        MeteoCacheData copy = data;
        copy.magic = MAGIC;
        copy.version = VERSION;
        // ArduinoNvs::setBlob takes a non-const uint8_t*
        return s_nvs->setBlob(NVS_KEY, reinterpret_cast<uint8_t*>(&copy), sizeof(copy));
    }

    static bool hasData() {
        // Cheap existence check: only the blob size, no deserialization.
        return s_nvs && s_nvs->getBlobSize(NVS_KEY) == sizeof(MeteoCacheData);
    }

    // Local "DD/MM HH:MM" format for display
    static void formatTimestamp(time_t fetchedAt, char* buf, size_t buflen) {
        if (!buf || buflen < 12) return;
        if (fetchedAt < 1000000000L) {
            snprintf(buf, buflen, "--/-- --:--");
            return;
        }
        struct tm tm_local = {};
        localtime_r(&fetchedAt, &tm_local);
        snprintf(buf, buflen, "%02d/%02d %02d:%02d",
                 (int)tm_local.tm_mday, (int)tm_local.tm_mon + 1,
                 (int)tm_local.tm_hour, (int)tm_local.tm_min);
    }

private:
    static ArduinoNvs* s_nvs;
};

#endif
