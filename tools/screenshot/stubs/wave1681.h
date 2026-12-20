// Stub: Watchy/Display.h includes wave1681.h for the SSD1681 LUT builder.
// The host harness never arms a waveform, so only the byte-count macro is
// needed (WatchyDisplay declares a _fastLut[WAVE1681_BYTES] member).
#pragma once
#include <cstdint>

#ifndef WAVE1681_BYTES
#define WAVE1681_BYTES 153
#endif