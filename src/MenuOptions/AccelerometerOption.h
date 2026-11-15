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
#ifndef YANCHY_ACCELEROMETEROPTION_H
#define YANCHY_ACCELEROMETEROPTION_H

#include <sstream>
#include "AbstractOption.h"
#include "Watchy/bma.h"
#include "AccelParser.h"

class AccelerometerOption : public AbstractOption {
public:
    explicit AccelerometerOption(BMA423* accelerometer) : _accelerometer(accelerometer) {}

    std::string getTitle() override {
        return ">Accel";
    }

    std::string getDescription(const StackPage& stackPage) override {
        Accel data;

        if (!_accelerometer->getAccel(data)) {
            return "Couldn't get accelerometer data";
        }

        AccelParser::Vector3 angles = AccelParser::normalizeAccel(data);

        std::ostringstream text;
        text.precision(2);
        text
            << "X: "
            << angles.x
            << "° Y: "
            << angles.y
            << "° Z: "
            << angles.z
            << "°"
        ;

        return text.str();
    }

    void onNextButtonPressed() override {}

    void onPrevButtonPressed() override {}

    bool onSelectButtonPressed(const StackPage &stackPage) override { return false; }

    void onBackButtonPressed() override {}

private:
    BMA423* _accelerometer;
};


#endif //YANCHY_ACCELEROMETEROPTION_H
