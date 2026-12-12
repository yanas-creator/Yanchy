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

#ifndef YANCHY_DATETIME_H
#define YANCHY_DATETIME_H

#include <cstdint>

typedef struct DateTime {
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t dayOfTheWeek; // day of week, sunday is day 1
    uint8_t day;
    uint8_t month;
    uint8_t year;   // offset from 2000;

    DateTime operator-(const DateTime& other) const
    {
        // Value-init: only hour/minute are meaningful for a duration, but
        // leaving the rest uninitialized is UB if the result is ever copied
        // or inspected (cppcheck uninitStructMember).
        DateTime result = {};

        int16_t hours   = static_cast<int16_t>(hour) - other.hour;
        int16_t minutes = static_cast<int16_t>(minute) - other.minute;

        // Borrow: a negative minute removes one hour (otherwise the result
        // is off by one hour when minute < other.minute, e.g. :30 timezones)
        if (minutes < 0) {
            minutes += 60;
            hours--;
        }
        if (hours < 0) {
            hours += 24;
        }

        result.hour   = static_cast<uint8_t>(hours);
        result.minute = static_cast<uint8_t>(minutes);
        return result;
    }
} DateTime;

#endif //YANCHY_DATETIME_H
