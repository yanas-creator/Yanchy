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
// Edit flow mirrors RemindMedicOption: a flat cursor over five fields — hour
// coarse/fine, minute coarse/fine, then the ON/OFF toggle. The first SELECT
// enters edit mode, further SELECT cycles the cursor, NEXT/PREV adjust the
// current field (coarse = +/-10, fine = +/-1, ON/OFF toggles), BACK exits.
// The cursor lives in RTC memory so it survives deep sleep between presses.
//
// When OFF the time fields are hidden and the cursor only cycles on the
// ON/OFF toggle (same rule as a disabled RemindMedic slot). Toggling ON jumps
// the cursor to the hour field; toggling OFF keeps it on the toggle.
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
    // Field layout: 0 hour coarse, 1 hour fine, 2 minute coarse, 3 minute fine,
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