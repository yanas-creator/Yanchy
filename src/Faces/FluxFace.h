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

#ifndef YANCHY_FLUXFACE_H
#define YANCHY_FLUXFACE_H

#include "AbstractFace.h"
#include "GreyStyle.h"
#include <memory>
#include <string>

// Flux-inspired face: giant typography over a "flux" fill that rises from the
// bottom of the screen as the hour progresses (minute/60). On e-ink there is no
// per-second animation, so the fill advances one step per minute instead.
class FluxFace : public AbstractFace {
public:
    explicit FluxFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display);

    void draw(const ScreenInfo &screenInfo) override;
    std::string getName() override { return "Flux"; };

private:
    std::unique_ptr<GreyStyle> _styledDisplay;   // for the grey dither flux fill

    void drawFluxFill(uint8_t minute);
    void drawTime(const DateTime &time);
    void drawDate(const DateTime &time);
    void drawBattery(const uint8_t &battery);
    void drawSteps(const unsigned int &steps);
    void drawMenuTitle(const std::string &title);
    void drawMenuDescription(const std::string &description);
    void drawMenuDescription2(const std::string &description);
    // White text with a 1px black halo so it stays readable over both the black
    // background and the grey dither fill.
    void drawOutlinedText(const char *text, int16_t x, int16_t y);
};

#endif //YANCHY_FLUXFACE_H