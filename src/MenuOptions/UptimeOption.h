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
#ifndef YANCHY_UPTIMEOPTION_H
#define YANCHY_UPTIMEOPTION_H

#include "AbstractOption.h"
#include "SmallRTC.h"
#include <ArduinoNvs.h>
#include <TimeLib.h>

class UptimeOption : public AbstractOption {
public:
    UptimeOption(SmallRTC *smallRTC, ArduinoNvs *nvs) : _smallRTC(smallRTC), _nvs(nvs) {}

    std::string getTitle() override {
        return ">Uptime";
    }

    std::string getDescription(const StackPage& stackPage) override {
        time_t firstBoot = static_cast<time_t>(_nvs->getInt("first_boot", 0));

        if (firstBoot == 0) {
            return "No time";
        }

        tmElements_t now;
        _smallRTC->read(now);
        time_t currentTime = SmallRTC::doMakeTime(now);

        if (currentTime < firstBoot) {
            return "Invalid";
        }

        time_t uptimeSeconds = currentTime - firstBoot;
        return prettyUptime(uptimeSeconds);
    }

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    void onBackButtonPressed() override {}

    bool onSelectButtonPressed(const StackPage &stackPage) override {
        _changed = true;
        return false;
    }

    std::string prettyUptime(unsigned long s) {
        unsigned long v[5], n = 0;
        const char* u[5] = {"w","d","h","m","s"};

        v[0] = s / 604800; s %= 604800;
        v[1] = s / 86400;  s %= 86400;
        v[2] = s / 3600;   s %= 3600;
        v[3] = s / 60;     s %= 60;
        v[4] = s;

        std::string o = "up ";
        for (int i = 0; i < 5 && n < 3; i++) {
            if (v[i]) {
                o += std::to_string(v[i]) + u[i] + " ";
                n++;
            }
        }
        if (o.back() == ' ') o.pop_back();
        return o;
    }

private:
    SmallRTC *_smallRTC;
    ArduinoNvs *_nvs;
    bool _changed = false;
};

#endif
