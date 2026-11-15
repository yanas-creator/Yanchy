/*
This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>
*/
#ifndef YANCHY_UPDATEMETEOOPTION_H
#define YANCHY_UPDATEMETEOOPTION_H

#include "AbstractOption.h"
#include "MeteoCache.h"
#include <Adafruit_GFX.h>
#include <string>

// Récupère les prévisions OpenWeatherMap et les enregistre en NVS.
class UpdateMeteoOption : public AbstractOption {
public:
    UpdateMeteoOption() = default;

    std::string getTitle() override;
    std::string getDescription(const StackPage& stackPage) override;

    void onNextButtonPressed() override {}
    void onPrevButtonPressed() override {}
    bool onSelectButtonPressed(const StackPage& stackPage) override;
    void onBackButtonPressed() override {}

    // Mise à jour sans interface (réveil RTC quotidien). Bloquant (WiFi + HTTP).
    static bool autoFetch() { UpdateMeteoOption u; return u.fetchAndSave(); }

private:
    bool fetchAndSave();
    static const char* weatherLabel(int weatherId);

    bool _fetching = false;
    bool _error = false;
    bool _ok = false;
    char _errorMsg[32] = {0};
    char _statusMsg[40] = {0};
};

#endif
