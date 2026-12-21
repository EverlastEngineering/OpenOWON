#!/usr/bin/env python3
"""Build the installer app for this machine, from this checkout.

CI builds it for a release (.github/workflows/installer.yml); this does the
same job locally, for testing a change to the app or for a machine the
released app doesn't fit (an Intel Mac, say).

    scripts/build-installer.py                  # the whole thing
    scripts/build-installer.py --dry-run        # print the plan, build nothing
    scripts/build-installer.py --image x.bin    # bundle that image, don't build one
    scripts/build-installer.py --no-link        # no Link image (no "Flash Link")
    scripts/build-installer.py --python /path/to/python3

It builds the meter image with PlatformIO (the xdm1241-ui environment),
takes the Link image from build/link/ or the latest release, and packs
everything with PyInstaller exactly as CI does. The result is in
build/installer/dist: an .app (macOS), an executable (Linux) or an .exe
(Windows), and a zip or tar.gz beside it.

Needs a Python with Tk 8.6 or newer: the app's window is blank on Apple's
old Tk 8.5. Homebrew's python-tk (brew install python-tk@3.13) or
python.org's installer both have it; the system python on macOS does not.
"""
import argparse
import hashlib
import json
import os
import shutil
import ssl
import subprocess
import sys
import urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent

# The app's own minimum: below this the window would be blank (the app says
# so itself, and refuses to start).
TK_MIN = 8.6

# The release the app checks for updates against, and where a Link image
# comes from when this checkout has none.
REPO = "halucinatedhex/OpenOWON"

# Where a Link image is looked for in a checkout, before the network.
LINK_DIR = ROOT / "build" / "link"

SMOKE_CHECKS = (
    "installer window ok",
    "bundled image: OpenOWON-",
    "live view: served the page",
    "link image: OpenOWON-Link-",
    "esptool: ",
    "certificates: certifi",
    "release check:",
)


class BuildError(Exception):
    pass


# ---- small, testable pieces ------------------------------------------------

def app_version(root=ROOT):
    """The firmware's version, from lib/app/app.h: "0.2.5-rc2"."""
    h = (Path(root) / "lib" / "app" / "app.h").read_text(errors="replace")
    for line in h.splitlines():
        if line.startswith("#define APP_VERSION"):
            v = line.split('"')[1]
            return v[len("OpenOWON-"):] if v.startswith("OpenOWON-") else v
    raise BuildError("no APP_VERSION in lib/app/app.h")


def image_name(version):
    """The release's name for the meter image."""
    return "OpenOWON-%s-xdm1241.bin" % version


def installer_name(version):
    return "OpenOWON-Installer-%s" % version


def tk_ok(version, minimum=TK_MIN):
    """Is a Tk version new enough for the app's window?"""
    try:
        return float(version) >= float(minimum)
    except (TypeError, ValueError):
        return False


def pyinstaller_command(python, root, name, image, link, sep=":", onedir=False,
                        dist=None, work=None, entry=None):
    """The PyInstaller command line, as CI runs it."""
    cmd = [python, "-m", "PyInstaller", "--onedir" if onedir else "--onefile",
           "--windowed", "--noconfirm", "--name", name,
           "--hidden-import", "serial.tools.list_ports",
           "--collect-all", "esptool",
           "--hidden-import", "certifi", "--collect-data", "certifi"]
    if dist:
        cmd += ["--distpath", str(dist)]
    if work:
        cmd += ["--workpath", str(work), "--specpath", str(work)]
    root = Path(root)
    for rel in ("scripts/serial-update.py", "scripts/serial-dump.py",
                "scripts/openowon_release.py", "scripts/link-bridge.py"):
        cmd += ["--add-data", "%s%s%s" % (root / rel, sep, "scripts")]
    for rel, dest in (("esp32/web/index.html", "web"),
                      ("esp32/web/setup.html", "web"),
                      ("esp32/web/css", "web/css"),
                      ("esp32/web/js", "web/js")):
        cmd += ["--add-data", "%s%s%s" % (root / rel, sep, dest)]
    cmd += ["--add-data", "%s%s." % (image, sep)]
    if link:
        cmd += ["--add-data", "%s%s." % (link, sep)]
    cmd.append(str(entry or (root / "scripts" / "openowon-installer.py")))
    return cmd


