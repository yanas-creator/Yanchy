#!/usr/bin/env python3
import argparse
import sys
from fontTools.ttLib import TTFont
from fontTools.pens.transformPen import TransformPen
from fontTools.pens.ttGlyphPen import TTGlyphPen


def stretch_font(input_path: str, output_path: str, scale_x: float, scale_y: float):
    font = TTFont(input_path)

    if "glyf" not in font:
        print("Error: Only TrueType fonts ('glyf' table) are supported.", file=sys.stderr)
        sys.exit(1)

    glyf_table = font["glyf"]
    hmtx_table = font["hmtx"]
    cmap = font.getBestCmap()

    # Target ASCII codes 48 ('0') to 57 ('9')
    for char_code in range(48, 58):
        if char_code not in cmap:
            continue

        glyph_name = cmap[char_code]
        glyph = glyf_table[glyph_name]

        # 1. Deform the vector outlines (and handle composite glyphs)
        if glyph.numberOfContours != 0:
            pen = TTGlyphPen(glyf_table)
            # Affine matrix: (xx, xy, yx, yy, dx, dy)
            tpen = TransformPen(pen, (scale_x, 0, 0, scale_y, 0, 0))
            glyph.draw(tpen, glyf_table)
            glyf_table[glyph_name] = pen.glyph()

        # 2. Update the advance width and left side bearing (LSB)
        advance_width, lsb = hmtx_table[glyph_name]
        new_width = int(round(advance_width * scale_x))
        new_lsb = int(round(lsb * scale_x))
        hmtx_table[glyph_name] = (new_width, new_lsb)

    # 3. Optional update of the global vertical metrics (ascent / descent)
    if "hhea" in font:
        font["hhea"].ascent = int(round(font["hhea"].ascent * scale_y))
        font["hhea"].descent = int(round(font["hhea"].descent * scale_y))

    font.save(output_path)
    print(f"Font generated: {output_path} (scale_x={scale_x}, scale_y={scale_y})")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Stretch the digit geometry of a TTF font.")
    parser.add_argument("input", help="Source TTF file")
    parser.add_argument("output", help="Output TTF file")
    parser.add_argument("--sx", type=float, default=1.0, help="Horizontal scale factor (e.g. 1.5)")
    parser.add_argument("--sy", type=float, default=1.0, help="Vertical scale factor (e.g. 0.65)")

    args = parser.parse_args()
    stretch_font(args.input, args.output, args.sx, args.sy)
