#!/usr/bin/env python3
"""Write a release's openowon-release.json (issue #39), from its assets.

    gh release download v0.2.2 -R halucinatedhex/OpenOWON -D rel
    scripts/release-manifest.py rel --version 0.2.2
    gh release upload v0.2.2 -R halucinatedhex/OpenOWON rel/openowon-release.json

Sizes and SHA-256 sums come from the files. Each file's key comes from its
name (FILES below); other assets (.hex, .sha256, SHA256SUMS, the holder's
STL) are left out. Refuses if there is no meter image, or if any
OpenOWON-<version>-... name has another version than --version. The tag is
v<version> unless --tag; the date is today (UTC) unless --date. Clients
read the result with openowon_release.read_manifest(), which this checks.
"""
import argparse
import datetime
import hashlib
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import openowon_release as rel  # noqa: E402

V = r"(?P<v>\d+\.\d+\.\d+(?:-rc\d+)?)"
FILES = {
    "meter": r"OpenOWON-%s-xdm1241\.bin" % V,
    "link-update": r"OpenOWON-Link-%s-c3-update\.bin" % V,
    "link-full": r"OpenOWON-Link-%s-c3-full\.bin" % V,
    "installer-windows": r"OpenOWON-Installer-%s-windows\.exe" % V,
    "installer-macos": r"OpenOWON-Installer-%s-macos\.zip" % V,
    "installer-macos-x64": r"OpenOWON-Installer-%s-macos-x64\.zip" % V,
    "installer-linux": r"OpenOWON-Installer-%s-linux\.tar\.gz" % V,
}
# any asset named for a version, keyed or not (the .hex, the .sha256s)
VERSIONED = re.compile(r"OpenOWON-(?:Link-|Installer-)?%s-" % V)


class GenError(Exception):
    pass


def build(d, version, tag=None, date=None, left_out=None):
    """The manifest as a dict; names of assets it leaves out go in left_out."""
    if not re.fullmatch(rel.VERSION_RE, version):
        raise GenError("version %r: want x.y.z or x.y.z-rcN" % version)
    tag = tag or "v" + version
    if not rel.safe_name(tag):
        raise GenError("tag %r" % tag)
    date = date or datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%d")

    files = {}
    for p in sorted(Path(d).iterdir()):
        if not p.is_file() or p.name == rel.MANIFEST_NAME:
            continue
        m = VERSIONED.match(p.name)
        if m and m.group("v") != version:
            raise GenError("%s is %s, not %s" % (p.name, m.group("v"), version))
        key = next((k for k, pat in FILES.items() if re.fullmatch(pat, p.name)), None)
        if key is None:
            if left_out is not None:
                left_out.append(p.name)
            continue
        data = p.read_bytes()
        files[key] = {"name": p.name, "size": len(data),
                      "sha256": hashlib.sha256(data).hexdigest()}
    if "meter" not in files:
        raise GenError("no meter image (OpenOWON-%s-xdm1241.bin) in %s" % (version, d))
    return {
        "format": rel.FORMAT,
        "version": version,
        "tag": tag,
        "date": date,
        "notes": "%s/releases/tag/%s" % (rel.REPO, tag),
        "files": {k: files[k] for k in rel.FILE_KEYS if k in files},
    }


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("dir", help="the release's assets")
    ap.add_argument("--version", required=True, help="e.g. 0.2.2")
    ap.add_argument("--tag", help="default v<version>")
    ap.add_argument("--date", help="YYYY-MM-DD, default today (UTC)")
    ap.add_argument("-o", "--out", help="default <dir>/" + rel.MANIFEST_NAME)
    a = ap.parse_args(argv)
    others = []
    try:
        m = build(Path(a.dir), a.version, a.tag, a.date, others)
    except GenError as e:
        print("release-manifest: %s" % e, file=sys.stderr)
        return 1
    text = json.dumps(m, indent=2) + "\n"
    rel.read_manifest(text.encode())          # what clients will accept
    out = Path(a.out) if a.out else Path(a.dir) / rel.MANIFEST_NAME
    out.write_text(text)
    for k, e in m["files"].items():
        print("%-18s %-42s %9d  %s" % (k, e["name"], e["size"], e["sha256"][:12]))
    if others:
        print("left out: " + ", ".join(others))
    print("wrote " + str(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
