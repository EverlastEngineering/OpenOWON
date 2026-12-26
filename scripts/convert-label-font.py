#!/usr/bin/env python3
"""
Convert a 4-bit-per-pixel label font header to the 2-bit-per-pixel one.

    scripts/convert-label-font.py lib/ui/label_font.h

The label fonts are rasterised by scripts/make-label-font.py from the
Liberation Sans TTFs, which are not in the repository (they carry their own
licence, and the derived bitmaps are what we keep). This script rewrites an
already-generated header from the old 4-bit coverage to the new 2-bit one,
so the committed font can be regenerated without the TTFs in hand. It keeps
the glyph metrics, the advances and the ordering exactly as they were: only
the coverage data changes, and only its depth.

The 4 bits hold a coverage of 0..15 (four bits of anti-aliasing). The 2
bits hold four levels: 0, 5, 10 and 15. A 4-bit value v maps to the 2-bit
level (v + 2) // 4, so 0..2 clear, 3..6 the lightest, 7..10 the middle,
11..14 the darkest and 15 solid.

The old packing was two pixels to a byte (high nibble first); the new one
is four pixels to a byte, the first pixel in the high bits. Byte offsets
into the bit array change, so the glyph table's `off` field is rewritten.

See docs/logs/0041-the-flash-budget-and-the-fonts.md for the measurements.
"""
import argparse
import re
import sys
from pathlib import Path

ROW = re.compile(r'\{\s*0x([0-9A-Fa-f]{4})\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(\d+)\s*\}')

# The 16 coverage levels -> the four the 2-bit font carries, as levels 0..3.
# The renderer maps them back to the blend alphas 0, 5, 10 and 15.
COV2 = [0 if v < 3 else 1 if v < 7 else 2 if v < 11 else 3 for v in range(16)]


def parse(path):
    s = path.read_text()
    fonts = []
    for m in re.finditer(r'static const uint8_t (lf_\w+)_bits\[(\d+)\]\s*=\s*\{(.*?)\n\};', s, re.S):
        name = m.group(1)
        body = m.group(3)
        data = bytes(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', body))
        gm = re.search(r'static const lf_glyph_t ' + name.replace('_bits', '') +
                       r'_g\[\d+\]\s*=\s*\{(.*?)\n\};', s, re.S)
        rows = ROW.findall(gm.group(1))
        fonts.append((name, data, rows))
    return s, fonts


def convert(name, data, rows):
    """Return (new_data, new_rows) for one font."""
    out = bytearray()
    new_rows = []
    off = 0
    for cp, adv, w, h, xo, yo, old_off in rows:
        w, h = int(w), int(h)
        # The glyph's pixels, in the old 4-bit packing.
        need = (w * h + 1) // 2
        chunk = data[off:off + need]
        if len(chunk) < need:
            sys.exit(f"{name}: glyph {cp} runs past the data")
        cov = []
        for i in range(need):              # two pixels to a byte, high nibble first
            cov.append(chunk[i] >> 4)
            cov.append(chunk[i] & 15)
        cov = [COV2[v] for v in cov[:w * h]]
        while len(cov) % 4:
            cov.append(0)
        # The new 2-bit packing: four pixels to a byte, first in the high bits.
        packed = bytes(cov[i] << 6 | cov[i + 1] << 4 | cov[i + 2] << 2 | cov[i + 3]
                       for i in range(0, len(cov), 4))
        new_rows.append((cp, adv, w, h, xo, yo, len(out)))
        out += packed
        off += need
    return bytes(out), new_rows


def emit_bytes(data):
    lines = []
    for i in range(0, len(data), 16):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + ",")
    return lines


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("header", help="lib/ui/label_font.h")
    ap.add_argument("-o", "--out", help="write here (default: in place)")
    a = ap.parse_args(argv)

    path = Path(a.header)
    s, fonts = parse(path)
    if not fonts:
        sys.exit(f"{path}: no label fonts found")

    for name, data, rows in fonts:
        new_data, new_rows = convert(name, data, rows)
        old = re.search(r'static const uint8_t ' + name + r'_bits\[\d+\]\s*=\s*\{.*?\n\};',
                        s, re.S)
        new = (f"static const uint8_t {name}_bits[{len(new_data)}] = {{\n"
               + "\n".join(emit_bytes(new_data)) + "\n};")
        s = s[:old.start()] + new + s[old.end():]

        gname = name.replace('_bits', '')
        old = re.search(r'static const lf_glyph_t ' + gname +
                        r'_g\[\d+\]\s*=\s*\{.*?\n\};', s, re.S)
        body = []
        for cp, adv, w, h, xo, yo, off in new_rows:
            cpv = int(cp, 16)
            ch = chr(cpv)
            shown = repr(ch) if 32 <= cpv < 127 else f"\\u{cpv:04X}"
            body.append(f"    {{ 0x{cpv:04X}, {adv}, {w}, {h}, {xo}, {yo}, {off} }},  /* {shown} */")
        new = (f"static const lf_glyph_t {gname}_g[{len(new_rows)}] = {{\n"
               + "\n".join(body) + "\n};")
        s = s[:old.start()] + new + s[old.end():]

    # The header comment now describes the new packing.
    s = re.sub(r'/\* Each glyph\'s ink box.*?\*/\n',
               "/* Each glyph's ink box, 2 bits of coverage per pixel (four per byte,\n"
               " * row by row). The four levels are 0, 5, 10 and 15 of the 0..15 the\n"
               " * blender mixes with. A pixel's value is at bits 6..7, 4..5, 2..1 or\n"
               " * 0..0 of its byte, counting from the top: the first pixel of a\n"
               " * glyph is in the high bits. */\n",
               s, flags=re.S)

    out = Path(a.out) if a.out else path
    out.write_text(s)
    sizes = [int(x) for x in re.findall(r'static const uint8_t lf_\w+_bits\[(\d+)\]', s)]
    print(f"wrote {out}: {len(fonts)} fonts, {sum(sizes):,} bytes of coverage data")
    return 0


if __name__ == "__main__":
    sys.exit(main())
