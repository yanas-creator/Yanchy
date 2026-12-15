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

// FastWave test option — a development tool, not a game. It moves a sprite on
// the glass with the custom fast differential waveform so ghosting and the
// frame rate can be observed directly (see TODO.md, "FastWave investigation").
//
//   Left / Right : move the sprite horizontally
//   Select       : move up
//   Left + Right : move down (chord)
//   Left + Select: white-drive isolation diagnostic (once per press)
//   Back         : quit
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

private:
    static bool _active;
};

#endif // YANCHY_FASTWAVEOPTION_H