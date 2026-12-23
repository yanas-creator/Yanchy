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
#ifndef YANCHY_TEXTPORTAL_H
#define YANCHY_TEXTPORTAL_H

#include <Arduino.h>
#include <string>
#include "ArduinoNvs.h"

// Shared SoftAP text portal (AP "Yanchy", http://192.168.4.1): serves a
// textarea, stores the submitted text as an NVS blob under `nvsKey` (an empty
// submission clears it). Used by VaultPutOption and NotesPutOption.
struct TextPortalConfig {
    ArduinoNvs *nvs;
    const char *nvsKey;      // NVS blob key ("vault" / "notes")
    const char *displayName; // shown in the web page ("Vault" / "Notes")
    const char *tag;         // log tag
    bool prefill;            // pre-fill the textarea with the stored text
    uint32_t timeoutMs;      // portal auto-expiry; 0 = no timeout (browser editor)
    std::string *status;     // menu description shown during the portal
};

void runTextPortal(const TextPortalConfig &cfg);

#endif // YANCHY_TEXTPORTAL_H