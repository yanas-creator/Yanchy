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

#include "FluxFace.h"
#include "resources.h"
#include <cstdio>

FluxFace::FluxFace(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> *display)
        : AbstractFace(display), _styledDisplay(std::make_unique<GreyStyle>(display)) {
}

void FluxFace::draw(const ScreenInfo &screenInfo) {
    // Light background, like the reference Flux face.
    _display->fillScreen(GxEPD_WHITE);

    // The flux fill is drawn before the digits so the dark ink sits on top.
    drawFluxFill(screenInfo.time.minute);
    drawTime(screenInfo.time);

    if (screenInfo.menuVisible) {
        drawMenu(screenInfo);
    }
}

void FluxFace::drawFluxFill(uint8_t minute) {
    // Grey dither band rising from the bottom: height tracks the minute of the
    // current hour (0 -> empty, 59 -> almost full), then resets on the hour.
    int16_t fillHeight = static_cast<int16_t>((static_cast<uint16_t>(minute) * WatchyDisplay::HEIGHT) / 60);
    if (fillHeight <= 0) {
        return;
    }
    _styledDisplay->fillRect(0, WatchyDisplay::HEIGHT - fillHeight, WatchyDisplay::WIDTH, fillHeight, GREY);
}

void FluxFace::drawTime(const DateTime &time) {
    _display->setTextColor(GxEPD_BLACK);

    // Flux "snap" effect: the two digits of a line are not the same size.
    // Line 1 (hours) is small/large, line 2 (minutes) is large/small.
    // The size contrast comes from two font sizes (48pt vs 64pt), not from
    // setTextSize(): a 2x scale would make each line 182px tall and the two
    // stacked lines would not fit the 200px screen.
    drawLine(time.hour / 10, time.hour % 10,
             &resources::ROBOTO_CONDENSED_EXTRABOLD_48, &resources::ROBOTO_CONDENSED_EXTRABOLD_64, 96);
    drawLine(time.minute / 10, time.minute % 10,
             &resources::ROBOTO_CONDENSED_EXTRABOLD_64, &resources::ROBOTO_CONDENSED_EXTRABOLD_48, 196);
}

void FluxFace::drawLine(uint8_t d1, uint8_t d2, const GFXfont *f1, const GFXfont *f2, int16_t inkBottom) {
    char b1[2] = {static_cast<char>('0' + d1), '\0'};
    char b2[2] = {static_cast<char>('0' + d2), '\0'};

    // Measure both digits with their own font.
    _display->setFont(f1);
    int16_t x1, y1;
    uint16_t w1, h1;
    _display->getTextBounds(b1, 0, 0, &x1, &y1, &w1, &h1);

    _display->setFont(f2);
    int16_t x2, y2;
    uint16_t w2, h2;
    _display->getTextBounds(b2, 0, 0, &x2, &y2, &w2, &h2);

    // Pack the two digits side by side (tight 2px gap) and center the pair.
    const int16_t gap = 2;
    int16_t totalW = static_cast<int16_t>(w1 + gap + w2);
    int16_t startX = static_cast<int16_t>((WatchyDisplay::WIDTH - totalW) / 2);

    // Baseline alignment: both ink bottoms sit on inkBottom.
    _display->setFont(f1);
    _display->setCursor(static_cast<int16_t>(startX - x1), static_cast<int16_t>(inkBottom - (y1 + h1 - 1)));
    _display->print(b1);

    _display->setFont(f2);
    _display->setCursor(static_cast<int16_t>(startX + w1 + gap - x2), static_cast<int16_t>(inkBottom - (y2 + h2 - 1)));
    _display->print(b2);
}

void FluxFace::drawMenu(const ScreenInfo &screenInfo) {
    // Black band so the menu stays readable over the digits and the fill.
    _display->fillRect(0, 148, WatchyDisplay::WIDTH, WatchyDisplay::HEIGHT - 148, GxEPD_BLACK);

    _display->setTextColor(GxEPD_WHITE);

    _display->setFont(&resources::ROBOTO_CONDENSED_BOLD_15);
    int16_t x, y;
    uint16_t w, h;
    _display->getTextBounds(screenInfo.title.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 152);
    _display->print(screenInfo.title.c_str());

    _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
    _display->getTextBounds(screenInfo.description.c_str(), 0, 0, &x, &y, &w, &h);
    _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 172);
    _display->print(screenInfo.description.c_str());

    if (!screenInfo.description2.empty()) {
        _display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
        _display->getTextBounds(screenInfo.description2.c_str(), 0, 0, &x, &y, &w, &h);
        _display->setCursor(static_cast<int16_t>((WatchyDisplay::WIDTH - w) / 2) - x, 186);
        _display->print(screenInfo.description2.c_str());
    }
}