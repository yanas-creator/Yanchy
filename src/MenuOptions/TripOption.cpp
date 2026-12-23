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
#include "TripOption.h"
#include "Yanchy.h"
#include "resources.h"
#include "log.h"

static constexpr float STEP_LENGTH_M = 0.75f;
static constexpr uint32_t SAMPLE_INTERVAL_S = 10;
static constexpr float KMH_FACTOR = 3.6f;

// === Persistent variables ===
bool     TripOption::_running = false;
uint32_t TripOption::_lastStepCount = 0;
uint32_t TripOption::_totalSteps = 0;
time_t   TripOption::_startEpoch = 0;
time_t   TripOption::_lastUpdateEpoch = 0;
float    TripOption::_lastSpeed = 0.0f;

// === Final values of the last trip ===
float    TripOption::_finalAvgSpeed = 0.0f;
uint32_t TripOption::_finalElapsed = 0;
float    TripOption::_finalDistanceKm = 0.0f;

// === Global variables ===
bool tbSelected = false;

TripOption::TripOption(SmallRTC *rtc,BMA423 *accelerometer) : _rtc(rtc),_accelerometer(accelerometer) {}

std::string TripOption::getTitle() { return ">Trip"; }

std::string TripOption::getDescription(const StackPage &stackPage) {
    tbSelected = stackPage.selected;
    return "";
}

void TripOption::onNextButtonPressed() {}
void TripOption::onPrevButtonPressed() {}

bool TripOption::onSelectButtonPressed(const StackPage &stackPage) {
    if (!stackPage.selected) return true;

    if (!_running)
        startTrip();
    else
        stopTrip();

    return false;
}

void TripOption::onBackButtonPressed() {
    if (_running) stopTrip();
}

// === Trip management ===
void TripOption::startTrip() {
    tmElements_t now;
    _rtc->read(now);
    time_t epochNow = _rtc->doMakeTime(now);

    _running = true;
    _startEpoch = epochNow;
    _lastUpdateEpoch = epochNow;
    _lastStepCount = 0;
    if (!_accelerometer->getCounter(_lastStepCount)) {
        ESP_LOGW("Trip", "Step counter read failed at trip start, baseline=0");
    }
    _totalSteps = 0;
    _lastSpeed = 0.0f;

    // reset the old final values
    _finalAvgSpeed = 0.0f;
    _finalElapsed = 0;
    _finalDistanceKm = 0.0f;

    ESP_LOGI("Trip", "Trip started at %ld", (long)_startEpoch);
}

void TripOption::stopTrip() {
    if (!_running) return;

    // Compute the values before setting _running to false
    uint32_t elapsed = getElapsedTime();  // still "running"
    float distKm = (_totalSteps * STEP_LENGTH_M) / 1000.0f;
    float avg = (elapsed > 0) ? (distKm * 3600.0f / elapsed) : 0.0f;

    // Save the final values
    _finalElapsed = elapsed;
    _finalDistanceKm = distKm;
    _finalAvgSpeed = avg;

    // Stop the trip
    _running = false;

    ESP_LOGI("Trip", "Trip stopped. Distance=%.2f km Avg=%.2f km/h Time=%lu s",
             _finalDistanceKm, _finalAvgSpeed, _finalElapsed);
}

void TripOption::updateTripData() {
    if (!_running) return;

    tmElements_t now;
    _rtc->read(now);
    time_t epochNow = _rtc->doMakeTime(now);

    if (epochNow - _lastUpdateEpoch < SAMPLE_INTERVAL_S) return;

    uint32_t currentSteps = _lastStepCount;
    bool readOk = _accelerometer->getCounter(currentSteps);
    uint32_t deltaSteps = 0;
    if (readOk) {
        if (currentSteps < _lastStepCount) {
            // The BMA423 counter was reset by the daily end-of-sleep reset
            // (Yanchy::updateData). Rebaseline to 0 so steps counted after the
            // reset are kept; the steps between the last sample and the reset
            // are unrecoverable (bounded by one sample interval).
            _lastStepCount = 0;
        }
        deltaSteps = currentSteps - _lastStepCount;
        _lastStepCount = currentSteps;
    } else {
        ESP_LOGW("Trip", "Step counter read failed, sample skipped");
    }

    float distance_m = deltaSteps * STEP_LENGTH_M;
    _lastSpeed = (distance_m / (epochNow - _lastUpdateEpoch)) * KMH_FACTOR;

    _totalSteps += deltaSteps;
    _lastUpdateEpoch = epochNow;

    ESP_LOGI("Trip", "Δsteps=%lu Δt=%ld speed=%.2f km/h",
             (unsigned long)deltaSteps, (long)(epochNow - _lastUpdateEpoch), _lastSpeed);
}

// === Computations ===
uint32_t TripOption::getElapsedTime() const {
    if (_running) {
        tmElements_t now;
        _rtc->read(now);
        return _rtc->doMakeTime(now) - _startEpoch;
    }
    return _finalElapsed;
}

float TripOption::getTotalDistanceKm() const {
    if (_running)
        return (_totalSteps * STEP_LENGTH_M) / 1000.0f;
    return _finalDistanceKm;
}

float TripOption::getAverageSpeed() const {
    uint32_t elapsed = getElapsedTime();
    if (elapsed == 0) return 0.0f;

    if (_running) {
        float total_m = _totalSteps * STEP_LENGTH_M;
        return (total_m / elapsed) * KMH_FACTOR;
    }
    return _finalAvgSpeed;
}

// === UI ===
void TripOption::drawMenuEntry(Adafruit_GFX* display, int16_t x, int16_t y, bool selected, uint16_t fg, uint16_t bg) {
    updateTripData();

    int bx = x + 30;
    int by = y + 35;

    display->setFont(&resources::ROBOTO_CONDENSED_BOLD_8);
    display->setTextColor(fg);

    if (tbSelected) {
//        display->setCursor(x + 125, y + 22);
//        display->print(_running ? ":running" : ":stopped");
        if(_running) {
           display->drawBitmap(x, y, resources::HUMAN_WALK_IMAGE, 32, 32, fg);
        } else {
          display->drawBitmap(x, y, resources::HUMAN_STAND_IMAGE, 32, 32, fg);
          }

        // instantaneous speed
        display->setFont(&resources::ROBOTO_CONDENSED_BOLD_22);
        display->setCursor(bx + 10, by + 30);
        char buf[64];
        snprintf(buf, sizeof(buf), "%.2f", _lastSpeed);
        display->print(buf);
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_6);
        display->setCursor(bx + 10, by - 5);
        display->print("Km/h");


        // average speed 
        display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_8);
        display->setCursor(bx + 100, by );
        snprintf(buf, sizeof(buf), "%.2f", getAverageSpeed());
        display->print(buf);


        // distance
        float dist = getTotalDistanceKm();
        display->setCursor(bx + 100, by +16);
        snprintf(buf, sizeof(buf), "%.3fkm", dist);
        display->print(buf);


        // duration
        uint32_t elapsed = getElapsedTime();
        uint16_t mins = elapsed / 60;
        uint8_t secs = elapsed % 60;

        display->setCursor(bx + 100, by +32);
        snprintf(buf, sizeof(buf), "%.02d:%02d", mins,secs);
        display->print(buf);

    } else {
            display->setFont(&resources::ROBOTO_CONDENSED_REGULAR_10);
            display->setCursor(bx +20, by + 15);
            display->print("Trip summary");
    }
}
