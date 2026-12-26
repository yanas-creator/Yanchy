/*
This file is part of Yanchy.
Copyright 2026, Yanas [sebastien.motala@gmail.com]
*/
#include "MeteoAutoOption.h"
#include "MeteoAutoConfig.h"
#include <string>

// Field cursor lives in RTC memory (see header). Cold-boot default: ON/OFF.
uint8_t MeteoAutoOption::_pos = FIELD_ONOFF;

MeteoAutoOption::MeteoAutoOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string MeteoAutoOption::getTitle() {
    return ">AutoFetch";
}

// Format "HH:MM" from the config (zero-padded).
static std::string formatTime(const MeteoAutoConfig &cfg) {
    std::string hour = std::to_string(cfg.hour);
    if (hour.size() < 2) {
        hour = "0" + hour;
    }
    std::string minute = std::to_string(cfg.minute);
    if (minute.size() < 2) {
        minute = "0" + minute;
    }
    return hour + ":" + minute;
}

std::string MeteoAutoOption::getDescription(const StackPage &stackPage) {
    MeteoAutoConfig cfg;
    loadMeteoAuto(_nvs, cfg);

    if (!stackPage.selected) {
        // Menu summary: "ON HH:MM" when enabled, "OFF" otherwise.
        return cfg.enabled ? "ON " + formatTime(cfg) : "OFF";
    }

    // Editing. Cursor on the ON/OFF toggle: ">ON HH:MM" (time shown after the
    // state) or ">OFF". NEXT/PREV toggle the state. SELECT moves the cursor to
    // the time digits for digit-by-digit editing.
    if (_pos == FIELD_ONOFF) {
        return cfg.enabled ? ">ON " + formatTime(cfg) : ">OFF";
    }

    // Cursor on a digit: "ON H>H:MM" with the ">" in front of the active digit.
    std::string timeStr = formatTime(cfg); // digits at positions 0,1,3,4
    const size_t pos = (_pos == 0) ? 0 : (_pos == 1) ? 1 : (_pos == 2) ? 3 : 4;
    timeStr.insert(pos, ">");
    return "ON " + timeStr;
}

// Digit-by-digit editing. Fields 0..3 are the four time digits; NEXT/PREV cycle
// the active digit within its range: hour tens 0-2, hour ones 0-9, minute tens
// 0-5, minute ones 0-9. The hour/minute values are rebuilt from the digits and
// clamped to 0-23 / 0-59 so an out-of-range combination (e.g. 29h) falls back
// to a valid time. `dir` is +1 (NEXT) or -1 (PREV).
static void adjustField(MeteoAutoConfig &cfg, uint8_t field, int dir) {
    // Split hour/minute into digits; fields 0/1 touch the hour, 2/3 the minute.
    uint8_t hourTens = cfg.hour / 10;
    uint8_t hourOnes = cfg.hour % 10;
    uint8_t minTens = cfg.minute / 10;
    uint8_t minOnes = cfg.minute % 10;

    uint8_t &digit = (field == 0) ? hourTens : (field == 1) ? hourOnes
                     : (field == 2) ? minTens
                                    : minOnes;

    // Per-digit range. The hour-ones digit is capped to 0-3 when the hour tens
    // is 2, so 20-23 are reachable but 24-29 are not (an hour of 29 is invalid).
    // Every other digit cycles over its full range.
    uint8_t range;
    if (field == 1 && hourTens == 2) {
        range = 4; // 0-3
    } else if (field == 0) {
        range = 3; // 0-2
    } else if (field == 2) {
        range = 6; // 0-5
    } else {
        range = 10; // 0-9
    }

    if (dir > 0) {
        digit = static_cast<uint8_t>((digit + 1) % range);
    } else {
        digit = static_cast<uint8_t>((digit + range - 1) % range);
    }

    cfg.hour = static_cast<uint8_t>(hourTens * 10 + hourOnes);
    cfg.minute = static_cast<uint8_t>(minTens * 10 + minOnes);
    // Safety net: moving the hour tens to 2 while the ones is >3 would give an
    // invalid hour (e.g. 29); fall back to the largest valid one (23).
    if (cfg.hour > 23) {
        cfg.hour = 23;
    }
    if (cfg.minute > 59) {
        cfg.minute = 59;
    }
}

void MeteoAutoOption::onNextButtonPressed() {
    MeteoAutoConfig cfg;
    loadMeteoAuto(_nvs, cfg);

    if (_pos == FIELD_ONOFF) { // ON/OFF toggle
        cfg.enabled = !cfg.enabled;
    } else {
        adjustField(cfg, _pos, +1);
    }
    saveMeteoAuto(_nvs, cfg);
}

void MeteoAutoOption::onPrevButtonPressed() {
    MeteoAutoConfig cfg;
    loadMeteoAuto(_nvs, cfg);

    if (_pos == FIELD_ONOFF) { // ON/OFF toggle
        cfg.enabled = !cfg.enabled;
    } else {
        adjustField(cfg, _pos, -1);
    }
    saveMeteoAuto(_nvs, cfg);
}

uint8_t MeteoAutoOption::nextEditablePos(uint8_t pos, bool enabled) {
    for (uint8_t step = 1; step <= FIELD_COUNT; ++step) {
        const uint8_t candidate = static_cast<uint8_t>((pos + step) % FIELD_COUNT);
        // The ON/OFF toggle is always editable; the time fields only when on.
        if (candidate == FIELD_ONOFF || enabled) {
            return candidate;
        }
    }
    return pos; // unreachable: the toggle is always editable
}

bool MeteoAutoOption::onSelectButtonPressed(const StackPage &stackPage) {
    MeteoAutoConfig cfg;
    loadMeteoAuto(_nvs, cfg);

    if (!stackPage.selected) {
        // First SELECT enters edit mode on the ON/OFF toggle (">ON HH:MM" /
        // ">OFF"); NEXT/PREV toggle, a further SELECT reaches the time digits.
        _pos = FIELD_ONOFF;
        return true;
    }
    // Cycle the cursor over the editable fields, skipping the time fields
    // while disabled.
    _pos = nextEditablePos(_pos, cfg.enabled);
    return true;
}

void MeteoAutoOption::onBackButtonPressed() {}
