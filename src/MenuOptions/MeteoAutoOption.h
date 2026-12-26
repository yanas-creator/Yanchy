/*
This file is part of Yanchy.
Copyright 2026, Yanas [sebastien.motala@gmail.com]
*/
#ifndef YANCHY_METEOAUTOOPTION_H
#define YANCHY_METEOAUTOOPTION_H

#include "AbstractOption.h"
#include "ArduinoNvs.h"

// Automatic daily weather fetch toggle (Weather menu). One on/off flag plus a
// user-set fetch time (hour:minute), stored as the NVS blob "meteoAuto" (see
// MeteoAutoConfig.h). CronJobs::configureCronJobs() reads it at boot to
// register the daily wake-up job at the configured time.
//
// Edit flow: a flat cursor over five fields — the four time digits, then the
// ON/OFF toggle. The first SELECT enters edit mode, further SELECT cycles the
// cursor, NEXT/PREV cycle the current digit within its range, BACK exits. The
// cursor lives in RTC memory so it survives deep sleep between presses.
//
// Digit ranges (HH:MM): hour tens 0-2, hour ones 0-9, minute tens 0-5, minute
// ones 0-9. The hour/minute values are rebuilt from the digits and clamped to
// 0-23 / 0-59, so an out-of-range combination (e.g. 29h) falls back to a valid
// time. When OFF the time fields are hidden and the cursor only cycles on the
// ON/OFF toggle; toggling ON jumps the cursor to the first digit, toggling OFF
// keeps it on the toggle.
class MeteoAutoOption : public AbstractOption {
public:
    explicit MeteoAutoOption(ArduinoNvs *nvs);

    std::string getTitle() override;

    std::string getDescription(const StackPage &stackPage) override;

    void onNextButtonPressed() override;

    void onPrevButtonPressed() override;

    bool onSelectButtonPressed(const StackPage &stackPage) override;

    void onBackButtonPressed() override;

private:
    // Field layout: 0 hour tens, 1 hour ones, 2 minute tens, 3 minute ones,
    // 4 ON/OFF toggle.
    static constexpr uint8_t FIELD_ONOFF = 4;
    static constexpr uint8_t FIELD_COUNT = 5;

    // Next editable field position after `pos`, wrapping around 0..4 and
    // skipping the time fields when disabled.
    static uint8_t nextEditablePos(uint8_t pos, bool enabled);

    ArduinoNvs *_nvs;

    // Field cursor (0..4), kept in RTC memory like the menu page stack so it
    // survives deep sleep between button presses.
    RTC_DATA_ATTR static uint8_t _pos;
};

#endif // YANCHY_METEOAUTOOPTION_H