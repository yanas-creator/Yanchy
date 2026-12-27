/* This file is part of Yanchy.
   Copyright 2026, Yanas <sebastien.motala@gmail.com>

   Yanchy is free software: you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation, either version 3 of the License, or
   (at your option) any later version.

   Yanchy is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with Yanchy. If not, see <http://www.gnu.org/licenses/>.
*/

#include "NTPOption.h"
#include "Yanchy.h"
#include "WiFiHelper.h"
#include "Dmesg.h"

NTPOption::NTPOption(NTP *ntp) : _ntp(ntp), _synced(false), _error(false), _syncing(false) {}

std::string NTPOption::getDescription(const StackPage& stackPage) {
    if (_driftBlocked) {
        return "Drift in progress";
    }
    if (_error) {
        return "WiFi not set up";
    }
    if (_syncing) return "Syncing ...";
    if (_synced) return "[Synced!]";
    return "Sync time via NTP";
}

bool NTPOption::onSelectButtonPressed(const StackPage& stackPage) {
    if (!_ntp) {
        _error = true;
        return false;
    }

    if (_synced || _syncing) return false;

    // A drift measurement in progress must not be invalidated by an RTC
    // write: refuse the sync and tell the user (NTP::sync() also guards
    // against this, but fail fast here before touching WiFi).
    _driftBlocked = _ntp->isDriftInProgress();
    if (_driftBlocked) {
        extern Yanchy yanchy;
        yanchy.updateMenu();
        yanchy.getScreen().update(true);
        return false;
    }

    // Unified Wi-Fi check
    if (!WiFiHelper::hasStoredCredentials()) {
        _error = true;
        extern Yanchy yanchy;
        yanchy.updateMenu();
        yanchy.getScreen().update(true);
        return false;
    }

    _syncing = true;
    _error = false;
    _synced = false;
    _driftBlocked = false;

    extern Yanchy yanchy;
    yanchy.updateMenu();
    yanchy.getScreen().update(true);

    bool success = _ntp->sync();

    // Record the manual NTP sync in the boot ring buffer (OK/FAIL).
    Dmesg::push(success ? "ntp-sync OK" : "ntp-sync FAIL");

    _syncing = false;
    _synced = success;
    _error = !success;

    return false;
}
