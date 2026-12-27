/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#include "CronScheduler.h"
#include "AlarmHandler.h"
#include "defines.h"
#include "esp_attr.h"
#include "Dmesg.h"
#include "log.h"
#include <cstdio>

// RTC memory: kept across Deep Sleep, unlike normal RAM.
// One entry per job to guarantee at most one run per day. The scheduled
// time is part of the guard so that editing a job's hour/minute in the menu
// re-arms it for the same day instead of leaving it skipped until tomorrow.
//
// RTC_NOINIT_ATTR (not RTC_DATA_ATTR): .rtc.data initializers are re-applied
// by the startup code at every boot, which would wipe the guard on every deep
// sleep wake. .rtc_noinit is never re-initialized, so the guard survives.
// A magic sentinel initializes the array on the first boot / after power loss.
struct CronLastRun {
    int dayKey;
    uint8_t hour;
    uint8_t minute;
};
RTC_NOINIT_ATTR static CronLastRun cronLastRun[CRON_MAX_JOBS];
RTC_NOINIT_ATTR static uint32_t cronGuardInit = 0;
static constexpr uint32_t CRON_GUARD_MAGIC = 0x59434821u; // "YCH!"

bool CronScheduler::addDailyJob(const char *name,
                                uint8_t hour,
                                uint8_t minute,
                                uint8_t minBattery,
                                JobCallback callback,
                                bool armAlarm) {
    if (!name || !callback || hour > 23 || minute > 59 ||
        _jobs.size() >= CRON_MAX_JOBS) {
        ESP_LOGW("CronScheduler", "Job registration rejected");
        return false;
    }

    const uint8_t slot = static_cast<uint8_t>(_jobs.size());
    _jobs.push_back({name, hour, minute, minBattery, callback, slot, armAlarm});

    ESP_LOGI("CronScheduler", "Registered daily job '%s' at %02u:%02u (battery >= %u%%)",
             name, hour, minute, minBattery);
    return true;
}

void CronScheduler::registerAlarms(AlarmHandler &alarmHandler) const {
    for (const Job &job : _jobs) {
        if (job.armAlarm) {
            alarmHandler.addSystemAlarm(job.hour, job.minute);
        }
    }
}

bool CronScheduler::runDue(const DateTime &now, uint8_t batteryPercent) {
    bool executed = false;

    // DateTime::year is an offset since 2000 (see DateTime.h).
    // The encoding includes the year to avoid collisions across years.
    const int dayKey = static_cast<int>(now.year) * 512
                     + static_cast<int>(now.month) * 32
                     + static_cast<int>(now.day);

    // Minute-of-day: lets a job fire at its scheduled minute OR be caught up
    // on a later wake the same day (the RTC alarm only wakes us at the exact
    // minute; if that wake is missed the job would otherwise be skipped).
    const int nowMin = static_cast<int>(now.hour) * 60 + now.minute;

    // First boot / power loss: .rtc_noinit is uninitialized. Initialize the
    // guard once via the magic sentinel; on later boots the sentinel persists
    // and the guard keeps its value across deep sleep.
    if (cronGuardInit != CRON_GUARD_MAGIC) {
        cronGuardInit = CRON_GUARD_MAGIC;
        for (int i = 0; i < CRON_MAX_JOBS; i++) {
            cronLastRun[i] = {0, 0, 0};
        }
    }

    for (const Job &job : _jobs) {
        const int jobMin = static_cast<int>(job.hour) * 60 + job.minute;
        if (nowMin < jobMin) {
            continue; // scheduled minute not reached yet today
        }

        // Guard: skip only if this exact job (same day AND same scheduled
        // time) already ran. A changed hour/minute re-arms it for today.
        if (cronLastRun[job.slot].dayKey == dayKey &&
            cronLastRun[job.slot].hour == job.hour &&
            cronLastRun[job.slot].minute == job.minute) {
            continue;
        }

        if (batteryPercent < job.minBattery) {
            ESP_LOGW("CronScheduler",
                     "Job '%s' skipped: battery %u%% (minimum %u%%)",
                     job.name, batteryPercent, job.minBattery);
            continue;
        }

        // Mark the guard BEFORE the call so a job runs at most once per day,
        // even if the callback reboots the watch. A failure is final for the
        // day: the job is not retried later ("tant pis").
        cronLastRun[job.slot].dayKey = dayKey;
        cronLastRun[job.slot].hour = job.hour;
        cronLastRun[job.slot].minute = job.minute;

        ESP_LOGI("CronScheduler", "Executing job '%s'", job.name);
        const bool ok = job.callback();
        ESP_LOGI("CronScheduler", "Job '%s': %s", job.name, ok ? "OK" : "FAIL");
        // Trace the job (auto-fetch = the "meteo" job) in the RTC ring buffer.
        char dmesgMsg[24];
        snprintf(dmesgMsg, sizeof(dmesgMsg), "cron:%s %s", job.name, ok ? "OK" : "FAIL");
        Dmesg::push(dmesgMsg);
        executed = true;
    }

    return executed;
}