def package_plan(system, name, x64=False):
    """What to pack for a platform: (file name, the command to pack it).

    The macOS one is an .app, zipped with ditto; Linux a tar.gz; on Windows
    the .exe is the artifact and there is nothing to pack.
    """
    if system == "Darwin":
        out = "%s-macos-x64.zip" % name if x64 else "%s-macos.zip" % name
        return out, ["ditto", "-c", "-k", "--keepParent", "%s.app" % name, out]
    if system == "Windows":
        return "%s-windows.exe" % name, None
    return "%s-linux.tar.gz" % name, ["tar", "czf", "%s-linux.tar.gz" % name, name]


def release_asset_url(tag, filename, repo=REPO):
    """A release asset's URL on GitHub."""
    return "https://github.com/%s/releases/download/%s/%s" % (repo, tag, filename)


def smoke_failures(output):
    """Which of the smoke test's checks the output missed."""
    return [c for c in SMOKE_CHECKS if c not in output]


# ---- the build -------------------------------------------------------------

def run(cmd, cwd=None, capture=False, check=True):
    """Run a command; print it first, so a log says what was done."""
    print("  $ %s" % " ".join(str(c) for c in cmd), flush=True)
    p = subprocess.run([str(c) for c in cmd], cwd=str(cwd) if cwd else None,
                       stdout=subprocess.PIPE if capture else None,
                       stderr=subprocess.STDOUT if capture else None, text=True)
    if check and p.returncode != 0:
        raise BuildError("%s failed (exit %d)" % (cmd[0], p.returncode))
    return p


def ssl_context():
    """The certificates to trust: certifi's, if it is here.

    macOS's own Python trusts very little over HTTPS (its OpenSSL has no
    certificate store), so a download without this fails on the certificate.
    """
    try:
        import certifi
        return ssl.create_default_context(cafile=certifi.where())
    except ImportError:
        return ssl.create_default_context()


def fetch(url, timeout=120):
    """The bytes at a URL, checked against the certificates."""
    with urllib.request.urlopen(url, timeout=timeout, context=ssl_context()) as r:
        return r.read()


def write_checksum(path):
    """The .sha256 beside a file, in the format the releases use."""
    path = Path(path)
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    out = path.with_name(path.name + ".sha256")
    out.write_text("%s  %s\n" % (digest, path.name))
    return out


def reexec_in_venv(py):
    """Run this script again with the venv's Python, and never return.

    The venv has certifi, so the downloads work; the interpreter that
    started the build (often macOS's own Python) has no certificates.
    """
    if os.environ.get("OPENOWON_INSTALLER_VENV"):
        return
    # compared without resolving symlinks: a venv's python is a link to the
    # interpreter it was made from, and that is still a different environment.
    if os.path.abspath(sys.executable) == os.path.abspath(str(py)):
        return
    env = dict(os.environ, OPENOWON_INSTALLER_VENV="1")
    os.execve(str(py), [str(py), str(Path(__file__).resolve())] + sys.argv[1:], env)


