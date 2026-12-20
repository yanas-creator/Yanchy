// Minimal Print.h stub for host rendering harness.
// Provides the Print base class that Adafruit_GFX extends, with the full set of
// Arduino integer/float print+println overloads so calls like println(uint32_t)
// resolve unambiguously (matching real Arduino Print, which has a dedicated
// println(unsigned int) overload).
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include "Arduino.h"

class Print {
public:
    virtual size_t write(uint8_t) = 0;
    virtual size_t write(const uint8_t *buffer, size_t size) {
        size_t n = 0;
        for (size_t i = 0; i < size; i++) n += write(buffer[i]);
        return n;
    }

    size_t write(const char *str) {
        if (str == nullptr) return 0;
        return write(reinterpret_cast<const uint8_t *>(str), strlen(str));
    }
    size_t write(const char *buffer, size_t size) {
        return write(reinterpret_cast<const uint8_t *>(buffer), size);
    }

    // ---- print overloads (full Arduino integer/float set) ----
    size_t print(const char *str) { return write(str); }
    size_t print(char c) { return write(static_cast<uint8_t>(c)); }
    size_t print(unsigned char n) { char b[8]; int l = snprintf(b, sizeof(b), "%u", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(int n) { char b[16]; int l = snprintf(b, sizeof(b), "%d", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(unsigned int n) { char b[16]; int l = snprintf(b, sizeof(b), "%u", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(long n) { char b[24]; int l = snprintf(b, sizeof(b), "%ld", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(unsigned long n) { char b[24]; int l = snprintf(b, sizeof(b), "%lu", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(long long n) { char b[32]; int l = snprintf(b, sizeof(b), "%lld", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(unsigned long long n) { char b[32]; int l = snprintf(b, sizeof(b), "%llu", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(float n) { char b[32]; int l = snprintf(b, sizeof(b), "%.2f", n); return write(reinterpret_cast<const uint8_t *>(b), l); }
    size_t print(double n) { char b[32]; int l = snprintf(b, sizeof(b), "%.2f", n); return write(reinterpret_cast<const uint8_t *>(b), l); }

    // ---- println overloads (mirror the print set + newline) ----
    size_t println() { return write('\r'); }
    size_t println(const char *str) { size_t n = print(str); return n + write('\n'); }
    size_t println(char c) { size_t m = print(c); return m + write('\n'); }
    size_t println(unsigned char n) { size_t m = print(n); return m + write('\n'); }
    size_t println(int n) { size_t m = print(n); return m + write('\n'); }
    size_t println(unsigned int n) { size_t m = print(n); return m + write('\n'); }
    size_t println(long n) { size_t m = print(n); return m + write('\n'); }
    size_t println(unsigned long n) { size_t m = print(n); return m + write('\n'); }
    size_t println(long long n) { size_t m = print(n); return m + write('\n'); }
    size_t println(unsigned long long n) { size_t m = print(n); return m + write('\n'); }
    size_t println(float n) { size_t m = print(n); return m + write('\n'); }
    size_t println(double n) { size_t m = print(n); return m + write('\n'); }
};