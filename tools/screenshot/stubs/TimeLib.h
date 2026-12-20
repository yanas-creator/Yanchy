// Minimal TimeLib.h stub for host rendering harness.
// ScreenInfo.h includes it; the faces only use DateTime (from DateTime.h) and
// the system time_t (mktime in DefaultFace), so we must NOT re-typedef time_t
// (it would clash with glibc's `typedef __time_t time_t`). Just pull in <ctime>.
#pragma once
#include <cstdint>
#include <ctime>

#define SECS_PER_MIN  60UL
#define SECS_PER_HOUR 3600UL
#define SECS_PER_DAY  86400UL