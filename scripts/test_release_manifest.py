#!/usr/bin/env python3
"""Tests for the release manifest (issue #39): scripts/release-manifest.py,
which writes openowon-release.json from a release's assets, and
scripts/openowon_release.py, the version comparator and manifest reader the
installer and the Link's tools share."""
import contextlib
import hashlib
import importlib.util
import io
import json
import tempfile
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent


def load(name, file):
    spec = importlib.util.spec_from_file_location(name, HERE / file)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


rel = load("openowon_release", "openowon_release.py")
gen = load("release_manifest", "release-manifest.py")

# The v0.2.1 release's assets on halucinatedhex/OpenOWON, by name.
ASSETS_021 = [
    "OpenOWON-0.2.1-xdm1241.bin",
    "OpenOWON-0.2.1-xdm1241.hex",
    "openowon-esp32-holder.stl",
    "OpenOWON-Installer-0.2.1-linux.tar.gz",
    "OpenOWON-Installer-0.2.1-linux.tar.gz.sha256",
    "OpenOWON-Installer-0.2.1-macos.zip",
    "OpenOWON-Installer-0.2.1-macos.zip.sha256",
    "OpenOWON-Installer-0.2.1-windows.exe",
    "OpenOWON-Installer-0.2.1-windows.exe.sha256",
    "OpenOWON-Link-0.2.1-c3-full.bin",
    "OpenOWON-Link-0.2.1-c3-full.bin.sha256",
    "OpenOWON-Link-0.2.1-c3-update.bin",
    "OpenOWON-Link-0.2.1-c3-update.bin.sha256",
    "SHA256SUMS",
]


class ParseVersion(unittest.TestCase):
    def test_plain_and_prefixed(self):
        self.assertEqual(rel.parse_version("0.2.1"), rel.parse_version("OpenOWON-0.2.1"))
        self.assertEqual(rel.parse_version("0.2.1"), rel.parse_version("link-0.2.1"))
        self.assertEqual(rel.parse_version("0.2.1"), rel.parse_version("v0.2.1"))
        self.assertEqual(rel.parse_version(" OpenOWON-0.2.1\r\n"), rel.parse_version("0.2.1"))
        self.assertIsNotNone(rel.parse_version("0.2.0-rc7"))
        self.assertIsNotNone(rel.parse_version("link-0.2.0-rc9"))

    def test_unparsable(self):
        for s in (None, "", "0.2", "0.2.1.4", "0.2.x", "0.2.1-beta", "0.2.1-rc",
                  "0.2.1-rcx", "XDM1241-OPEN", "V4.9.1", "OpenOWON-", "0.2.1 extra",
                  "stock-0.2.1", 21, b"0.2.1"):
            self.assertIsNone(rel.parse_version(s), repr(s))


class Newer(unittest.TestCase):
    def test_numbers_first(self):
        self.assertTrue(rel.newer("0.2.2", "0.2.1"))
        self.assertTrue(rel.newer("0.3.0", "0.2.9"))
        self.assertTrue(rel.newer("1.0.0", "0.99.99"))
        self.assertTrue(rel.newer("0.2.10", "0.2.9"))      # numerically, not as text
        self.assertFalse(rel.newer("0.2.1", "0.2.2"))
        self.assertFalse(rel.newer("0.2.1", "0.2.1"))

    def test_release_beats_its_rcs(self):
        self.assertTrue(rel.newer("0.2.1", "0.2.1-rc3"))
        self.assertFalse(rel.newer("0.2.1-rc3", "0.2.1"))
        self.assertTrue(rel.newer("0.2.1-rc1", "0.2.0"))
        self.assertFalse(rel.newer("0.2.1-rc9", "0.2.1"))

    def test_rc_numbers_numerically(self):
        self.assertTrue(rel.newer("0.2.1-rc10", "0.2.1-rc9"))
        self.assertFalse(rel.newer("0.2.1-rc9", "0.2.1-rc10"))
        self.assertFalse(rel.newer("0.2.1-rc2", "0.2.1-rc2"))

    def test_prefixes_from_the_meter_and_the_link(self):
        self.assertTrue(rel.newer("0.2.2", "OpenOWON-0.2.1"))
        self.assertTrue(rel.newer("0.2.2", "link-0.2.1"))
        self.assertFalse(rel.newer("0.2.1", "OpenOWON-0.2.1"))

    def test_unparsable_is_never_older(self):
        # Whatever runs now can't be read (a stock build, a dev build): offer nothing.
        self.assertFalse(rel.newer("0.2.2", "XDM1241-OPEN"))
        self.assertFalse(rel.newer("0.2.2", ""))
        self.assertFalse(rel.newer("0.2.2", None))
        self.assertFalse(rel.newer("0.2.2", "0.2.1-dirty"))
        # and an unreadable candidate is never newer
        self.assertFalse(rel.newer("next", "0.2.1"))
        self.assertFalse(rel.newer(None, None))


