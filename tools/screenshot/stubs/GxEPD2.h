// Host GxEPD2.h stub: Panel enum + color defines only.
#pragma once
#include <cstdint>

#define GxEPD_BLACK     0x0000
#define GxEPD_WHITE     0xFFFF
#define GxEPD_DARKGREY  0x7BEF
#define GxEPD_LIGHTGREY 0xC618

class GxEPD2 {
public:
    enum Panel {
        GDEW0102T4,
        GDEP015OC1,
        DEPG0150BN,
        GDEH0154D67,
        GDEW0154T8,
        GDE0213B1,
        GDEH0213B72,
    };
};