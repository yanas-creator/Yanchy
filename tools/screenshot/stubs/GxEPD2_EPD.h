// Host GxEPD2_EPD.h stub: minimal base class, no pure virtuals, empty bodies.
// The real Watchy/Display.h extends this; on host we never talk to SPI, so all
// controller methods are no-ops. WIDTH/HEIGHT/panel are provided by the derived
// WatchyDisplay (real header), not here.
#pragma once
#include <cstdint>
#include "Arduino.h"
#include "SPI.h"
#include "GxEPD2.h"

class GxEPD2_EPD {
public:
    GxEPD2_EPD(int16_t cs, int16_t dc, int16_t rst, int16_t busy, int16_t busy_level = 0,
               uint32_t busy_timeout = 5000, uint16_t w = 200, uint16_t h = 200,
               GxEPD2::Panel p = GxEPD2::GDEH0154D67, bool c = false, bool pu = true, bool fpu = true)
        : _cs(cs), _dc(dc), _rst(rst), _busy(busy), _busy_level(busy_level),
          _busy_timeout(busy_timeout) {}
    virtual ~GxEPD2_EPD() = default;

    virtual void init(uint32_t = 0) {}
    virtual void init(uint32_t, bool, uint16_t = 10, bool = false) {}
    virtual void end() {}
    virtual void clearScreen(uint8_t = 0xFF) {}
    virtual void writeScreenBuffer(uint8_t = 0xFF) {}
    virtual void writeImage(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                            bool = false, bool = false, bool = false) {}
    virtual void writeImageForFullRefresh(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                                          bool = false, bool = false, bool = false) {}
    virtual void writeImageToPrevious(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                                      bool = false, bool = false, bool = false) {}
    virtual void writeImagePart(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                                int16_t, int16_t, int16_t, int16_t,
                                bool = false, bool = false, bool = false) {}
    virtual void writeScreenBufferAgain(uint8_t = 0xFF) {}
    virtual void writeImageAgain(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                                 bool = false, bool = false, bool = false) {}
    virtual void writeImagePartAgain(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                                     int16_t, int16_t, int16_t, int16_t,
                                     bool = false, bool = false, bool = false) {}
    virtual void writeNative(const uint8_t*, const uint8_t*, int16_t, int16_t, int16_t, int16_t,
                             bool = false, bool = false, bool = false) {}
    virtual void drawImage(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                            bool = false, bool = false, bool = false) {}
    virtual void drawImagePart(const uint8_t[], int16_t, int16_t, int16_t, int16_t,
                               int16_t, int16_t, int16_t, int16_t,
                               bool = false, bool = false, bool = false) {}
    virtual void drawNative(const uint8_t*, const uint8_t*, int16_t, int16_t, int16_t, int16_t,
                            bool = false, bool = false, bool = false) {}
    virtual void refresh(bool = false) {}
    virtual void refresh(int16_t, int16_t, int16_t, int16_t) {}
    virtual void powerOff() {}
    virtual void hibernate() {}
    virtual void setPaged() {}
    virtual void selectFastFullUpdate(bool) {}
    virtual void drawNativeColors() {}
    virtual void writeDemoBitmap(const uint8_t*, const uint8_t*, int16_t, int16_t, int16_t, int16_t,
                                 int16_t = 0, bool = false, bool = false) {}
    virtual void drawDemoBitmap(const uint8_t*, const uint8_t*, int16_t, int16_t, int16_t, int16_t,
                                int16_t = 0, bool = false, bool = false) {}

    void setBusyCallback(void (*)(const void*), const void* = 0) {}
    void enableRead(int16_t, int16_t) {}
    void selectSPI(SPIClass&, SPISettings) {}

    static inline uint16_t gx_uint16_min(uint16_t a, uint16_t b) { return a < b ? a : b; }
    static inline uint16_t gx_uint16_max(uint16_t a, uint16_t b) { return a > b ? a : b; }

protected:
    int16_t _cs, _dc, _rst, _busy, _busy_level;
    uint32_t _busy_timeout;
};