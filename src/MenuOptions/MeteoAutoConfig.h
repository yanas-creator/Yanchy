/*
This file is part of Yanchy.
Copyright 2026, Yanas [sebastien.motala@gmail.com]
*/
#ifndef YANCHY_METEOAUTOCONFIG_H
#define YANCHY_METEOAUTOCONFIG_H

#include <ArduinoNvs.h>
#include <cstdint>
#include <vector>

// Daily automatic weather fetch (MeteoAutoOption). One on/off flag plus the
// fetch time (hour:minute). Stored as the NVS blob "meteoAuto":
// [enabled, hour, minute]. Read by CronJobs::configureCronJobs() to register
// the daily job at the user-configured time.
struct MeteoAutoConfig {
    bool enabled = true; // default on: keeps the former always-on behaviour
    uint8_t hour = 7;    // default 07:00 (former CRON_METEO_HOUR/MINUTE)
    uint8_t minute = 0;
};

inline constexpr uint8_t METEO_AUTO_BLOB_BYTES = 3;
inline constexpr const char *METEO_AUTO_NVS_KEY = "meteoAuto";

// Load the config. Missing blob (fresh NVS) keeps the struct defaults.
inline void loadMeteoAuto(ArduinoNvs *nvs, MeteoAutoConfig &cfg) {
    std::vector<uint8_t> blob = nvs->getBlob(METEO_AUTO_NVS_KEY);
    if (blob.size() == METEO_AUTO_BLOB_BYTES) {
        cfg.enabled = blob[0] != 0;
        // Clamp to valid ranges: a corrupt/future blob must not kill the cron
        // registration or render an impossible time (e.g. 25:99).
        cfg.hour = blob[1] > 23 ? 23 : blob[1];
        cfg.minute = blob[2] > 59 ? 59 : blob[2];
    }
}

// Persist the config to NVS.
inline void saveMeteoAuto(ArduinoNvs *nvs, const MeteoAutoConfig &cfg) {
    // setBlob() takes a non-const buffer (ArduinoNvs API).
    uint8_t blob[METEO_AUTO_BLOB_BYTES] = {
        static_cast<uint8_t>(cfg.enabled ? 1 : 0), cfg.hour, cfg.minute};
    nvs->setBlob(METEO_AUTO_NVS_KEY, blob, METEO_AUTO_BLOB_BYTES);
}

#endif // YANCHY_METEOAUTOCONFIG_H