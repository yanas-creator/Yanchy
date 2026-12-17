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
#ifndef YANCHY_FEATURES_H
#define YANCHY_FEATURES_H

// =====================================================
// Compile-time feature selection.
//
// Each flag defaults to 1 (enabled). Override with tools/setup.sh:
//   ./tools/setup.sh --no-games --no-tides
// The script writes the disabled defines into .pio/features_override.h,
// which is included below if present.
//
// PlatformIO 6.2 has no --extra-build-flags, so overrides go through this
// generated header (included from platformio.ini via -I .pio).
// =====================================================

#if __has_include("features_override.h")
#include "features_override.h"
#endif

// ---------------------------------------------------- individual features --

#ifndef YANCHY_FEATURE_TIDES
#define YANCHY_FEATURE_TIDES 1
#endif

#ifndef YANCHY_FEATURE_QRCODE
#define YANCHY_FEATURE_QRCODE 1
#endif

#ifndef YANCHY_FEATURE_VAULT
#define YANCHY_FEATURE_VAULT 1
#endif

// Weather submenu (OpenWeatherMap). Also disables the meteo cron job,
// which depends on UpdateMeteoOption.
#ifndef YANCHY_FEATURE_WEATHER
#define YANCHY_FEATURE_WEATHER 1
#endif

// Master switch for all scheduled jobs (see src/CronJobs.cpp).
#ifndef YANCHY_FEATURE_CRONJOBS
#define YANCHY_FEATURE_CRONJOBS 1
#endif

// Automatic daily meteo fetch cron job. Disable it to keep the weather option
// (manual fetch from the menu) without the daily WiFi wake. Requires
// YANCHY_FEATURE_WEATHER; needs YANCHY_FEATURE_CRONJOBS to run.
#ifndef YANCHY_FEATURE_CRON_WEATHER
#define YANCHY_FEATURE_CRON_WEATHER 1
#endif

// Bubble level (accelerometer).
#ifndef YANCHY_FEATURE_LEVEL
#define YANCHY_FEATURE_LEVEL 1
#endif

#ifndef YANCHY_FEATURE_SOLARCOMPASS
#define YANCHY_FEATURE_SOLARCOMPASS 1
#endif

#ifndef YANCHY_FEATURE_TRIP
#define YANCHY_FEATURE_TRIP 1
#endif

// Steps history graph.
#ifndef YANCHY_FEATURE_STEPSGRAPH
#define YANCHY_FEATURE_STEPSGRAPH 1
#endif

// FastWave e-ink waveform test tool (sprite + frame rate). Development aid for
// the custom fast differential port; not a user-facing feature.
#ifndef YANCHY_FEATURE_FASTWAVE
#define YANCHY_FEATURE_FASTWAVE 1
#endif

// -------------------------------------------------------------- games ------

#ifndef YANCHY_FEATURE_GAME_TETRIS
#define YANCHY_FEATURE_GAME_TETRIS 1
#endif

#ifndef YANCHY_FEATURE_GAME_PONG
#define YANCHY_FEATURE_GAME_PONG 1
#endif

#ifndef YANCHY_FEATURE_GAME_SNAKE
#define YANCHY_FEATURE_GAME_SNAKE 1
#endif

#ifndef YANCHY_FEATURE_GAME_BREAKOUT
#define YANCHY_FEATURE_GAME_BREAKOUT 1
#endif

#ifndef YANCHY_FEATURE_GAME_FLAPPY
#define YANCHY_FEATURE_GAME_FLAPPY 1
#endif

#ifndef YANCHY_FEATURE_GAME_2048
#define YANCHY_FEATURE_GAME_2048 1
#endif

#ifndef YANCHY_FEATURE_GAME_SOKOBAN
#define YANCHY_FEATURE_GAME_SOKOBAN 1
#endif

#ifndef YANCHY_FEATURE_GAME_CONNECT4
#define YANCHY_FEATURE_GAME_CONNECT4 1
#endif

#ifndef YANCHY_FEATURE_GAME_LIGHTSOUT
#define YANCHY_FEATURE_GAME_LIGHTSOUT 1
#endif

#ifndef YANCHY_FEATURE_GAME_MINESWEEPER
#define YANCHY_FEATURE_GAME_MINESWEEPER 1
#endif

#ifndef YANCHY_FEATURE_GAME_AWALE
#define YANCHY_FEATURE_GAME_AWALE 1
#endif

#ifndef YANCHY_FEATURE_GAME_BLACKJACK
#define YANCHY_FEATURE_GAME_BLACKJACK 1
#endif

// True when at least one game is enabled (games submenu / page visibility).
#define YANY_GAME \
    (YANCHY_FEATURE_GAME_TETRIS || YANCHY_FEATURE_GAME_PONG || \
     YANCHY_FEATURE_GAME_SNAKE || YANCHY_FEATURE_GAME_BREAKOUT || \
     YANCHY_FEATURE_GAME_FLAPPY || YANCHY_FEATURE_GAME_2048 || \
     YANCHY_FEATURE_GAME_SOKOBAN || YANCHY_FEATURE_GAME_CONNECT4 || \
     YANCHY_FEATURE_GAME_LIGHTSOUT || YANCHY_FEATURE_GAME_MINESWEEPER || \
     YANCHY_FEATURE_GAME_AWALE || YANCHY_FEATURE_GAME_BLACKJACK)

// ------------------------------------------------- compile-safe shims ------
// Call sites (Menu.cpp, Yanchy.cpp) use these instead of referencing option
// classes directly, so disabled games expand to `false` / 0 and never break
// compilation. Requires the corresponding option header to be included where
// the macro is used.

#if YANCHY_FEATURE_GAME_TETRIS
#define YGAME_TET_RUNNING TetrisOption::isRunning()
#else
#define YGAME_TET_RUNNING false
#endif

#if YANCHY_FEATURE_GAME_2048
#define YGAME_G2048_RUNNING Game2048Option::isRunning()
#else
#define YGAME_G2048_RUNNING false
#endif

#if YANCHY_FEATURE_GAME_SOKOBAN
#define YGAME_SOK_RUNNING SokobanOption::isRunning()
#define YGAME_SOK_UNDO SokobanOption::CHORD_UNDO
#define YGAME_SOK_RESTART SokobanOption::CHORD_RESTART
#else
#define YGAME_SOK_RUNNING false
#define YGAME_SOK_UNDO 0
#define YGAME_SOK_RESTART 0
#endif

#if YANCHY_FEATURE_GAME_MINESWEEPER
#define YGAME_MINE_RUNNING MinesweeperOption::isRunning()
#else
#define YGAME_MINE_RUNNING false
#endif

#if YANCHY_FEATURE_GAME_CONNECT4
#define YGAME_CON4_RUNNING Connect4Option::isRunning()
#else
#define YGAME_CON4_RUNNING false
#endif

#if YANCHY_FEATURE_GAME_LIGHTSOUT
#define YGAME_LOUT_RUNNING LightsOutOption::isRunning()
#else
#define YGAME_LOUT_RUNNING false
#endif

#if YANCHY_FEATURE_GAME_AWALE
#define YGAME_AWALE_RUNNING AwaleOption::isRunning()
#else
#define YGAME_AWALE_RUNNING false
#endif

#if YANCHY_FEATURE_GAME_BLACKJACK
#define YGAME_BJ_RUNNING BlackjackOption::isRunning()
#else
#define YGAME_BJ_RUNNING false
#endif

#endif // YANCHY_FEATURES_H