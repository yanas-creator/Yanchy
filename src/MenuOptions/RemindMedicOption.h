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

#ifndef YANCHY_REMINDMEDICOPTION_H
#define YANCHY_REMINDMEDICOPTION_H

#include "AbstractOption.h"
#include "ArduinoNvs.h"
#include "MedicConfig.h"

// Medication reminder (RemindMedic). Three slots (Morning / Noon / Evening),
// each with an on/off flag and a user-set wake time (hour:minute). Stored as the
// NVS blob "medicSlots" (see MedicConfig.h) and read by
// AlarmHandler::loadMedicAlarms() to register the wake-up alarms.
//
// Edit flow (flat digit editor, mirrors AlarmSetOption and fits the menu button
// model where BACK always leaves edit mode). Per slot the fields are, in order:
// hour tens, hour ones, minute tens, minute ones, ON/OFF — five fields x three
// slots = fifteen. The first SELECT enters edit mode, further SELECT cycles the
// field cursor, NEXT/PREV adjust the current digit (hour/minute) or toggle
// ON/OFF, BACK exits. The cursor lives in RTC memory so it survives deep sleep
// between presses.
class RemindMedicOption : public AbstractOption {
public:
    explicit RemindMedicOption(ArduinoNvs *nvs);

    std::string getTitle() override;

    std::string getDescription(const StackPage &stackPage) override;

    // Optional second description line: the full configured times of the three
    // slots, shown in the menu box under the main description.
    std::string getDescriptionLine2(const StackPage &stackPage) override;

    void onNextButtonPressed() override;

    void onPrevButtonPressed() override;

    bool onSelectButtonPressed(const StackPage &stackPage) override;

    void onBackButtonPressed() override;

private:
    // Number of editable fields per slot (hour tens/ones, minute tens/ones, on/off).
    static constexpr uint8_t FIELDS_PER_SLOT = 5;

    ArduinoNvs *_nvs;

    // Field cursor (0 .. 3*FIELDS_PER_SLOT-1): slot = _pos / FIELDS_PER_SLOT,
    // field = _pos % FIELDS_PER_SLOT with 0 = hour tens, 1 = hour ones,
    // 2 = minute tens, 3 = minute ones, 4 = ON/OFF. Kept in RTC memory (like the
    // menu page stack) so it survives deep sleep between button presses.
    RTC_DATA_ATTR static uint8_t _pos;
};

#endif //YANCHY_REMINDMEDICOPTION_H