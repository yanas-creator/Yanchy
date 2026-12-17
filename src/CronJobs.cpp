/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#include "CronJobs.h"
#include "CronScheduler.h"
#include "defines.h"
#include "features.h"
#if YANCHY_FEATURE_WEATHER
#include "MenuOptions/UpdateMeteoOption.h"
#endif

void configureCronJobs(CronScheduler &scheduler) {
#if YANCHY_FEATURE_CRONJOBS && YANCHY_FEATURE_CRON_WEATHER && YANCHY_FEATURE_WEATHER
    // The meteo job depends on UpdateMeteoOption: skip it when the weather
    // feature is compiled out (YANCHY_FEATURE_WEATHER=0). YANCHY_FEATURE_CRON_WEATHER
    // disables just this daily fetch while keeping the rest of the scheduler.
    scheduler.addDailyJob(
        "meteo",
        CRON_METEO_HOUR,
        CRON_METEO_MINUTE,
        CRON_METEO_MIN_BATTERY,
        []() { return UpdateMeteoOption::autoFetch(); }
    );
#endif

    // Add future scheduled tasks here:
    // #define CRON_NTP_ENABLED ...
    // scheduler.addDailyJob("ntp", ..., []() { return ...; });
}
