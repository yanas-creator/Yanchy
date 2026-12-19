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

#ifndef YANCHY_SCREENINFO_H
#define YANCHY_SCREENINFO_H

#include <string>
#include "TimeLib.h"
#include "DateTime.h"

class AbstractOption;

struct ScreenInfo {
    DateTime time{};
    uint32_t steps = 0;
    uint8_t battery = 0;
    std::string title;
    std::string description;
    std::string description2;
    bool onMainOption = true;
    bool humanInSleep = false;
    bool menuVisible = false;
    bool hasAlarm = false;   // an alarm is set (bell icon on the face)
    bool alarmRinging = false;    // the user alarm is ringing now (vibration + window)
    uint8_t alarmBellFrame = 0;   // which ring frame to show (alternated by the alarm animation loop)
    uint8_t alarmMedicSlot = 0;   // 0 = classic bell; 1/2/3 = medication reminder M/N/E (pill overlay)
    AbstractOption* currentOption = nullptr;
};


#endif //YANCHY_SCREENINFO_H
