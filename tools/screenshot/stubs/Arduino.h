// Minimal Arduino.h stub for host rendering harness.
// Provides only what Adafruit_GFX + GxEPD2 shims need. No ESP32 HAL.
#pragma once

// Adafruit_GFX.h branches on ARDUINO >= 100; define it so we take the modern
// Arduino.h/Print.h path instead of the legacy WProgram.h one.
#ifndef ARDUINO
#define ARDUINO 10600
#endif

#include <cstdint>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <string>

// Arduino type aliases
typedef uint8_t byte;
typedef bool boolean;

// Minimal Arduino String. Adafruit_GFX.h declares a getTextBounds(const String&)
// overload and Adafruit_GFX.cpp defines it (uses length()/c_str()), so String
// must be a complete type even though the faces themselves use std::string.
class String {
public:
    String() {}
    String(const char* s) : _s(s ? s : "") {}
    String(const std::string& s) : _s(s) {}
    unsigned int length() const { return static_cast<unsigned int>(_s.size()); }
    const char* c_str() const { return _s.c_str(); }
    operator const char*() const { return _s.c_str(); }
    String& operator+=(const char* s) { _s += s; return *this; }
    String& operator+=(char c) { _s += c; return *this; }
    String& operator+=(const String& o) { _s += o._s; return *this; }
    bool operator==(const char* s) const { return _s == s; }
    bool operator==(const String& o) const { return _s == o._s; }
private:
    std::string _s;
};

#ifndef PROGMEM
#define PROGMEM
#endif
// ESP32 memory-section attributes (RTC/DRAM/IRAM). On host they are no-ops.
#ifndef RTC_DATA_ATTR
#define RTC_DATA_ATTR
#endif
#ifndef DRAM_ATTR
#define DRAM_ATTR
#endif
#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(addr) (*(const unsigned char *)(addr))
#endif
#ifndef pgm_read_word
#define pgm_read_word(addr) (*(const unsigned short *)(addr))
#endif
#ifndef pgm_read_dword
#define pgm_read_dword(addr) (*(const unsigned long *)(addr))
#endif
#ifndef pgm_read_pointer
#define pgm_read_pointer(addr) ((void *)pgm_read_dword(addr))
#endif

// NOTE: min/max are NOT defined here. Adafruit_GFX.cpp defines its own `min`
// macro internally, and the faces use qualified std::max. Defining min/max as
// macros here would be textually substituted into libstdc++ template bodies
// (std::string, string_view) and break them.
#ifndef constrain
#define constrain(amt, low, high) ((amt) < (low) ? (low) : ((amt) > (high) ? (high) : (amt)))
#endif
#ifndef PI
#define PI 3.1415926535897932384626433832795
#endif
// NOTE: PI_F is NOT defined here. AnalogFace.cpp declares its own
// `static const float PI_F`, so a PI_F macro would collide with it.
#ifndef HIGH
#define HIGH 1
#endif
#ifndef LOW
#define LOW 0
#endif
#ifndef INPUT
#define INPUT 0
#endif
#ifndef OUTPUT
#define OUTPUT 1
#endif
#ifndef radians
#define radians(deg) ((deg) * PI / 180.0)
#endif
#ifndef degrees
#define degrees(rad) ((rad) * 180.0 / PI)
#endif
#ifndef sq
#define sq(x) ((x) * (x))
#endif

// Time stubs (no-ops on host)
inline unsigned long millis() { return 0; }
inline unsigned long micros() { return 0; }
inline void delay(unsigned long) {}
inline void delayMicroseconds(unsigned int) {}
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t, uint8_t) {}
inline int digitalRead(uint8_t) { return 0; }
inline int analogRead(uint8_t) { return 0; }
inline long analogReadMilliVolts(uint8_t) { return 0; }
inline void randomSeed(unsigned long) {}
inline long random(long a, long b) { (void)a; (void)b; return a; }
inline long map(long x, long in_min, long in_max, long out_min, long out_max) {
    (void)in_min; (void)in_max; (void)out_min; (void)out_max; return x;
}

// Flash string helper (Adafruit GFX uses __FlashStringHelper in overloads)
class __FlashStringHelper;
#define F(str) (reinterpret_cast<const __FlashStringHelper *>(str))