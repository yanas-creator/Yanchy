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
#ifndef YANCHY_DRIFTINFOOPTION_H
#define YANCHY_DRIFTINFOOPTION_H

#include "AbstractOption.h"
#include "ArduinoNvs.h"

class DriftInfoOption : public AbstractOption {
public:
    explicit DriftInfoOption(ArduinoNvs *nvs) : _nvs(nvs) {}

    std::string getTitle() override {
        return ">Drift Info";
    }

    std::string getDescription(const StackPage& stackPage) override {
        int64_t drift = _nvs->getInt("drift", -1);
        if (drift == -1) {
            return "Not measured";
        }
        bool isFast = _nvs->getInt("drift_fast", 0);
        // NVS stores centiseconds per HOUR (SmallRTC::getDrift): x24 -> sec/day.
        float driftSec = static_cast<float>(drift) * 24.0f / 100.0f;
        if (!isFast) driftSec = -driftSec;
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "%+.2f sec/day", driftSec);
        return std::string(buffer);
    }

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    void onBackButtonPressed() override {}

    bool onSelectButtonPressed(const StackPage &stackPage) override {
        return false; // no action, only reading
    }

private:
    ArduinoNvs *_nvs;
};

#endif //YANCHY_DRIFTINFOOPTION_H
