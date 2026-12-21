#ifndef YANCHY_DRIFTOPTION_H
#define YANCHY_DRIFTOPTION_H

#include "AbstractOption.h"
#include "SmallRTC.h"
#include "NTP.h"
#include "ArduinoNvs.h"
#include "log.h"

class DriftOption : public AbstractOption {
public:
    // Default minimum measurement duration before the correction can be ended
    // (7 days). The actual minimum is runtime-configurable via the NVS key
    // "drift_min_hours" (see DriftMinOption); shorter windows are only meant
    // for testing the flow and give a noisier drift estimate.
    //
    // Rationale for the 7-day default: the PCF8563 has no temperature
    // compensation (no TCXO); with a standard 32.768 kHz quartz it typically
    // drifts by ~±20 ppm (~±1.7 s/day). The drift rate is computed from
    // whole-second timestamps (RTC and NTP), so the total drift measurement
    // carries ~±1-2 s of quantization/network noise. Over 7 days a typical
    // drift accumulates to ~12 s, i.e. the noise stays around ~±12% of the
    // measured rate — good enough for the software correction (which is
    // re-synced periodically anyway). Shorter windows (e.g. 1-3 days) would
    // make the noise dominate; 14 days would only marginally improve accuracy
    // (~±6%) while doubling the wait time.
    static constexpr int64_t DRIFT_DEFAULT_MIN_HOURS = 7LL * 24;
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

    // Minimum measurement duration in seconds: NVS "drift_min_hours"
    // (default DRIFT_DEFAULT_MIN_HOURS), clamped to 1h..30d.
    int64_t minDurationSec();

    NTP *_ntp;
    SmallRTC *_smallRTC;
    ArduinoNvs *_nvs;
    bool _wifiError = false;
    bool _ntpError = false;
    bool _driftError = false;
    bool _waitingInfo = false;
    bool _starting = false; // intermediate state while NTP sync runs
};

#endif //YANCHY_DRIFTOPTION_H
