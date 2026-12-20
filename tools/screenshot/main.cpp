// Host rendering harness for Yanchy watchfaces.
// Compiles the REAL face code (DefaultFace, AnalogFace, FluxFace) against host
// shims (GxEPD2/Arduino/SPI/TimeLib) + the REAL Adafruit_GFX + REAL fonts from
// src/resources.h. Each face draws into a 200x200 1-bit framebuffer; we dump it
// as a PGM (bit=1 -> white, bit=0 -> black) which build.sh converts to PNG.
//
// Usage: ./render <face-name> [scene]   e.g. ./render default time
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <memory>

#include "ScreenInfo.h"
#include "Theme.h"
#include "DateTime.h"
#include "Faces/DefaultFace.h"
#include "Faces/AnalogFace.h"
#include "Faces/FluxFace.h"
#include "MenuOptions/AbstractOption.h"
#include "StackPage.h"

// Host display type: the shim GxEPD2_BW template parameterised on WatchyDisplay.
// We never instantiate WatchyDisplay itself (no SPI), only use its static consts.
#include <GxEPD2_BW.h>
#include "Watchy/Display.h"

using HostDisplay = GxEPD2_BW<WatchyDisplay, WatchyDisplay::HEIGHT>;

static void dump_pgm(HostDisplay& disp, const char* path) {
    // 200x200, MSB-first, 25 bytes/row. bit=1 -> white(255), bit=0 -> black(0).
    FILE* f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(1); }
    fprintf(f, "P5\n200 200\n255\n");
    const uint8_t* buf = disp.buffer();
    for (int y = 0; y < 200; y++) {
        for (int x = 0; x < 200; x++) {
            uint32_t i = x / 8 + uint32_t(y) * 25;
            uint8_t bit = (buf[i] >> (7 - x % 8)) & 1;
            fputc(bit ? 255 : 0, f);
        }
    }
    fclose(f);
    printf("wrote %s\n", path);
}

static ScreenInfo make_info() {
    ScreenInfo si;
    // 10:09, Wednesday 12 June 2026 (year offset from 2000 = 26)
    si.time.second = 0;
    si.time.minute = 9;
    si.time.hour   = 10;
    si.time.dayOfTheWeek = 3;
    si.time.day   = 12;
    si.time.month = 6;
    si.time.year  = 26;
    si.steps = 2400;
    si.battery = 78;
    si.title = ">Default";
    si.description = "Yanchy";
    si.description2 = "";
    si.menuVisible = false;
    si.hasAlarm = false;
    si.alarmRinging = false;
    si.alarmMedicSlot = 0;
    si.currentOption = nullptr;
    return si;
}

int main(int argc, char** argv) {
    std::string face = (argc > 1) ? argv[1] : "default";
    bool dark = (argc > 2 && std::string(argv[2]) == "dark");
    g_darkTheme = dark;

    HostDisplay disp;
    ScreenInfo si = make_info();

    // Screen.cpp fills the whole screen with themeBg() before face->draw()
    // (Screen.cpp:78). Mirror that so the background matches the theme; without
    // it the buffer stays at its white init value and dark-theme (white) text is
    // invisible.
    auto render = [&](auto& face, const char* path) {
        disp.fillScreen(themeBg());
        face.draw(si);
        dump_pgm(disp, path);
    };

    if (face == "default") {
        DefaultFace f(&disp);
        render(f, dark ? "out/default_dark.pgm" : "out/default.pgm");
    } else if (face == "analog") {
        AnalogFace f(&disp);
        render(f, dark ? "out/analog_dark.pgm" : "out/analog.pgm");
    } else if (face == "flux") {
        FluxFace f(&disp);
        render(f, dark ? "out/flux_dark.pgm" : "out/flux.pgm");
    } else if (face == "all") {
        {
            DefaultFace f(&disp);
            render(f, "out/default.pgm");
        }
        {
            AnalogFace f(&disp);
            render(f, "out/analog.pgm");
        }
        {
            FluxFace f(&disp);
            render(f, "out/flux.pgm");
        }
    } else {
        fprintf(stderr, "unknown face '%s' (default|analog|flux|all)\n", face.c_str());
        return 1;
    }
    return 0;
}