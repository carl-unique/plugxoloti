#!/usr/bin/env python3
"""Convert the X11 misc-fixed 5x7 bitmap font (public domain) into a C table for the SSD1306.

Each character = 5 column bytes, bit 0 = top pixel row (SSD1306 page layout), ASCII 32..126.
    python3 tools/make_font.py /usr/share/fonts/misc/5x7.pcf.gz > lib/objects/smp/smp_font5x7.h
"""
import gzip, io, sys
from PIL import PcfFontFile, Image

path = sys.argv[1] if len(sys.argv) > 1 else "/usr/share/fonts/misc/5x7.pcf.gz"
raw = gzip.open(path).read() if path.endswith(".gz") else open(path, "rb").read()
pcf = PcfFontFile.PcfFontFile(io.BytesIO(raw))
glyphs = pcf.glyph            # index = character code: (dx, dst box, src box, image)

ascent = 6                    # misc-fixed 5x7: 6 rows above the baseline, 1 below
out = ["/* 5x7 font, converted from X11 misc-fixed 5x7 (public domain) by tools/make_font.py.",
       "   5 bytes per char (columns), bit 0 = top row. ASCII 32..126. */",
       "#ifndef SMP_FONT5X7_H", "#define SMP_FONT5X7_H",
       "static const uint8_t smp_font5x7[95 * 5] = {"]
for code in range(32, 127):
    cols = [0] * 5
    g = glyphs[code]
    if g:
        dx, dst, src, im = g
        x0, y0, x1, y1 = dst  # relative to the origin, y up is negative
        w, h = im.size
        for y in range(h):
            for x in range(w):
                if im.getpixel((x, y)):
                    cx = x0 + x
                    row = ascent + y0 + y   # dst y0 is relative to the baseline (negative = above)
                    if 0 <= cx < 5 and 0 <= row < 8:
                        cols[cx] |= 1 << row
    shown = chr(code) if code != 92 else "backslash"
    out.append("   " + ", ".join("0x%02X" % c for c in cols) + ",  /* %d %s */" % (code, shown))
out += ["};", "#endif", ""]
print("\n".join(out))
