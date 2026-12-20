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
#ifndef YANCHY_VIEWQRCODEOPTION_H
#define YANCHY_VIEWQRCODEOPTION_H

#include "AbstractOption.h"
#include "ArduinoNvs.h"

class ViewQRCodeOption : public AbstractOption {
public:
    explicit ViewQRCodeOption(ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX *display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) override;

private:
    void drawQRCode(Adafruit_GFX *display);

    ArduinoNvs *_nvs;
    // RTC_DATA_ATTR: survives deep sleep so the full-screen QR view is still
    // active on the capture wake (same pattern as Meteo/Tide/SolarCompass).
    RTC_DATA_ATTR static bool _active;
};

#endif
