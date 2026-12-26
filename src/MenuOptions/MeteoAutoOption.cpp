/*
This file is part of Yanchy.
Copyright 2026, Yanas [sebastien.motala@gmail.com]
*/
#include "MeteoAutoOption.h"
#include "MeteoAutoConfig.h"
#include <string>

// Field cursor lives in RTC memory (see header). Cold-boot default: hour coarse.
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
    // a time field is selected (same digit mapping as RemindMedicOption).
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

// Coarse (fields 0/2) steps by 10, fine (fields 1/3) by 1. Hour modulo 24,
// minute modulo 60 — same arithmetic as RemindMedicOption/AlarmSetOption.
// `dir` is +1 (NEXT) or -1 (PREV).
static void adjustField(MeteoAutoConfig &cfg, uint8_t field, int dir) {
    const uint8_t stepSize = (field == 0 || field == 2) ? 10 : 1;
    const bool isHour = (field <= 1);
    const uint8_t modulo = isHour ? 24 : 60;
    uint8_t &value = isHour ? cfg.hour : cfg.minute;
    if (dir > 0) {
        if (value + stepSize > modulo) {
            value = 0;
        } else if (isHour) {
            value += stepSize;
        } else {
            value = static_cast<uint8_t>((value + stepSize) % modulo);
        }
    } else {
        if (value == 0) {
            value = static_cast<uint8_t>(modulo - 1);
        } else {
            value = static_cast<uint8_t>(value - stepSize);
        }
    }
}

void MeteoAutoOption::onNextButtonPressed() {
    MeteoAutoConfig cfg;
    loadMeteoAuto(_nvs, cfg);

    if (_pos == FIELD_ONOFF) { // ON/OFF toggle
        cfg.enabled = !cfg.enabled;
        // Turning it ON exposes the time fields: jump the cursor to the hour
        // field so NEXT/PREV can set the time right away. Turning it OFF keeps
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