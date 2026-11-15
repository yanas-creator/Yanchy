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
#ifndef YANCHY_ACCELPARSER_H
#define YANCHY_ACCELPARSER_H

#include <Arduino.h>
#include "Watchy/bma.h"

class AccelParser {
public:
    struct Vector3 {
        float x = 0;
        float y = 0;
        float z = 0;
    };

    enum Orientation {
        FACE_UP,
        FACE_DOWN,
        LEFT_EDGE,
        RIGHT_EDGE,
        TOP_EDGE,
        BOTTOM_EDGE,
    };

    static Vector3 normalizeAccel(const Accel &data);

    static Orientation normalizeOrientation(const Vector3 &vec3);
    static Orientation normalizeOrientation(const Accel &data);

private:
    static bool isWithinRange(float angle, float centerPoint);
};


#endif //YANCHY_ACCELPARSER_H
