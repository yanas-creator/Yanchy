#ifndef YANCHY_DRIFTOPTION_H
#define YANCHY_DRIFTOPTION_H

#include "AbstractOption.h"
#include "SmallRTC.h"
#include "NTP.h"
#include "ArduinoNvs.h"
#include "log.h"

class DriftOption : public AbstractOption {
public:
    // Minimum measurement duration before the correction can be ended (7 days)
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
    NTP *_ntp;
    SmallRTC *_smallRTC;
    ArduinoNvs *_nvs;
    bool _changed = false;
    bool _wifiError = false;
    bool _ntpError = false;
    bool _driftError = false;
    bool _tooEarlyError = false;
    bool _waitingInfo = false;
};

#endif //YANCHY_DRIFTOPTION_H
