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
    struct Alarm {
        uint8_t hour{};
        uint8_t minute{};
        bool system = false;
    };

    explicit AlarmHandler(SmallRTC *smallRTC, BMA423 *accel, bool *_accelStatus, ArduinoNvs *nvs);

    void handle(ScreenInfo const *screenInfo);
    void setNextAlarm(const DateTime &time);

    // Recharge SLEEP_START / SLEEP_END depuis SettingsHelper (après portail Settings)
    void reloadSystemAlarms();

    // Ajoute une échéance système (utilisée par CronScheduler).
    void addSystemAlarm(uint8_t hour, uint8_t minute);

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

    std::map<uint16_t, Alarm> _alarms;
};


#endif //YANCHY_ALARMHANDLER_H
