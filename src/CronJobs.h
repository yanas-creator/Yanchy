/*
 * This file is part of Yanchy.
 * Copyright 2026, Yanas
 * Distributed under the GNU General Public License v3 or later.
 */
#ifndef YANCHY_CRONJOBS_H
#define YANCHY_CRONJOBS_H

class CronScheduler;

// Declare the application tasks configured in defines.h here.
void configureCronJobs(CronScheduler &scheduler);

#endif // YANCHY_CRONJOBS_H
