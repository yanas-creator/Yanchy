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

#include "AlarmSetOption.h"

enum AlarmSetOption::STEPS AlarmSetOption::_currentStep = AlarmSetOption::HOURS_FIRST;

AlarmSetOption::AlarmSetOption(AlarmHandler *alarmHandler, ArduinoNvs *nvs) : _alarmHandler(alarmHandler), _nvs(nvs),
    _alarm({0, 0}) {
}

std::string AlarmSetOption::getTitle() {
    return ">Set alarm";
}

std::string AlarmSetOption::getDescription(const StackPage &stackPage) {
    if (stackPage.selected) {
        loadAlarm();
        return formatAlarm();
    } else {
        return "Set alarm";
    }
}

// Digit-by-digit stepping for the four steps. The cursor already sits on one
// digit (formatAlarm), so each step cycles that digit within its valid range:
// hour tens 0-2, hour ones 0-9 (capped to 0-3 when the tens is 2, since 24-29h
// are invalid), minute tens 0-5, minute ones 0-9. The value is rebuilt from the
// digits; the clamp is only a safety net for moving the hour tens to 2 while the
// ones is >3. `dir` is +1 (NEXT) or -1 (PREV).
void AlarmSetOption::adjustStep(int dir) {
    uint8_t hourTens = _alarm.hour / 10;
    uint8_t hourOnes = _alarm.hour % 10;
    uint8_t minTens = _alarm.minute / 10;
    uint8_t minOnes = _alarm.minute % 10;

    uint8_t *digit;
    uint8_t range;
    switch (_currentStep) {
        case HOURS_FIRST:
            digit = &hourTens;
            range = 3; // 0-2
            break;
        case HOURS_SECOND:
            digit = &hourOnes;
            range = (hourTens == 2) ? 4 : 10; // 0-3 when tens is 2, else 0-9
            break;
        case MINUTES_FIRST:
            digit = &minTens;
            range = 6; // 0-5
            break;
        default: // MINUTES_SECOND
            digit = &minOnes;
            range = 10; // 0-9
            break;
    }

    *digit = static_cast<uint8_t>((dir > 0) ? (*digit + 1) % range
                                            : (*digit + range - 1) % range);

    _alarm.hour = static_cast<uint8_t>(hourTens * 10 + hourOnes);
    _alarm.minute = static_cast<uint8_t>(minTens * 10 + minOnes);
    if (_alarm.hour > 23) {
        _alarm.hour = 23;
    }
    if (_alarm.minute > 59) {
        _alarm.minute = 59;
    }
}

void AlarmSetOption::onNextButtonPressed() {
    loadAlarm();
    adjustStep(+1);
    saveAlarm();
}

void AlarmSetOption::onPrevButtonPressed() {
    loadAlarm();
    adjustStep(-1);
    saveAlarm();
}
/*
bool AlarmSetOption::onSelectButtonPressed(const StackPage &stackPage) {
    loadAlarm();

    if (!stackPage.selected) {
        _currentStep = HOURS_FIRST;
        return true;
    } else {
        _currentStep = static_cast<STEPS>((_currentStep + 1) % 4);
        return false;
    }
}
*/

bool AlarmSetOption::onSelectButtonPressed(const StackPage &stackPage) {
    loadAlarm();

    if (!stackPage.selected) {
        _currentStep = HOURS_FIRST;
        return true;
    } else {
        // Loop through the 4 steps continuously without ever leaving selection mode on its own
        _currentStep = static_cast<STEPS>((_currentStep + 1) % 4);
        return true; // Stay in edit mode to set the alarm
    }
}

void AlarmSetOption::onBackButtonPressed() {
}

std::string AlarmSetOption::formatAlarm() const {
    std::string result;

    if (_alarm.hour < 10)
        result += "0";

    result += std::to_string(_alarm.hour);

    result += ":";

    if (_alarm.minute < 10)
        result += "0";

    result += std::to_string(_alarm.minute);

    uint8_t insertPosition = _currentStep == HOURS_FIRST ? 0 :
                                _currentStep == HOURS_SECOND ? 1 :
                                    _currentStep == MINUTES_FIRST ? 3 :
                                        _currentStep == MINUTES_SECOND ? 4 : 0;

    result.insert(insertPosition, ">");

    return result;
}

void AlarmSetOption::loadAlarm() {
    std::vector<uint8_t> alarmTime = _nvs->getBlob("alarm");
    if (!alarmTime.empty()) {
        _alarm.hour = alarmTime[0];
        _alarm.minute = alarmTime[1];
    }
}

void AlarmSetOption::saveAlarm() {
    union {
        AlarmSettings alarm;
        uint8_t alarmArray[2];
    } alarmUnion = {
        .alarm = _alarm
    };

    _nvs->setBlob("alarm", alarmUnion.alarmArray, sizeof(uint8_t)*2);
}
