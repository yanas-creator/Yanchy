/*
This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>
*/
#ifndef YANCHY_METEOOPTION_H
#define YANCHY_METEOOPTION_H

#include "AbstractOption.h"
#include "MeteoCache.h"
#include <Adafruit_GFX.h>
#include <string>

// Displays the weather cache offline (no WiFi).
class MeteoOption : public AbstractOption {
public:
    MeteoOption() = default;

    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage& stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected) override;

    static bool isRunning() { return _active; }

private:
    void drawFullScreen(Adafruit_GFX* display);
    static const char* weatherLabel(int weatherId);

    MeteoCacheData _data{};
    bool _hasData = false;

    RTC_DATA_ATTR static bool _active;
};

#endif
