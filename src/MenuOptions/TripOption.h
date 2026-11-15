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
#ifndef YANCHY_TRIPOPTION_H
#define YANCHY_TRIPOPTION_H

#include "AbstractOption.h"
#include <SmallRTC.h>
#include <string>
#include <Adafruit_GFX.h>
#include "Watchy/bma.h"

class TripOption : public AbstractOption {
public:

    explicit TripOption(SmallRTC *rtc, BMA423 *accelerometer);

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

    void drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected);

    static bool isRunning() { return _running;}

private:
    void startTrip();
    void stopTrip();
    void updateTripData(); 
    std::string formatTripInfo() const;

    float getAverageSpeed() const;
    uint32_t getElapsedTime() const;
    float getTotalDistanceKm() const;

private:
    SmallRTC* _rtc;
    BMA423* _accelerometer;

    // Données persistantes
    RTC_DATA_ATTR static bool     _running;
    RTC_DATA_ATTR static uint32_t _lastStepCount;
    RTC_DATA_ATTR static uint32_t _totalSteps;
    RTC_DATA_ATTR static time_t _startEpoch;
    RTC_DATA_ATTR static time_t _lastUpdateEpoch;
    RTC_DATA_ATTR static float    _lastSpeed;

    // Dernier trip sauvegardé
    RTC_DATA_ATTR static float _finalAvgSpeed;
    RTC_DATA_ATTR static uint32_t _finalElapsed;
    RTC_DATA_ATTR static float _finalDistanceKm;

};

#endif // YANCHY_TRIPOPTION_H
