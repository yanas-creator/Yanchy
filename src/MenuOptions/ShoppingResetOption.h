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

#ifndef YANCHY_SHOPPINGRESETOPTION_H
#define YANCHY_SHOPPINGRESETOPTION_H

#include <ArduinoNvs.h>
#include "AbstractOption.h"

// Menu option: un-strike every item of the shopping list. One-shot action on
// SELECT — clears the "shoppingDone" flag blob written by ShoppingViewOption.
class ShoppingResetOption : public AbstractOption {
public:
    explicit ShoppingResetOption(ArduinoNvs *nvs) : _nvs(nvs) {}

    std::string getTitle() override;
    std::string getDescription(const StackPage &stackPage) override;
    std::string getDescriptionLine2(const StackPage &stackPage) override;
    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

private:
    ArduinoNvs *_nvs;
};

#endif //YANCHY_SHOPPINGRESETOPTION_H