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

DriftOption::DriftOption(NTP *ntp, SmallRTC *smallRTC, ArduinoNvs *nvs)
    : _ntp(ntp), _smallRTC(smallRTC), _nvs(nvs) {}

std::string DriftOption::getTitle() {
    return ">Drift";
}

std::string DriftOption::getDescription(const StackPage& stackPage) {
    if (_wifiError) return "WiFi not set up";
    if (_ntpError)  return "NTP sync failed";

    bool correctionInProgress = (bool) _nvs->getInt("drift_status", 0);
    return correctionInProgress ? "End correction" : "Start correction";
}

void DriftOption::onNextButtonPressed() {}

void DriftOption::onPrevButtonPressed() {}

bool DriftOption::onSelectButtonPressed(const StackPage &stackPage) {
   bool correctionInProgress = _nvs->getInt("drift_status", 0);

   // Réinitialisation des erreurs au début de l'action
   _wifiError = false;
   _ntpError = false;

   // Rafraîchissement immédiat pour effacer l'ancienne erreur à l'écran
   extern Yanchy yanchy;
   yanchy.updateMenu();
   yanchy.getScreen().update(true);

   // 1. Vérification unifiée du Wi-Fi via WiFiHelper
   if (!WiFiHelper::hasStoredCredentials()) {
      _wifiError = true;
      yanchy.updateMenu();
      yanchy.getScreen().update(true);
      return false;
   }

   time_t ntpTime = _ntp->getTime();

   // 2. Vérification du succès de la récupération NTP
   if (ntpTime == 0 || ntpTime < 946684800) { // Before 01/01/2000 00:00:00
      ESP_LOGE("Drift", "ntp time failed!");
      _ntpError = true;
      _changed = false;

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
   } else {
        ESP_LOGI("Drift", "correction ended. time:%lld", ntpTime);
        _smallRTC->endDrift(time, false);

        // get raw values
        uint32_t driftCentiseconds = _smallRTC->getDrift(false);
        bool isFast = _smallRTC->isFastDrift(false); // true = in advance

        // Save exactly as expected by Yanchy.cpp
        _nvs->setInt("drift", driftCentiseconds);
        _nvs->setInt("drift_fast", (int32_t)(isFast ? 1 : 0));
   }

   _nvs->setInt("drift_status", (int32_t)(!correctionInProgress));
   _changed = true;

   return false;
}

void DriftOption::onBackButtonPressed() {}
