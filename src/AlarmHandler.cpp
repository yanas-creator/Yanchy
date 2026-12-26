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
#include "AlarmHandler.h"
#if PRIVATE == 1
#include "Private/AlarmHandlerPrivate.h"
#endif
#include <stdexcept>
#include "MedicConfig.h"
#include "MenuOptions/MeteoAutoConfig.h"
#include "features.h"
#include "defines_private.h"
#include "defines.h"
#include "SettingsHelper.h"
#include "log.h"

AlarmHandler::AlarmHandler(SmallRTC *smallRTC, BMA423 *accel, bool *accelStatus, ArduinoNvs *nvs) :
    _smallRTC(smallRTC), _accel(accel), _accelStatus(accelStatus), _nvs(nvs)
{
    // System alarms will be loaded on the first handle() / setNextAlarm()
    // once SettingsHelper::setNvs() has been called (after _nvs.begin()).
    reloadSystemAlarms();
}

void AlarmHandler::reloadSystemAlarms() {
    // Remove old system alarms (sleep start / end times)
    for (auto it = _alarms.begin(); it != _alarms.end(); ) {
        if (it->second.system) {
            it = _alarms.erase(it);
        } else {
            ++it;
        }
    }
    const int sleepStart = SettingsHelper::getSleepStart();
    const int sleepEnd   = SettingsHelper::getSleepEnd();
    _alarms[alarmTimeToIndex(static_cast<uint8_t>(sleepStart))] =
        {static_cast<uint8_t>(sleepStart), 0, true};
    _alarms[alarmTimeToIndex(static_cast<uint8_t>(sleepEnd))] =
        {static_cast<uint8_t>(sleepEnd), 0, true};
    ESP_LOGI("AlarmHandler", "System alarms: sleep %d:00 → %d:00", sleepStart, sleepEnd);
}

void AlarmHandler::addSystemAlarm(uint8_t hour, uint8_t minute) {
    if (hour > 23 || minute > 59) {
        ESP_LOGW("AlarmHandler", "Invalid system alarm: %02u:%02u", hour, minute);
        return;
    }

    _alarms[alarmTimeToIndex(hour, minute)] = {hour, minute, true};
    ESP_LOGI("AlarmHandler", "Registered system alarm: %02u:%02u", hour, minute);
}

void AlarmHandler::handle(ScreenInfo *screenInfo) {
#if PRIVATE == 1
    AlarmHandlerPrivate privateHandler(_smallRTC, _accel);
    privateHandler.handle(screenInfo);
#endif

    // Load order matters on a same-time collision: medication first, then the
    // classic alarm, so the classic alarm overwrites the medication slot and wins.
    loadMedicAlarms();
    loadUserAlarm();

    uint16_t currentIndex = alarmTimeToIndex(screenInfo->time.hour, screenInfo->time.minute);
    try {
        const Alarm &alarm = _alarms.at(currentIndex);

        if (!alarm.system) {
            digitalWrite(VIB_MOTOR_PIN, HIGH);
            gpio_hold_en((gpio_num_t)VIB_MOTOR_PIN);
            screenInfo->alarmRinging = true; // alarm window overlay (Screen::update)
            // 0 = classic bell; 1/2/3 = medication reminder M/N/E (pill overlay).
            screenInfo->alarmMedicSlot = alarm.medicSlot;
        }
    } catch (std::out_of_range&) {}

    if (screenInfo->humanInSleep && *_accelStatus) {
        _accel->disableAccel();
        *_accelStatus = false;
    } else if (!screenInfo->humanInSleep && !*_accelStatus) {
        _accel->enableAccel();
        *_accelStatus = true;
    }
}

AlarmHandler::Alarm AlarmHandler::getNextAlarm(const uint16_t &currentIndex) {
    for (std::pair<uint16_t, Alarm> alarm : _alarms) {
        if (alarm.first > currentIndex) {
            return alarm.second;
        }
    }

    return _alarms.begin()->second;
}

uint16_t AlarmHandler::alarmTimeToIndex(uint8_t hour, uint8_t minute) {
    return minute + hour*100;
}

