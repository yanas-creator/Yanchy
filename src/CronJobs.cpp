/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#include "CronJobs.h"
#include "CronScheduler.h"
#include "defines.h"
#include "MenuOptions/UpdateMeteoOption.h"

void configureCronJobs(CronScheduler &scheduler) {
#if CRON_METEO_ENABLED
    scheduler.addDailyJob(
        "meteo",
        CRON_METEO_HOUR,
        CRON_METEO_MINUTE,
        CRON_METEO_MIN_BATTERY,
        []() { return UpdateMeteoOption::autoFetch(); }
    );
#endif

    // Ajouter ici les futures tâches planifiées :
    // #define CRON_NTP_ENABLED ...
    // scheduler.addDailyJob("ntp", ..., []() { return ...; });
}
