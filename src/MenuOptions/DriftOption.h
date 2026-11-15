#ifndef YANCHY_DRIFTOPTION_H
#define YANCHY_DRIFTOPTION_H

#include "AbstractOption.h"
#include "SmallRTC.h"
#include "NTP.h"
#include "ArduinoNvs.h"
#include "log.h"

class DriftOption : public AbstractOption {
public:
    DriftOption(NTP *ntp, SmallRTC *smallRTC, ArduinoNvs *nvs);

    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;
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
};

#endif //YANCHY_DRIFTOPTION_H
