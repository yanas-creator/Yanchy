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
#ifndef YANCHY_LOG_H
#define YANCHY_LOG_H
#pragma once
#include <Arduino.h>

#ifdef ESP_LOGE
#undef ESP_LOGE
#endif

#ifdef ESP_LOGW
#undef ESP_LOGW
#endif

#ifdef ESP_LOGI
#undef ESP_LOGI
#endif

#ifdef ESP_LOGD
#undef ESP_LOGD
#endif

#ifdef ESP_LOGV
#undef ESP_LOGV
#endif



// Verbose debug logs (ESP_LOGD / ESP_LOGV). Performance plan lot 1:
// per-wake debug logs cost CPU formatting + UART time on every wake-up.
// Set YANCHY_LOG_VERBOSE=1 (e.g. -DYANCHY_LOG_VERBOSE=1 in build_flags)
// to re-enable them.
#ifndef YANCHY_LOG_VERBOSE
#define YANCHY_LOG_VERBOSE 0
#endif

#ifdef ANSI_LOGS_COLORS
 #define ANSI_COLOR_RED     "\x1b[38;5;196m" //"\x1b[91m" 
 #define ANSI_COLOR_GREEN   "\x1b[38;5;046m"  //"\x1b[92m"
 #define ANSI_COLOR_YELLOW  "\x1b[38;5;226m" //"\x1b[93m"
 #define ANSI_COLOR_BLUE    "\x1b[94m"
 #define ANSI_COLOR_CYAN    "\x1b[38;5;51m"  //"\x1b[96m"
 #define ANSI_COLOR_RESET   "\x1b[0m"

 #define ESP_LOGE(tag, format, ...) \
    Serial.printf(ANSI_COLOR_RED "E [%s] " format ANSI_COLOR_RESET "\r\n", tag, ##__VA_ARGS__)

 #define ESP_LOGW(tag, format, ...) \
    Serial.printf(ANSI_COLOR_YELLOW "W [%s] " format ANSI_COLOR_RESET "\r\n", tag, ##__VA_ARGS__)

 #define ESP_LOGI(tag, format, ...) \
    Serial.printf(ANSI_COLOR_GREEN "I [%s] " format ANSI_COLOR_RESET "\r\n", tag, ##__VA_ARGS__)

 #if YANCHY_LOG_VERBOSE
  #define ESP_LOGD(tag, format, ...) \
    Serial.printf(ANSI_COLOR_CYAN "D [%s] " format ANSI_COLOR_RESET "\r\n", tag, ##__VA_ARGS__)

  #define ESP_LOGV(tag, format, ...) \
    Serial.printf(ANSI_COLOR_BLUE "V [%s] " format ANSI_COLOR_RESET "\r\n", tag, ##__VA_ARGS__)
 #else
  #define ESP_LOGD(tag, format, ...) ((void)0)
  #define ESP_LOGV(tag, format, ...) ((void)0)
 #endif

#else
 #define ESP_LOGE(tag, format, ...) Serial.printf("E [%s] " format "\r\n", tag, ##__VA_ARGS__)
 #define ESP_LOGW(tag, format, ...) Serial.printf("W [%s] " format "\r\n", tag, ##__VA_ARGS__)
 #define ESP_LOGI(tag, format, ...) Serial.printf("I [%s] " format "\r\n", tag, ##__VA_ARGS__)
 #if YANCHY_LOG_VERBOSE
  #define ESP_LOGD(tag, format, ...) Serial.printf("D [%s] " format "\r\n", tag, ##__VA_ARGS__)
  #define ESP_LOGV(tag, format, ...) Serial.printf("V [%s] " format "\r\n", tag, ##__VA_ARGS__)
 #else
  #define ESP_LOGD(tag, format, ...) ((void)0)
  #define ESP_LOGV(tag, format, ...) ((void)0)
 #endif
#endif

#endif //YANCHY_LOG_H
