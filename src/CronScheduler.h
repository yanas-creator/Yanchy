/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#ifndef YANCHY_CRONSCHEDULER_H
#define YANCHY_CRONSCHEDULER_H

#include <Arduino.h>
#include <functional>
#include <vector>
#include "DateTime.h"

class AlarmHandler;

/*
 * Small daily scheduler inspired by crontab.
 *
 * A task is declared with an hour/minute, a minimum battery level
 * (0 = no condition) and a function to run.
 * The scheduler also registers the time in AlarmHandler so the watch
 * wakes up from Deep Sleep.
 */
class CronScheduler {
public:
    using JobCallback = std::function<bool()>;

    // `armAlarm` false when the wake-up alarm is armed elsewhere from NVS
    // (meteo auto-fetch: the time is user-editable, AlarmHandler re-reads it
    // on every deep sleep).
    bool addDailyJob(const char *name,
                     uint8_t hour,
                     uint8_t minute,
                     uint8_t minBattery,
                     JobCallback callback,
                     bool armAlarm = true);

    void registerAlarms(AlarmHandler &alarmHandler) const;

    // Returns true if at least one task was executed.
    bool runDue(const DateTime &now, uint8_t batteryPercent);

private:
    struct Job {
        const char *name;
        uint8_t hour;
        uint8_t minute;
        uint8_t minBattery;
        JobCallback callback;
        uint8_t slot;
        bool armAlarm;
    };

    std::vector<Job> _jobs;
};

#endif // YANCHY_CRONSCHEDULER_H
