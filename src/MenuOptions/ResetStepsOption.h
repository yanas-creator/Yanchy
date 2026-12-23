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
#ifndef YANCHY_RESETSTEPSOPTION_H
#define YANCHY_RESETSTEPSOPTION_H

#include "AbstractOption.h"
#include "Watchy/bma.h"
#include "Screen.h"
#include "log.h"

// Manual reset of the BMA423 step counter, independent of the daily
// end-of-sleep reset done in Yanchy::updateData().
class ResetStepsOption : public AbstractOption {
public:
    ResetStepsOption(BMA423* accelerometer, Screen* screen)
        : _accelerometer(accelerometer), _screen(screen) {}

    std::string getTitle() override {
        return ">Reset steps";
    }

    std::string getDescription(const StackPage& stackPage) override {
        if (_resetDone) {
            return "Counter reseted !";
        }
        return "Press SELECT";
    }

    void onNextButtonPressed() override {}

    void onPrevButtonPressed() override {}

    bool onSelectButtonPressed(const StackPage& stackPage) override {
        if (_accelerometer == nullptr) {
            ESP_LOGW("ResetSteps", "No accelerometer");
            return false;
        }
        // Best-effort diagnostic snapshot; 0 if the read fails (the reset
        // result `ok` below is the authoritative outcome).
        uint32_t before = 0;
        _accelerometer->getCounter(before);
        // The reset re-inits the sensor and takes a few hundred ms: show a
        // message first so the user knows something is happening.
        if (_screen != nullptr) {
            _screen->updateWithMessage(getTitle(), "Resetting...", true);
        }
        bool ok = _accelerometer->resetStepCounter();
        uint32_t after = 0;
        _accelerometer->getCounter(after);
        ESP_LOGI("ResetSteps", "reset=%d before=%lu after=%lu", ok, before, after);
        _resetDone = ok;
        return false; // action option: no page change, screen redraws the line
    }

    void onBackButtonPressed() override {}

private:
    BMA423* _accelerometer;
    Screen* _screen;
    bool _resetDone = false;
};

#endif //YANCHY_RESETSTEPSOPTION_H
