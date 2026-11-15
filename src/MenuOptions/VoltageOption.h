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
#ifndef YANCHY_VOLTAGEOPTION_H
#define YANCHY_VOLTAGEOPTION_H

#include <ios>
#include <sstream>
#include <esp32-hal-adc.h>
#include "AbstractOption.h"
#include "defines.h"

class VoltageOption : public AbstractOption {
public:
    std::string getTitle() override {
        return ">Voltage";
    }

    std::string getDescription(const StackPage& stackPage) override {
        float voltage = static_cast<float>(analogReadMilliVolts(BATT_ADC_PIN)) / 1000.0f * 2.0f;
        std::ostringstream out;
        out.precision(2);
        out << std::fixed << voltage;
        return out.str() + " V";
    }

    void onNextButtonPressed() override {}

    void onPrevButtonPressed() override {}

    bool onSelectButtonPressed(const StackPage &stackPage) override { return false;}

    void onBackButtonPressed() override {}
};


#endif //YANCHY_VOLTAGEOPTION_H
