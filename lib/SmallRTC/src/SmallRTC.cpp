#include <SmallRTC.h>
#include "../../../src/log.h"

/*
 * SmallRTC by GuruSR (https://github.com/GuruSR/SmallRTC)
 * A WatchyRTC replacement that is time.h/timelib.h compliant and NTP-safe.
 * MIT License – Copyright (c) 2023 GuruSR
 */

// Persistent RTC state (retained across deep sleep)
RTC_DATA_ATTR uint8_t m_rtctype = RTC_UNKNOWN;
RTC_DATA_ATTR uint32_t m_adc_pin = 0;
RTC_DATA_ATTR bool b_operational = false;
RTC_DATA_ATTR float f_watchyhwver = 0.0f;
RTC_DATA_ATTR bool b_forceesp32 = false;
RTC_DATA_ATTR bool b_use32K = false;
RTC_DATA_ATTR bool b_pcf_invalid = false;  // PCF8563 VL bit detected at init
RTC_DATA_ATTR uint8_t m_rtc_pin = 0;
RTC_DATA_ATTR gsrdrift __srtcdrift;

// Constructor
SmallRTC::SmallRTC() {}

// ========================
// Initialization
// ========================
void SmallRTC::init() {
    uint8_t controlReg, mask;
    m_rtctype = RTC_UNKNOWN;
    m_adc_pin = 0;
    m_rtc_pin = 0;
    f_watchyhwver = 0.0f;
    b_operational = false;
    b_forceesp32 = false;
    b_pcf_invalid = false;

    // Reset drift structure
    __srtcdrift.esprtc.drift = 0;
    __srtcdrift.extrtc.drift = 0;
    __srtcdrift.esprtc.begin = 0;
    __srtcdrift.extrtc.begin = 0;
    __srtcdrift.esprtc.slush = 0;
    __srtcdrift.extrtc.slush = 0;
    __srtcdrift.esprtc.fast = false;
    __srtcdrift.extrtc.fast = false;
    __srtcdrift.paused = false;

#ifndef SMALL_RTC_NO_INT
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    if (chip_info.model == CHIP_ESP32S3) {
        m_rtctype = RTC_ESP32;
        b_operational = true;
        m_adc_pin = 9;
        f_watchyhwver = 3.0f;
        b_use32K = true;
    } else {
#else
    if (1) {
#endif
        Wire.begin();

#ifndef SMALL_RTC_NO_DS3232
        Wire.beginTransmission(RTC_DS_ADDR);
        if (!Wire.endTransmission()) {
            m_rtctype = RTC_DS3231;
            m_adc_pin = 33;
            m_rtc_pin = 27;
            f_watchyhwver = 1.0f;
            // Clear OSF (Oscillator Stop Flag)
            controlReg = rtc_ds.readRTC(0x0E);
            mask = _BV(7);
            if (controlReg & mask) {
                controlReg &= ~mask;
                rtc_ds.writeRTC(0x0E, controlReg);
            }
            b_operational = true;
            checkStatus(b_operational);
            rtc_ds.squareWave(DS3232RTC::SQWAVE_NONE);
            rtc_ds.alarm(DS3232RTC::ALARM_2);
            rtc_ds.setAlarm(DS3232RTC::ALM2_EVERY_MINUTE, 0, 0, 0, 0);
            rtc_ds.alarmInterrupt(DS3232RTC::ALARM_2, true);
        } else {
#endif

#ifndef SMALL_RTC_NO_PCF8563
            Wire.beginTransmission(RTC_PCF_ADDR);
            if (!Wire.endTransmission()) {
                m_rtctype = RTC_PCF8563;
                m_rtc_pin = 27;
                b_operational = true;
                rtc_pcf.clearStatus();

                // Clock integrity check: VL bit (bit 7 of the seconds register,
                // reg 0x02) is set when the oscillator stopped (battery loss).
                // The time read back is then unreliable until the next set().
                Wire.beginTransmission(RTC_PCF_ADDR);
                Wire.write(0x02);
                Wire.endTransmission();
                if (Wire.requestFrom((uint8_t)RTC_PCF_ADDR, (uint8_t)1) && (Wire.read() & 0x80)) {
                    b_pcf_invalid = true;
                    ESP_LOGW("SmallRTC", "PCF8563 VL bit set: RTC time unreliable, NTP sync required");
                }
                // Clear timer registers
                Wire.beginTransmission(0xA3 >> 1);
                Wire.write(0x09);
                Wire.write(0x80); Wire.write(0x80); Wire.write(0x80);
                Wire.write(0x80); Wire.write(0x00); Wire.write(0x00);
                Wire.endTransmission();

                if ((analogReadMilliVolts(34) / 500.0f) > 2.0f) {
                    m_adc_pin = 34;
                    f_watchyhwver = 2.0f;
                }
                if ((analogReadMilliVolts(35) / 500.0f) > 2.0f) {
                    m_adc_pin = 35;
                    f_watchyhwver = 1.5f;
                }
            }
#endif

#ifndef SMALL_RTC_NO_DS3232
        }
#endif
    }

    // Fallback battery-based detection
    if (!f_watchyhwver) {
#ifndef SMALL_RTC_NO_DS3232
        if ((analogReadMilliVolts(33) / 500.0f) > 2.0f) {
            m_adc_pin = 33;
            m_rtc_pin = 27;
            f_watchyhwver = 1.0f;
        }
#endif
#ifndef SMALL_RTC_NO_PCF8563
        if ((analogReadMilliVolts(34) / 500.0f) > 2.0f) {
            m_adc_pin = 34;
            m_rtc_pin = 27;
            f_watchyhwver = 2.0f;
        }
        if ((analogReadMilliVolts(35) / 500.0f) > 2.0f) {
            m_adc_pin = 35;
            m_rtc_pin = 27;
            f_watchyhwver = 1.5f;
        }
#endif
        if (!f_watchyhwver) {
            b_forceesp32 = true;
        }
    }

    if (b_use32K) {
        rtc_clk_32k_enable(b_use32K);
    }
}

// ========================
// Time Setting & Reading
// ========================
void SmallRTC::setDateTime(String datetime) {
    tmElements_t tm{}, tst{};   // zero-init: tst may be read by the validation below
    uint8_t controlReg, mask;

    //tm.Year = CalendarYrToTm(_getValue(datetime, ':', 0).toInt());
    tm.Year = _getValue(datetime, ':', 0).toInt() - 2000;
    tm.Month = _getValue(datetime, ':', 1).toInt();   // 1–12 → will be converted
    tm.Day = _getValue(datetime, ':', 2).toInt();
    tm.Hour = _getValue(datetime, ':', 3).toInt();
    tm.Minute = _getValue(datetime, ':', 4).toInt();
    tm.Second = _getValue(datetime, ':', 5).toInt();

    // tmElements_t.Month reste en 1–12 partout (doMakeTime/doBreakTime, appli, RTC matériel)

    time_t t = doMakeTime(tm);
    // Normalise tous les champs à partir de t (notamment Wday = 0–6) :
    // le parsing de la chaîne ne remplit pas Wday, il serait sinon poubelle.
    doBreakTime(t, tm);

#ifndef SMALL_RTC_NO_INT
    struct timespec tv;
    tv.tv_sec = t;
    tv.tv_nsec = 0;
    clock_settime(CLOCK_REALTIME, &tv);
    driftReset(t, true);
#endif

#ifndef SMALL_RTC_NO_DS3232
    if (m_rtctype == RTC_DS3231) {
        tm.Wday++; // DS3231 expects 1–7
        rtc_ds.write(tm);
        driftReset(t, false);
        // Clear OSF again after write
        controlReg = rtc_ds.readRTC(0x0E);
        mask = _BV(7);
        if (controlReg & mask) {
            controlReg &= ~mask;
            rtc_ds.writeRTC(0x0E, controlReg);
        }
        checkStatus();
        rtc_ds.read(tst);
        tst.Wday--;  // Convert back for comparison
    }
#endif

#ifndef SMALL_RTC_NO_PCF8563
    if (m_rtctype == RTC_PCF8563) {
        rtc_pcf.setDate(tm.Day, tm.Wday, tm.Month, 0, tm.Year);
        rtc_pcf.setTime(tm.Hour, tm.Minute, tm.Second);
        rtc_pcf.clearStatus();

        tst.Year = rtc_pcf.getYear();
        tst.Month = rtc_pcf.getMonth();
        tst.Day = rtc_pcf.getDay();
        tst.Wday = rtc_pcf.getWeekday();
        tst.Hour = rtc_pcf.getHour();
        tst.Minute = rtc_pcf.getMinute();
        driftReset(t, false);
    }
#endif

    // Validate write success (only meaningful when an external RTC was written)
    if (b_operational && (m_rtctype == RTC_DS3231 || m_rtctype == RTC_PCF8563)) {
        b_operational = (tm.Year == tst.Year && tm.Month == tst.Month &&
                         tm.Day == tst.Day && tm.Hour == tst.Hour &&
                         tm.Minute == tst.Minute);
    }

    // A known-good time has just been written: the clock can be trusted again.
    b_pcf_invalid = false;
}

void SmallRTC::read(tmElements_t &p_tmoutput) {
    read(p_tmoutput, false);
}

void SmallRTC::read(tmElements_t &p_tmoutput, bool internal) {
#ifndef SMALL_RTC_NO_INT
    if (m_rtctype == RTC_ESP32 || b_forceesp32 || internal) {
        struct timespec tv;
        clock_gettime(CLOCK_REALTIME, &tv);
        doBreakTime(tv.tv_sec, p_tmoutput);
        __srtcdrift.newmin = millis() + (60U - p_tmoutput.Second) * 1000U;
        __srtcdrift.esprtc.drifted = false;
        manageDrift(p_tmoutput, true);
        return;
    }
#endif

#ifndef SMALL_RTC_NO_DS3232
    if (m_rtctype == RTC_DS3231) {
        rtc_ds.read(p_tmoutput);
        p_tmoutput.Wday--;  // 1–7 → 0–6
        __srtcdrift.newmin = millis() + (60U - p_tmoutput.Second) * 1000U;

        struct timespec tv;
        tv.tv_sec = doMakeTime(p_tmoutput);
        tv.tv_nsec = 0;
        clock_settime(CLOCK_REALTIME, &tv);

        __srtcdrift.extrtc.drifted = false;
        manageDrift(p_tmoutput, false);
        return;
    }
#endif

#ifndef SMALL_RTC_NO_PCF8563
    if (m_rtctype == RTC_PCF8563) {
        p_tmoutput.Year = rtc_pcf.getYear();
        p_tmoutput.Month = rtc_pcf.getMonth();
        p_tmoutput.Day = rtc_pcf.getDay();
        p_tmoutput.Wday = rtc_pcf.getWeekday();
        p_tmoutput.Hour = rtc_pcf.getHour();
        p_tmoutput.Minute = rtc_pcf.getMinute();
        p_tmoutput.Second = rtc_pcf.getSecond();
        __srtcdrift.newmin = millis() + (60U - p_tmoutput.Second) * 1000U;

        struct timespec tv;
        tv.tv_sec = doMakeTime(p_tmoutput);
        tv.tv_nsec = 0;
        clock_settime(CLOCK_REALTIME, &tv);

        __srtcdrift.extrtc.drifted = false;
        manageDrift(p_tmoutput, false);
        return;
    }
#endif
}

void SmallRTC::set(tmElements_t tminput) {
    set(tminput, false, false);
}

void SmallRTC::set(tmElements_t tm, bool enforce, bool internal) {
    if (!internal) internal = b_forceesp32;
    time_t t = doMakeTime(tm);
    __srtcdrift.newmin = millis() + (60U - tm.Second) * 1000U;

    // Toute écriture d'heure invalide une mesure de drift en cours :
    // sans cela, une synchro NTP pendant beginDrift/endDrift corromprait
    // la calibration (le PCF serait réécrit sous les pieds de la mesure).
    __srtcdrift.esprtc.begin = 0;
    __srtcdrift.extrtc.begin = 0;
    b_pcf_invalid = false;  // heure connue bonne : RTC à nouveau fiable

#ifndef SMALL_RTC_NO_INT
    if (!enforce || (enforce && internal)) {
        struct timespec tv;
        tv.tv_sec = t;
        tv.tv_nsec = 0;
        clock_settime(CLOCK_REALTIME, &tv);
        driftReset(t, true);
    }
#endif

    if (!(!enforce || (enforce && !internal))) return;

#ifndef SMALL_RTC_NO_DS3232
    if (m_rtctype == RTC_DS3231) {
        tm.Wday++;
        rtc_ds.write(tm);
        driftReset(t, false);
        uint8_t controlReg = rtc_ds.readRTC(0x0E);
        if (controlReg & _BV(7)) {
            controlReg &= ~_BV(7);
            rtc_ds.writeRTC(0x0E, controlReg);
        }
        checkStatus();
    }
#endif

#ifndef SMALL_RTC_NO_PCF8563
    if (m_rtctype == RTC_PCF8563) {
        rtc_pcf.setDate(tm.Day, tm.Wday, tm.Month, 0, tm.Year);
        rtc_pcf.setTime(tm.Hour, tm.Minute, tm.Second);
        rtc_pcf.clearStatus();
        driftReset(t, false);
    }
#endif
}

// ========================
// Drift Management
// ========================
void SmallRTC::driftReset(time_t t, bool internal) {
    gsrdrifting* g = internal ? &__srtcdrift.esprtc : &__srtcdrift.extrtc;
    g->last = t;
    g->slush = 0;
}

void SmallRTC::manageDrift(tmElements_t &p_tminput, bool internal) {
    if (__srtcdrift.paused) return;

    time_t t_rtc = doMakeTime(p_tminput);
    gsrdrifting* g = internal ? &__srtcdrift.esprtc : &__srtcdrift.extrtc;

    if (g->begin != 0 || g->drift == 0.0f) {
        g->last = t_rtc;
        return;
    }

    if (g->last == 0) {
        g->last = t_rtc;
        return;
    }

    double elapsed = static_cast<double>(t_rtc - g->last);
    if (elapsed <= 0.0) {
        g->last = t_rtc;
        return;
    }

    double correction = g->drift * elapsed;        // sec
    double total = g->slush + correction;
    int32_t whole_sec = static_cast<int32_t>(round(total));
    g->slush = total - static_cast<double>(whole_sec);

    if (whole_sec != 0) {
        time_t corrected = t_rtc - whole_sec;      // soustrait l'excès si RTC avance
        doBreakTime(corrected, p_tminput);
        set(p_tminput, true, internal);
        g->last = corrected;
        g->drifted = true;
    } else {
        g->last = t_rtc;
        g->drifted = false;
    }
}


void SmallRTC::beginDrift(tmElements_t &p_tminput, bool internal) {
    if (!internal) internal = b_forceesp32;
    gsrdrifting* g = internal ? &__srtcdrift.esprtc : &__srtcdrift.extrtc;
    if (g->begin == 0) {
        set(p_tminput, true, internal);   // écrit le RTC et remet les références de drift à 0
        // La référence est posée APRÈS set() (qui efface désormais g->begin).
        g->begin = doMakeTime(p_tminput);
        g->drift = 0.0f;
        g->fast = false;
        g->slush = 0.0f;
    }
}
void SmallRTC::pauseDrift(bool Pause) {
    __srtcdrift.paused = Pause;
}

void SmallRTC::endDrift(tmElements_t &p_tminput, bool internal) {
    if (!internal) internal = b_forceesp32;
    gsrdrifting* g = internal ? &__srtcdrift.esprtc : &__srtcdrift.extrtc;

    if (g->begin == 0) return;

    time_t t_ref = doMakeTime(p_tminput);        // temps de référence (ex: NTP)

    tmElements_t rtc_tm;
    read(rtc_tm, internal);
    time_t t_rtc = doMakeTime(rtc_tm);           // temps lu sur le RTC

    int64_t real_duration = t_ref - g->begin;    // durée réelle (référence)
    int64_t rtc_duration  = t_rtc - g->begin;    // durée mesurée par le RTC

    if (real_duration <= 0) {
        g->drift = 0.0f;
        g->begin = 0;
        return;
    }

    // Dérive totale en secondes (positif = RTC avance)
    int64_t total_drift_sec = rtc_duration - real_duration;
    g->fast = (total_drift_sec > 0);

    // Convertir en taux (sec/sec) pour usage interne
    g->drift = static_cast<float>(total_drift_sec) / static_cast<float>(real_duration);

    g->begin = 0;
    g->slush = 0.0f;
    set(p_tminput, true, internal); // applique la synchronisation finale
}
uint32_t SmallRTC::getDrift(bool internal) {
    if (!internal) internal = b_forceesp32;
    gsrdrifting* g = internal ? &__srtcdrift.esprtc : &__srtcdrift.extrtc;

    float drift_sec_per_sec = fabs(g->drift);
    float drift_sec_per_hour = drift_sec_per_sec * 3600.0f;
    return static_cast<uint32_t>(round(drift_sec_per_hour * 100.0f));
}
void SmallRTC::setDrift(uint32_t drift, bool isfast, bool internal) {
    if (!internal) internal = b_forceesp32;
    gsrdrifting* g = internal ? &__srtcdrift.esprtc : &__srtcdrift.extrtc;

    // drift = centièmes de seconde par heure → convertir en sec/sec
    float drift_sec_per_hour = static_cast<float>(drift) / 100.0f;
    float drift_sec_per_sec = drift_sec_per_hour / 3600.0f;
    g->drift = isfast ? drift_sec_per_sec : -drift_sec_per_sec;
    g->fast = isfast;
}

bool SmallRTC::isFastDrift(bool internal) {
    if (!internal) internal = b_forceesp32;
    return internal ? __srtcdrift.esprtc.fast : __srtcdrift.extrtc.fast;
}

bool SmallRTC::isNewMinute() {
    if (millis() >= __srtcdrift.newmin) {
        __srtcdrift.newmin += 60000U;
        return true;
    }
    return false;
}

bool SmallRTC::updatedDrift(bool internal) {
    if (!internal) internal = b_forceesp32;
    return internal ? __srtcdrift.esprtc.drifted : __srtcdrift.extrtc.drifted;
}

bool SmallRTC::checkingDrift(bool internal) {
    if (!internal) internal = b_forceesp32;
    return internal ? (__srtcdrift.esprtc.begin != 0) : (__srtcdrift.extrtc.begin != 0);
}

// ========================
// Alarm & Wakeup
// ========================
void SmallRTC::clearAlarm() {
#ifndef SMALL_RTC_NO_DS3232
    if (m_rtctype == RTC_DS3231) {
        rtc_ds.clearAlarm(DS3232RTC::ALARM_2);
        return;
    }
#endif
#ifndef SMALL_RTC_NO_PCF8563
    if (m_rtctype == RTC_PCF8563) {
        rtc_pcf.clearAlarm();
    }
#endif
}

void SmallRTC::nextMinuteWake(bool enabled) {
    tmElements_t t;
    read(t);
    atMinuteWake(t.Minute + 1, enabled);
}

void SmallRTC::atTimeWake(uint8_t hour, uint8_t minute, bool enabled) {
    atMinuteWake(hour, minute, enabled);
}

void SmallRTC::atMinuteWake(uint8_t minute, bool enabled) {
    atMinuteWake(RTC_OMIT_HOUR, minute, enabled);
}

void SmallRTC::atMinuteWake(uint8_t hour, uint8_t minute, bool enabled) {
    bool nextDay = false;
    tmElements_t t;
    int8_t wantedHour = static_cast<int8_t>(hour);
    int8_t wantedMinute = static_cast<int8_t>(minute);
    // RTC_OMIT_HOUR (0xFF) ne peut pas être détecté via hours (int8_t → -1 ≠ 255) :
    // on le propage explicitement à _validateWakeup.
    const bool noHour = (hour == RTC_OMIT_HOUR);

#ifndef SMALL_RTC_NO_INT
    if (m_rtctype == RTC_ESP32 || b_forceesp32) {
        _validateWakeup(wantedMinute, wantedHour, t, true, noHour);
        int64_t workHour = noHour ? 0 : static_cast<int64_t>(wantedHour) * 3600;
        int64_t workMin  = static_cast<int64_t>(wantedMinute) * 60;
        int64_t waitSec  = workHour + workMin - t.Second;
        if (waitSec <= 0) {
            // Heure demandée identique à l'heure courante : éviter le sous-débord
            // unsigned et un réveil immédiat en boucle, reporter à la minute suivante.
            waitSec += 60;
        }
        esp_sleep_enable_timer_wakeup(static_cast<uint64_t>(waitSec) * 1000000ULL);
    }
#endif

#ifndef SMALL_RTC_NO_DS3232
    if (m_rtctype == RTC_DS3231) {
        nextDay = _validateWakeup(wantedMinute, wantedHour, t, false, noHour);
        if (noHour) wantedHour = t.Hour;
        if (nextDay) t.Wday++;
        rtc_ds.clearAlarm(DS3232RTC::ALARM_2);
        rtc_ds.setAlarm(
            (!noHour ? DS3232RTC::ALM2_MATCH_HOURS : DS3232RTC::ALM2_MATCH_MINUTES),
            wantedMinute, wantedHour, (t.Wday % 7) + 1
        );
        rtc_ds.alarmInterrupt(DS3232RTC::ALARM_2, enabled);
    }
#endif

#ifndef SMALL_RTC_NO_PCF8563
    if (m_rtctype == RTC_PCF8563) {
        rtc_pcf.clearAlarm();
        nextDay = _validateWakeup(wantedMinute, wantedHour, t, false, noHour);
        if (noHour) wantedHour = 99;
        if (enabled) {
            rtc_pcf.setAlarm(wantedMinute % 60, wantedHour, 99, 99);
        } else {
            rtc_pcf.resetAlarm();
        }
    }
#endif

    // Alarmes PCF/DS récurrentes quotidiennement : l'info « nextDay » n'est pas nécessaire ici.
    (void)nextDay;

    // As of v2.3.7, ext0 wakeup is auto-enabled if m_rtc_pin is set
    if (m_rtc_pin && enabled) {
        esp_sleep_enable_ext0_wakeup(static_cast<gpio_num_t>(m_rtc_pin), 0);
    }
}

// ========================
// Utility Functions
// ========================
uint8_t SmallRTC::temperature() {
#ifndef SMALL_RTC_NO_DS3232
    if (m_rtctype == RTC_DS3231) {
        return rtc_ds.temperature();
    }
#endif
    return 255; // error
}

uint8_t SmallRTC::getType() { return m_rtctype; }
uint32_t SmallRTC::getADCPin() { return m_adc_pin; }
uint16_t SmallRTC::getLocalYearOffset() { return 2000; }  // année absolue = tm.Year + offset
float SmallRTC::getWatchyHWVer() { return f_watchyhwver; }

void SmallRTC::useESP32(bool enforce, bool need32K) {
#ifndef SMALL_RTC_NO_INT
    if (m_rtctype != RTC_ESP32) {
        b_forceesp32 = enforce;
    }
    if (need32K) {
        use32K(need32K);
    }
#endif
}

bool SmallRTC::onESP32() {
    return (m_rtctype == RTC_ESP32) || b_forceesp32;
}

/**************************
time_t SmallRTC::doMakeTime(tmElements_t tminput) {
    return makeTime(tminput); // expects Month=0–11, Wday=0–6
}

void SmallRTC::doBreakTime(time_t T, tmElements_t &p_tminout) {
    breakTime(T, p_tminout);
}
***************************/

// Conversion fiable : time_t (UTC) → tmElements_t 
//                  et tmElements_t → time_t

void SmallRTC::doBreakTime(time_t timeInput, tmElements_t &tm) {
    uint32_t seconds = timeInput % SECS_PER_DAY;
    tm.Second = seconds % 60;
    tm.Minute = (seconds / 60) % 60;
    tm.Hour = seconds / 3600;

    uint32_t days = timeInput / SECS_PER_DAY;

    const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    uint16_t year = 1970;
    while (true) {
        uint16_t yearDays = 365;
        if ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0)) {
            yearDays = 366;
        }
        if (days < yearDays) break;
        days -= yearDays;
        year++;
    }

    uint8_t month = 0;
    while (month < 12) {
        uint8_t dim = daysInMonth[month];
        if (month == 1 && ((year % 4 == 0 && year % 100 != 0) || (year % 400 == 0))) {
            dim = 29;
        }
        if (days < dim) break;
        days -= dim;
        month++;
    }

    tm.Year = year - 2000;
    tm.Month = month + 1;    // 1–12
    //tm.Month = month;
    tm.Day = days + 1;       // 1–31
    tm.Wday = (timeInput / SECS_PER_DAY + 4) % 7; // 0 = dimanche
}

