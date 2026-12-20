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
#include "FastWaveOption.h"
#include "defines.h"
#include "resources.h"
#include "log.h"
#include "CaptureChord.h"

bool FastWaveOption::_active = false;

// Wait until all four buttons are released (or 1.5 s elapse), so the wake press
// that opened this option does not immediately count as a button press.
static void waitButtonsReleased() {
    const uint32_t t0 = millis();
    while ((digitalRead(RIGHT_BTN_PIN) == HIGH || digitalRead(LEFT_BTN_PIN) == HIGH ||
            digitalRead(SELECT_BTN_PIN) == HIGH || digitalRead(BACK_BTN_PIN) == HIGH) &&
           (millis() - t0) < 1500) {
        delay(10);
    }
}

// FastWave tuning app: a disc at the top that you slide left/right (the visual
// ghosting test), and the live waveform parameters listed below it. Select
// varies the highlighted parameter; Left+Right picks which parameter; Back quits.
// Not a game; a development tool for the e-ink fast port (see docs/FASTWAVE.md).
void FastWaveOption::runLoop(GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT>& display) {
    pinMode(RIGHT_BTN_PIN, INPUT);
    pinMode(LEFT_BTN_PIN, INPUT);
    pinMode(SELECT_BTN_PIN, INPUT);
    pinMode(BACK_BTN_PIN, INPUT);

    ESP_LOGE("FastWave", "tuning loop start (disc + live parameters)");
    waitButtonsReleased();

    // Arm the custom fast waveform. The initial draw below goes through the
    // OTP partial (fastDiff still off), which seeds the differential shadow to
    // what the glass will show; the moves then use the differential.
    const bool fastReady = display.epd2.loadFastWaveform();

    // --- Tunable parameters (the knobs FastWave exposes at runtime) ---------
    // drive/settle/fr rebuild the RAM LUT; topBb/topWw/ddbl act on the next
    // differential. Defaults match the armed config (loadFastWaveform: drive 8,
    // settle 0, fr 100) — the visually validated FastWave tuning. "fr" stores an
    // index into frCodes[] (default 6 = WV_FR_100).
    struct Param {
        const char* name;
        int value;
        int max;
    };
    Param params[] = {
        { "drive",  8,  20 },  // drive_tp  (LUT rebuild), min 1
        { "settle", 0,  4  },  // settle_tp (LUT rebuild)
        { "topBb",  12, 12 },  // topupBb   (differential)
        { "topWw",  0,  12 },  // topupWw   (differential)
        { "fr",     6,  8  },  // frame-rate index into frCodes[]
        { "ddbl",   0,  1  },  // fastDoubleDrive on/off
    };
    static const uint8_t frCodes[] = {
        WV_FR_25, WV_FR_37, WV_FR_50, WV_FR_62, WV_FR_75,
        WV_FR_87, WV_FR_100, WV_FR_112, WV_FR_125,
    };
    static const int frHz[] = { 25, 37, 50, 62, 75, 87, 100, 112, 125 };
    const int NPARAM = (int)(sizeof(params) / sizeof(params[0]));
    int sel    = 0;    // highlighted parameter index
    int discX  = 100;  // disc center x (px)
    const int DISC_R = 16;  // disc radius
    const int DISC_Y = 44;  // disc center y
    const int STEP   = 4;   // px per disc move
    uint32_t moveCount = 0;
    uint32_t lastBusyUs = 0;
    // Rolling FPS: redraws counted per 1-second window, shown in the status line.
    uint16_t fps = 0;
    uint16_t fpsFrameCount = 0;
    uint32_t fpsLastMs = millis();

    // Push a parameter value into the live display state.
    auto applyParam = [&](int idx) {
        const int v = params[idx].value;
        switch (idx) {
            case 0: display.epd2.setFastDrive((uint8_t)v); break;
            case 1: display.epd2.setFastSettle((uint8_t)v); break;
            case 2: display.epd2.topupBb = (uint8_t)v; break;
            case 3: display.epd2.topupWw = (uint8_t)v; break;
            case 4: display.epd2.setFastFr(frCodes[v]); break;
            case 5: display.epd2.fastDoubleDrive = (v != 0); break;
        }
    };

    // Label for a parameter row ("fr" shows the resulting Hz).
    auto paramLabel = [&](int idx, char* buf, size_t n) {
        if (idx == 4) snprintf(buf, n, "fr %dHz", frHz[params[idx].value]);
        else          snprintf(buf, n, "%s %d", params[idx].name, params[idx].value);
    };

    // Draw the whole screen: status line + disc on top, parameter list below.
    auto drawScreen = [&]() {
        display.setFullWindow();
        display.fillScreen(themeBg());
        display.fillCircle(discX, DISC_Y, DISC_R, themeFg());
        // Status line (bold, top): refresh FPS + busy time + LUT frames.
        display.setFont(&resources::ROBOTO_CONDENSED_BOLD_10);
        char buf[40];
        snprintf(buf, sizeof(buf), "%u fps  %ums  F%u", (unsigned)fps,
                 (unsigned)(lastBusyUs / 1000), (unsigned)display.epd2.fastFrames());
        display.setTextColor(themeFg());
        display.setCursor(2, 15);
        display.print(buf);
        const int y0 = 96;
        const int rowH = 16;
        for (int i = 0; i < NPARAM; i++) {
            const int rowTop = y0 + i * rowH;
            paramLabel(i, buf, sizeof(buf));
            // Vertically center the label in its row.
            int16_t x1, y1; uint16_t tw, th;
            display.getTextBounds(buf, 0, 0, &x1, &y1, &tw, &th);
            const int textY = rowTop + (rowH - (int)th) / 2 - (int)y1;
            if (i == sel) {
                // Selection bar: row height + 3 px toward the bottom.
                display.fillRect(0, rowTop, 200, rowH - 2 + 3, themeFg());
                display.setTextColor(themeBg());
            } else {
                display.setTextColor(themeFg());
            }
            display.setCursor(6, textY);
            display.print(buf);
        }
        display.setTextColor(themeFg());
    };

    if (fastReady) {
        display.epd2.fastDiffEnabled = true;
        // BB top-up ON (validated config, ring depth 12): re-drives recently
        // changed black pixels so a stalled W->B transition does not park grey.
        // WW stays 0: measured on this glass, WW re-drive returns a grey trail.
        // reset_tp must stay 0 with trail chasing.
        display.epd2.topupBb = 12;
        display.epd2.topupWw = 0;
        display.epd2.fastTopUpEnabled = true;
        ESP_LOGE("FastWave", "BB top-up=12, WW=0");
    } else {
        ESP_LOGE("FastWave", "arm failed -> OTP partial fallback");
    }

    // Initial frame through the OTP partial seeds the differential shadow; it
    // draws the disc + the parameter list.
    drawScreen();
    {
        const uint32_t t0 = micros();
        display.display(true);
        lastBusyUs = micros() - t0;
    }

    bool prevBack = false, prevSelect = false, prevLR = false, prevTriple = false;
    char buf0[40]; // scratch for the parameter-change log
    uint32_t lastMoveMs = 0;
    // Chord debounce: a single button only commits after it has been held ALONE
    // for DEBOUNCE_MS, so a chord (e.g. Left+Right) can form first. Without this,
    // pressing Left then Right fires a stray disc move before the chord.
    constexpr uint32_t DEBOUNCE_MS = 80;
    uint8_t  soloBtn     = 0;
    uint32_t soloSinceMs = 0;

    while (FastWaveOption::isActive()) {
        const bool right  = digitalRead(RIGHT_BTN_PIN)  == HIGH;
        const bool left   = digitalRead(LEFT_BTN_PIN)   == HIGH;
        const bool select = digitalRead(SELECT_BTN_PIN) == HIGH;
        const bool back   = digitalRead(BACK_BTN_PIN)   == HIGH;
        const uint32_t now = millis();
        // Back+Select held >= 2 s: dump the framebuffer, the tuning continues.
        if (back && select) {
            captureChordHeld(display);
            continue;
        }

        // Solo-button tracking: a chord (>=2 movement buttons held) clears the
        // solo state so no move can commit while the chord is forming.
        const int moveBtns = (right ? 1 : 0) + (left ? 1 : 0) + (select ? 1 : 0);
        uint8_t curSolo = 0;
        if (moveBtns == 1) {
            if (right)     curSolo = 1;
            else if (left) curSolo = 2;
            else           curSolo = 4;   // select
        }
        if (curSolo != soloBtn) { soloBtn = curSolo; soloSinceMs = now; }
        const bool soloSettled = curSolo && (now - soloSinceMs) >= DEBOUNCE_MS;

        bool redraw = false;
        if (left && right && select) {              // triple chord: toggle LUT block order
            if (!prevTriple) {
                display.epd2.setFastBlockOrder(!display.epd2.fastBlockSwapped());
                ESP_LOGE("FastWave", "LUT blocks -> %s",
                         display.epd2.fastBlockSwapped() ? "SWAPPED" : "normal");
                redraw = true;
            }
            prevTriple = true;
        } else if (left && right) {                 // chord: pick the next parameter
            if (!prevLR) {
                sel = (sel + 1) % NPARAM;
                ESP_LOGE("FastWave", "highlight -> %s", params[sel].name);
                redraw = true;
            }
            prevLR = true;
        } else if (soloSettled) {                   // single button, debounce passed
            if (select) {
                // Select: vary the highlighted parameter (one shot per press).
                if (!prevSelect) {
                    params[sel].value = (params[sel].value >= params[sel].max) ? 0
                                       : params[sel].value + 1;
                    if (sel == 0 && params[sel].value < 1) params[sel].value = 1; // drive min 1
                    applyParam(sel);
                    paramLabel(sel, buf0, sizeof(buf0));
                    ESP_LOGE("FastWave", "%s -> %s", params[sel].name, buf0);
                    redraw = true;
                }
                prevSelect = true;
            } else if (now - lastMoveMs >= 130) {
                // Left/Right: slide the disc (repeats while held).
                if (right)     discX += STEP;
                else if (left) discX -= STEP;
                if (discX < DISC_R)     discX = DISC_R;
                if (discX > 200 - DISC_R) discX = 200 - DISC_R;
                lastMoveMs = now;
                redraw = true;
            }
        }
        if (!select) prevSelect = false;
        if (!(left && right)) prevLR = false;
        if (!(left && right && select)) prevTriple = false;
        if (back && !prevBack) FastWaveOption::setActive(false);   // quit
        prevBack = back;

        if (redraw) {
            // Rolling FPS: count this redraw, close the 1-second window.
            ++fpsFrameCount;
            const uint32_t nowMs = millis();
            if (nowMs - fpsLastMs >= 1000) {
                fps = (uint16_t)((uint32_t)fpsFrameCount * 1000UL / (nowMs - fpsLastMs));
                fpsFrameCount = 0;
                fpsLastMs = nowMs;
            }
            drawScreen();
            const uint32_t t0 = micros();
            display.display(true);                 // differential when armed
            lastBusyUs = micros() - t0;
            ++moveCount;
            ESP_LOGE("FastWave", "frame %u: discX=%d busy=%u us F%u fps=%u",
                     (unsigned)moveCount, discX, (unsigned)lastBusyUs,
                     (unsigned)display.epd2.fastFrames(), (unsigned)fps);
        }

        delay(5);
    }

    display.epd2.fastDiffEnabled = false;          // back to OTP outside FastWave
    display.epd2.fastTopUpEnabled = false;
    ESP_LOGE("FastWave", "tuning loop end -> deep sleep");
}