def manifest(**over):
    m = {
        "format": 1,
        "version": "0.2.2",
        "tag": "v0.2.2",
        "date": "2026-12-12",
        "notes": "https://github.com/halucinatedhex/OpenOWON/releases/tag/v0.2.2",
        "files": {
            "meter": {"name": "OpenOWON-0.2.2-xdm1241.bin", "size": 183524, "sha256": "ab" * 32},
            "link-update": {"name": "OpenOWON-Link-0.2.2-c3-update.bin", "size": 1092976,
                            "sha256": "cd" * 32},
        },
    }
    m.update(over)
    return m


def raw(m):
    return json.dumps(m).encode()


class ReadManifest(unittest.TestCase):
    def test_reads_the_spec_example(self):
        m = rel.read_manifest(raw(manifest()))
        self.assertEqual(m["format"], 1)
        self.assertEqual(m["version"], "0.2.2")
        self.assertEqual(m["tag"], "v0.2.2")
        self.assertEqual(m["date"], "2026-12-12")
        self.assertEqual(set(m["files"]), {"meter", "link-update"})
        self.assertEqual(m["files"]["meter"]["size"], 183524)

    def test_refuses_another_format(self):
        for f in (2, 0, "1", None, True, 1.0):
            with self.assertRaises(rel.ManifestError, msg=repr(f)):
                rel.read_manifest(raw(manifest(format=f)))
        m = manifest()
        del m["format"]
        with self.assertRaises(rel.ManifestError):
            rel.read_manifest(raw(m))

    def test_refuses_what_isnt_json_or_an_object(self):
        for b in (b"", b"<html>", b"[1]", b"\xff\xfe", b'"x"'):
            with self.assertRaises(rel.ManifestError, msg=repr(b)):
                rel.read_manifest(b)

    def test_unknown_keys_are_ignored(self):
        m = manifest(colour="blue")
        m["files"]["meter"]["signature"] = "later"
        m["files"]["meter-xdm9999"] = {"anything": True}       # a future file kind
        out = rel.read_manifest(raw(m))
        self.assertNotIn("colour", out)
        self.assertNotIn("signature", out["files"]["meter"])
        self.assertNotIn("meter-xdm9999", out["files"])

    def test_any_file_may_be_missing(self):
        self.assertEqual(rel.read_manifest(raw(manifest(files={})))["files"], {})
        m = manifest()
        del m["files"]
        self.assertEqual(rel.read_manifest(raw(m))["files"], {})

    def test_names_only_from_a_safe_alphabet(self):
        for name in ("../evil.bin", "a/b.bin", "a\\b.bin", "", "x y.bin", "x%2f.bin",
                     "https://e.com/x", "é.bin", 7, None):
            m = manifest()
            m["files"]["meter"]["name"] = name
            with self.assertRaises(rel.ManifestError, msg=repr(name)):
                rel.read_manifest(raw(m))

    def test_sha256_and_size(self):
        for sha in ("ab" * 31, "ab" * 33, "zz" * 32, None, 5):
            m = manifest()
            m["files"]["meter"]["sha256"] = sha
            with self.assertRaises(rel.ManifestError, msg=repr(sha)):
                rel.read_manifest(raw(m))
        m = manifest()
        m["files"]["meter"]["sha256"] = "AB" * 32
        self.assertEqual(rel.read_manifest(raw(m))["files"]["meter"]["sha256"], "ab" * 32)
        for size in (-1, "183524", 1.5, None, True):
            m = manifest()
            m["files"]["meter"]["size"] = size
            with self.assertRaises(rel.ManifestError, msg=repr(size)):
                rel.read_manifest(raw(m))

    def test_version_and_tag(self):
        with self.assertRaises(rel.ManifestError):
            rel.read_manifest(raw(manifest(version="soon")))
        with self.assertRaises(rel.ManifestError):
            rel.read_manifest(raw(manifest(tag="../v0.2.2")))
        m = manifest()
        del m["tag"]
        with self.assertRaises(rel.ManifestError):
            rel.read_manifest(raw(m))

    def test_notes_only_on_the_projects_releases(self):
        m = rel.read_manifest(raw(manifest(notes="https://evil.example/x")))
        self.assertIsNone(m["notes"])
        m = rel.read_manifest(raw(manifest(notes=None)))
        self.assertIsNone(m["notes"])


