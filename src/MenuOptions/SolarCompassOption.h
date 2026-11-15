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
    float computeSunAzimuthDeg();   // 0 = Nord, 90 = Est, 180 = Sud, 270 = Ouest
    float computeSunAltitudeDeg();  // pour indiquer si le Soleil est assez haut

    RTC_DATA_ATTR static bool _active;
};
