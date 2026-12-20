// Minimal SPI.h stub for host rendering harness. GxEPD2_EPD.h includes it
// but the host display never talks to real SPI.
#pragma once
#include <cstdint>

class SPISettings {
public:
    SPISettings() = default;
    SPISettings(uint32_t, uint8_t = 0, uint8_t = 0) {}
};

class SPIClass {
public:
    void begin(int8_t, int8_t = -1, int8_t = -1) {}
    void end() {}
    void transfer(uint8_t, uint8_t = 0) {}
    void transfer(const uint8_t *, size_t, uint8_t *) {}
};

#ifndef MSBFIRST
#define MSBFIRST 1
#endif
#ifndef LSBFIRST
#define LSBFIRST 0
#endif