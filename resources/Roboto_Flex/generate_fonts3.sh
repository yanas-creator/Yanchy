#!/usr/bin/env bash
set -euo pipefail

# --- Configuration ---
FONT_SRC="RobotoFlex-VariableFont_GRAD,XOPQ,XTRA,YOPQ,YTAS,YTDE,YTFI,YTLC,YTUC,opsz,slnt,wdth,wght.ttf"
OUT_DIR="./fonts"
FONTCONVERT="../../.pio/libdeps/esp32dev/Adafruit GFX Library/fontconvert/fontconvert"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

# Auto-compile fontconvert if missing
if [ -e "$FONTCONVERT" ]; then
    echo "fontconvert exists"
else
    echo "fontconvert does not exist, creating it..."
    (cd "$(dirname "$FONTCONVERT")" && make -j"$(nproc)")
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
command -v python3 &> /dev/null || { echo "Error: 'python3' not installed." >&2; exit 1; }

mkdir -p "$OUT_DIR"

TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT

# Internal Python script to deform the digit (0-9) outlines
STRETCHER="$TMP_DIR/stretch_glyphs.py"
if [[ -f "$SCRIPT_DIR/stretch_glyphs.py" ]]; then
    STRETCHER="$SCRIPT_DIR/stretch_glyphs.py"
else
    cat <<'EOF' > "$STRETCHER"
#!/usr/bin/env python3
import argparse
import sys
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.ttLib import TTFont


def stretch_font(input_path: str, output_path: str, scale_x: float, scale_y: float) -> None:
    font = TTFont(input_path)

    if "glyf" not in font:
        print("Error: Only TrueType fonts ('glyf' table) are supported.", file=sys.stderr)
        sys.exit(1)

    glyf_table = font["glyf"]
    hmtx_table = font["hmtx"]
    cmap = font.getBestCmap()

    for char_code in range(48, 58):  # '0'..'9'
        if char_code not in cmap:
            continue

        glyph_name = cmap[char_code]
        glyph = glyf_table[glyph_name]

        if glyph.numberOfContours != 0:
            pen = TTGlyphPen(glyf_table)
            tpen = TransformPen(pen, (scale_x, 0, 0, scale_y, 0, 0))
            glyph.draw(tpen, glyf_table)
            glyf_table[glyph_name] = pen.glyph()

        advance_width, lsb = hmtx_table[glyph_name]
        new_width = max(1, int(round(advance_width * scale_x)))
        new_lsb = int(round(lsb * scale_x))
        hmtx_table[glyph_name] = (new_width, new_lsb)

    if "hhea" in font:
        font["hhea"].ascent = int(round(font["hhea"].ascent * scale_y))
        font["hhea"].descent = int(round(font["hhea"].descent * scale_y))

    font.save(output_path)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("input")
    parser.add_argument("output")
    parser.add_argument("--sx", type=float, default=1.0)
    parser.add_argument("--sy", type=float, default=1.0)
    args = parser.parse_args()
    stretch_font(args.input, args.output, args.sx, args.sy)
EOF
    chmod +x "$STRETCHER"
fi

generate_variant() {
    local NAME="$1"
    local SIZE_PT="$2"
    local YTFI_VAL="$3"
    local YOPQ_VAL="$4"
    local WDTH_VAL="$5"
    local XTRA_VAL="$6"
    local SCALE_X="$7"
    local SCALE_Y="$8"
    local WGHT_VAL="${9:-$WGHT}"
    local GRAD_VAL="${10:-$GRAD}"

    local INSTANCED_TTF="$TMP_DIR/RobotoFlex_${NAME}_raw.ttf"
    local CLEAN_TTF="$TMP_DIR/RobotoFlex_${NAME}.ttf"

    echo "Generating RobotoFlex_${NAME} (${SIZE_PT}pt | YTFI=$YTFI_VAL | wdth=$WDTH_VAL | XTRA=$XTRA_VAL | wght=$WGHT_VAL | grad=$GRAD_VAL | sx=$SCALE_X | sy=$SCALE_Y)..."
    fonttools varLib.instancer "$FONT_SRC" \
        YTFI="$YTFI_VAL" \
        YOPQ="$YOPQ_VAL" \
        opsz="$OPSZ" \
        wght="$WGHT_VAL" \
        wdth="$WDTH_VAL" \
        XTRA="$XTRA_VAL" \
        GRAD="$GRAD_VAL" \
        -o "$INSTANCED_TTF"

    python3 "$STRETCHER" "$INSTANCED_TTF" "$CLEAN_TTF" --sx "$SCALE_X" --sy "$SCALE_Y"

    local OUT_FILE="$OUT_DIR/RobotoFlex_${NAME}_${SIZE_PT}pt.h"
    "$FONTCONVERT" "$CLEAN_TTF" "$SIZE_PT" 48 57 > "$OUT_FILE"
    echo " -> $OUT_FILE"
}

# 1. Large and wide (~90 px tall)
generate_variant "Normal" 56 788 90 151 603 1.00 1.00

# 2. Squashed in height and widened, with lighter weight/grade so '5' renders cleanly in 1-bit
generate_variant "Condensed" 66 680 85 151 603 1.06 0.75 650 25

echo "Done! The 2 clean fonts are ready in '$OUT_DIR'."
