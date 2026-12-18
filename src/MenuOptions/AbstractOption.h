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

#ifndef YANCHY_ABSTRACTOPTION_H
#define YANCHY_ABSTRACTOPTION_H

#include <cstdint>
#include <string>
#include <vector>
#include "StackPage.h"
#include "Theme.h"

class Adafruit_GFX;

class AbstractOption {
public:
    virtual ~AbstractOption() = default;

    virtual std::string getTitle() = 0;
    virtual std::string getDescription(const StackPage& stackPage) = 0;

    virtual void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {};

    // Optional second description line (drawn below the main description).
    // Default: empty, so existing options are unaffected.
    virtual std::string getDescriptionLine2(const StackPage& stackPage) { return ""; }
    virtual void onNextButtonPressed() = 0;
    virtual void onPrevButtonPressed() = 0;
    virtual bool onSelectButtonPressed(const StackPage& stackPage) = 0;
    virtual void onBackButtonPressed() = 0;

    // Game hooks (performance plan lot 4a): virtual so Menu can drive games
    // through AbstractOption* without type-specific members. Defaults are
    // no-ops; only the game options override them. Each game checks its own
    // running state internally, so iterating all options is safe.
    virtual bool tick(uint32_t elapsedMs = 0) { (void)elapsedMs; return false; }
    virtual bool onPrevNextPressed() { return false; }
    virtual bool onSelectChord(uint8_t chord) { (void)chord; return false; }
};

#endif //YANCHY_ABSTRACTOPTION_H
