/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#ifndef YANCHY_CRONJOBS_H
#define YANCHY_CRONJOBS_H

class CronScheduler;
class ArduinoNvs;

// Declare the application tasks configured in defines.h here. The meteo job
// reads its on/off flag and time from NVS (see MeteoAutoConfig.h).
void configureCronJobs(CronScheduler &scheduler, ArduinoNvs *nvs);

#endif // YANCHY_CRONJOBS_H