def tk_version(python):
    """The Tk version a Python has, or None if it has no Tk at all."""
    p = subprocess.run([str(python), "-c",
                        "import tkinter;print(tkinter.TkVersion)"],
                       stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    if p.returncode != 0:
        return None
    try:
        return p.stdout.strip()
    except Exception:                                   # noqa: BLE001
        return None


def find_python(asked=None):
    """A Python with a Tk new enough for the app's window."""
    tried = []
    candidates = []
    if asked:
        candidates.append(Path(asked))
    candidates.append(Path(sys.executable))
    candidates += [Path(p) for p in (
        "/usr/local/opt/python@3.13/bin/python3.13",
        "/usr/local/opt/python@3.12/bin/python3.12",
        "/opt/homebrew/opt/python@3.13/bin/python3.13",
        "/opt/homebrew/opt/python@3.12/bin/python3.12",
    )]
    candidates += sorted(Path("/Library/Frameworks/Python.framework/Versions")
                         .glob("*/bin/python3*")) if Path(
        "/Library/Frameworks/Python.framework/Versions").is_dir() else []
    for name in ("python3.13", "python3.12", "python3"):
        found = shutil.which(name)
        if found:
            candidates.append(Path(found))
    for c in candidates:
        if not c.exists():
            continue
        v = tk_version(c)
        tried.append("%s (Tk %s)" % (c, v if v else "none"))
        if v and tk_ok(v):
            return c, v
    raise BuildError(
        "no Python with Tk %s or newer here, so the app's window would be blank:\n  %s\n"
        "Install one: brew install python-tk@3.13, or python.org's installer\n"
        "(https://www.python.org/downloads/macos/), then run this again."
        % (TK_MIN, "\n  ".join(tried)))


def venv_python(venv, base):
    """The venv's Python, creating the venv if it is not there yet."""
    venv = Path(venv)
    py = venv / ("Scripts" if os.name == "nt" else "bin") / (
        "python.exe" if os.name == "nt" else "python")
    if not py.exists():
        print("== making a virtualenv in %s" % venv)
        run([base, "-m", "venv", str(venv)])
    return py


def venv_deps(py, needed=("serial", "PyInstaller", "esptool", "certifi")):
    """The build's Python packages, installed if they are missing."""
    check = "import %s" % ",".join(needed)
    p = subprocess.run([str(py), "-c", check], stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)
    if p.returncode == 0:
        return
    print("== installing the build's packages (pyserial, pyinstaller, esptool, certifi)")
    run([py, "-m", "pip", "install", "--upgrade", "pip"])
    run([py, "-m", "pip", "install", "pyserial", "pyinstaller", "esptool", "certifi"])


def find_pio(vpy=None):
    """PlatformIO: on PATH, in its own directory, or in the build's venv."""
    found = shutil.which("pio")
    if found:
        return [found]
    home = Path.home() / ".platformio" / "penv" / "bin" / "pio"
    if home.exists():
        return [str(home)]
    if vpy:
        p = subprocess.run([str(vpy), "-m", "platformio", "--version"],
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        if p.returncode == 0:
            return [str(vpy), "-m", "platformio"]
    raise BuildError("PlatformIO is not here: install it (pip install platformio) "
                     "or build the firmware yourself and pass --image")


def build_meter_image(version, root=ROOT, vpy=None):
    """The meter image, built with PlatformIO and named as a release names it."""
    cmd = find_pio(vpy)
    print("== building the meter image (pio run -e xdm1241-ui)")
    run(cmd + ["run", "-e", "xdm1241-ui"], cwd=root)
    built = Path(root) / ".pio/build/xdm1241-ui/firmware.bin"
    if not built.exists():
        raise BuildError("no firmware at %s" % built)
    return built


def find_link_image():
    """The Link's full image: from this checkout, or the latest release."""
    if LINK_DIR.is_dir():
        found = sorted(LINK_DIR.glob("OpenOWON-Link-*-c3-full.bin"))
        if found:
            return found[-1], "this checkout"
    try:
        tag = json.loads(fetch("https://api.github.com/repos/%s/releases/latest"
                               % REPO, timeout=30))["tag_name"]
    except Exception as e:                               # noqa: BLE001
        raise BuildError("no Link image in build/link/ and the latest release "
                         "could not be read (%s); build one with make link-release, "
                         "or pass --no-link" % e)
    version = tag.lstrip("v")
    name = "OpenOWON-Link-%s-c3-full.bin" % version
    url = release_asset_url(tag, name)
    print("== fetching the Link image from the latest release (%s)" % name)
    out = Path(LINK_DIR) / name
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(fetch(url))
    sums = out.with_name(out.name + ".sha256")
    try:
        sums.write_bytes(fetch(url + ".sha256", timeout=30))
    except Exception:                                    # noqa: BLE001
        pass
    if sums.exists():
        want = sums.read_text(errors="replace").split()[0]
        got = hashlib.sha256(out.read_bytes()).hexdigest()
        if want != got:
            raise BuildError("%s doesn't match its SHA-256" % out.name)
    return out, "the latest release (%s)" % tag


def main(argv=None):
    a = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    a.add_argument("--version", help="the version to build (default: lib/app/app.h)")
    a.add_argument("--image", help="the meter image to bundle (default: build it)")
    a.add_argument("--link-image", help="the Link image to bundle")
    a.add_argument("--no-link", action="store_true", help="bundle no Link image")
    a.add_argument("--python", help="the Python to build with (needs Tk 8.6+)")
    a.add_argument("--dist", default=str(ROOT / "build/installer/dist"),
                   help="where the app goes (default: build/installer/dist)")
    a.add_argument("--venv", default=str(ROOT / "build/installer/venv"),
                   help="the build's virtualenv (default: build/installer/venv)")
    a.add_argument("--dry-run", action="store_true", help="print the plan, build nothing")
    a.add_argument("--skip-smoke", action="store_true", help="don't smoke test the app")
    args = a.parse_args(argv)

    version = args.version or app_version()
    if not args.dry_run:
        base, tk = find_python(args.python)
        print("== Python %s (Tk %s): %s" % (base, tk, base))
        py = venv_python(args.venv, base)
        venv_deps(py)
        reexec_in_venv(py)             # the venv's Python has certifi
    else:
        base, tk = Path(args.python or sys.executable), "?"
        py = base

    name = installer_name(version)
    dist = Path(args.dist)
    work = ROOT / "build/installer/work"
    sep = ";" if os.name == "nt" else ":"
    onedir = sys.platform == "darwin"

    # the images
    if args.image:
        image = Path(args.image)
    elif args.dry_run:
        image = Path("OpenOWON-%s-xdm1241.bin" % version)
    else:
        image = build_meter_image(version, vpy=py)
    bundle = ROOT / "build/installer/bundle"
    bundle.mkdir(parents=True, exist_ok=True)
    named = bundle / image_name(version)
    if not args.dry_run and image.resolve() != named.resolve():
        shutil.copyfile(image, named)
        image = named

    link = None
    if args.link_image:
        link = Path(args.link_image)
    elif not args.no_link:
        if args.dry_run:
            link = Path("OpenOWON-Link-<version>-c3-full.bin")
        else:
            link, source = find_link_image()
            print("== Link image: %s (%s)" % (link.name, source))

    cmd = pyinstaller_command(str(base), ROOT, name, image, link, sep=sep,
                              onedir=onedir, dist=dist, work=work)
    out_file, pack = package_plan("Darwin" if sys.platform == "darwin"
                                  else "Windows" if os.name == "nt" else "Linux", name)

    print("== the build")
    print("  image:  %s" % image)
    print("  link:   %s" % (link or "none"))
    print("  app:    %s" % name)
    print("  output: %s" % dist)
    for part in cmd:
        print("    %s" % part)
    if args.dry_run:
        print("== dry run: nothing built")
        return 0

    cmd[0] = str(py)
    run(cmd, cwd=ROOT)

    # it starts, and it carries what it should
    if onedir:
        exe = dist / ("%s.app/Contents/MacOS/%s" % (name, name))
    else:
        exe = dist / ("%s.exe" % name if os.name == "nt" else name)
    if not exe.exists():
        raise BuildError("no app at %s" % exe)
    if not args.skip_smoke:
        print("== smoke test (the app opens and closes itself)")
        p = subprocess.run([str(exe), "--smoke"], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, text=True, timeout=180)
        out = p.stdout or ""
        print(out.strip())
        missed = smoke_failures(out) if os.name != "nt" else []
        if p.returncode != 0 or missed:
            raise BuildError("the app did not start: exit %d%s" % (
                p.returncode, ("; missing: " + ", ".join(missed)) if missed else ""))

    if pack:
        print("== packing")
        run(pack, cwd=dist)
        sums = write_checksum(dist / out_file)
        print("  %s" % sums.name)

    print()
    print("built: %s" % exe)
    if pack:
        print("packed: %s" % (dist / out_file))
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except BuildError as e:
        print("error: %s" % e, file=sys.stderr)
        sys.exit(2)
