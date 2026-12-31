#!/usr/bin/env python3
"""Tests for scripts/record-map.py: the settings record map allocator,
checker, header generator and doc renderer.  Temp files only; nothing here
touches the repository's map or generated header."""
import contextlib
import importlib.util
import io
import sys
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, HERE / file)
    m = importlib.util.module_from_spec(spec)
    sys.modules[name] = m
    spec.loader.exec_module(m)
    return m


rm = load("record_map", "record-map.py")

MAP_HEADER = "# test map\n# name | type | bits | count | align | at | default | scope | description\n"
DOC = "before\n<!-- record-map:begin -->\n<!-- record-map:end -->\nafter\n"


class MapCase(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = Path(self.tmp.name)
        self.map = self.dir / "settings_record.map"
        self.header = self.dir / "settings_record_map.h"
        self.doc = self.dir / "settings-record-map.md"
        self.map.write_text(MAP_HEADER)
        self.doc.write_text(DOC)

    def tearDown(self):
        self.tmp.cleanup()

    def run_main(self, *args):
        out, err = io.StringIO(), io.StringIO()
        argv = list(args) + ["--map", str(self.map), "--header", str(self.header),
                             "--doc", str(self.doc)]
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            rc = rm.main(argv)
        return rc, out.getvalue(), err.getvalue()

    def add(self, *args):
        return self.run_main("--add", *args)

    def fields(self):
        return rm.load_map(self.map)


class EmitAndRender(MapCase):
    def test_empty_map_has_no_shared_bytes(self):
        rc, out, err = self.run_main("--emit")
        self.assertEqual(rc, 0, err)
        h = self.header.read_text()
        self.assertIn("#define SETTINGS_EXTRA_BYTES 0u", h)
        self.assertIn("#define SETTINGS_FULL_LEN (SETTINGS_SHARED_BASE + SETTINGS_EXTRA_BYTES)", h)
        self.assertIn("#define SETTINGS_NFIELDS 0u", h)
        self.assertEqual(self.run_main("--render")[0], 0)
        self.assertEqual(self.run_main("--check")[0], 0)
        self.assertIn("no shared fields yet", self.doc.read_text())

    def test_check_fails_when_the_doc_is_missing(self):
        self.assertEqual(self.run_main("--emit")[0], 0)
        self.doc.unlink()
        rc, _, err = self.run_main("--check")
        self.assertEqual(rc, 2)
        self.assertIn("does not exist", err)

    def test_check_fails_until_header_and_doc_render(self):
        self.assertEqual(self.run_main("--emit")[0], 0)
        self.assertEqual(self.run_main("--check")[0], 2)   # doc table not rendered
        self.assertEqual(self.run_main("--render")[0], 0)
        self.assertEqual(self.run_main("--check")[0], 0)
        self.header.write_text(self.header.read_text() + "\n/* stale */\n")
        self.assertEqual(self.run_main("--check")[0], 2)
        self.assertEqual(self.run_main("--emit")[0], 0)
        self.assertEqual(self.run_main("--check")[0], 0)
        text = self.doc.read_text().replace("no shared fields yet", "stale")
        self.doc.write_text(text)
        self.assertEqual(self.run_main("--check")[0], 2)
        self.assertEqual(self.run_main("--render")[0], 0)
        self.assertEqual(self.run_main("--check")[0], 0)


class Allocate(MapCase):
    def test_add_packs_bits_and_aligns_numerics(self):
        rc, out, err = self.add("flag", "--type", "bool", "--default", "1",
                                "--desc", "a boolean")
        self.assertEqual(rc, 0, err)
        self.assertIn("56.0", out)
        rows = self.fields()
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0].pos, 56 * 8)
        self.assertEqual(rows[0].type, "bool")
        self.assertEqual(rows[0].align, "bit")

        rc, out, err = self.add("level", "--type", "u16", "--count", "11",
                                "--default", "600", "--scope", "function",
                                "--desc", "a level per function")
        self.assertEqual(rc, 0, err)
        self.assertIn("57.0", out)                 # next byte boundary
        rows = self.fields()
        self.assertEqual(rows[1].pos, 57 * 8)
        self.assertEqual(rows[1].count, 11)
        self.assertEqual(rows[1].scope, "function")

        rc, out, err = self.add("thresh", "--type", "u16", "--count", "3",
                                "--align", "word", "--desc", "three thresholds")
        self.assertEqual(rc, 0, err)
        rows = self.fields()
        self.assertEqual(rows[2].pos, 80 * 8)          # word-aligned: byte 80
        self.assertEqual(rows[2].count, 3)

        h = self.header.read_text()
        self.assertIn("#define SETTINGS_EXTRA_BYTES 30u", h)
        self.assertIn("#define SETTINGS_FULL_LEN (SETTINGS_SHARED_BASE + SETTINGS_EXTRA_BYTES)", h)
        self.assertIn("#define REC_FIELD_FLAG 0u", h)
        self.assertIn("#define REC_FLAG_BIT 0u", h)
        self.assertIn("#define REC_LEVEL_BIT 8u", h)
        self.assertIn("#define REC_LEVEL_FLAGS 0x02u", h)   # PER_FN; unsigned
        self.assertIn("#define REC_LEVEL_COUNT 11u", h)
        self.assertIn("#define REC_THRESH_BIT 192u", h)
        self.assertIn("#define REC_THRESH_COUNT 3u", h)
        self.assertIn("#define REC_THRESH_STRIDE 16u", h)
        self.assertIn("flag", self.doc.read_text())
        self.assertIn("thresh", self.doc.read_text())
        self.assertEqual(self.run_main("--check")[0], 0)

    def test_default_bytes_encode_lsb_first(self):
        self.assertEqual(self.add("a", "--type", "bool", "--default", "1",
                                  "--desc", "bit")[0], 0)
        self.assertEqual(self.add("b", "--type", "u16", "--default", "1234",
                                  "--desc", "number")[0], 0)
        self.assertEqual(self.add("c", "--type", "i16", "--default", "-2",
                                  "--desc", "signed")[0], 0)
        rows = self.fields()
        extra, _ = rm.validate(rows)
        b = rm.default_bytes(rows, extra)
        self.assertEqual(b[0] & 1, 1)               # bool bit 0
        self.assertEqual(b[1:3], [0xD2, 0x04])      # 1234 LE at byte 1
        self.assertEqual(b[3:5], [0xFE, 0xFF])      # -2 two's complement
        h = self.header.read_text()
        self.assertIn("#define REC_A_DEFAULT 1", h)
        self.assertIn("#define REC_C_DEFAULT -2", h)

    def test_add_rejects_bad_inputs_without_changing_the_map(self):
        before = self.map.read_text()
        bad = [
            ("--type", "bool", "--bits", "8", "--desc", "x"),           # width mismatch
            ("--type", "u16", "--align", "byte", "--default", "70000", "--desc", "x"),
            ("--type", "u16", "--scope", "galaxy", "--desc", "x"),
            ("--type", "bool", "--desc", ""),                           # desc required
            ("--type", "bool", "--desc", "   "),                         # blank desc
            ("--type", "bool", "--desc", "two\nlines"),                 # newline desc
            ("--type", "bool", "--desc", "a | pipe"),                    # pipe breaks columns
            ("--type", "u8", "--count", "0", "--desc", "x"),
            ("--type", "u8", "--scope", "function", "--desc", "x"),      # count required
            ("--type", "u8", "--scope", "screen", "--desc", "x"),        # count required
            ("--type", "u8", "--scope", "function", "--count", "3", "--desc", "x"),
        ]
        for extra in bad:
            rc, _, _ = self.add("bad", *extra)
            self.assertEqual(rc, 2, extra)
            self.assertEqual(self.map.read_text(), before, extra)
        self.assertEqual(self.add("ok", "--type", "u8", "--desc", "first")[0], 0)
        rc, _, _ = self.add("ok", "--type", "u8", "--desc", "duplicate")
        self.assertEqual(rc, 2)
        # Descriptions are trimmed before the row is written.
        rc, out, err = self.add("padded", "--type", "u8", "--desc", "  padded  ")
        self.assertEqual(rc, 0, err)
        self.assertEqual(self.fields()[-1].desc, "padded")

    def test_add_failure_does_not_touch_the_map_or_header(self):
        self.assertEqual(self.run_main("--emit")[0], 0)
        header_before = self.header.read_text()
        map_before = self.map.read_text()
        self.doc.write_text("no markers here\n")
        rc, _, err = self.add("ok", "--type", "u8", "--desc", "first")
        self.assertEqual(rc, 2)
        self.assertIn("block", err)
        self.assertEqual(self.map.read_text(), map_before)
        self.assertEqual(self.header.read_text(), header_before)
        self.doc.unlink()
        rc, _, err = self.add("ok", "--type", "u8", "--desc", "first")
        self.assertEqual(rc, 2)
        self.assertIn("block", err)
        self.assertEqual(self.map.read_text(), map_before)
        self.assertEqual(self.header.read_text(), header_before)

    def test_allocator_appends_instead_of_filling_gaps(self):
        self.map.write_text(MAP_HEADER +
                            "first | bool |  1 | 1 | bit  | 56.0 | 0 | meter | first\n"
                            "later | u8   |  8 | 1 | byte | 60.0 | 0 | meter | leaves a gap\n")
        rc, out, err = self.add("after", "--type", "u8", "--desc", "goes after later")
        self.assertEqual(rc, 0, err)
        self.assertIn("61.0", out)
        self.assertEqual(self.fields()[-1].pos, 61 * 8)

    def test_scope_element_counts(self):
        rc, out, err = self.add("per_fn", "--type", "u8", "--count", "11",
                                "--scope", "function", "--desc", "one per function")
        self.assertEqual(rc, 0, err)
        self.assertIn("56.0", out)
        rc, out, err = self.add("per_scr", "--type", "u16", "--count", "9",
                                "--align", "byte", "--scope", "screen",
                                "--desc", "one per screen")
        self.assertEqual(rc, 0, err)
        self.assertIn("67.0", out)
        self.assertEqual(self.fields()[-1].count, 9)
        self.assertEqual(self.fields()[-1].scope, "screen")

    def test_no_room_and_old_232_length_are_rejected(self):
        # 0.2.6-rc1 reads a record of 232 bytes or more as its old shelf
        # layout, so 231 bytes is the hard ceiling for the new format.
        rc, _, err = self.add("shelves", "--type", "u8", "--count", "176",
                              "--desc", "too much")
        self.assertEqual(rc, 2)
        self.assertIn("232", err)
        # 175 shared bytes (record 231) fills the new format; one more byte
        # has no room.
        self.assertEqual(self.add("fill", "--type", "u8", "--count", "175",
                                  "--desc", "rest")[0], 0)
        rc, _, err = self.add("more", "--type", "u8", "--desc", "too far")
        self.assertEqual(rc, 2)
        self.assertIn("no room", err)

    def test_validation_catches_overlap_alignment_and_overflow(self):
        bad_rows = [
            "a | bool | 1 | 1 | bit | 56.0 | 0 | meter | one\n"
            "b | bool | 1 | 1 | bit | 56.0 | 0 | meter | two\n",
            "a | u16 | 16 | 1 | byte | 56.1 | 0 | meter | unaligned\n",
            "a | u16 | 16 | 1 | byte | 230.0 | 0 | meter | over the end\n",
            "a | u8 | 8 | 1 | byte | 231.0 | 0 | meter | old shelf length\n",
            "a | u8 | 8 | 1 | byte | 55.0 | 0 | meter | inside prefs\n",
            "a | u8 | 8 | 1 | byte | 56.0 | 0 | meter | bad | pipe\n",
        ]
        for rows in bad_rows:
            self.map.write_text(MAP_HEADER + rows)
            with self.assertRaises(rm.MapError):
                rm.load_map(self.map)
        # a valid row at the last new-format byte (230, record 231) is accepted
        self.map.write_text(MAP_HEADER + "a | u8 | 8 | 1 | byte | 230.0 | 0 | meter | last\n")
        self.assertEqual(self.run_main("--emit")[0], 0)
        self.assertEqual(self.run_main("--render")[0], 0)
        self.assertEqual(self.run_main("--check")[0], 0)


if __name__ == "__main__":
    unittest.main()