// Conversion fiable : tmElements_t → time_t (UTC)
time_t SmallRTC::doMakeTime(tmElements_t tm) {

    uint16_t year = tm.Year + 2000;  // ✅ remettre l'année absolue
    uint32_t days = 0;

    // Jours complets des années précédentes
    for (uint16_t y = 1970; y < year; y++) {
        days += ( (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0) ) ? 366 : 365;
    }

    // Jours complets des mois précédents de l'année en cours
    const uint8_t daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    for (uint8_t m = 1; m < tm.Month; m++) {
        days += daysInMonth[m - 1];
        if (m == 2 && ( (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0) )) {
            days++; // année bissextile
        }
    }

    // Jours écoulés dans le mois courant (tm.Day commence à 1)
    days += (tm.Day - 1);

    // Calcul final en secondes
    time_t t = ((days * SECS_PER_DAY) +
                (tm.Hour * 3600) +
                (tm.Minute * 60) +
                tm.Second);

    return t;
}


bool SmallRTC::isOperating() {
    return b_operational || m_rtctype == RTC_ESP32 || b_forceesp32;
}

bool SmallRTC::rtcClockValid() {
    return !b_pcf_invalid;
}

void SmallRTC::checkStatus(bool reset_op) {
#ifndef SMALL_RTC_NO_DS3232
    if (b_operational && m_rtctype == RTC_DS3231) {
        b_operational = !rtc_ds.oscStopped(reset_op);
    }
#endif
}