class Urls(unittest.TestCase):
    def test_default_from_the_release(self):
        self.assertEqual(rel.MANIFEST_URL,
                         "https://github.com/halucinatedhex/OpenOWON/releases/latest/download/"
                         "openowon-release.json")
        self.assertEqual(rel.asset_url("v0.2.2", "OpenOWON-0.2.2-xdm1241.bin"),
                         "https://github.com/halucinatedhex/OpenOWON/releases/download/v0.2.2/"
                         "OpenOWON-0.2.2-xdm1241.bin")

    def test_override_fetches_beside_the_manifest(self):
        self.assertEqual(rel.asset_url("v0.2.2-rc1", "OpenOWON-0.2.2-rc1-xdm1241.bin",
                                       "http://192.168.1.20:8000/rc/openowon-release.json"),
                         "http://192.168.1.20:8000/rc/OpenOWON-0.2.2-rc1-xdm1241.bin")

    def test_refuses_an_unsafe_name(self):
        with self.assertRaises(rel.ManifestError):
            rel.asset_url("v0.2.2", "../x.bin")

    def test_matches(self):
        data = b"\x01" * 100
        entry = {"name": "x.bin", "size": 100, "sha256": hashlib.sha256(data).hexdigest()}
        self.assertTrue(rel.matches(data, entry))
        self.assertFalse(rel.matches(data[:-1], entry))
        self.assertFalse(rel.matches(b"\x02" * 100, entry))


def run(argv):
    with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
        return gen.main(argv)


def fake_release(d, names):
    for i, n in enumerate(names):
        (Path(d) / n).write_bytes(n.encode() * (i + 1))


