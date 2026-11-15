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
#include "RebootOption.h"
#include "Yanchy.h"
#include <TimeLib.h>
#include <esp_system.h>
#include <Arduino.h>

RebootOption::RebootOption(SmallRTC *smallRTC, ArduinoNvs *nvs) 
    : _smallRTC(smallRTC), _nvs(nvs), _rebooting(false) {}

std::string RebootOption::getTitle() {
    return ">Reboot";
}

std::string RebootOption::getDescription(const StackPage& stackPage) {
    if (_rebooting) return "Rebooting ...";
    return "Restart device";
}

bool RebootOption::onSelectButtonPressed(const StackPage &stackPage) {
    Serial.println("Rebooting...");

    _rebooting = true;

    // 1. Met à jour le ScreenInfo pour que le menu affiche "Rebooting..."
    extern Yanchy yanchy;
    yanchy.updateMenu(); 

    // 2. Force l'affichage SANS attendre la fin du rafraîchissement
    yanchy.getScreen().update(true);

    tmElements_t now;
    _smallRTC->read(now);
    time_t rebootBootTime = SmallRTC::doMakeTime(now);

    _nvs->setInt("first_boot", static_cast<int32_t>(rebootBootTime));

    delay(100);
    ESP.restart();
    return false;
}
