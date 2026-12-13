#!/usr/bin/env bash
set -euo pipefail

# --- Configuration ---
FONT_SRC="RobotoFlex-VariableFont_GRAD,XOPQ,XTRA,YOPQ,YTAS,YTDE,YTFI,YTLC,YTUC,opsz,slnt,wdth,wght.ttf"           # Police Roboto Flex variable
OUT_DIR="./fonts"             # Dossier PlatformIO


FONTCONVERT="../../.pio/libdeps/esp32dev/Adafruit GFX Library/fontconvert/fontconvert"

if [ -e "$FONTCONVERT" ]; then
    echo "fontconvert exists"
else
    echo "fontconvert does not exist, creating it..."
    cd ../../.pio/libdeps/esp32dev/Adafruit\ GFX\ Library/fontconvert/
    make -j$(nproc)
    cd ../../../../../resources/fonts/
    if [ ! -e "$FONTCONVERT" ]; then
        echo "Couldn't compile fontconvert, exiting"
        exit 1
    fi
fi

# --- Shared settings ---
OPSZ=8      # Maximal counter opening for a 200x200 screen
WGHT=750    # Marked weight (readable in 1-bit)
GRAD=100    # Strengthens the outline without widening the glyphs

# --- Checks ---
[[ -f "$FONT_SRC" ]] || { echo "Error: '$FONT_SRC' not found." >&2; exit 1; }
[[ -x "$FONTCONVERT" ]] || { echo "Error: '$FONTCONVERT' not found or not executable." >&2; exit 1; }
command -v fonttools &> /dev/null || { echo "Error: 'fonttools' not installed." >&2; exit 1; }

mkdir -p "$OUT_DIR"

# Dossier temporaire unique supprimé automatiquement à la fin
TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT

generate_variant() {
    local NAME="$1"
    local SIZE_PT="$2"
    local YTFI_VAL="$3"
    local YOPQ_VAL="$4"
    local WDTH_VAL="$5"

    # The .ttf file name defines the font symbol name in the .h
    local CLEAN_TTF="$TMP_DIR/RobotoFlex_${NAME}.ttf"

    echo "Generating RobotoFlex_${NAME} (${SIZE_PT}pt | YTFI=$YTFI_VAL | YOPQ=$YOPQ_VAL | wdth=$WDTH_VAL)..."
    fonttools varLib.instancer "$FONT_SRC" \
        YTFI="$YTFI_VAL" \
        YOPQ="$YOPQ_VAL" \
        opsz="$OPSZ" \
        wght="$WGHT" \
        wdth="$WDTH_VAL" \
        GRAD="$GRAD" \
        -o "$CLEAN_TTF"

    local OUT_FILE="$OUT_DIR/RobotoFlex_${NAME}_${SIZE_PT}pt.h"
    "$FONTCONVERT" "$CLEAN_TTF" "$SIZE_PT" 48 57 > "$OUT_FILE"
    echo " -> $OUT_FILE"
}

# Both variants share the same height (YTFI/YOPQ); only the width axis differs:
# 1. Normal width (~65 px tall)
generate_variant "Normal" 42 788 90 100

# 2. Condensed, same height (~65 px tall, ~84% width like Roboto Condensed)
generate_variant "Condensed" 42 560 90 25

echo "Done! The 2 clean fonts are ready in '$OUT_DIR'."
