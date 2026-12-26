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

#include "RemindMedicOption.h"
#include <string>

// Field cursor lives in RTC memory (see header). Cold-boot default: Morning hour coarse.
uint8_t RemindMedicOption::_pos = 0;

RemindMedicOption::RemindMedicOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string RemindMedicOption::getTitle() {
    return ">RemindMedic";
}

std::string RemindMedicOption::getDescription(const StackPage &stackPage) {
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);
    static const char letters[3] = {'M', 'N', 'E'};

    if (!stackPage.selected) {
        // Summary: one character per slot, its letter when enabled, '.' when off.
        std::string result;
        for (uint8_t i = 0; i < MEDIC_SLOT_COUNT; ++i) {
            if (i > 0) {
                result += ' ';
            }
            result += slots[i].enabled ? letters[i] : '.';
        }
        return result;
    }

    // Editing: slot letter, then the ON/OFF state, then the time (only when the
    // slot is enabled). A ">" cursor sits in front of the active field: before the
    // state when ON/OFF is selected, before the matching digit when a time field
    // is selected (same digit mapping as AlarmSetOption::formatAlarm).
    const uint8_t slot = _pos / FIELDS_PER_SLOT;
    const uint8_t field = _pos % FIELDS_PER_SLOT;
    const bool enabled = slots[slot].enabled;

    std::string result;
    result += letters[slot];
    result += ' ';
    if (field == 4) {
        result += '>'; // cursor in front of the ON/OFF state
    }
    result += enabled ? "ON" : "OFF";

    if (enabled) {
        std::string hour = std::to_string(slots[slot].hour);
        if (hour.size() < 2) {
            hour = "0" + hour;
        }
        std::string minute = std::to_string(slots[slot].minute);
        if (minute.size() < 2) {
            minute = "0" + minute;
        }
        std::string timeStr = hour + ":" + minute; // digits at positions 0,1,3,4
        if (field <= 3) {
            // Cursor position: 0=hour tens, 1=hour ones, 2=min tens, 3=min ones.
            const size_t pos = (field == 0) ? 0 : (field == 1) ? 1 : (field == 2) ? 3 : 4;
            timeStr.insert(pos, ">");
        }
        result += ' ';
        result += timeStr;
    }
    return result;
}

std::string RemindMedicOption::getDescriptionLine2(const StackPage &stackPage) {
    if (!stackPage.selected) {
        return "";
    }
    // Compact reference: the three configured times (or "off" when disabled).
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);
    static const char letters[3] = {'M', 'N', 'E'};

    std::string result;
    for (uint8_t i = 0; i < MEDIC_SLOT_COUNT; ++i) {
        if (i > 0) {
            result += ' ';
        }
        result += letters[i];
        result += ':';
        if (!slots[i].enabled) {
            result += "off";
            continue;
        }
        std::string hour = std::to_string(slots[i].hour);
        if (hour.size() < 2) {
            hour = "0" + hour;
        }
        std::string minute = std::to_string(slots[i].minute);
        if (minute.size() < 2) {
            minute = "0" + minute;
        }
        result += hour;
        result += ':';
        result += minute;
    }
    return result;
}

// Digit-by-digit stepping for the four time fields of a slot (0=hour tens,
// 1=hour ones, 2=minute tens, 3=minute ones). Each field cycles its digit within
// its valid range: hour tens 0-2, hour ones 0-9 (capped to 0-3 when the tens is
// 2, since 24-29h are invalid), minute tens 0-5, minute ones 0-9. The value is
// rebuilt from the digits; the clamp is only a safety net. `dir` is +1 (NEXT) or
// -1 (PREV).
static void adjustDigit(MedicSlotConfig &s, uint8_t field, int dir) {
    uint8_t hourTens = s.hour / 10;
    uint8_t hourOnes = s.hour % 10;
    uint8_t minTens = s.minute / 10;
    uint8_t minOnes = s.minute % 10;

    uint8_t *digit;
    uint8_t range;
    switch (field) {
        case 0:
            digit = &hourTens;
            range = 3; // 0-2
            break;
        case 1:
            digit = &hourOnes;
            range = (hourTens == 2) ? 4 : 10; // 0-3 when tens is 2, else 0-9
            break;
        case 2:
            digit = &minTens;
            range = 6; // 0-5
            break;
        default:
            digit = &minOnes;
            range = 10; // 0-9
            break;
    }

    *digit = static_cast<uint8_t>((dir > 0) ? (*digit + 1) % range
                                            : (*digit + range - 1) % range);

    s.hour = static_cast<uint8_t>(hourTens * 10 + hourOnes);
    s.minute = static_cast<uint8_t>(minTens * 10 + minOnes);
    if (s.hour > 23) {
        s.hour = 23;
    }
    if (s.minute > 59) {
        s.minute = 59;
    }
}

