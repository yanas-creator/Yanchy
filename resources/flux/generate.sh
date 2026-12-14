#!/usr/bin/env bash
set -euo pipefail

# --- Configuration ---
FONT_SRC="Oxanium.ttf"   # Exact name of the source .ttf file
FONT_PREFIX="Oxanium"    # Prefix of the generated .h files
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

# --- Checks ---
[[ -f "$FONT_SRC" ]] || { echo "Error: '$FONT_SRC' not found." >&2; exit 1; }
[[ -x "$FONTCONVERT" ]] || { echo "Error: '$FONTCONVERT' not found or not executable." >&2; exit 1; }
command -v python3 &> /dev/null || { echo "Error: 'python3' not installed." >&2; exit 1; }
python3 -c "import fontTools" &> /dev/null || { echo "Error: 'fonttools' Python package not installed." >&2; exit 1; }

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
    local SCALE_X="$3"
    local SCALE_Y="$4"

    local CLEAN_TTF="$TMP_DIR/${FONT_PREFIX}_${NAME}.ttf"

    echo "Generating ${FONT_PREFIX}_${NAME} (${SIZE_PT}pt | sx=$SCALE_X | sy=$SCALE_Y)..."
    python3 "$STRETCHER" "$FONT_SRC" "$CLEAN_TTF" --sx "$SCALE_X" --sy "$SCALE_Y"

    local OUT_FILE="$OUT_DIR/${FONT_PREFIX}_${NAME}_${SIZE_PT}pt.h"
    "$FONTCONVERT" "$CLEAN_TTF" "$SIZE_PT" 48 57 > "$OUT_FILE"
    echo " -> $OUT_FILE"
}

# Column scaling factors applied on top of the base Flux stretch:
# left column compressed to 75%, right column stretched to 125%.
# Each column swaps between the Normal and Condensed faces on every refresh,
# so both base fonts need a narrow and a wide variant (4 fonts total).

# 1. Normal 56pt (base sx=1.35): narrow = 1.35*0.75, wide = 1.35*1.25
generate_variant "Normal_Narrow" 56 1.0125 1.00
generate_variant "Normal_Wide" 56 1.6875 1.00

# 2. Condensed 66pt (base sx=1.25, sy=0.50): narrow = 1.25*0.75, wide = 1.25*1.25
generate_variant "Condensed_Narrow" 66 0.9375 0.50
generate_variant "Condensed_Wide" 66 1.5625 0.50

echo "Done! The 4 clean fonts are ready in '$OUT_DIR'."
