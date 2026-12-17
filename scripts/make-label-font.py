#!/usr/bin/env python3
"""
Rasterise the label font: Liberation Sans, anti-aliased, into lib/ui/label_font.h.

    scripts/make-label-font.py LiberationSans-Regular.ttf --bold LiberationSans-Bold.ttf

Liberation Sans has Arial's metrics, so the screens match stock's look
(the manual's screens use an Arial-like face, bold for labels). Its
licence is the SIL Open Font License 1.1 (lib/ui/LICENSE-Liberation): a
derived bitmap may be redistributed with the licence, and must not be
called "Liberation" (the Reserved Font Name), so ours is just the label
font. Get the fonts from
https://github.com/liberationfonts/liberation-fonts/releases (2.1.5,
liberation-fonts-ttf-2.1.5.tar.gz).

Four sizes, picked by fb_text's `scale` (lib/ui/ui.c):

    scale 1  small  graph axes, overflow
    scale 2  large  menus, soft-key values, footer values
    scale 3  label  soft-key labels and footer captions (the bold cut)
    scale 4  unit   the unit under the main reading

Each glyph is its ink box, 4 bits of coverage per pixel (two per byte, row
by row), with its advance and its offset from the pen at the baseline.
Characters: printable ASCII and the few symbols a meter needs (° µ Ω ±);
the unit size only what units use. Glyphs are sorted by code point.
Needs Pillow built with FreeType.

The bitmaps are stored packed (pack()), lossless: each row is XORed onto
the row above it (glyph rows repeat), and the result is a stream of 4-bit
codes, 0 n meaning n + 1 zeros and 1..15 itself. lib/ui/ui.c unpacks a
glyph row by row as it draws. With LABEL_FONT_RAW defined the header also
holds the plain bitmaps, for the tests.

    scripts/make-label-font.py --from-header lib/ui/label_font.h

re-packs an existing header's bitmaps without the fonts or Pillow (a
different FreeType or Pillow can move a glyph's advance by a pixel).
"""
import argparse
import re
import sys
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent
ASCII = [chr(c) for c in range(0x20, 0x7F)]
SYMBOLS = ["°", "µ", "Ω", "±"]
# The unit size only draws unit strings ("mV DC", "kOhm" -> kΩ, "°C", "dBm"):
# capitals, digits and the lower-case letters units use. test_ui checks every
# unit the app can produce against it.
UNIT_CHARS = sorted(set(" %+-./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabdhkmnpstuz") | set(SYMBOLS))
# Stock's sizes, measured on the manual's screens scaled to 480x320: values
# and labels ~19 px (cap 13.7), the unit ~41 px (docs/ui-development.md).
SIZES = [("small", 1, 14, ASCII + SYMBOLS, False),     # name, fb_text scale, px, characters, bold
         ("large", 2, 19, ASCII + SYMBOLS, False),
         ("label", 3, 19, ASCII + SYMBOLS, True),      # soft-key labels and captions
         ("unit", 4, 41, UNIT_CHARS, False)]


def glyph(font, ch, asc, desc):
    from PIL import Image, ImageDraw          # only when rasterising (--from-header needs no Pillow)
    adv = round(font.getlength(ch))
    pad = 4
    w, h = adv + 2 * pad + 8, asc + desc + 2 * pad
    im = Image.new("L", (w, h), 0)
    ImageDraw.Draw(im).text((pad, pad + asc), ch, font=font, anchor="ls", fill=255)
    box = im.getbbox()
    if box is None:                                   # space
        return adv, 0, 0, 0, 0, b""
    x0, y0, x1, y1 = box
    cov = [round(im.getpixel((x, y)) / 17) for y in range(y0, y1) for x in range(x0, x1)]
    if len(cov) % 2:
        cov.append(0)
    packed = bytes(cov[i] << 4 | cov[i + 1] for i in range(0, len(cov), 2))
    return adv, x1 - x0, y1 - y0, x0 - pad, y0 - (pad + asc), packed


