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
along with Yanchy.  If not, see <http://www.gnu.org/licenses/>.

*/
#include <Arduino.h>
#include "ShoppingResetOption.h"
#include "log.h"

static const char *TAG = "Shopping-Reset";
// Must match ShoppingViewOption's DONE_KEY.
static const char *DONE_KEY = "shoppingDone";

std::string ShoppingResetOption::getTitle() {
    return ">Reset";
}

std::string ShoppingResetOption::getDescription(const StackPage &stackPage) {
    (void)stackPage;
    return "Un-strike all";
}

void ShoppingResetOption::onNextButtonPressed() {}

void ShoppingResetOption::onPrevButtonPressed() {}

bool ShoppingResetOption::onSelectButtonPressed(const StackPage &stackPage) {
    (void)stackPage;
    // One-shot action: clear the strike flags, stay unselected.
    _nvs->erase(DONE_KEY);
    ESP_LOGI(TAG, "shopping strike flags cleared");
    return false;
}

void ShoppingResetOption::onBackButtonPressed() {}