/*
This file is part of Yanchy.
Copyright 2026, Yanas [sebastien.motala@gmail.com]
*/
#include "MeteoAutoOption.h"
#include "MeteoAutoConfig.h"
#include <string>

// Field cursor lives in RTC memory (see header). Cold-boot default: hour tens.
uint8_t MeteoAutoOption::_pos = 0;

MeteoAutoOption::MeteoAutoOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string MeteoAutoOption::getTitle() {
    return ">AutoFetch";
}

std::string MeteoAutoOption::getDescription(const StackPage &stackPage) {
    MeteoAutoConfig cfg;
    loadMeteoAuto(_nvs, cfg);

    if (!stackPage.selected) {
        // Summary: "ON HH:MM" when enabled, "OFF" otherwise.
        if (!cfg.enabled) {
            return "OFF";
        }
        std::string hour = std::to_string(cfg.hour);
        if (hour.size() < 2) {
            hour = "0" + hour;
        }
        std::string minute = std::to_string(cfg.minute);
        if (minute.size() < 2) {
            minute = "0" + minute;
        }
        return "ON " + hour + ":" + minute;
    }

    // Editing: a ">" cursor sits in front of the active field — before the
    // ON/OFF state when the toggle is selected, before the matching digit when
    // a time field is selected.
    if (_pos == FIELD_ONOFF) {
        return cfg.enabled ? ">ON" : ">OFF";
    }

    std::string hour = std::to_string(cfg.hour);
    if (hour.size() < 2) {
        hour = "0" + hour;
    }
    std::string minute = std::to_string(cfg.minute);
    if (minute.size() < 2) {
        minute = "0" + minute;
    }
    std::string timeStr = hour + ":" + minute; // digits at positions 0,1,3,4
    if (_pos <= 3) {
        // Cursor position: 0=hour tens, 1=hour ones, 2=min tens, 3=min ones.
        const size_t pos = (_pos == 0) ? 0 : (_pos == 1) ? 1 : (_pos == 2) ? 3 : 4;
        timeStr.insert(pos, ">");
    }
    return "ON " + timeStr;
}

// Digit-by-digit editing. Fields 0..3 are the four time digits; NEXT/PREV cycle
// the active digit within its range: hour tens 0-2, hour ones 0-9, minute tens
// 0-5, minute ones 0-9. The hour/minute values are rebuilt from the digits and
// clamped to 0-23 / 0-59 so an out-of-range combination (e.g. 29h) falls back
// to a valid time. `dir` is +1 (NEXT) or -1 (PREV).
static void adjustField(MeteoAutoConfig &cfg, uint8_t field, int dir) {
    // Per-digit range: hour tens 3, hour ones 10, minute tens 6, minute ones 10.
    static const uint8_t kRanges[4] = {3, 10, 6, 10};
    const uint8_t range = kRanges[field];

    // Split hour/minute into digits; fields 0/1 touch the hour, 2/3 the minute.
    uint8_t hourTens = cfg.hour / 10;
    uint8_t hourOnes = cfg.hour % 10;
    uint8_t minTens = cfg.minute / 10;
    uint8_t minOnes = cfg.minute % 10;

    uint8_t &digit = (field == 0) ? hourTens : (field == 1) ? hourOnes
                     : (field == 2) ? minTens
                                    : minOnes;
    if (dir > 0) {
        digit = static_cast<uint8_t>((digit + 1) % range);
    } else {
        digit = static_cast<uint8_t>((digit + range - 1) % range);
    }

    cfg.hour = static_cast<uint8_t>(hourTens * 10 + hourOnes);
    cfg.minute = static_cast<uint8_t>(minTens * 10 + minOnes);
    // Clamp to a valid time (digit combos like 29h are out of range).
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
        // Turning it ON exposes the time fields: jump the cursor to the first
        // digit so NEXT/PREV can set the time right away. Turning it OFF keeps
        // the cursor on the toggle (the time fields become unreadable).
        if (cfg.enabled) {
            _pos = 0;
        }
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
        if (cfg.enabled) {
            _pos = 0;
        }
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
        // First SELECT enters edit mode at the first editable field. A disabled
        // config starts on its ON/OFF toggle instead of the hour field.
        _pos = cfg.enabled ? 0 : FIELD_ONOFF;
        return true;
    }
    // Cycle the cursor over the editable fields, skipping the time fields
    // while disabled.
    _pos = nextEditablePos(_pos, cfg.enabled);
    return true;
}

void MeteoAutoOption::onBackButtonPressed() {}
