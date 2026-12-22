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

#include "NTP.h"
#include "WiFiHelper.h"
#include "SmallNTP.h"
#include "log.h"

static const char* TAG = "NTP";

NTP::NTP(SmallRTC *smallRTC) : _smallRTC(smallRTC) {}

bool NTP::isDriftInProgress() const {
    return _smallRTC && _smallRTC->checkingDrift(false);
}

bool NTP::sync() {
    const char* days[] = {"sun", "mon", "tue", "wed", "thu", "fri", "sat"};

    if (!_smallRTC) {
        ESP_LOGE(TAG, "NTP sync refused: no RTC available");
        return false;
    }

    // Refuse to write the RTC while a drift measurement is in progress:
    // SmallRTC::set() invalidates the measurement (begin = 0), which would
    // silently destroy days of calibration. The user must end (or let the
    // Drift option reset) the correction before syncing.
    if (_smallRTC->checkingDrift(false)) {
        ESP_LOGE(TAG, "NTP sync refused: drift measurement in progress");
        return false;
    }

    ESP_LOGI(TAG,"Starting synchronization...");
    time_t epochTime = getTime();
    if (epochTime == 0) {
        ESP_LOGE(TAG,"Failed to retrieve NTP time!");
        return false;
    }

    // Minimal sanity check: after January 1st, 2000
    if (epochTime < 946684800) { // 2000-01-01 00:00:00 UTC
        ESP_LOGE(TAG,"invalid NTP time received: %llu (too old)", epochTime);
        return false;
    }

    ESP_LOGI(TAG,"NTP time received : %llu", epochTime);
    tmElements_t tm;
    breakTime(epochTime, tm);
//    _smallRTC->doBreakTime(epochTime, tm);

     ESP_LOGI(TAG,"RTC synchronized (UTC) : %s %02d/%02d/20%02d %02d:%02d:%02d",
        days[tm.Wday], tm.Day, tm.Month, tm.Year, tm.Hour, tm.Minute, tm.Second);
    
    _smallRTC->set(tm);

    return true;
}

time_t NTP::getTime() {
    static const char* NTP_SERVERS[] = {
        "europe.pool.ntp.org",
        "fr.pool.ntp.org",
        "pool.ntp.org",
        "time.google.com"
    };
    const size_t NUM_SERVERS = sizeof(NTP_SERVERS) / sizeof(NTP_SERVERS[0]);


    if (!WiFiHelper::connect()) {
        WiFiHelper::disconnect();
        return 0;
    }

    // Wait for a valid IP (max 3s)
    unsigned long start = millis();
    while (WiFi.localIP() == INADDR_NONE && (millis() - start) < 3000) {
        delay(100);
    }


    time_t result = 0;
    bool success = false;

    for (size_t i = 0; i < NUM_SERVERS && !success; i++) {
        const char* server = NTP_SERVERS[i];
        ESP_LOGI(TAG,"Attempt with server: %s", server);

        SmallNTP sNTP;
        sNTP.Begin(server);

        int attempts = 0;
        const int MAX_ATTEMPTS = 20; // 20 * 50ms = 1s max par serveur
        while (attempts < MAX_ATTEMPTS) {
            if (sNTP.Query()) {
                result = sNTP.Results;
                if (result > 946684800) { // Valid after year 2000
                    success = true;
                    ESP_LOGI(TAG,"Response received: %llu", result);
                    break;
                } else {
                    ESP_LOGE(TAG,"Invalid time received: %llu", result);
                }
            }
            delay(50);
            attempts++;
        }

        sNTP.End();

        if (!success) {
            ESP_LOGE(TAG,"Timeout for %s", server);
        }
    }

    WiFiHelper::disconnect();

    if (success) {
        return result;
    } else {
        ESP_LOGE(TAG,"[NTP] All NTP servers failed.");
        return 0;
    }
}

// Conversion fiable : time_t (UTC) → tmElements_t
void NTP::breakTime(time_t timeInput, tmElements_t &tm) {
    uint32_t seconds = timeInput % SECS_PER_DAY;
    tm.Second = seconds % 60;
    tm.Minute = (seconds / 60) % 60;
    tm.Hour = seconds / 3600;

    uint32_t days = timeInput / SECS_PER_DAY;

    const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    uint16_t year = 1970;
    while (true) {
        uint16_t yearDays = 365;
        if ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0)) {
            yearDays = 366;
        }
        if (days < yearDays) break;
        days -= yearDays;
        year++;
    }

    uint8_t month = 0;
    while (month < 12) {
        uint8_t dim = daysInMonth[month];
        if (month == 1 && ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))) {
            dim = 29;
        }
        if (days < dim) break;
        days -= dim;
        month++;
    }

    tm.Year = year - 2000;   // ex: 2025 → 55
    tm.Month = month + 1;    // 1–12
    tm.Day = days + 1;       // 1–31
    tm.Wday = (timeInput / SECS_PER_DAY + 4) % 7; // 0 = dimanche
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Conversion fiable : time_t (UTC) → tmElements_t 
//                  et tmElements_t → time_t

void NTP::doBreakTime(time_t timeInput, tmElements_t &tm) {
    uint32_t seconds = timeInput % SECS_PER_DAY;
    tm.Second = seconds % 60;
    tm.Minute = (seconds / 60) % 60;
    tm.Hour = seconds / 3600;

    uint32_t days = timeInput / SECS_PER_DAY;

    const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    uint16_t year = 1970;
    while (true) {
        uint16_t yearDays = 365;
        if ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0)) {
            yearDays = 366;
        }
        if (days < yearDays) break;
        days -= yearDays;
        year++;
    }

    uint8_t month = 0;
    while (month < 12) {
        uint8_t dim = daysInMonth[month];
        if (month == 1 && ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))) {
            dim = 29;
        }
        if (days < dim) break;
        days -= dim;
        month++;
    }

    tm.Year = year - 2000;
    tm.Month = month + 1;    // 1–12
    tm.Day = days + 1;       // 1–31
    tm.Wday = (timeInput / SECS_PER_DAY + 4) % 7; // 0 = dimanche
  
//    ESP_LOGD("NTP::doBreakTime","time: %d %02d/%02d/%04d %02d:%02d:%02d"
//              ,tm.Wday,tm.Day,tm.Month,tm.Year,tm.Hour,tm.Minute,tm.Second);
}

// Reliable conversion: tmElements_t → time_t (UTC)
time_t NTP::doMakeTime(const tmElements_t &tm) {
    uint16_t year = tm.Year + 2000;  // restore the absolute year
    uint32_t days = 0;

    // Full days of previous years
    for (uint16_t y = 1970; y < year; y++) {
        days += ( (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0) ) ? 366 : 365;
    }

    // Full days of the months preceding the current one
    const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    for (uint8_t m = 1; m < tm.Month; m++) {
        days += daysInMonth[m - 1];
        if (m == 2 && ( (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0) )) {
            days++; // leap year
        }
    }

    // Days elapsed in the current month (tm.Day starts at 1)
    days += (tm.Day - 1);

    // Calcul final en secondes
    time_t t = ((days * SECS_PER_DAY) +
                (tm.Hour * 3600) +
                (tm.Minute * 60) +
                tm.Second);

    return t;
}
