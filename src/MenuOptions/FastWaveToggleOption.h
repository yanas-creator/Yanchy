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
along with Yanchy. If not, see <https://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_FASTWAVETOGGLEOPTION_H
#define YANCHY_FASTWAVETOGGLEOPTION_H

#include "AbstractOption.h"
#include "Screen.h"
#include <string>

// FastWave on/off toggle (menu). Select flips the global fast-differential flag
// and re-arms the waveform; partial updates then run through FastWave. The
// Prev+Select chord does the same (see Yanchy). Distinct from the FastWave
// tuning app (FastWaveOption, in the Games submenu). Kept in RTC memory,
// survives deep sleep, no NVS write.
class FastWaveToggleOption : public AbstractOption {
public:
    explicit FastWaveToggleOption(Screen *screen) : _screen(screen) {}

    std::string getTitle() override { return ">FastWave"; }
    std::string getDescription(const StackPage &stackPage) override {
        return _screen->isFastWaveEnabled() ? "On" : "Off";
    }

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage &stackPage) override {
        _screen->toggleFastWave();
        return false;
    }
    void onBackButtonPressed() override {}

private:
    Screen *_screen;
};

#endif // YANCHY_FASTWAVETOGGLEOPTION_H