def pack(cov, w, h):
    """Coverage (w x h values 0-15, row by row) -> the packed stream ui.c reads."""
    x = [cov[i] ^ (cov[i - w] if i >= w else 0) for i in range(w * h)]
    out, i = [], 0
    while i < len(x):
        if x[i]:
            out.append(x[i]); i += 1
            continue
        j = i
        while j < len(x) and x[j] == 0 and j - i < 16:
            j += 1
        out += [0, j - i - 1]
        i = j
    if len(out) % 2:
        out.append(0)
    return bytes(out[k] << 4 | out[k + 1] for k in range(0, len(out), 2))


def unpack(data, w, h):
    """pack()'s inverse, as ui.c does it (the tests compare the two)."""
    nib = [v for b in data for v in (b >> 4, b & 15)]
    out, row, k, zeros = [], [0] * w, 0, 0
    for _ in range(h):
        for c in range(w):
            if zeros:
                zeros -= 1; v = 0
            else:
                v = nib[k]; k += 1
                if v == 0:
                    zeros = nib[k]; k += 1
            row[c] ^= v
        out += row
    return out


def raster(a):
    """Render every size from the TTFs: [(name, scale, px, cap, asc, desc, [(cp, adv, w, h, xo, yo, cov)])]."""
    sizes = SIZES
    if a.px:
        px = [int(v) for v in a.px.split(",")]
        sizes = [(n, sc, p, ch, b) for (n, sc, _, ch, b), p in zip(SIZES, px)]
    from PIL import ImageFont
    fonts = []
    for name, scale, px, chars, bold in sizes:
        font = ImageFont.truetype(a.bold if bold and a.bold else a.ttf, px)
        asc, desc = font.getmetrics()
        cap = -font.getbbox("H", anchor="ls")[1]
        glyphs = []
        for ch in sorted(chars, key=ord):
            adv, w, h, xo, yo, packed = glyph(font, ch, asc, desc)
            cov = [v for b in packed for v in (b >> 4, b & 15)][:w * h]
            glyphs.append((ord(ch), adv, w, h, xo, yo, cov))
        fonts.append((name, scale, px, cap, asc, desc, glyphs))
    return fonts