float SmallRTC::getRTCBattery(bool critical) {
#ifndef SMALL_RTC_NO_PCF8563
    if (m_rtctype == RTC_PCF8563) {
        return critical ? 3.45f : 3.58f;
    }
#endif
#ifndef SMALL_RTC_NO_DS3232
    if (m_rtctype == RTC_DS3231) {
        return critical ? 3.65f : 3.69f;
    }
#endif
    return critical ? 3.45f : 3.49f;
}

void SmallRTC::use32K(bool active) {
    if (m_rtctype == RTC_ESP32 || b_forceesp32) {
        b_use32K = active;
    }
}

bool SmallRTC::_validateWakeup(int8_t &mins, int8_t &hours, tmElements_t &t_data, bool b_internal, bool noHour) {
    read(t_data, b_internal);
    // hours est un int8_t : la comparaison avec RTC_OMIT_HOUR (0xFF) ne peut
    // jamais réussir (-1 != 255). Le drapeau explicite noHour fait foi.
    bool b_NoHour = noHour || (hours == RTC_OMIT_HOUR);
    if (b_NoHour) hours = 0;

    // Normalize minutes
    int8_t extraHours = mins / 60;
    mins %= 60;
    if (mins < 0) {
        mins += 60;
        extraHours--;
    }
    hours += extraHours;

    // Handle minute wrap for "next minute" logic
    if (b_NoHour && !b_internal && mins <= t_data.Minute) {
        hours++;
    }

    bool nextDay = (hours > 23);
    hours %= 24;
    if (hours < 0) hours += 24;

    // For internal ESP32 timer, compute offset from current time
    if (b_internal) {
        mins -= t_data.Minute;
        if (mins < 0) {
            mins += 60;
            hours--;
        }
        if (!b_NoHour) {
            hours -= t_data.Hour;
            if (hours < 0) hours += 24;
        }
    }

    return nextDay;
}

// Static helper – parses "YYYY:MM:DD:HH:MM:SS"
static String _getValue(String data, char separator, int index) {
    int found = 0;
    int start = 0;
    int end = -1;
    for (int i = 0; i <= data.length(); i++) {
        if (i == data.length() || data.charAt(i) == separator) {
            if (found == index) {
                return data.substring(start, i);
            }
            found++;
            start = i + 1;
        }
    }
    return "";
}
