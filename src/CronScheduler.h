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
 * Petit ordonnanceur quotidien inspiré de crontab.
 *
 * Une tâche est déclarée avec une heure/minute, une batterie minimale
 * (0 = aucune condition) et une fonction à exécuter.
 * L'ordonnanceur enregistre aussi l'heure dans AlarmHandler pour réveiller
 * la montre depuis son Deep Sleep.
 */
class CronScheduler {
public:
    using JobCallback = std::function<bool()>;

    bool addDailyJob(const char *name,
                     uint8_t hour,
                     uint8_t minute,
                     uint8_t minBattery,
                     JobCallback callback);

    void registerAlarms(AlarmHandler &alarmHandler) const;

    // Retourne true si au moins une tâche a été exécutée.
    bool runDue(const DateTime &now, uint8_t batteryPercent);

private:
    struct Job {
        const char *name;
        uint8_t hour;
        uint8_t minute;
        uint8_t minBattery;
        JobCallback callback;
        uint8_t slot;
    };

    std::vector<Job> _jobs;
};

#endif // YANCHY_CRONSCHEDULER_H
