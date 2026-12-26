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
#ifndef YANCHY_ALARMHANDLER_H
#define YANCHY_ALARMHANDLER_H

#include <map>
#include "SmallRTC.h"
#include "Watchy/bma.h"
#include "ScreenInfo.h"
#include "ArduinoNvs.h"

class AlarmHandler {
public:
    // Medication reminder slots (RemindMedic). Times are user-configurable per
    // slot (M/N/E) via the RemindMedic menu option; stored in NVS "medicSlots".
    enum MedicSlot : uint8_t { MEDIC_NONE = 0, MEDIC_MORNING = 1, MEDIC_NOON = 2, MEDIC_EVENING = 3 };

    struct Alarm {
        uint8_t hour{};
        uint8_t minute{};
        bool system = false;
        uint8_t medicSlot = MEDIC_NONE; // 0 = not a medication reminder; 1/2/3 = M/N/E
    };

    explicit AlarmHandler(SmallRTC *smallRTC, BMA423 *accel, bool *_accelStatus, ArduinoNvs *nvs);

    void handle(ScreenInfo *screenInfo);
    void setNextAlarm(const DateTime &time);

    // Reload SLEEP_START / SLEEP_END from SettingsHelper (after the Settings portal)
    void reloadSystemAlarms();

    // Add a system deadline (used by CronScheduler).
    void addSystemAlarm(uint8_t hour, uint8_t minute);

    // Load the enabled medication reminders (NVS "medicSlots" blob) into _alarms.
    void loadMedicAlarms();

    // Arm the daily weather auto-fetch alarm from NVS "meteoAuto" (enabled +
    // hour/minute). Called from setNextAlarm() on every deep sleep so a time
    // edited in the menu takes effect immediately, like the medic alarms.
    void loadMeteoAutoAlarm();

private:
    static uint16_t alarmTimeToIndex(uint8_t hour, uint8_t minute = 0);

    Alarm getNextAlarm(const uint16_t &currentIndex);
    void loadUserAlarm();

private:
    SmallRTC *_smallRTC;
    BMA423 *_accel;
    bool *_accelStatus;
    ArduinoNvs *_nvs;
    bool _userAlarmLoaded = false;
    bool _medicAlarmsLoaded = false;

    std::map<uint16_t, Alarm> _alarms;
};


#endif //YANCHY_ALARMHANDLER_H
