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

#ifndef YANCHY_MEDICCONFIG_H
#define YANCHY_MEDICCONFIG_H

#include <ArduinoNvs.h>
#include <vector>
#include <cstdint>

// Medication reminder slots (RemindMedic). Each slot (Morning/Noon/Evening) has
// an enabled flag and a wake time (hour:minute). Stored as an NVS blob
// "medicSlots": 3 slots x 3 bytes, layout per slot = [enabled, hour, minute].
struct MedicSlotConfig {
    bool enabled = false;
    uint8_t hour = 8;
    uint8_t minute = 0;
};

inline constexpr uint8_t MEDIC_SLOT_COUNT = 3;
inline constexpr uint8_t MEDIC_BLOB_BYTES = MEDIC_SLOT_COUNT * 3; // 9
inline constexpr const char *MEDIC_NVS_KEY = "medicSlots";

// Default times per slot: Morning 08:00, Noon 12:00, Evening 18:00.
inline constexpr uint8_t MEDIC_DEFAULT_HOURS[MEDIC_SLOT_COUNT] = {8, 12, 18};

// Load the 3 slot configs. If nothing is stored yet, derive the enabled flags
// from the legacy "medication" bitmask (older firmware) and default the times.
inline void loadMedicSlots(ArduinoNvs *nvs, MedicSlotConfig slots[MEDIC_SLOT_COUNT]) {
    std::vector<uint8_t> blob = nvs->getBlob(MEDIC_NVS_KEY);
    if (blob.size() == MEDIC_BLOB_BYTES) {
        for (uint8_t i = 0; i < MEDIC_SLOT_COUNT; ++i) {
            slots[i].enabled = blob[i * 3 + 0] != 0;
            slots[i].hour = blob[i * 3 + 1];
            slots[i].minute = blob[i * 3 + 2];
        }
        return;
    }
    // Migration: legacy "medication" bitmask -> enabled flags, default times.
    const uint8_t legacyMask = static_cast<uint8_t>(nvs->getInt("medication", 0));
    for (uint8_t i = 0; i < MEDIC_SLOT_COUNT; ++i) {
        slots[i].enabled = (legacyMask & (1u << i)) != 0;
        slots[i].hour = MEDIC_DEFAULT_HOURS[i];
        slots[i].minute = 0;
    }
}

// Persist the 3 slot configs to NVS.
inline void saveMedicSlots(ArduinoNvs *nvs, const MedicSlotConfig slots[MEDIC_SLOT_COUNT]) {
    uint8_t blob[MEDIC_BLOB_BYTES];
    for (uint8_t i = 0; i < MEDIC_SLOT_COUNT; ++i) {
        blob[i * 3 + 0] = slots[i].enabled ? 1 : 0;
        blob[i * 3 + 1] = slots[i].hour;
        blob[i * 3 + 2] = slots[i].minute;
    }
    nvs->setBlob(MEDIC_NVS_KEY, blob, MEDIC_BLOB_BYTES);
}

#endif // YANCHY_MEDICCONFIG_H