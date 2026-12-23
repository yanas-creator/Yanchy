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
#include "VaultPutOption.h"
#include "TextPortal.h"

VaultPutOption::VaultPutOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string VaultPutOption::getTitle() {
    return ">Put in Vault";
}

std::string VaultPutOption::getDescription(const StackPage &stackPage) {
    if (!_status.empty()) return _status;
    return "AP: Yanchy";
}

bool VaultPutOption::onSelectButtonPressed(const StackPage &stackPage) {
    runConfigPortal();
    return false;
}

void VaultPutOption::runConfigPortal() {
    // Expires after 5 minutes so a forgotten portal cannot drain the battery.
    runTextPortal({_nvs, "vault", "Vault", "VAULT-PUT", false, 5UL * 60UL * 1000UL, &_status});
}