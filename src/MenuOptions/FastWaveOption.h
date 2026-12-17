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
#ifndef YANCHY_FASTWAVEOPTION_H
#define YANCHY_FASTWAVEOPTION_H

#include <Arduino.h>
#include <cstdint>
#include <string>
#include "AbstractOption.h"
#include "Watchy/Display.h"
#include <GxEPD2_BW.h>

// FastWave tuning app — a development tool, not a game. A disc at the top is
// slid left/right (the visual ghosting test); the live waveform parameters are
// listed below it and tuned with the buttons (see docs/FASTWAVE.md).
//
//   Left / Right      : slide the disc left/right
//   Select            : vary the highlighted parameter (increment, wraps)
//   Left + Right      : move the highlight to the next parameter
//   Left+Right+Select : toggle LUT block order (diagnostic)
//   Back              : quit
class FastWaveOption : public AbstractOption {
public:
    std::string getTitle() override { return "FastWave"; }
    std::string getDescription(const StackPage &stackPage) override { return "test waveform"; }

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage &stackPage) override {
        if (!stackPage.selected) {
            _active = true;
            return true;
        }
        return false;
    }
    void onBackButtonPressed() override { _active = false; }

    static bool isActive() { return _active; }
    static void setActive(bool a) { _active = a; }

    // Run the FastWave tuning app (disc on top + live parameter list below) on
    // the given display. Blocks until Back is pressed. Called from Yanchy's
    // awake loop when this option is active.
    static void runLoop(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT>& display);

private:
    static bool _active;
};

#endif // YANCHY_FASTWAVEOPTION_H