#!/usr/bin/env python3
"""Build materialdesignicons-menu.ttf from the stock Material file.

Menu buttons draw an icon inside Roboto's 56px line at 48px. ESPHome places
each extra glyph from that glyph's own ascender, so the stock icons sit a few
pixels above the centre of the line. This script moves each outline down by
that amount. Letters and digits stay in Roboto and are not in this file.

The codepoint list is the &mdi_glyphs anchor in thermostat-common.yaml.
Run this from the repository root after adding a codepoint there:

    python3 esphome/fonts/build_menu_font.py
"""

import re
import sys
from pathlib import Path

from fontTools.ttLib import TTFont
from fontTools.subset import Options, Subsetter

ROOT = Path(__file__).resolve().parents[2]
YAML = ROOT / "esphome" / "thermostat-common.yaml"
STOCK = ROOT / "esphome" / "fonts" / "materialdesignicons-webfont.ttf"
OUT = ROOT / "esphome" / "fonts" / "materialdesignicons-menu.ttf"
SIZE = 48
LINE = 56

import freetype  # noqa: E402  freetype-py, used only when rebuilding this font.


def codepoints():
    text = YAML.read_text()
    match = re.search(r"glyphs: &mdi_glyphs \[(.*?)\]", text, re.S)
    if not match:
        raise SystemExit("mdi_glyphs anchor not found")
    return [int(value, 16) for value in re.findall(r"\\U([0-9A-Fa-f]+)", match.group(1))]


def ink_dy(face, codepoint):
    """Pixels of the ink centre below the centre of Roboto's line. Negative is high."""
    face.set_pixel_sizes(SIZE, 0)
    face.load_char(codepoint, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_NO_BITMAP)
    glyph = face.glyph
    bitmap = glyph.bitmap
    width, height = bitmap.width, bitmap.rows
    if width == 0 or height == 0:
        return 0.0
    pitch = bitmap.pitch
    raw = bytes(bitmap.buffer)
    rows = [list(raw[y * pitch : y * pitch + width]) for y in range(height)]
    used_rows = [y for y, row in enumerate(rows) if any(row)]
    used_cols = [x for x in range(width) if any(row[x] for row in rows)]
    left, top = used_cols[0], used_rows[0]
    cropped_w = used_cols[-1] + 1 - left
    cropped_h = used_rows[-1] + 1 - top
    ascender = (face.size.ascender + 63) // 64
    advance = (glyph.metrics.horiAdvance + 63) // 64
    offset_y = ascender - glyph.bitmap_top + top
    return offset_y + cropped_h / 2 - LINE / 2


def shift_glyph(glyph, glyf, funits):
    if glyph.isComposite():
        for component in glyph.components:
            component.y += funits
    elif glyph.numberOfContours > 0:
        for index, (x, y) in enumerate(glyph.coordinates):
            glyph.coordinates[index] = (x, y + funits)
    glyph.recalcBounds(glyf)


def main():
    points = codepoints()
    measure = freetype.Face(str(STOCK))
    shifts = {}
    for codepoint in points:
        dy = ink_dy(measure, codepoint)
        shifts[codepoint] = int(round(dy * 512 / SIZE))

    font = TTFont(str(STOCK))
    options = Options()
    options.layout_features = ["*"]
    options.name_IDs = ["*"]
    options.notdef_outline = True
    options.recommended_glyphs = True
    subsetter = Subsetter(options=options)
    subsetter.populate(unicodes=points)
    subsetter.subset(font)

    glyf = font["glyf"]
    hmtx = font["hmtx"]
    cmap = font.getBestCmap()
    for codepoint, funits in shifts.items():
        name = cmap[codepoint]
        glyph = glyf[name]
        shift_glyph(glyph, glyf, funits)
        advance, _lsb = hmtx[name]
        # Points are stored relative to xMin. The bearing has to follow, or
        # FreeType draws the ink at the origin.
        hmtx[name] = (advance, glyph.xMin)

    font.save(str(OUT))
    print(f"wrote {OUT.name} ({len(points)} icons)")


if __name__ == "__main__":
    main()
