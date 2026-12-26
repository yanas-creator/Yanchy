/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If not, see <http://www.gnu.org/licenses/>.

*/

#ifndef YANCHY_DEFINES_H
#define YANCHY_DEFINES_H

// Pins
#define RIGHT_BTN_PIN 4
#define LEFT_BTN_PIN 26
#define SELECT_BTN_PIN 35
#define BACK_BTN_PIN 25
#define DISPLAY_CS 5
#define DISPLAY_RES 9
#define DISPLAY_DC 10
#define DISPLAY_BUSY 19
#define ACC_INT_1_PIN 14
#define VIB_MOTOR_PIN 13
#define RTC_INT_PIN 27
#define BATT_ADC_PIN 34

// HW info
#define WIFI_HOSTNAME "Yanchy"


// Pin masks
#define RIGHT_BTN_MASK (1ULL << RIGHT_BTN_PIN)
#define LEFT_BTN_MASK  (1ULL << LEFT_BTN_PIN)
#define SELECT_BTN_MASK (1ULL << SELECT_BTN_PIN)
#define BACK_BTN_MASK  (1ULL << BACK_BTN_PIN)
#define ACC_INT_MASK   (1ULL << ACC_INT_1_PIN)

// =====================================================
// CRON JOBS — daily scheduling (local time)
// Deliberately simple syntax: enable flag + hour/minute.
// Tasks run at the corresponding RTC wake-up.
// =====================================================

#define CRON_MAX_JOBS 8

// Weather update schedule. On/off and hour/minute are user-configurable at
// runtime (Weather menu > AutoFetch, NVS "meteoAuto", defaults 07:00 on).
// YANCHY_FEATURE_CRONJOBS is the compile-time master switch for the job.
#define CRON_METEO_MIN_BATTERY   10   // minimum % required to allow WiFi

#endif //YANCHY_DEFINES_H
