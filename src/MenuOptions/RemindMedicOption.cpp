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

// Static cursor lives in RTC memory (see header). Cold-boot default: Morning.
uint8_t RemindMedicOption::_cursor = 0;

RemindMedicOption::RemindMedicOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string RemindMedicOption::getTitle() {
    return ">RemindMedic";
}

std::string RemindMedicOption::getDescription(const StackPage &stackPage) {
    const uint8_t mask = loadMask();
    static const char letters[3] = {'M', 'N', 'E'};

    std::string result;
    for (uint8_t i = 0; i < 3; ++i) {
        if (i > 0) {
            result += ' ';
        }
        const bool on = (mask & (1u << i)) != 0;
        const char c = on ? letters[i] : '.';
        if (stackPage.selected && i == _cursor) {
            result += '<';
            result += c;
            result += '>';
        } else {
            result += c;
        }
    }
    return result;
}

void RemindMedicOption::onNextButtonPressed() {
    _cursor = (_cursor + 1) % 3;
}

void RemindMedicOption::onPrevButtonPressed() {
    _cursor = (_cursor + 2) % 3;
}

bool RemindMedicOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) {
        // First SELECT enters edit mode without toggling a slot yet.
        return true;
    }
    // Toggle the slot under the cursor and persist the new bitmask.
    uint8_t mask = loadMask();
    mask ^= static_cast<uint8_t>(1u << _cursor);
    saveMask(mask);
    return true; // stay in edit mode
}

void RemindMedicOption::onBackButtonPressed() {}

uint8_t RemindMedicOption::loadMask() const {
    return static_cast<uint8_t>(_nvs->getInt("medication", 0));
}

void RemindMedicOption::saveMask(uint8_t mask) const {
    _nvs->setInt("medication", mask);
}