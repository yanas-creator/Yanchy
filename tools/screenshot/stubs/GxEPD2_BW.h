// Host GxEPD2_BW.h: a minimal stand-in for the vendored GxEPD2_BW template.
// It extends the REAL Adafruit_GFX (so setFont/print/drawBitmap/fillRect/...
// are the genuine rendering code) and keeps a 200x200 1-bit framebuffer that
// drawPixel() writes into, exactly like the real GxEPD2_BW::drawPixel.
// The WatchyDisplay type parameter is only used for its static WIDTH/HEIGHT;
// we never instantiate it on host, so no SPI/controller code is needed.
#pragma once
#include <cstdint>
#include <cstring>
#include <Adafruit_GFX.h>
#include "GxEPD2.h"
#include "GxEPD2_EPD.h"

#ifndef WAVE1681_BYTES
#define WAVE1681_BYTES 153
#endif

template <class GxEPD2_Type, uint16_t PAGE_HEIGHT = 200>
class GxEPD2_BW : public Adafruit_GFX {
public:
    static const uint16_t WIDTH = 200;
    static const uint16_t HEIGHT = 200;
    static const uint16_t WIDTH_VISIBLE = 200;

    // 200x200 1-bit framebuffer, MSB-first per byte, 25 bytes/row -> 5000 bytes
    uint8_t _buffer[WIDTH * HEIGHT / 8];

    GxEPD2_BW() : Adafruit_GFX(WIDTH, HEIGHT) {
        // Real panels start white (0xFF); our bit convention: 1 = white.
        memset(_buffer, 0xFF, sizeof(_buffer));
    }

    // Mirrors GxEPD2_BW::drawPixel: color truthy (GxEPD_WHITE) -> set bit,
    // color falsy (GxEPD_BLACK) -> clear bit. Bit 7 = leftmost pixel.
    void drawPixel(int16_t x, int16_t y, uint16_t color) override {
        if (x < 0 || x >= WIDTH || y < 0 || y >= HEIGHT) return;
        uint32_t i = x / 8 + uint32_t(y) * (WIDTH / 8);
        if (color)
            _buffer[i] |= (1 << (7 - x % 8));
        else
            _buffer[i] &= (0xFF ^ (1 << (7 - x % 8)));
    }

    uint8_t* buffer() { return _buffer; }
    uint32_t bufferSize() { return sizeof(_buffer); }

    // No-op on host: nothing is pushed to a real panel.
    void display(bool partial_update_mode = false) { (void)partial_update_mode; }
    void setFullWindow() {}
    void init(uint32_t = 0) {}
    void clearScreen(uint8_t = 0xFF) { memset(_buffer, 0xFF, sizeof(_buffer)); }
    void powerOff() {}
    void hibernate() {}

    // GreyStyle / faces may call these; harmless no-ops or real fills.
    void resetTopUp() {}
    bool loadFastWaveform() { return true; }
    bool fastDiffEnabled = false;
    bool fastTopUpEnabled = false;
    uint8_t topupBb = 0;
    uint8_t topupWw = 0;
    bool invertOutput = false;
    bool darkBorder = false;
};