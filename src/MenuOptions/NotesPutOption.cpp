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
#include "NotesPutOption.h"
#include "TextPortal.h"

NotesPutOption::NotesPutOption(ArduinoNvs *nvs) : _nvs(nvs) {}

std::string NotesPutOption::getTitle() {
    return ">Put in Notes";
}

std::string NotesPutOption::getDescription(const StackPage &stackPage) {
    if (!_status.empty()) return _status;
    return "AP: Yanchy";
}

bool NotesPutOption::onSelectButtonPressed(const StackPage &stackPage) {
    runConfigPortal();
    return false;
}

void NotesPutOption::runConfigPortal() {
    // shortcut: no timeout + prefill on purpose — this portal doubles as the
    // browser-based notes editor (a timeout would cut an editing session;
    // prefill is needed to edit an existing note). Accepted residuals: an
    // abandoned portal (no Back press) keeps the watch awake; the open AP
    // exposes the prefilled note via GET / (low softAP range keeps this to
    // physical proximity). VaultPut (view-only) expires after 5 min.
    runTextPortal({_nvs, "notes", "Notes", "NOTES-PUT", true, 0, &_status});
}