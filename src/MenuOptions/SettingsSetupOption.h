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
#ifndef YANCHY_SETTINGSSETUPOPTION_H
#define YANCHY_SETTINGSSETUPOPTION_H

#include "AbstractOption.h"
#include <string>

// Configuration portal for local settings (GPS, timezone, sleep window):
// the watch opens an access point "Yanchy-Settings", a captive portal
// lets the user enter values, stored in NVS (see SettingsHelper).
class SettingsSetupOption : public AbstractOption {
public:
    SettingsSetupOption() = default;

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override {}

private:
    void runConfigPortal();

    std::string _status;   // message shown during / after the portal
};

#endif // YANCHY_SETTINGSSETUPOPTION_H