void AlarmHandler::setNextAlarm(const DateTime &screenTime) {
    _smallRTC->clearAlarm();

    // Same precedence as handle(): medication loaded first so a classic alarm at
    // the same time overwrites it and wins.
    loadMedicAlarms();
    loadUserAlarm();
    loadMeteoAutoAlarm();

    tmElements_t rtcTm;
    _smallRTC->read(rtcTm);

    // Explicit copy: DateTime and tmElements_t share the same layout
    // (7 × uint8_t: s, m, h, wday, day, month, year) but we don't rely on it.
    DateTime utcTime;
    utcTime.second      = rtcTm.Second;
    utcTime.minute      = rtcTm.Minute;
    utcTime.hour        = rtcTm.Hour;
    utcTime.dayOfTheWeek = rtcTm.Wday;
    utcTime.day         = rtcTm.Day;
    utcTime.month       = rtcTm.Month;
    utcTime.year        = rtcTm.Year;

    uint16_t currentIndex = alarmTimeToIndex(screenTime.hour, screenTime.minute);
    Alarm nextAlarm = getNextAlarm(currentIndex);

    DateTime timeDiff = screenTime - utcTime;
    DateTime alarmTimeTmp = {
        .minute = nextAlarm.minute,
        .hour = nextAlarm.hour,
    };
    DateTime alarmTime = alarmTimeTmp - timeDiff;
   
    ESP_LOGI("AlarmHandler","Wake up: %d:%d, current index: %d, (%d) %02d/%02d/%04d, localhour: %02d:%02d, utchour: %02d:%02d, time diff: %02d:%02d, alarm time: %02d:%02d",
        nextAlarm.hour, nextAlarm.minute,
        currentIndex,
        screenTime.dayOfTheWeek,screenTime.day, screenTime.month, 2000+screenTime.year,
        screenTime.hour, screenTime.minute,
        utcTime.hour, utcTime.minute,
        timeDiff.hour, timeDiff.minute,
        alarmTime.hour, alarmTime.minute
    );

    _smallRTC->atTimeWake(alarmTime.hour, alarmTime.minute, true);
}

void AlarmHandler::loadMeteoAutoAlarm() {
#if YANCHY_FEATURE_CRON_WEATHER && YANCHY_FEATURE_WEATHER
    // Read NVS fresh on every deep sleep: the fetch time edited in the menu
    // (MeteoAutoOption) must arm the alarm immediately, not at the next boot.
    MeteoAutoConfig cfg;
    loadMeteoAuto(_nvs, cfg);
    if (cfg.enabled) {
        addSystemAlarm(cfg.hour, cfg.minute);
    }
#endif
}

void AlarmHandler::loadUserAlarm() {
    if (_userAlarmLoaded) return;

    std::vector<uint8_t> alarmTime = _nvs->getBlob("alarm");
    // Need at least 2 bytes (hour, minute); guard against a truncated blob.
    // Also reject out-of-range values: hour*100+minute must stay a unique,
    // valid time index (hour <= 23, minute <= 59).
    if (alarmTime.size() >= 2 && alarmTime[0] <= 23 && alarmTime[1] <= 59) {
        _alarms[alarmTimeToIndex(alarmTime[0], alarmTime[1])] = {alarmTime[0], alarmTime[1], false, MEDIC_NONE};
        _userAlarmLoaded = true;
    }
}

void AlarmHandler::loadMedicAlarms() {
    if (_medicAlarmsLoaded) return;

    // NVS "medicSlots" blob: per slot [enabled, hour, minute]. Only the enabled
    // slots are registered as alarms, at their configured time.
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);
    for (uint8_t i = 0; i < MEDIC_SLOT_COUNT; ++i) {
        if (slots[i].enabled) {
            _alarms[alarmTimeToIndex(slots[i].hour, slots[i].minute)] =
                {slots[i].hour, slots[i].minute, false, static_cast<uint8_t>(MEDIC_MORNING + i)};
            ESP_LOGI("AlarmHandler", "Medication alarm: slot %u at %02u:%02u",
                     MEDIC_MORNING + i, slots[i].hour, slots[i].minute);
        }
    }
    _medicAlarmsLoaded = true;
}
