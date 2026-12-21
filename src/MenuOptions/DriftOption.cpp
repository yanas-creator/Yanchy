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
#include "DriftOption.h"
#include "Yanchy.h"
#include "WiFiHelper.h"
#include <inttypes.h>

DriftOption::DriftOption(NTP *ntp, SmallRTC *smallRTC, ArduinoNvs *nvs)
    : _ntp(ntp), _smallRTC(smallRTC), _nvs(nvs) {}

std::string DriftOption::getTitle() {
    return ">Drift";
}

std::string DriftOption::getDescription(const StackPage& stackPage) {
    if (_wifiError) return "WiFi not set up";
    if (_ntpError)  return "NTP sync failed";
    if (_driftError) return "Drift lost, restart";
    if (_starting) return "Starting drift...";

    bool correctionInProgress = (bool) _nvs->getInt("drift_status", 0);
    // "Keep measuring" is informational: only while the minimum duration is
    // not yet reached, so it cannot stay stale after the 7 days elapse.
    if (_waitingInfo && correctionInProgress && remainingSeconds() > 0)
        return "Keep measuring";
    return correctionInProgress ? "Measuring..." : "Start correction";
}

int64_t DriftOption::minDurationSec() {
    int hours = _nvs->getInt("drift_min_hours",
                             static_cast<int32_t>(DRIFT_DEFAULT_MIN_HOURS));
    if (hours < 1) hours = 1;
    if (hours > 30 * 24) hours = 30 * 24; // sanity cap
    return static_cast<int64_t>(hours) * 3600;
}

int64_t DriftOption::remainingSeconds() {
    int64_t start = _nvs->getInt("drift_start", 0);
    if (start == 0) return -1;
    tmElements_t nowTm;
    _smallRTC->read(nowTm);
    int64_t now = SmallRTC::doMakeTime(nowTm);
    return minDurationSec() - (now - start);
}

std::string DriftOption::getDescriptionLine2(const StackPage& stackPage) {
    bool correctionInProgress = (bool) _nvs->getInt("drift_status", 0);
    if (!correctionInProgress) return "";

    // Correction in progress: show the remaining measurement time.
    // Distinguish "no start recorded" (drift_start == 0) from "duration
    // reached or passed" (remaining <= 0): the latter must show
    // "Select to save drift" instead of vanishing.
    int64_t start = _nvs->getInt("drift_start", 0);
    if (start == 0) return "";             // genuinely no start recorded
    int64_t remaining = remainingSeconds();
    if (remaining <= 0) return "Select to save drift";

    char buffer[32];
    if (remaining < 3600) {
        // Less than one hour left: show minutes instead of "0d 00h"
        snprintf(buffer, sizeof(buffer), "%lldm left", (long long)(remaining / 60));
    } else {
        snprintf(buffer, sizeof(buffer), "%lldd %02lldh left",
                 (long long)(remaining / 86400),
                 (long long)((remaining % 86400) / 3600));
    }
    return std::string(buffer);
}

void DriftOption::onNextButtonPressed() {}

void DriftOption::onPrevButtonPressed() {}

bool DriftOption::onSelectButtonPressed(const StackPage &stackPage) {
   bool correctionInProgress = _nvs->getInt("drift_status", 0);

   // Reset errors at the start of the action
   _wifiError = false;
   _ntpError = false;
   _driftError = false;
   _waitingInfo = false;

   // Immediate refresh to clear the old error from the screen
   extern Yanchy yanchy;
   yanchy.updateMenu();
   yanchy.getScreen().update(true);

   // 0. If a correction is in progress but the minimum duration is not
   // reached yet, just inform the user: no WiFi/NTP call needed.
   if (correctionInProgress && remainingSeconds() > 0) {
        ESP_LOGW("Drift", "too early to end the correction (min %lldh)",
                 (long long)(minDurationSec() / 3600));
        // Informational message: show the remaining time instead of
        // a generic error, so the user knows when they can end it.
        _waitingInfo = true;
        yanchy.updateMenu();
        yanchy.getScreen().update(true);
        return false;
   }

   // 1. Unified Wi-Fi check via WiFiHelper
   if (!WiFiHelper::hasStoredCredentials()) {
      _wifiError = true;
      yanchy.updateMenu();
      yanchy.getScreen().update(true);
      return false;
   }

   // Intermediate message while the NTP sync runs (a few seconds)
   _starting = true;
   yanchy.updateMenu();
   yanchy.getScreen().update(true);

   time_t ntpTime = _ntp->getTime();
   _starting = false;

   // 2. Check that the NTP fetch succeeded
   if (ntpTime == 0 || ntpTime < 946684800) { // Before 01/01/2000 00:00:00
      ESP_LOGE("Drift", "ntp time failed!");
      _ntpError = true;

      yanchy.updateMenu();
      yanchy.getScreen().update(true);
      return false;
   }

   tmElements_t time;
   _ntp->doBreakTime(ntpTime, time);

   ESP_LOGI("Drift", "Time synchronized : %d %02d/%02d/%04d %02d:%02d:%02d",
    time.Wday, time.Day, time.Month, time.Year, time.Hour, time.Minute, time.Second);

   if (!correctionInProgress) {
        ESP_LOGI("Drift", "correction started. time:%lld", ntpTime);
        _smallRTC->beginDrift(time, false);
        _nvs->setInt("drift_status", (int32_t)1);
        _nvs->setInt("drift_start", (int64_t)ntpTime);
   } else {
        // endDrift() silently does nothing if the measurement was invalidated
        // (NTP sync during the correction, power loss...). Detect it and
        // report an error instead of saving a bogus zero drift.
        if (!_smallRTC->checkingDrift(false)) {
            ESP_LOGE("Drift", "drift measurement lost (invalidated or power loss)");
            _driftError = true;
            _nvs->setInt("drift_status", (int32_t)0);
            _nvs->setInt("drift_start", (int64_t)0);
            yanchy.updateMenu();
            yanchy.getScreen().update(true);
            return false;
        }

        ESP_LOGI("Drift", "correction ended. time:%lld", ntpTime);
        _smallRTC->endDrift(time, false);

        // get raw values
        uint32_t driftCentiseconds = _smallRTC->getDrift(false);
        bool isFast = _smallRTC->isFastDrift(false); // true = in advance

        // Save exactly as expected by Yanchy.cpp
        _nvs->setInt("drift", driftCentiseconds);
        _nvs->setInt("drift_fast", (int32_t)(isFast ? 1 : 0));
        _nvs->setInt("drift_status", (int32_t)0);
        _nvs->setInt("drift_start", (int64_t)0);
        ESP_LOGI("Drift", "drift saved: %" PRIu32 " cs/h, %s",
                 driftCentiseconds, isFast ? "fast" : "slow");
   }

   return false;
}

void DriftOption::onBackButtonPressed() {}
