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
along with Yanchy.  If not, see <http://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_DRIFTMINOPTION_H
#define YANCHY_DRIFTMINOPTION_H

#include <cstdio>
#include <cstdlib>
#include "AbstractOption.h"
#include "ArduinoNvs.h"

// Lets the user pick the minimum drift measurement duration (NVS key
// "drift_min_hours"). The default is 7 days; shorter windows are only meant
// for testing the drift flow and give a noisier drift estimate (see
// DriftOption's rationale). Select to enter edit mode, next/prev to cycle,
// back to leave.
class DriftMinOption : public AbstractOption {
public:
    explicit DriftMinOption(ArduinoNvs *nvs) : _nvs(nvs) {}

    std::string getTitle() override {
        return ">Drift Min";
    }

    std::string getDescription(const StackPage& stackPage) override {
        if (stackPage.selected) {
            return ">" + formatHours(getHours());
        }
        return "Set min duration";
    }

    void onNextButtonPressed() override { cycle(1); }
    void onPrevButtonPressed() override { cycle(-1); }

    bool onSelectButtonPressed(const StackPage& stackPage) override {
        return true; // enter edit mode; next/prev change the value
    }

    void onBackButtonPressed() override {}

private:
    // Allowed minimum durations, in hours (6h .. 7d).
    static constexpr int OPTIONS[] = {6, 12, 24, 72, 168};
    static constexpr int COUNT = sizeof(OPTIONS) / sizeof(OPTIONS[0]);
    static constexpr int DEFAULT_HOURS = 168; // 7 days

    ArduinoNvs *_nvs;

    int getHours() const {
        int hours = _nvs->getInt("drift_min_hours", DEFAULT_HOURS);
        if (hours < 1) hours = 1;
        return hours;
    }

    void cycle(int direction) {
        int hours = getHours();
        for (int i = 0; i < COUNT; i++) {
            if (OPTIONS[i] == hours) {
                int next = (i + direction + COUNT) % COUNT;
                _nvs->setInt("drift_min_hours", static_cast<int32_t>(OPTIONS[next]));
                return;
            }
        }
        // Value not on the list (e.g. written by another tool): snap to the
        // closest step instead of cycling from an arbitrary position.
        int best = 0;
        for (int i = 1; i < COUNT; i++) {
            if (abs(OPTIONS[i] - hours) < abs(OPTIONS[best] - hours)) best = i;
        }
        _nvs->setInt("drift_min_hours", static_cast<int32_t>(OPTIONS[best]));
    }

    static std::string formatHours(int hours) {
        // 16 bytes: enough for "%d" at INT_MIN (11 digits + sign) plus the
        // unit suffix and the NUL, so snprintf can never truncate.
        char buffer[16];
        if (hours % 24 == 0) {
            snprintf(buffer, sizeof(buffer), "%dd", hours / 24);
        } else {
            snprintf(buffer, sizeof(buffer), "%dh", hours);
        }
        return std::string(buffer);
    }
};

#endif //YANCHY_DRIFTMINOPTION_H