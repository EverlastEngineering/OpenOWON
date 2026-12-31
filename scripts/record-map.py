#!/usr/bin/env python3
"""Settings record map: allocate, check and emit the shared record bytes.

The settings record has 56 legacy preference bytes (0..55, unchanged in
lib/app/settings.c) followed by shared bytes allocated here.  One line in
lib/app/settings_record.map is one field; the script appends its position,
checks that nothing overlaps or reaches the 232-byte old-shelf length, and
generates lib/app/settings_record_map.h (compile-time constants, descriptors
and the inline bit accessors).

Only the standard library is used.  Nothing here runs on the meter.
"""
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MAP_PATH = ROOT / "lib/app/settings_record.map"
HEADER_PATH = ROOT / "lib/app/settings_record_map.h"
DOC_PATH = ROOT / "docs/settings-record-map.md"
DOC_BEGIN = "<!-- record-map:begin -->"
DOC_END = "<!-- record-map:end -->"

PREFS_BASE = 56                 # legacy preference bytes 0..55
OLD_SHELF_LEN = 232             # the 0.2.6-rc1 eight-shelf record
MAX_FULL_LEN = OLD_SHELF_LEN - 1  # 0.2.6-rc1 reads len >= 232 as shelves
FUNCTION_COUNT = 11             # MEAS_NFUNC in lib/measure/meas.h (keep in sync)
SHARED_BIT = PREFS_BASE * 8
MAX_BITS = MAX_FULL_LEN * 8

FIELD_SIGNED = 0x01
FIELD_PER_FN = 0x02
FIELD_PER_SCR = 0x04

# type -> (width in bits, signed)
TYPES = {
    "bool": (1, False),
    "u8": (8, False),
    "i8": (8, True),
    "u16": (16, False),
    "i16": (16, True),
    "u32": (32, False),
    "i32": (32, True),
}
ALIGNS = {"bit": 1, "byte": 8, "word": 16, "dword": 32}
SCOPES = {"meter": 0, "function": FIELD_PER_FN, "screen": FIELD_PER_SCR}

COLUMNS = ("name", "type", "bits", "count", "align", "at", "default", "scope", "description")


class MapError(Exception):
    pass


@dataclass(frozen=True)
class Field:
    name: str
    type: str
    bits: int
    count: int
    align: str
    pos: int                    # absolute bit offset from the record start
    default: int
    scope: str
    desc: str

    @property
    def total_bits(self) -> int:
        return self.bits * self.count

    @property
    def end(self) -> int:
        return self.pos + self.total_bits

    @property
    def align_bits(self) -> int:
        return ALIGNS[self.align]

    @property
    def signed(self) -> bool:
        return TYPES[self.type][1]

    @property
    def flags(self) -> int:
        return SCOPES[self.scope] | (FIELD_SIGNED if self.signed else 0)

    @property
    def shared_bit(self) -> int:
        return self.pos - SHARED_BIT


def parse_pos(tok: str) -> int:
    m = re.fullmatch(r"(\d+)(?:\.(\d+))?", tok)
    if not m:
        raise MapError("bad position %r (expected byte.bit, e.g. 56.0)" % tok)
    byte, bit = int(m.group(1)), int(m.group(2) or 0)
    if bit > 7:
        raise MapError("bad position %r: bit must be 0..7" % tok)
    return byte * 8 + bit


