"""Compile a local TrueType font into 4-bit glyph coverage for the MC-8 console.

Optional. The generated header is included in both source trees. Run with
Python 3 and Pillow. See terminal-font-LICENSE.txt for the font license.
"""
from pathlib import Path
import sys
from PIL import ImageFont

path = sys.argv[1] if len(sys.argv)>1 else '/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf'
font = ImageFont.truetype(path, 13)
rows = []
for code in range(32, 127):
    bitmap, (x, y) = font.getmask2(chr(code),mode='L',anchor='ls')
    width, height = bitmap.size
    assert x >= 0 and width+x <= 8 and y >= -11 and height+y <= 3
    glyph = [0]*14
    for i, alpha in enumerate(bitmap):
        coverage = round(15*(alpha/255)**0.80)
        glyph[11+y+i//width] |= coverage << (4*(x+i%width))
    rows.append("    {"+",".join(f"0x{row:08x}" for row in glyph)+"}")
Path(__file__).with_name("term_font.inc").write_text(
    "/* MC-8 Mono. Derived from DejaVu Sans Mono. See terminal-font-LICENSE.txt. */\n"
    "static const uint32_t term_font[95][14]={\n"+",\n".join(rows)+"\n};\n")
