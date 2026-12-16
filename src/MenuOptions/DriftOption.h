#ifndef YANCHY_DRIFTOPTION_H
#define YANCHY_DRIFTOPTION_H

#include "AbstractOption.h"
#include "SmallRTC.h"
#include "NTP.h"
#include "ArduinoNvs.h"
#include "log.h"

class DriftOption : public AbstractOption {
public:
    // Minimum measurement duration before the correction can be ended (7 days).
    //
    // Rationale: the PCF8563 has no temperature compensation (no TCXO); with a
    // standard 32.768 kHz quartz it typically drifts by ~±20 ppm (~±1.7 s/day).
    // The drift rate is computed from whole-second timestamps (RTC and NTP),
    // so the total drift measurement carries ~±1-2 s of quantization/network
    // noise. Over 7 days a typical drift accumulates to ~12 s, i.e. the noise
    // stays around ~±12% of the measured rate — good enough for the software
    // correction (which is re-synced periodically anyway). Shorter windows
    // (e.g. 1-3 days) would make the noise dominate; 14 days would only
    // marginally improve accuracy (~±6%) while doubling the wait time.
    static constexpr int64_t DRIFT_MIN_DURATION_SEC = 7LL * 24 * 3600;
    DriftOption(NTP *ntp, SmallRTC *smallRTC, ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;
    std::string getDescriptionLine2(const StackPage& stackPage) override;
    void onNextButtonPressed() override;
    void onPrevButtonPressed() override;
    bool onSelectButtonPressed(const StackPage &stackPage) override;
    void onBackButtonPressed() override;

private:
    // Remaining seconds before the minimum measurement duration is reached.
    // Returns -1 if no measurement start is recorded in NVS.
    int64_t remainingSeconds();

    NTP *_ntp;
    SmallRTC *_smallRTC;
    ArduinoNvs *_nvs;
    bool _wifiError = false;
    bool _ntpError = false;
    bool _driftError = false;
    bool _waitingInfo = false;
};

#endif //YANCHY_DRIFTOPTION_H
