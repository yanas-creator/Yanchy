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

    // Editing, mirroring AlarmSetOption::formatAlarm: slot letter + "HH:MM" with a
    // ">" cursor inserted at the active digit, then the ON/OFF state (wrapped in
    // angle brackets when it is the active field).
    const uint8_t slot = _pos / FIELDS_PER_SLOT;
    const uint8_t field = _pos % FIELDS_PER_SLOT;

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

    std::string result;
    result += letters[slot];
    result += ' ';
    result += timeStr;
    result += ' ';
    if (field == 4) {
        result += slots[slot].enabled ? "<ON>" : "<OFF>";
    } else {
        result += slots[slot].enabled ? "ON" : "OFF";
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

void RemindMedicOption::onNextButtonPressed() {
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);

    const uint8_t slot = _pos / FIELDS_PER_SLOT;
    const uint8_t field = _pos % FIELDS_PER_SLOT;
    MedicSlotConfig &s = slots[slot];

    if (field == 4) { // ON/OFF toggle
        s.enabled = !s.enabled;
    } else {
        // Coarse (fields 0/2) steps by 10, fine (fields 1/3) by 1. Hour modulo 24,
        // minute modulo 60 — same arithmetic as AlarmSetOption.
        const uint8_t stepSize = (field == 0 || field == 2) ? 10 : 1;
        const bool isHour = (field <= 1);
        const uint8_t modulo = isHour ? 24 : 60;
        uint8_t &value = isHour ? s.hour : s.minute;
        if (value + stepSize > modulo) {
            value = 0;
        } else if (isHour) {
            value += stepSize;
        } else {
            value = static_cast<uint8_t>((value + stepSize) % modulo);
        }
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
    } else {
        const uint8_t stepSize = (field == 0 || field == 2) ? 10 : 1;
        const bool isHour = (field <= 1);
        const uint8_t modulo = isHour ? 24 : 60;
        uint8_t &value = isHour ? s.hour : s.minute;
        if (value == 0) {
            value = static_cast<uint8_t>(modulo - 1);
        } else {
            value = static_cast<uint8_t>(value - stepSize);
        }
    }
    saveMedicSlots(_nvs, slots);
}

bool RemindMedicOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // First SELECT enters edit mode at the first field (Morning hour coarse).
        _pos = 0;
        return true;
    }
    // Cycle the cursor through all fifteen fields, staying in edit mode.
    _pos = static_cast<uint8_t>((_pos + 1) % (MEDIC_SLOT_COUNT * FIELDS_PER_SLOT));
    return true;
}

void RemindMedicOption::onBackButtonPressed() {}