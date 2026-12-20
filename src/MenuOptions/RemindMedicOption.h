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
// Edit flow mirrors AlarmSetOption: a flat cursor over fifteen fields — for each
// slot M/N/E the four time steps (hour coarse/fine, minute coarse/fine) plus the
// ON/OFF toggle. The first SELECT enters edit mode, further SELECT cycles the
// cursor, NEXT/PREV adjust the current field (coarse = +/-10, fine = +/-1, ON/OFF
// toggles), BACK exits. The cursor lives in RTC memory so it survives deep sleep
// between presses.
//
// Disabled slots hide their time and expose only the ON/OFF toggle: the cursor
// skips the four time fields of an OFF slot (Option A), so a slot must be turned
// ON before its time can be edited. Toggling a slot ON jumps the cursor to its
// hour field; toggling it OFF keeps the cursor on the ON/OFF field.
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
    // Field layout within a slot: hour coarse, hour fine, minute coarse, minute
    // fine, then the ON/OFF toggle. Five fields per slot.
    static constexpr uint8_t FIELDS_PER_SLOT = 5;

    // True when the field at `pos` is editable: the ON/OFF toggle (field 4) always,
    // the four time fields only when the slot is enabled (Option A).
    static bool isFieldEditable(uint8_t pos, const MedicSlotConfig slots[MEDIC_SLOT_COUNT]);

    // First editable field position scanning from 0 (where edit mode starts).
    static uint8_t firstEditablePos(const MedicSlotConfig slots[MEDIC_SLOT_COUNT]);

    // Next editable field position after `pos`, wrapping around 0..14 and skipping
    // the time fields of disabled slots.
    static uint8_t nextEditablePos(uint8_t pos, const MedicSlotConfig slots[MEDIC_SLOT_COUNT]);

    ArduinoNvs *_nvs;

    // Field cursor (0 .. 3*FIELDS_PER_SLOT-1): slot = _pos / FIELDS_PER_SLOT,
    // field = _pos % FIELDS_PER_SLOT with 0 = hour coarse, 1 = hour fine,
    // 2 = minute coarse, 3 = minute fine, 4 = ON/OFF. Kept in RTC memory (like
    // the menu page stack) so it survives deep sleep between button presses.
    RTC_DATA_ATTR static uint8_t _pos;
};

#endif //YANCHY_REMINDMEDICOPTION_H