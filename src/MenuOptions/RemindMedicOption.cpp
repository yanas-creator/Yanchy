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

// Field cursor lives in RTC memory (see header). Cold-boot default: Morning ON/OFF.
uint8_t RemindMedicOption::_pos = 0;

RemindMedicOption::RemindMedicOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string RemindMedicOption::getTitle() {
    return ">RemindMedic";
}

std::string RemindMedicOption::getDescription(const StackPage &stackPage) {
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);

    if (!stackPage.selected) {
        // Summary: one character per slot, its letter when enabled, '.' when off.
        static const char letters[3] = {'M', 'N', 'E'};
        std::string result;
        for (uint8_t i = 0; i < MEDIC_SLOT_COUNT; ++i) {
            if (i > 0) {
                result += ' ';
            }
            result += slots[i].enabled ? letters[i] : '.';
        }
        return result;
    }

    // Editing: current slot letter, then ON/OFF and HH:MM with the active field
    // wrapped in angle brackets (mirrors AlarmSetOption's cursor marker).
    static const char letters[3] = {'M', 'N', 'E'};
    const uint8_t slot = _pos / 3;
    const uint8_t field = _pos % 3; // 0 = ON/OFF, 1 = hour, 2 = minute

    const std::string onoff = slots[slot].enabled ? "ON" : "OFF";
    std::string hour = std::to_string(slots[slot].hour);
    if (hour.size() < 2) {
        hour = "0" + hour;
    }
    std::string minute = std::to_string(slots[slot].minute);
    if (minute.size() < 2) {
        minute = "0" + minute;
    }

    std::string result;
    result += letters[slot];
    result += ' ';
    if (field == 0) {
        result += '<';
        result += onoff;
        result += '>';
    } else {
        result += onoff;
        result += ' ';
        if (field == 1) {
            result += '<';
            result += hour;
            result += '>';
        } else {
            result += hour;
            result += ':';
            result += '<';
            result += minute;
            result += '>';
        }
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

    const uint8_t slot = _pos / 3;
    const uint8_t field = _pos % 3;
    if (field == 0) {
        slots[slot].enabled = !slots[slot].enabled;
    } else if (field == 1) {
        slots[slot].hour = static_cast<uint8_t>((slots[slot].hour + 1) % 24);
    } else {
        // Minute steps by 5 (0,5,...,55) so a time like 08:30 takes few presses.
        slots[slot].minute = static_cast<uint8_t>((slots[slot].minute + 5) % 60);
    }
    saveMedicSlots(_nvs, slots);
}

void RemindMedicOption::onPrevButtonPressed() {
    MedicSlotConfig slots[MEDIC_SLOT_COUNT];
    loadMedicSlots(_nvs, slots);

    const uint8_t slot = _pos / 3;
    const uint8_t field = _pos % 3;
    if (field == 0) {
        slots[slot].enabled = !slots[slot].enabled;
    } else if (field == 1) {
        slots[slot].hour = static_cast<uint8_t>((slots[slot].hour + 23) % 24);
    } else {
        // Minute steps down by 5 (wraps 0 -> 55).
        slots[slot].minute = static_cast<uint8_t>((slots[slot].minute + 55) % 60);
    }
    saveMedicSlots(_nvs, slots);
}

bool RemindMedicOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // First SELECT enters edit mode at the first field (Morning ON/OFF).
        _pos = 0;
        return true;
    }
    // Cycle the field cursor through the nine fields, staying in edit mode.
    _pos = static_cast<uint8_t>((_pos + 1) % (MEDIC_SLOT_COUNT * 3));
    return true;
}

void RemindMedicOption::onBackButtonPressed() {}