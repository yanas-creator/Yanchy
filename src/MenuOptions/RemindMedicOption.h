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

// Medication reminder (RemindMedic). Pick any combination of Morning / Noon /
// Evening (fixed times 08:00 / 12:00 / 18:00). The selection is stored as a
// bitmask in NVS ("medication": bit0=M, bit1=N, bit2=E) and read by
// AlarmHandler::loadMedicAlarms() to register the wake-up alarms. In edit mode
// Next/Prev move the cursor over M/N/E and Select toggles the current slot.
class RemindMedicOption : public AbstractOption {
public:
    explicit RemindMedicOption(ArduinoNvs *nvs);

    std::string getTitle() override;

    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;

    void onPrevButtonPressed() override;

    bool onSelectButtonPressed(const StackPage &stackPage) override;

    void onBackButtonPressed() override;

private:
    uint8_t loadMask() const;
    void saveMask(uint8_t mask) const;

    ArduinoNvs *_nvs;
    // Cursor over the three slots (0=M, 1=N, 2=E). Kept in RTC memory (like the
    // menu page stack) so it survives deep sleep between button presses while
    // the user is editing.
    RTC_DATA_ATTR static uint8_t _cursor;
};

#endif //YANCHY_REMINDMEDICOPTION_H