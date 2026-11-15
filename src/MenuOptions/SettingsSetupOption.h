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

// Portail de configuration des paramètres locaux (GPS, fuseau, sommeil) :
// la montre ouvre un point d'accès "Yanchy-Settings", un portail captif
// permet de saisir les valeurs, enregistrées dans la NVS (voir SettingsHelper).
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

    std::string _status;   // message affiché pendant / après le portail
};

#endif // YANCHY_SETTINGSSETUPOPTION_H