void RemindMedicOption::onNextButtonPressed() {
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);

    const uint8_t slot = _pos / FIELDS_PER_SLOT;
    const uint8_t field = _pos % FIELDS_PER_SLOT;
    MedicSlotConfig &s = slots[slot];

    if (field == 4) { // ON/OFF toggle
        s.enabled = !s.enabled;
        // Turning a slot ON exposes its time fields: jump the cursor to the hour
        // field so NEXT/PREV can set the time right away. Turning it OFF keeps the
        // cursor on the ON/OFF field (the time fields become unreadable).
        if (s.enabled) {
            _pos = static_cast<uint8_t>(slot * FIELDS_PER_SLOT);
        }
    } else {
        adjustDigit(s, field, +1);
    }
    saveMedicSlots(_nvs, slots);
}

void RemindMedicOption::onPrevButtonPressed() {
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);

    const uint8_t slot = _pos / FIELDS_PER_SLOT;
    const uint8_t field = _pos % FIELDS_PER_SLOT;
    MedicSlotConfig &s = slots[slot];

    if (field == 4) { // ON/OFF toggle
        s.enabled = !s.enabled;
        // Same as onNextButtonPressed: jumping to the hour field when turned ON.
        if (s.enabled) {
            _pos = static_cast<uint8_t>(slot * FIELDS_PER_SLOT);
        }
    } else {
        adjustDigit(s, field, -1);
    }
    saveMedicSlots(_nvs, slots);
}

bool RemindMedicOption::isFieldEditable(uint8_t pos, const MedicSlotConfig slots[MEDIC_SLOT_COUNT]) {
    const uint8_t slot = pos / FIELDS_PER_SLOT;
    const uint8_t field = pos % FIELDS_PER_SLOT;
    // The ON/OFF toggle is always editable; the time fields only when the slot is on.
    return field == 4 || slots[slot].enabled;
}

uint8_t RemindMedicOption::firstEditablePos(const MedicSlotConfig slots[MEDIC_SLOT_COUNT]) {
    const uint8_t total = MEDIC_SLOT_COUNT * FIELDS_PER_SLOT;
    for (uint8_t pos = 0; pos < total; ++pos) {
        if (isFieldEditable(pos, slots)) {
            return pos;
        }
    }
    return 0; // unreachable: every slot has its ON/OFF field
}

uint8_t RemindMedicOption::nextEditablePos(uint8_t pos, const MedicSlotConfig slots[MEDIC_SLOT_COUNT]) {
    const uint8_t total = MEDIC_SLOT_COUNT * FIELDS_PER_SLOT;
    for (uint8_t step = 1; step <= total; ++step) {
        const uint8_t candidate = static_cast<uint8_t>((pos + step) % total);
        if (isFieldEditable(candidate, slots)) {
            return candidate;
        }
    }
    return pos; // unreachable: every slot has its ON/OFF field
}

bool RemindMedicOption::onSelectButtonPressed(const StackPage &stackPage) {
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);

    if (!stackPage.selected) {
        // First SELECT enters edit mode at the first editable field. A disabled
        // Morning slot starts on its ON/OFF toggle instead of the hour field.
        _pos = firstEditablePos(slots);
        return true;
    }
    // Cycle the cursor over the editable fields, skipping the time fields of
    // disabled slots (Option A).
    _pos = nextEditablePos(_pos, slots);
    return true;
}

void RemindMedicOption::onBackButtonPressed() {}