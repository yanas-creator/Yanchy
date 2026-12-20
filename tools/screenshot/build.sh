#!/usr/bin/env bash
# Build + run the host rendering harness, convert PGM -> PNG.
# Compiles the REAL face code against host shims + real Adafruit_GFX + real fonts.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
STUBS="$HERE/stubs"
GFX="$ROOT/.pio/libdeps/esp32dev/Adafruit GFX Library"
OUT="$HERE/out"
mkdir -p "$OUT"

CXX="${CXX:-g++}"
# -DARDUINO must be set before any header: Adafruit_GFX.h tests `#if ARDUINO>=100`
# at the very top, before it includes Arduino.h, so a #define inside the stub is
# too late. The compile flag guarantees it is defined from the start.
CXXFLAGS=(-std=gnu++17 -O2 -Wall -Wno-unused-parameter -Wno-sign-compare -DARDUINO=10600)

# Include order matters: stubs first (host GxEPD2/Arduino/SPI/TimeLib win over
# the vendored ones), then real Adafruit GFX. Project src/ is added with
# -iquote (quoted includes only) so src/features.h does NOT shadow the system
# <features.h> pulled in by <stdio.h>.
INCLUDES=(
    -I"$STUBS"
    -I"$GFX"
    -iquote"$ROOT/src"
    -iquote"$ROOT"
    -iquote"$ROOT/resources/flux/fonts"
)

SOURCES=(
    "$HERE/main.cpp"
    "$ROOT/src/Theme.cpp"
    "$ROOT/src/Faces/DefaultFace.cpp"
    "$ROOT/src/Faces/AnalogFace.cpp"
    "$ROOT/src/Faces/FluxFace.cpp"
    "$ROOT/src/GreyStyle.cpp"
    "$GFX/Adafruit_GFX.cpp"
)

echo "compiling host harness..."
"$CXX" "${CXXFLAGS[@]}" "${INCLUDES[@]}" "${SOURCES[@]}" -o "$OUT/render"

# Run: render every scene, then convert PGM -> PNG. main.cpp writes to relative
# "out/", so run from the harness dir where out/ lives.
cd "$HERE"
for face in default analog flux; do
    "$OUT/render" "$face"
    "$OUT/render" "$face" dark
done

echo "converting PGM -> PNG..."
for pgm in "$OUT"/*.pgm; do
    png="${pgm%.pgm}.png"
    magick "$pgm" "$png"
    echo "  $pgm -> $png"
done

echo "done. PNGs in $OUT"