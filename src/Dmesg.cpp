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
#include "Dmesg.h"
#include "log.h"
#include <cstdio>
#include <cstring>
#include <time.h>

// dmesg dump is colour-coded blue so it stands out from the green INFO logs.
#ifdef ANSI_LOGS_COLORS
#define DMESG_LOG(fmt, ...) \
    Serial.printf(ANSI_COLOR_BLUE "I [DMESG] " fmt ANSI_COLOR_RESET "\r\n", ##__VA_ARGS__)
#else
#define DMESG_LOG(fmt, ...) Serial.printf("I [DMESG] " fmt "\r\n", ##__VA_ARGS__)
#endif

// Definitions carry no RTC_*_ATTR: the attribute lives on the header
// declaration only, repeating it here would trip -Wattributes.
Dmesg::Entry Dmesg::ring[Dmesg::CAPACITY];
uint8_t Dmesg::head = 0;
uint8_t Dmesg::count = 0;
SmallRTC *Dmesg::_rtc = nullptr;

void Dmesg::init(SmallRTC *rtc) {
    _rtc = rtc;
}

void Dmesg::push(const char *msg) {
    uint32_t epoch = 0;
    if (_rtc) {
        tmElements_t t;
        _rtc->read(t);
        epoch = static_cast<uint32_t>(SmallRTC::doMakeTime(t));
    }
    Entry &e = ring[head];
    e.epoch = epoch;
    snprintf(e.msg, sizeof(e.msg), "%s", msg);
    head = static_cast<uint8_t>((head + 1) % CAPACITY);
    if (count < CAPACITY) count++;
}

void Dmesg::dump() {
    DMESG_LOG("---- ring buffer: %u/%u entries ----",
              static_cast<unsigned>(count), static_cast<unsigned>(CAPACITY));
    // When full, the oldest entry sits at `head` (the next slot to overwrite);
    // otherwise entries fill 0..count-1 in order. Either way we print
    // oldest -> newest.
    const uint8_t start = (count == CAPACITY) ? head : 0;
    for (uint8_t i = 0; i < count; i++) {
        const uint8_t idx = static_cast<uint8_t>((start + i) % CAPACITY);
        // Render the UTC epoch as local time DD/MM HH:MM:SS. The TZ is set by
        // applyTimezone() before the dump, so localtime_r yields local time.
        char stamp[20];
        const time_t t = static_cast<time_t>(ring[idx].epoch);
        struct tm localTM;
        localtime_r(&t, &localTM);
        strftime(stamp, sizeof(stamp), "%d/%m %H:%M:%S", &localTM);
        DMESG_LOG("[%s] %s", stamp, ring[idx].msg);
    }
    DMESG_LOG("-----< END >-----");
}
