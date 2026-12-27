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
along with Yanchy.  If not, see <https://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_DMESG_H
#define YANCHY_DMESG_H

#include <Arduino.h>
#include <SmallRTC.h>
#include "esp_attr.h"

// dmesg-like ring buffer kept in RTC memory so it survives deep sleep across
// wakes. Each entry is stamped with the RTC Unix epoch when pushed; adding a
// message past the capacity evicts the oldest one (circular). dump() prints the
// whole ring to serial at boot, which is how auto-fetch and the daily step
// reset are verified from the monitor.
class Dmesg {
public:
    static constexpr uint8_t CAPACITY = 10;

    // Wire the RTC source used to stamp epochs. Called once per boot from
    // Yanchy::setup(); _rtc is a plain pointer, not persisted.
    static void init(SmallRTC *rtc);

    // Stamp `msg` with the current RTC epoch and push it into the ring,
    // evicting the oldest entry once CAPACITY is reached. No-op message copy
    // is truncated to 23 chars + NUL.
    static void push(const char *msg);

    // Print the ring (oldest -> newest) to serial. Called at boot.
    static void dump();

private:
    struct Entry {
        uint32_t epoch; // Unix epoch (UTC seconds) captured at push time
        char msg[24];
    };

    // Attribute lives on the declaration only (codebase convention); the .cpp
    // definitions must not repeat it or -Wattributes fires.
    RTC_DATA_ATTR static Entry ring[CAPACITY];
    RTC_DATA_ATTR static uint8_t head;  // next write index, 0..CAPACITY-1
    RTC_DATA_ATTR static uint8_t count; // valid entries, 0..CAPACITY

    static SmallRTC *_rtc; // RTC source, set by init() each boot
};

#endif // YANCHY_DMESG_H
