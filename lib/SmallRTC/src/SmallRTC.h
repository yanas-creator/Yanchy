#ifndef SMALLRTC_H
#define SMALLRTC_H

// TimeLib compatibility
#include <TimeLib.h>


#include <Arduino.h>
#include <Wire.h>
#include <time.h>
#include "soc/rtc.h"
#include "esp_chip_info.h"

// Optional RTC disables (must be defined BEFORE including this file)
#ifndef SMALL_RTC_NO_DS3232
  #include <DS3232RTC.h>  // From https://github.com/GuruSR/DS3232RTC
#endif
#ifndef SMALL_RTC_NO_PCF8563
  #include <Rtc_Pcf8563.h>    // From https://github.com/GuruSR/PCF8563
#endif


// RTC Type Definitions
#define RTC_UNKNOWN   0
#define RTC_DS3231    1
#define RTC_PCF8563   2
#define RTC_ESP32     3

// Special value for hour omission in atMinuteWake
#define RTC_OMIT_HOUR 0xFF
#define RTC_PCF_ADDR 0x51
#define RTC_DS_ADDR 0x68
#define RTC_UNKNOWN 0
#define RTC_DS3231 1
#define RTC_PCF8563 2
#define RTC_ESP32 3

// Drift structure
struct gsrdrifting {
    time_t begin = 0;      // Start time of drift measurement
    time_t last = 0;       // Last time drift was applied
    float drift = 0.0f;    // Drift rate in sec/sec (positive = RTC runs fast)
    float slush = 0.0f;    // Fractional leftover drift
    bool fast = false;     // True if RTC runs fast
    bool drifted = false;  // True if drift correction was applied
};

// Global drift state
struct gsrdrift {
    gsrdrifting esprtc;
    gsrdrifting extrtc;
    bool paused = false;
    uint32_t newmin = 0;
};

// Main class
class SmallRTC {
public:
    SmallRTC();

    // Initialization
    void init();

    // Time setting & reading
    void setDateTime(String datetime);
    void read(tmElements_t &tm);
    void read(tmElements_t &tm, bool internal);
    void set(tmElements_t tm);
    void set(tmElements_t tm, bool enforce, bool internal);

    // Alarm & wakeup
    void clearAlarm();
    void nextMinuteWake(bool enabled = true);
    void atMinuteWake(uint8_t minute, bool enabled = true);
    void atMinuteWake(uint8_t hour, uint8_t minute, bool enabled = true);
    void atTimeWake(uint8_t hour, uint8_t minute, bool enabled = true);

    // Drift management
    void beginDrift(tmElements_t &tm, bool internal = false);
    void pauseDrift(bool pause);
    void endDrift(tmElements_t &tm, bool internal = false);
    uint32_t getDrift(bool internal = false);
    void setDrift(uint32_t drift, bool isFast, bool internal = false);
    bool isFastDrift(bool internal = false);
    bool isNewMinute();
    bool updatedDrift(bool internal = false);
    bool checkingDrift(bool internal = false);

    // Utility functions
    uint8_t temperature();
    uint8_t getType();
    uint32_t getADCPin();
    uint16_t getLocalYearOffset();
    float getWatchyHWVer();
    void useESP32(bool enforce, bool need32K = false);
    bool onESP32();
    bool isOperating();
    // False if the PCF8563 VL bit (clock integrity) was detected at init
    // and no time has been set since (NTP sync / manual set).
    bool rtcClockValid();
    float getRTCBattery(bool critical = false);
    void use32K(bool active);

    // TimeLib-compliant helpers
    static time_t doMakeTime(tmElements_t tm);
    static void doBreakTime(time_t t, tmElements_t &tm);

private:
    // noHour must be passed explicitly by the caller: hours is int8_t, so
    // comparing it against RTC_OMIT_HOUR (0xFF) would never match (-1 != 255).
    bool _validateWakeup(int8_t &mins, int8_t &hours, tmElements_t &t_data, bool b_internal, bool noHour = false);
    void driftReset(time_t t, bool internal);
    void manageDrift(tmElements_t &tm, bool internal);
    static String _getValue(String data, char separator, int index);

#ifndef SMALL_RTC_NO_DS3232
    DS3232RTC rtc_ds;
#endif
#ifndef SMALL_RTC_NO_PCF8563
    Rtc_Pcf8563 rtc_pcf;
#endif

    void checkStatus(bool reset_op = false);
};

// I2C Addresses
#ifndef RTC_DS_ADDR
  #define RTC_DS_ADDR 0x68
#endif
#ifndef RTC_PCF_ADDR
  #define RTC_PCF_ADDR 0x51
#endif

#endif // SMALLRTC_H
