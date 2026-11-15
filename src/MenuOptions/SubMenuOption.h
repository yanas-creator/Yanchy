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
#ifndef YANCHY_SUBMENUOPTION_H
#define YANCHY_SUBMENUOPTION_H

#include <functional>
#include <utility>
#include "AbstractOption.h"

class SubMenuOption : public AbstractOption {
public:
    SubMenuOption(std::string title, std::string description, std::function<bool()> selectCallback) :
        _title(std::move(title)), _description(std::move(description)), _selectCallback(std::move(selectCallback)) {};

    std::string getTitle() override {
        return _title;
    }

    std::string getDescription(const StackPage& stackPage) override {
        return _description;
    }

    void onNextButtonPressed() override {}

    void onPrevButtonPressed() override {}

    bool onSelectButtonPressed(const StackPage &stackPage) override {
        return _selectCallback();
    }

    void onBackButtonPressed() override {}

private:
    std::string _title;
    std::string _description;
    std::function<bool()> _selectCallback;
};

#endif //YANCHY_SUBMENUOPTION_H
