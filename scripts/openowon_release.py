"""OpenOWON releases: the version rules and the release manifest (issue #39).

Each release on halucinatedhex/OpenOWON carries openowon-release.json
(written by scripts/release-manifest.py); the newest is always at
MANIFEST_URL, with no GitHub API. The installer and the Link's tools read
it with read_manifest() and compare versions with newer(). Standard
library only, so the installer app can bundle it.

Rules (the shared spec in issue #39):
- versions are x.y.z or x.y.z-rcN, after an optional "OpenOWON-" (the
  meter's *IDN?), "link-" (the Link) or "v" (a tag);
- x.y.z compare as numbers; a release is newer than its own rcs, and rc
  numbers compare as numbers;
- anything unparsable is never older, so nothing is offered over it;
- a manifest's format must be 1; unknown keys are ignored; any file may be
  missing; names are ^[A-Za-z0-9._-]+$ and are the only part of a manifest
  a URL is built from (with the tag).
"""
import hashlib
import json
import re

FORMAT = 1
REPO = "https://github.com/halucinatedhex/OpenOWON"
MANIFEST_NAME = "openowon-release.json"
MANIFEST_URL = REPO + "/releases/latest/download/" + MANIFEST_NAME
NOTES_PREFIX = REPO + "/releases/"

# The files a release may carry, in the manifest's order.
FILE_KEYS = ("meter", "link-update", "link-full",
             "installer-windows", "installer-macos", "installer-macos-x64",
             "installer-linux")

VERSION_RE = r"(\d+)\.(\d+)\.(\d+)(?:-rc(\d+))?"
_VERSION = re.compile(r"(?:OpenOWON-|link-|v)?" + VERSION_RE)
_NAME = re.compile(r"[A-Za-z0-9._-]+")
_SHA256 = re.compile(r"[0-9a-fA-F]{64}")


class ManifestError(ValueError):
    pass


def parse_version(s):
    """"0.2.1", "OpenOWON-0.2.1", "link-0.2.0-rc9", "v0.2.1" -> a tuple that
    sorts in release order; None if it isn't one of those."""
    if not isinstance(s, str):
        return None
    m = _VERSION.fullmatch(s.strip())
    if not m:
        return None
    x, y, z, rc = m.groups()
    # a release sorts after every rc of the same x.y.z
    return (int(x), int(y), int(z)) + ((1, 0) if rc is None else (0, int(rc)))


def newer(a, b):
    """Is version a newer than version b? False if either can't be read."""
    pa, pb = parse_version(a), parse_version(b)
    return pa is not None and pb is not None and pa > pb


def safe_name(s):
    return isinstance(s, str) and _NAME.fullmatch(s) is not None


def _file(key, e):
    if not isinstance(e, dict):
        raise ManifestError("files.%s is not an object" % key)
    name, size, sha = e.get("name"), e.get("size"), e.get("sha256")
    if not safe_name(name):
        raise ManifestError("files.%s: bad name %r" % (key, name))
    if type(size) is not int or size < 0:
        raise ManifestError("files.%s: bad size %r" % (key, size))
    if not isinstance(sha, str) or not _SHA256.fullmatch(sha):
        raise ManifestError("files.%s: bad sha256 %r" % (key, sha))
    return {"name": name, "size": size, "sha256": sha.lower()}


def read_manifest(data):
    """Bytes of openowon-release.json -> {format, version, tag, date, notes,
    files: {key: {name, size, sha256}}}, keeping only the keys we know.
    Raises ManifestError for anything not to be trusted."""
    try:
        m = json.loads(data.decode("utf-8"))
    except (UnicodeDecodeError, ValueError) as e:
        raise ManifestError("not a manifest: %s" % e)
    if not isinstance(m, dict):
        raise ManifestError("not a manifest")
    if type(m.get("format")) is not int or m["format"] != FORMAT:
        raise ManifestError("manifest format %r, not %d" % (m.get("format"), FORMAT))
    version, tag = m.get("version"), m.get("tag")
    if parse_version(version) is None:
        raise ManifestError("bad version %r" % (version,))
    if not safe_name(tag):
        raise ManifestError("bad tag %r" % (tag,))
    files = m.get("files", {})
    if not isinstance(files, dict):
        raise ManifestError("files is not an object")
    notes = m.get("notes")
    date = m.get("date")
    return {
        "format": FORMAT,
        "version": version.strip(),
        "tag": tag,
        "date": date if isinstance(date, str) else None,
        # only ever a link to this project's releases
        "notes": notes if isinstance(notes, str) and notes.startswith(NOTES_PREFIX) else None,
        "files": {k: _file(k, files[k]) for k in FILE_KEYS if k in files},
    }


def asset_url(tag, name, manifest_url=MANIFEST_URL):
    """Where a release file is fetched: from the tag's release, or beside a
    manifest served from elsewhere (a developer's test server)."""
    if not safe_name(name) or not safe_name(tag):
        raise ManifestError("bad name %r or tag %r" % (name, tag))
    if manifest_url == MANIFEST_URL:
        return "%s/releases/download/%s/%s" % (REPO, tag, name)
    return manifest_url.rsplit("/", 1)[0] + "/" + name


def matches(data, entry):
    """Does a downloaded file match its manifest entry (size and SHA-256)?"""
    return len(data) == entry["size"] and hashlib.sha256(data).hexdigest() == entry["sha256"]