class Generator(unittest.TestCase):
    def test_from_the_021_assets(self):
        with tempfile.TemporaryDirectory() as d:
            fake_release(d, ASSETS_021)
            m = gen.build(Path(d), "0.2.1", date="2026-12-08")
            self.assertEqual(m["format"], 1)
            self.assertEqual(m["version"], "0.2.1")
            self.assertEqual(m["tag"], "v0.2.1")
            self.assertEqual(m["date"], "2026-12-08")
            self.assertEqual(m["notes"],
                             "https://github.com/halucinatedhex/OpenOWON/releases/tag/v0.2.1")
            self.assertEqual(list(m["files"]), ["meter", "link-update", "link-full",
                                                "installer-windows", "installer-macos",
                                                "installer-linux"])
            for key, name in (("meter", "OpenOWON-0.2.1-xdm1241.bin"),
                              ("link-update", "OpenOWON-Link-0.2.1-c3-update.bin"),
                              ("link-full", "OpenOWON-Link-0.2.1-c3-full.bin"),
                              ("installer-windows", "OpenOWON-Installer-0.2.1-windows.exe"),
                              ("installer-macos", "OpenOWON-Installer-0.2.1-macos.zip"),
                              ("installer-linux", "OpenOWON-Installer-0.2.1-linux.tar.gz")):
                data = (Path(d) / name).read_bytes()
                e = m["files"][key]
                self.assertEqual(e["name"], name)
                self.assertEqual(e["size"], len(data))
                self.assertEqual(e["sha256"], hashlib.sha256(data).hexdigest())

    def test_main_writes_a_manifest_the_reader_takes(self):
        with tempfile.TemporaryDirectory() as d:
            fake_release(d, ASSETS_021)
            self.assertEqual(run([d, "--version", "0.2.1", "--date", "2026-12-08"]), 0)
            out = Path(d) / "openowon-release.json"
            m = rel.read_manifest(out.read_bytes())
            self.assertEqual(m["version"], "0.2.1")
            self.assertEqual(len(m["files"]), 6)
            # a second run (the manifest now among the assets) gives the same file
            first = out.read_bytes()
            self.assertEqual(run([d, "--version", "0.2.1", "--date", "2026-12-08"]), 0)
            self.assertEqual(out.read_bytes(), first)

    def test_only_what_is_there(self):
        with tempfile.TemporaryDirectory() as d:
            fake_release(d, ["OpenOWON-0.2.1-xdm1241.bin", "SHA256SUMS"])
            m = gen.build(Path(d), "0.2.1")
            self.assertEqual(list(m["files"]), ["meter"])

    def test_refuses_without_a_meter_image(self):
        with tempfile.TemporaryDirectory() as d:
            fake_release(d, [n for n in ASSETS_021 if n != "OpenOWON-0.2.1-xdm1241.bin"])
            with self.assertRaisesRegex(gen.GenError, "meter"):
                gen.build(Path(d), "0.2.1")
            self.assertNotEqual(run([d, "--version", "0.2.1"]), 0)
            self.assertFalse((Path(d) / "openowon-release.json").exists())

    def test_refuses_names_of_another_version(self):
        with tempfile.TemporaryDirectory() as d:
            fake_release(d, ASSETS_021)
            with self.assertRaisesRegex(gen.GenError, "0.2.1"):
                gen.build(Path(d), "0.2.2")
        with tempfile.TemporaryDirectory() as d:     # one stray file is enough
            fake_release(d, ["OpenOWON-0.2.2-xdm1241.bin", "OpenOWON-Link-0.2.1-c3-update.bin"])
            with self.assertRaisesRegex(gen.GenError, "OpenOWON-Link-0.2.1-c3-update.bin"):
                gen.build(Path(d), "0.2.2")
        with tempfile.TemporaryDirectory() as d:     # an rc's files aren't the release's
            fake_release(d, ["OpenOWON-0.2.2-rc1-xdm1241.bin"])
            with self.assertRaises(gen.GenError):
                gen.build(Path(d), "0.2.2")

    def test_an_rc_for_a_test_server(self):
        with tempfile.TemporaryDirectory() as d:
            fake_release(d, ["OpenOWON-0.2.2-rc1-xdm1241.bin", "OpenOWON-Link-0.2.2-rc1-c3-update.bin"])
            m = gen.build(Path(d), "0.2.2-rc1")
            self.assertEqual(m["tag"], "v0.2.2-rc1")
            self.assertEqual(set(m["files"]), {"meter", "link-update"})

    def test_refuses_a_bad_version_or_tag(self):
        with tempfile.TemporaryDirectory() as d:
            fake_release(d, ["OpenOWON-0.2.1-xdm1241.bin"])
            for v in ("0.2", "v0.2.1", "OpenOWON-0.2.1", "0.2.1-beta"):
                with self.assertRaises(gen.GenError, msg=v):
                    gen.build(Path(d), v)
            with self.assertRaises(gen.GenError):
                gen.build(Path(d), "0.2.1", tag="v0.2.1/../x")
            self.assertEqual(gen.build(Path(d), "0.2.1", tag="release-0.2.1")["tag"], "release-0.2.1")


if __name__ == "__main__":
    unittest.main(verbosity=0)
