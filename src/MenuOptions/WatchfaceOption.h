/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If not, see <http://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_WATCHFACEOPTION_H
#define YANCHY_WATCHFACEOPTION_H

class WatchfaceOption : public AbstractOption {
public:
    WatchfaceOption(Screen *screen, ArduinoNvs *nvs) : _screen(screen), _nvs(nvs) {}

    std::string getTitle() override {
        return ">Watchface";
    }

    std::string getDescription(const StackPage& stackPage) override {
        int64_t watchface = _nvs->getInt("watchface", 0);
        uint32_t count = (uint32_t)_screen->getFaces().size();
        // NVS may hold a stale/corrupt value: clamp before .at() (would throw
        // std::out_of_range on a negative or out-of-range index).
        if (watchface < 0 || (uint32_t)watchface >= count) watchface = 0;
        return _screen->getFaces().at((uint32_t)watchface)->getName();
    }

    void onNextButtonPressed() override {}

    void onPrevButtonPressed() override {}

    bool onSelectButtonPressed(const StackPage &stackPage) override {
        int64_t watchface = _nvs->getInt("watchface", 0);
        uint32_t watchFaceCount = (uint32_t)_screen->getFaces().size();
        // Normalize a corrupt NVS value first: a negative index would otherwise
        // propagate through the modulo and be written back.
        if (watchface < 0 || (uint32_t)watchface >= watchFaceCount) watchface = 0;
        _nvs->setInt("watchface", (int32_t)((watchface + 1) % watchFaceCount));
        return false;
    }

    void onBackButtonPressed() override {}

private:
    Screen *_screen;
    ArduinoNvs *_nvs;
};

#endif //YANCHY_WATCHFACEOPTION_H
