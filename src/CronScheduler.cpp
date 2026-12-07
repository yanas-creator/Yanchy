/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#include "CronScheduler.h"
#include "AlarmHandler.h"
#include "defines.h"
#include "esp_attr.h"
#include "log.h"

// RTC memory: conservée pendant le Deep Sleep, contrairement à la RAM normale.
// Une entrée par job pour garantir au maximum une exécution par jour.
RTC_DATA_ATTR static int cronLastRunDay[CRON_MAX_JOBS] = {};

bool CronScheduler::addDailyJob(const char *name,
                                uint8_t hour,
                                uint8_t minute,
                                uint8_t minBattery,
                                JobCallback callback) {
    if (!name || !callback || hour > 23 || minute > 59 ||
        _jobs.size() >= CRON_MAX_JOBS) {
        ESP_LOGW("CronScheduler", "Job registration rejected");
        return false;
    }

    const uint8_t slot = static_cast<uint8_t>(_jobs.size());
    _jobs.push_back({name, hour, minute, minBattery, callback, slot});

    ESP_LOGI("CronScheduler", "Registered daily job '%s' at %02u:%02u (battery >= %u%%)",
             name, hour, minute, minBattery);
    return true;
}

void CronScheduler::registerAlarms(AlarmHandler &alarmHandler) const {
    for (const Job &job : _jobs) {
        alarmHandler.addSystemAlarm(job.hour, job.minute);
    }
}

bool CronScheduler::runDue(const DateTime &now, uint8_t batteryPercent) {
    bool executed = false;

    // DateTime::year est un offset depuis 2000 (voir DateTime.h).
    // L'encodage inclut l'année pour éviter les collisions entre années.
    const int dayKey = static_cast<int>(now.year) * 512
                     + static_cast<int>(now.month) * 32
                     + static_cast<int>(now.day);

    for (const Job &job : _jobs) {
        if (now.hour != job.hour || now.minute != job.minute)
            continue;

        if (cronLastRunDay[job.slot] == dayKey) {
            ESP_LOGD("CronScheduler", "Job '%s' already executed today", job.name);
            continue;
        }

        if (batteryPercent < job.minBattery) {
            ESP_LOGW("CronScheduler",
                     "Job '%s' skipped: battery %u%% (minimum %u%%)",
                     job.name, batteryPercent, job.minBattery);
            continue;
        }

        // Marquer avant l'appel : évite une double exécution si la tâche
        // provoque un redémarrage ou si le réveil est répété à la même minute.
        cronLastRunDay[job.slot] = dayKey;

        ESP_LOGI("CronScheduler", "Executing job '%s'", job.name);
        const bool ok = job.callback();
        ESP_LOGI("CronScheduler", "Job '%s': %s", job.name, ok ? "OK" : "FAIL");
        executed = true;
    }

    return executed;
}
