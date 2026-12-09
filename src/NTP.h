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

#ifndef YANCHY_NTP_H
#define YANCHY_NTP_H

#include "SmallRTC.h"

class NTP {
public:
    explicit NTP(SmallRTC *smallRTC);

    bool sync();

    // True while a drift measurement is in progress (RTC write would
    // invalidate it). Used to refuse NTP syncs at the right moment.
    bool isDriftInProgress() const;

    time_t getTime();
    void   breakTime(time_t timeInput, tmElements_t &tm);
    void   doBreakTime(time_t timeInput, tmElements_t &tm);
    time_t doMakeTime(const tmElements_t &tm);

private:
    SmallRTC *_smallRTC{};
};

#endif //YANCHY_NTP_H