def fmt_pos(pos: int) -> str:
    return "%d.%d" % (pos // 8, pos % 8)


def format_row(f: Field) -> str:
    return (f"{f.name:<14} | {f.type:<4} | {f.bits:>2} | {f.count:>2} | "
            f"{f.align:<5} | {fmt_pos(f.pos):<7} | {f.default:>5} | "
            f"{f.scope:<8} | {f.desc}")


def parse_fields(text: str, where: str = "map") -> list[Field]:
    fields: list[Field] = []
    for lineno, raw in enumerate(text.splitlines(), 1):
        s = raw.strip()
        if not s or s.startswith("#"):
            continue
        if s.startswith("|"):
            s = s[1:]
        if s.endswith("|"):
            s = s[:-1]
        parts = [p.strip() for p in s.split("|", 8)]
        if len(parts) != 9:
            raise MapError(f"{where}:{lineno}: expected 9 columns "
                           f"({', '.join(COLUMNS)}), got {len(parts)}")
        name, typ, bits_s, count_s, align, at, default_s, scope, desc = parts
        try:
            bits = int(bits_s, 0)
            count = int(count_s, 0)
            default = int(default_s, 0)
        except ValueError as e:
            raise MapError(f"{where}:{lineno}: {e}") from None
        try:
            pos = parse_pos(at)
        except MapError as e:
            raise MapError(f"{where}:{lineno}: {e}") from None
        fields.append(Field(name=name, type=typ, bits=bits, count=count,
                            align=align, pos=pos, default=default,
                            scope=scope, desc=desc))
    return fields


def validate(fields: list[Field]) -> tuple[int, int]:
    """Validate fields; return (extra_bytes, full_len)."""
    seen: set[str] = set()
    for f in fields:
        if not re.fullmatch(r"[a-z][a-z0-9_]*", f.name):
            raise MapError(f"{f.name!r}: name must be lowercase snake_case (a C identifier)")
        if f.name in seen:
            raise MapError(f"{f.name}: duplicate field name")
        seen.add(f.name)
        if f.type not in TYPES:
            raise MapError(f"{f.name}: unknown type {f.type!r} "
                           f"(one of {', '.join(TYPES)})")
        want_bits, signed = TYPES[f.type]
        if f.bits != want_bits:
            raise MapError(f"{f.name}: type {f.type} is {want_bits} bits, map says {f.bits}")
        if not 1 <= f.count <= 255:
            raise MapError(f"{f.name}: count must be 1..255")
        if f.align not in ALIGNS:
            raise MapError(f"{f.name}: unknown align {f.align!r} "
                           f"(one of {', '.join(ALIGNS)})")
        if f.pos < SHARED_BIT:
            raise MapError(f"{f.name}: position {fmt_pos(f.pos)} is inside the "
                           f"legacy preferences (bytes 0..{PREFS_BASE - 1})")
        if f.pos % f.align_bits:
            raise MapError(f"{f.name}: position {fmt_pos(f.pos)} is not aligned to {f.align}")
        if f.end > MAX_BITS:
            over = (f.end + 7) // 8
            raise MapError(f"{f.name}: ends at byte {over}; the new record must stay "
                           f"below {OLD_SHELF_LEN} bytes because 0.2.6-rc1 reads a "
                           f"{OLD_SHELF_LEN}-byte-or-longer record as its old shelf "
                           f"layout")
        if f.scope not in SCOPES:
            raise MapError(f"{f.name}: unknown scope {f.scope!r} "
                           f"(one of {', '.join(SCOPES)})")
        if f.scope == "function" and f.count != FUNCTION_COUNT:
            raise MapError(f"{f.name}: function scope needs one element per function "
                           f"({FUNCTION_COUNT}), not {f.count}")
        if f.desc and ("\n" in f.desc or "\r" in f.desc or "|" in f.desc):
            raise MapError(f"{f.name}: description must be one line without '|'")
        lo, hi = (-(1 << (f.bits - 1)), (1 << (f.bits - 1)) - 1) if signed \
            else (0, (1 << f.bits) - 1)
        if not lo <= f.default <= hi:
            raise MapError(f"{f.name}: default {f.default} does not fit "
                           f"{f.type} ({lo}..{hi})")
        if not f.desc:
            raise MapError(f"{f.name}: description is required")
        if f.shared_bit > 0xffff:
            raise MapError(f"{f.name}: offset does not fit a 16-bit bit offset")

    ordered = sorted(fields, key=lambda f: (f.pos, f.end))
    for a, b in zip(ordered, ordered[1:]):
        if b.pos < a.end:
            raise MapError(f"{a.name} ({fmt_pos(a.pos)}..{fmt_pos(a.end)}) overlaps "
                           f"{b.name} ({fmt_pos(b.pos)}..{fmt_pos(b.end)})")

    max_end = max((f.end for f in fields), default=SHARED_BIT)
    extra_bits = max_end - SHARED_BIT
    extra_bytes = (extra_bits + 7) // 8
    full_len = PREFS_BASE + extra_bytes
    if full_len > MAX_FULL_LEN:
        raise MapError(f"SETTINGS_FULL_LEN {full_len} exceeds the {MAX_FULL_LEN}-byte "
                       f"new-format layout (0.2.6-rc1 reads {OLD_SHELF_LEN} bytes or more "
                       f"as its old eight-shelf record)")
    return extra_bytes, full_len


def load_map(path: Path) -> list[Field]:
    if not path.exists():
        raise MapError(f"{path} does not exist")
    fields = parse_fields(path.read_text(), str(path))
    validate(fields)
    return fields


def default_bytes(fields: list[Field], extra_bytes: int) -> list[int]:
    out = bytearray(extra_bytes)
    for f in fields:
        for elem in range(f.count):
            base = f.shared_bit + elem * f.bits
            v = f.default & ((1 << f.bits) - 1)
            for j in range(f.bits):
                if (v >> j) & 1:
                    p = base + j
                    out[p >> 3] |= 1 << (p & 7)
    return list(out)


def _fields_init(fields: list[Field]) -> str:
    if not fields:
        return "{ { .bit = 0u, .bits = 0u, .stride = 0u, .count = 0u, .flags = 0u } }"
    parts = ["{ \\"]
    for i, f in enumerate(fields):
        parts.append("    [%d] = { .bit = %du, .bits = %du, .stride = %du, "
                     ".count = %du, .flags = 0x%02xu }, /* %s */ \\" %
                     (i, f.shared_bit, f.bits, f.bits, f.count, f.flags, f.name))
    parts.append("}")
    return "\n".join(parts)


def header_text(fields: list[Field], extra_bytes: int, full_len: int) -> str:
    lines: list[str] = []
    lines += [
        "/* Generated from lib/app/settings_record.map by scripts/record-map.py.",
        " * Do not edit by hand: change the map and run",
        " *   python3 scripts/record-map.py --emit",
        " * (--add updates both the map and this file).",
        " *",
        " * The record starts with 56 legacy preference bytes (settings.c); the",
        " * shared bytes after them live in app_t.extra.  The REC_* bit offsets",
        " * below are inside the shared bytes, i.e. record bit minus 56 * 8.",
        " */",
        "#ifndef APP_SETTINGS_RECORD_MAP_H",
        "#define APP_SETTINGS_RECORD_MAP_H",
        "",
        "#include <stdbool.h>",
        "#include <stdint.h>",
        "",
        f"#define SETTINGS_SHARED_BASE {PREFS_BASE}u",
        f"#define SETTINGS_EXTRA_BYTES {extra_bytes}u",
        "#define SETTINGS_FULL_LEN (SETTINGS_SHARED_BASE + SETTINGS_EXTRA_BYTES)",
        f"#define SETTINGS_NFIELDS {len(fields)}u",
        "",
        "/* Field descriptor flags. */",
        f"#define SETTINGS_FIELD_SIGNED 0x{FIELD_SIGNED:02x}u",
        f"#define SETTINGS_FIELD_PER_FN 0x{FIELD_PER_FN:02x}u",
        f"#define SETTINGS_FIELD_PER_SCR 0x{FIELD_PER_SCR:02x}u",
        "",
        "/* One stored field a menu row can edit (lib/app/panel.c). */",
        "typedef struct {",
        "    uint16_t bit;    /* bit offset in the shared bytes */",
        "    uint8_t  bits;   /* width of one element, 1..32 */",
        "    uint8_t  stride; /* bits from one element to the next */",
        "    uint8_t  count;  /* elements; 1 for a plain field */",
        "    uint8_t  flags;  /* SETTINGS_FIELD_* */",
        "} settings_field_t;",
        "",
        "/* Shared fields, generated from the map.  Empty map: one dummy entry,",
        " * SETTINGS_NFIELDS == 0. */",
        "extern const settings_field_t settings_fields[];",
        "#define SETTINGS_FIELDS_INIT " + _fields_init(fields),
        "",
    ]
    dflt = default_bytes(fields, extra_bytes)
    lines += [
        "#define SETTINGS_EXTRA_DEFAULTS_INIT { " + ", ".join(f"{b}u" for b in dflt) + " }"
        if dflt else "#define SETTINGS_EXTRA_DEFAULTS_INIT { 0u }",
        "",
    ]
    for i, f in enumerate(fields):
        m = "REC_" + f.name.upper()
        lines += [
            f"#define REC_FIELD_{f.name.upper()} {i}u",
            f"#define {m}_BIT {f.shared_bit}u",
            f"#define {m}_BITS {f.bits}u",
            f"#define {m}_STRIDE {f.bits}u",
            f"#define {m}_COUNT {f.count}u",
            f"#define {m}_FLAGS 0x{f.flags:02x}u",
            f"#define {m}_DEFAULT {f.default}",
            "",
        ]
    lines += [
        "/* Type bits, LSB first; n is 1..32.  With constant arguments these",
        " * fold into a load, shift and mask. */",
        "static inline uint32_t settings_bits_get(const uint8_t *b, uint16_t bit, uint8_t n)",
        "{",
        "    if (n == 0u) return 0u;",
        "    uint64_t raw = 0;",
        "    uint8_t shift = (uint8_t)(bit & 7u);",
        "    uint8_t bytes = (uint8_t)((shift + n + 7u) >> 3);",
        "    for (uint8_t i = 0; i < bytes; i++)",
        "        raw |= (uint64_t)b[(bit >> 3) + i] << (8u * i);",
        "    uint32_t v = (uint32_t)(raw >> shift);",
        "    return n < 32u ? v & ((1u << n) - 1u) : v;",
        "}",
        "",
        "static inline void settings_bits_set(uint8_t *b, uint16_t bit, uint8_t n, uint32_t v)",
        "{",
        "    if (n == 0u) return;",
        "    uint64_t keep = ((uint64_t)1u << n) - 1u;",
        "    uint8_t shift = (uint8_t)(bit & 7u);",
        "    uint8_t bytes = (uint8_t)((shift + n + 7u) >> 3);",
        "    uint64_t field = keep << shift;",
        "    uint64_t raw = ((uint64_t)(v & (uint32_t)keep)) << shift;",
        "    for (uint8_t i = 0; i < bytes; i++) {",
        "        uint8_t m = (uint8_t)(field >> (8u * i));",
        "        uint8_t x = (uint8_t)(raw >> (8u * i));",
        "        b[(bit >> 3) + i] = (uint8_t)((b[(bit >> 3) + i] & (uint8_t)~m) | (x & m));",
        "    }",
        "}",
        "",
        "static inline bool settings_bit_get(const uint8_t *b, uint16_t bit)",
        "{",
        "    return ((b[bit >> 3] >> (bit & 7u)) & 1u) != 0u;",
        "}",
        "",
        "static inline void settings_bit_set(uint8_t *b, uint16_t bit, bool on)",
        "{",
        "    uint8_t m = (uint8_t)(1u << (bit & 7u));",
        "    if (on) b[bit >> 3] |= m;",
        "    else    b[bit >> 3] &= (uint8_t)~m;",
        "}",
        "",
        "static inline uint32_t settings_field_get(const uint8_t *b, const settings_field_t *f,",
        "                                          uint8_t idx)",
        "{",
        "    if (!f || idx >= f->count) return 0u;",
        "    return settings_bits_get(b, (uint16_t)(f->bit + (uint16_t)idx * f->stride), f->bits);",
        "}",
        "",
        "static inline void settings_field_set(uint8_t *b, const settings_field_t *f,",
        "                                      uint8_t idx, uint32_t v)",
        "{",
        "    if (!f || idx >= f->count) return;",
        "    settings_bits_set(b, (uint16_t)(f->bit + (uint16_t)idx * f->stride), f->bits, v);",
        "}",
        "",
        "static inline int32_t settings_field_get_signed(const uint8_t *b,",
        "                                                const settings_field_t *f, uint8_t idx)",
        "{",
        "    uint32_t v = settings_field_get(b, f, idx);",
        "    uint8_t n = f ? f->bits : 0u;",
        "    if (n == 0u || n >= 32u) return (int32_t)v;",
        "    if (v & (1u << (n - 1u))) v |= ~((1u << n) - 1u);",
        "    return (int32_t)v;",
        "}",
        "",
        "#endif",
        "",
    ]
    return "\n".join(lines)


def render_table(fields: list[Field]) -> str:
    lines = [
        "| Field | Type | Bits | Count | Align | At | Default | Scope | Description |",
        "| --- | --- | ---: | ---: | --- | ---: | ---: | --- | --- |",
        "| *preferences* (legacy) | raw | 448 | 1 | byte | 0.0 | - | meter | "
        "bytes 0..55: unchanged legacy preferences (settings.c) |",
    ]
    if not fields:
        lines.append("| *no shared fields yet* | | | | | | | | |")
    for f in fields:
        desc = f.desc.replace("|", "\\|")
        lines.append(f"| {f.name} | {f.type} | {f.bits} | {f.count} | {f.align} | "
                     f"{fmt_pos(f.pos)} | {f.default} | {f.scope} | {desc} |")
    return "\n".join(lines)


def render_doc(path: Path, fields: list[Field], write: bool = True) -> bool:
    if not path.exists():
        return False
    text = path.read_text()
    if DOC_BEGIN not in text or DOC_END not in text:
        return False
    before, rest = text.split(DOC_BEGIN, 1)
    _, after = rest.split(DOC_END, 1)
    block = DOC_BEGIN + "\n" + render_table(fields) + "\n" + DOC_END
    new = before + block + after
    if write and new != text:
        path.write_text(new)
    return True


def doc_block(path: Path) -> str | None:
    if not path.exists():
        return None
    text = path.read_text()
    if DOC_BEGIN not in text or DOC_END not in text:
        return None
    return text.split(DOC_BEGIN, 1)[1].split(DOC_END, 1)[0].strip()


def emit_header(fields: list[Field], extra_bytes: int, full_len: int, path: Path) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(header_text(fields, extra_bytes, full_len))


def allocate(fields: list[Field], spec: dict) -> Field:
    typ = spec["type"]
    if typ not in TYPES:
        raise MapError(f"unknown type {typ!r} (one of {', '.join(TYPES)})")
    bits, _ = TYPES[typ]
    if spec.get("bits") is not None and spec["bits"] != bits:
        raise MapError(f"type {typ} is {bits} bits, not {spec['bits']}")
    count = spec["count"]
    align = spec["align"]
    if align not in ALIGNS:
        raise MapError(f"unknown align {align!r} (one of {', '.join(ALIGNS)})")
    total = bits * count
    step = ALIGNS[align]
    end = max((f.end for f in fields), default=SHARED_BIT)  # append, never fill gaps
    cand = (end + step - 1) // step * step
    if cand + total > MAX_BITS:
        raise MapError(f"no room: {count} x {bits} bits needs {total} bits, "
                       f"candidate starts at byte {cand // 8}; the new-format record "
                       f"ends at byte {MAX_FULL_LEN} (byte {OLD_SHELF_LEN} and above is "
                       f"the old eight-shelf layout)")
    f = Field(name=spec["name"], type=typ, bits=bits, count=count, align=align,
              pos=cand, default=spec["default"], scope=spec["scope"], desc=spec["desc"])
    validate(fields + [f])
    return f


def _run_check(args, fields, extra_bytes, full_len) -> int:
    want = header_text(fields, extra_bytes, full_len)
    if not args.header.exists():
        raise MapError(f"{args.header} does not exist (run --emit)")
    got = args.header.read_text()
    if got != want:
        raise MapError(f"{args.header} is out of sync with {args.map} (run --emit)")
    if not args.doc.exists():
        raise MapError(f"{args.doc} does not exist (run --render)")
    block = doc_block(args.doc)
    if block is None:
        raise MapError(f"{args.doc} has no {DOC_BEGIN} ... {DOC_END} block (run --render)")
    if block != render_table(fields):
        raise MapError(f"{args.doc}'s record-map table is out of sync (run --render)")
    print(f"settings record map: OK ({len(fields)} fields, "
          f"{extra_bytes} shared bytes, record {full_len} bytes)")
    return 0


def main(argv: list[str] | None = None) -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--check", action="store_true", help="validate the map and its generated files")
    p.add_argument("--emit", action="store_true", help="regenerate the C header")
    p.add_argument("--render", action="store_true", help="regenerate the table in the design doc")
    p.add_argument("--add", metavar="NAME", help="allocate a new field and update the map")
    p.add_argument("--type", help="bool, u8, i8, u16, i16, u32 or i32")
    p.add_argument("--bits", type=int, help="cross-check the type width")
    p.add_argument("--count", type=int, default=None,
                   help="elements (default 1; required for function/screen scope)")
    p.add_argument("--align", help="bit, byte, word or dword")
    p.add_argument("--default", type=int, default=0, help="value when absent (default 0)")
    p.add_argument("--scope", default="meter", help="meter, function or screen (default meter)")
    p.add_argument("--desc", default="", help="human description (required with --add)")
    p.add_argument("--map", type=Path, default=MAP_PATH)
    p.add_argument("--header", type=Path, default=HEADER_PATH)
    p.add_argument("--doc", type=Path, default=DOC_PATH)
    args = p.parse_args(argv)

    modes = sum(bool(x) for x in (args.check, args.emit, args.render, args.add))
    if modes != 1:
        p.error("choose exactly one of --check, --emit, --render, --add")
    try:
        fields = load_map(args.map)
        extra_bytes, full_len = validate(fields)

        if args.add:
            if not args.type:
                raise MapError("--add needs --type")
            align = args.align or ("bit" if args.type == "bool" else "byte")
            desc = args.desc.strip() if args.desc is not None else ""
            if not desc:
                raise MapError("--add needs --desc")
            if "\n" in desc or "\r" in desc or "|" in desc:
                raise MapError("--desc must be one line without '|'")
            if args.count is None:
                if args.scope in ("function", "screen"):
                    raise MapError(f"--scope {args.scope} needs --count "
                                   f"(one element per {args.scope})")
                count = 1
            else:
                count = args.count
            spec = {"name": args.add, "type": args.type, "bits": args.bits,
                    "count": count, "align": align, "default": args.default,
                    "scope": args.scope, "desc": desc}
            f = allocate(fields, spec)
            text = args.map.read_text()
            if text and not text.endswith("\n"):
                text += "\n"
            new_text = text + format_row(f) + "\n"
            new_fields = parse_fields(new_text, str(args.map))
            new_extra, new_full = validate(new_fields)
            if not render_doc(args.doc, new_fields, write=False):
                raise MapError(f"{args.doc} has no {DOC_BEGIN} ... {DOC_END} block (run --render)")
            new_header = header_text(new_fields, new_extra, new_full)
            args.map.write_text(new_text)
            args.header.parent.mkdir(parents=True, exist_ok=True)
            args.header.write_text(new_header)
            render_doc(args.doc, new_fields, write=True)
            print(f"allocated {f.name} at {fmt_pos(f.pos)} ({f.count} x {f.bits} bits) -> "
                  f"shared bytes {new_extra}, record {new_full} bytes")
            return 0

        if args.emit:
            emit_header(fields, extra_bytes, full_len, args.header)
            print(f"wrote {args.header} ({len(fields)} fields, record {full_len} bytes)")
            return 0

        if args.render:
            if not render_doc(args.doc, fields, write=True):
                raise MapError(f"{args.doc} does not exist or has no "
                               f"{DOC_BEGIN} ... {DOC_END} block")
            print(f"updated {args.doc}")
            return 0

        return _run_check(args, fields, extra_bytes, full_len)
    except MapError as e:
        print(f"record-map: error: {e}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
