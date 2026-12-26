/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#include "CronJobs.h"
#include "CronScheduler.h"
#include "ArduinoNvs.h"
#include "defines.h"
#include "features.h"
#if YANCHY_FEATURE_WEATHER
#include "MenuOptions/UpdateMeteoOption.h"
#include "MenuOptions/MeteoAutoConfig.h"
#endif

void configureCronJobs(CronScheduler &scheduler, ArduinoNvs *nvs) {
#if YANCHY_FEATURE_CRONJOBS && YANCHY_FEATURE_CRON_WEATHER && YANCHY_FEATURE_WEATHER
    // The meteo job depends on UpdateMeteoOption: skip it when the weather
    // feature is compiled out (YANCHY_FEATURE_WEATHER=0). YANCHY_FEATURE_CRON_WEATHER
    // disables just this daily fetch while keeping the rest of the scheduler.
    // On/off and the fetch time are user-configurable at runtime (MeteoAutoOption,
    // NVS "meteoAuto"); a fresh NVS defaults to 07:00 enabled.
    MeteoAutoConfig cfg;
    loadMeteoAuto(nvs, cfg);
    if (cfg.enabled) {
        scheduler.addDailyJob(
            "meteo",
            cfg.hour,
            cfg.minute,
            CRON_METEO_MIN_BATTERY,
            [nvs]() {
                // Re-check the toggle at run time: it may have been disabled
                // after this boot registered the job.
                MeteoAutoConfig cfg;
                loadMeteoAuto(nvs, cfg);
                return cfg.enabled && UpdateMeteoOption::autoFetch();
            },
            false); // alarm armed from NVS on every sleep (AlarmHandler::loadMeteoAutoAlarm),
                    // so a menu time edit takes effect immediately
    }
#endif

    // Add future scheduled tasks here:
    // #define CRON_NTP_ENABLED ...
    // scheduler.addDailyJob("ntp", ..., []() { return ...; });
}