def from_header(path):
    """The same list, read back from a header this script wrote (packed or not)."""
    s = Path(path).read_text()
    src = re.search(r"Generated by scripts/make-label-font.py from (.*)\. Do not edit", s).group(1)
    lic = re.search(r"Font licence: (.*)\. \*/", s).group(1)
    fonts = []
    for m in re.finditer(r"/\* (\w+): (\d+) px, cap height (\d+), used for fb_text scale (\d+) \*/", s):
        name, px, cap, scale = m.group(1), int(m.group(2)), int(m.group(3)), int(m.group(4))
        f = re.search(r"lf_%s = \{ (\d+), (\d+), (\d+), (\d+), (\d+)," % name, s)
        asc, desc = int(f.group(3)), int(f.group(4))
        raw = re.search(r"lf_%s_raw\[\d+\] = \{(.*?)\};" % name, s, re.S)
        packed = raw is None
        data = raw or re.search(r"lf_%s_bits\[\d+\] = \{(.*?)\};" % name, s, re.S)
        data = bytes(int(v, 16) for v in re.findall(r"0x([0-9a-f]{2})", data.group(1)))
        rows = re.search(r"lf_%s_g\[\d+\] = \{(.*?)\n\};" % name, s, re.S).group(1)
        offs = None
        if not packed:
            offs = [int(v) for v in re.findall(r"\d+", re.search(r"lf_%s_raw_off\[\d+\] = \{(.*?)\};" % name,
                                                                  s, re.S).group(1))]
        glyphs = []
        for k, g in enumerate(re.findall(r"\{ 0x([0-9A-F]+), (-?\d+), (-?\d+), (-?\d+), (-?\d+), (-?\d+), (\d+) \}",
                                         rows)):
            cp, adv, w, h, xo, yo, off = int(g[0], 16), *(int(v) for v in g[1:])
            o = off if packed else offs[k]
            cov = [v for b in data[o:o + (w * h + 1) // 2] for v in (b >> 4, b & 15)][:w * h]
            glyphs.append((cp, adv, w, h, xo, yo, cov))
        fonts.append((name, scale, px, cap, asc, desc, glyphs))
    return src, lic, fonts


def hexrows(data):
    return ["    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 16]) + "," for i in range(0, len(data), 16)]


def header(src, licence, fonts):
    out = [f"/* Generated by scripts/make-label-font.py from {src}. Do not edit.",
           f" * Font licence: {licence}. */",
           "#ifndef LABEL_FONT_H", "#define LABEL_FONT_H", "#include <stdint.h>", "",
           "/* off: where the glyph's packed rows start in lf_<size>_bits (pack() in the script). */",
           "typedef struct { uint16_t cp; uint8_t adv, w, h; int8_t xo, yo; uint16_t off; } lf_glyph_t;",
           "typedef struct { uint8_t px, cap, asc, desc; uint16_t n; const lf_glyph_t *g; const uint8_t *bits; } lf_font_t;",
           f"#define LF_MAXW {max(g[2] for f in fonts for g in f[6])}   /* the widest glyph */",
           ""]
    total = 0
    for name, scale, px, cap, asc, desc, glyphs in fonts:
        rows, bits, raw, raw_off = [], bytearray(), bytearray(), []
        for cp, adv, w, h, xo, yo, cov in glyphs:
            p = pack(cov, w, h)
            assert unpack(p, w, h) == cov
            if len(bits) + len(p) > 0xFFFF:
                sys.exit(f"{name}: glyph data over 64 KB")
            rows.append(f"    {{ 0x{cp:04X}, {adv}, {w}, {h}, {xo}, {yo}, {len(bits)} }},  /* {chr(cp)!r} */")
            bits += p
            raw_off.append(len(raw))
            c = cov + [0] * (len(cov) % 2)
            raw += bytes(c[i] << 4 | c[i + 1] for i in range(0, len(c), 2))
        total += len(bits) + len(rows) * 10
        out.append(f"/* {name}: {px} px, cap height {cap}, used for fb_text scale {scale} */")
        out.append(f"static const uint8_t lf_{name}_bits[{len(bits)}] = {{")
        out += hexrows(bits)
        out.append("};")
        out.append(f"static const lf_glyph_t lf_{name}_g[{len(rows)}] = {{")
        out += rows
        out.append("};")
        out.append(f"static const lf_font_t lf_{name} = {{ {px}, {cap}, {asc}, {desc}, {len(rows)}, "
                   f"lf_{name}_g, lf_{name}_bits }};")
        out.append("#ifdef LABEL_FONT_RAW   /* the plain bitmaps, 4 bits a pixel row by row: tests only */")
        out.append(f"static const uint8_t lf_{name}_raw[{len(raw)}] = {{")
        out += hexrows(raw)
        out.append("};")
        out.append(f"static const uint16_t lf_{name}_raw_off[{len(raw_off)}] = {{")
        out += ["    " + ", ".join(str(v) for v in raw_off[i:i + 16]) + "," for i in range(0, len(raw_off), 16)]
        out.append("};")
        out.append("#endif")
        out.append("")
    out.append("#endif")
    return "\n".join(out) + "\n", total


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("ttf", nargs="?", help="the regular cut")
    ap.add_argument("--bold", help="the bold cut, for the label size (default: the regular cut)")
    ap.add_argument("--from-header", metavar="H", help="re-pack the bitmaps of an existing header instead")
    ap.add_argument("-o", "--out", default=str(ROOT / "lib/ui/label_font.h"))
    ap.add_argument("--px", help="pixel sizes small,large,label,unit (default %s)"
                    % ",".join(str(s[2]) for s in SIZES))
    ap.add_argument("--licence", default="lib/ui/LICENSE-Liberation (SIL Open Font License 1.1)",
                    help="licence note for the header comment")
    a = ap.parse_args(argv)
    if a.from_header:
        src, licence, fonts = from_header(a.from_header)
    elif a.ttf:
        src = Path(a.ttf).stem + (f" and {Path(a.bold).stem}" if a.bold else "")
        licence, fonts = a.licence, raster(a)
    else:
        ap.error("give the TTF, or --from-header")
    text, total = header(src, licence, fonts)
    Path(a.out).write_text(text)
    print(f"wrote {a.out}: {len(fonts)} sizes, ~{total} bytes of flash")
    return 0


if __name__ == "__main__":
    sys.exit(main())
