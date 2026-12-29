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
#include "ShoppingPutOption.h"
#include "TextPortal.h"

ShoppingPutOption::ShoppingPutOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string ShoppingPutOption::getTitle() {
    return ">Put List";
}

std::string ShoppingPutOption::getDescription(const StackPage &stackPage) {
    if (!_status.empty()) return _status;
    return "AP: Yanchy";
}

bool ShoppingPutOption::onSelectButtonPressed(const StackPage &stackPage) {
    runConfigPortal();
    return false;
}

void ShoppingPutOption::runConfigPortal() {
    // Same browser-editor portal as Notes: no timeout (an editing session must
    // not be cut) and pre-fill so an existing list can be edited. Accepted
    // residuals: an abandoned portal keeps the watch awake; the open AP exposes
    // the list via GET / (low softAP range keeps this to physical proximity).
    runTextPortal({_nvs, "shopping", "Shopping List", "SHOPPING-PUT", true, 0, &_status});
}