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
along with Yanchy.  If not, see <https://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_CAPTURE_CHORD_H
#define YANCHY_CAPTURE_CHORD_H

#include <Arduino.h>
#include <GxEPD2_BW.h>
#include "Watchy/Display.h"
#include "defines.h"

// In-game screenshot capture: the awake game loops never return to
// handleWakeUp(), so the Back+Select held-2s chord that arms capture mode on a
// normal wake is invisible to them. These free helpers let every loop (and the
// FastWave tuning app, which has no Yanchy instance) run the same blocking
// detection and dump the framebuffer it is already drawing. Back+Select is
// unused by every game loop, so the chord can be intercepted without stealing
// any existing control.

// Base64-encode `len` bytes from `data` onto the serial port, 72 chars/line.
// ASCII-only so it survives the serial link cleanly (unlike raw hex or binary).
// Standard alphabet, '=' padding for the trailing partial group.
inline void sendBase64Serial(const uint8_t *data, uint32_t len) {
    static const char alphabet[] =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char line[73];
    int li = 0;
    for (uint32_t i = 0; i < len; i += 3) {
        uint32_t n = (uint32_t)data[i] << 16;
        if (i + 1 < len) n |= (uint32_t)data[i + 1] << 8;
        if (i + 2 < len) n |= (uint32_t)data[i + 2];
        line[li++] = alphabet[(n >> 18) & 0x3F];
        line[li++] = alphabet[(n >> 12) & 0x3F];
        line[li++] = (i + 1 < len) ? alphabet[(n >> 6) & 0x3F] : '=';
        line[li++] = (i + 2 < len) ? alphabet[n & 0x3F] : '=';
        if (li >= 72) {
            Serial.write(line, li);
            Serial.println();
            li = 0;
        }
    }
    if (li > 0) {
        Serial.write(line, li);
        Serial.println();
    }
}

// Dump the 1-bit framebuffer (200x200, MSB-first, 25 bytes/row = 5000 bytes)
// as base64 between BEGIN_BMP / END_BMP markers. Bit=1 -> white, bit=0 -> black
// (GxEPD_WHITE=0xFFFF sets the bit in drawPixel). The PC script decodes and
// rebuilds the PNG; any mirror/inversion is corrected there, not here.
inline void dumpFramebufferSerial(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> &display) {
    Serial.println("BEGIN_BMP");
    sendBase64Serial(display.buffer(), display.bufferSize());
    Serial.println("END_BMP");
    Serial.flush();
}

// Blocking capture chord for the awake game loops: when Back+Select are both
// held, confirm a >= 2 s hold (exiting early on release), dump the framebuffer
// once, then wait for the buttons to be released. Returns true when a dump
// happened. Back+Select is unused by every game loop, so a short tap is simply
// swallowed (no Back/Select action fires) and the game resumes on the next tick
// -- the game state is kept in RAM, nothing is committed or quit.
inline bool captureChordHeld(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT> &display) {
    // Fast path: chord not present, nothing to do, no blocking.
    if (digitalRead(BACK_BTN_PIN) != HIGH || digitalRead(SELECT_BTN_PIN) != HIGH) {
        return false;
    }
    // Confirm the >= 2 s hold (same gesture as the wake-time chord), exiting
    // early if either button is released so a stray tap does not dump.
    const uint32_t holdStart = millis();
    bool stillHeld = true;
    while (millis() - holdStart < 2000) {
        if (digitalRead(BACK_BTN_PIN) != HIGH || digitalRead(SELECT_BTN_PIN) != HIGH) {
            stillHeld = false;
            break;
        }
        delay(20);
    }
    if (!stillHeld) {
        return false; // released early: not a capture, the tick is swallowed
    }
    // Dump the framebuffer the loop is currently drawing; the game continues.
    dumpFramebufferSerial(display);
    // Wait for release so the hold is not seen as a Back press on resume.
    const uint32_t releaseStart = millis();
    while ((digitalRead(BACK_BTN_PIN) == HIGH || digitalRead(SELECT_BTN_PIN) == HIGH) &&
           (millis() - releaseStart) < 1500) {
        delay(10);
    }
    return true;
}

#endif // YANCHY_CAPTURE_CHORD_H