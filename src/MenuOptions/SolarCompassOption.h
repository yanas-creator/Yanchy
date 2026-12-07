/*
This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>
*/
#pragma once

#include "AbstractOption.h"
#include <Adafruit_GFX.h>

class SolarCompassOption : public AbstractOption {
public:
    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage& stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) override;

    static bool isRunning();

private:
    void drawFullScreen(Adafruit_GFX* display);
    float computeSunAzimuthDeg();   // 0 = North, 90 = East, 180 = South, 270 = West
    float computeSunAltitudeDeg();  // to check whether the Sun is high enough

    RTC_DATA_ATTR static bool _active;
};
