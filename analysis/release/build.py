#!/usr/bin/env python3
"""Packs the database viewer's release (ROADMAP 4.52) for the system it runs on: Windows or
Linux.

    python analysis/release/build.py

It runs in a Python of 3.11 or later with the release's packages, each at the version
analysis/release/requirements.txt pins, PyInstaller among them, and no other packages:

    python -m pip install --no-deps -r analysis/release/requirements.txt
    python -m pip check

PyInstaller packs any installed package that the packed code can import, so another
package in the environment can end up in the pack: PyYAML did, as one more file, in a
trial on 2026-12-14. A new virtual environment holds only what the list pins, as the
workflow's fresh Python does.

The workflow .github/workflows/db-viewer-release.yml does that, and then checks the pack with
smoke_test.py. Everything this writes is under build/db-viewer-release/, which it empties
first. The pack is db-viewer-windows.zip or db-viewer-linux.tar.gz there, with its SHA-256
beside it in <pack>.sha256. Inside it is one folder, db-viewer/: the program, db_viewer.exe
or db_viewer, beside it _internal/, its own Python and the packages, and version.json, which
says what the pack is. The pack has no data/ folder, so an update, which puts a new release's
files in the place of the old one's, keeps the release's own (analysis/viewer_update.py).

A pack is made the same, byte for byte, from the same inputs: the sources, the packages, Python
and PyInstaller, the build of httpfs that DuckDB serves for its version, and on Linux the
system's libraries that PyInstaller packs for Python and Tk. Two things would vary otherwise,
both in the files PyInstaller makes: the order of the files in _internal/base_library.zip,
which follows Python's random hashing, and on Windows the time stamped into the program. So
this script packs with PYTHONHASHSEED and SOURCE_DATE_EPOCH set to 0, which PyInstaller
honors, and starts itself again with them when they are not set, since Python reads
PYTHONHASHSEED only as it starts. Two packs made so on 2026-12-14, from one installation of
the packages, had all 3,307 files the same; without them, two files differed. A runner with a
newer Python 3.12, or on Linux newer system libraries, packs other files, and the workflow
then releases them.

version.json holds the pack's fingerprint: a SHA-256 of every file of the pack's folder, by
its path, except version.json and the packages' install records. An install record is the
file RECORD in a package's .dist-info folder: pip's list of the files it installed, each with
its SHA-256. On Windows pip also writes a small program for each command a package has, such
as numpy's Scripts/f2py.exe, and each of those programs holds the time pip wrote it. So
numpy's record changes with every installation: it was the one file that differed between
the Windows packs of two runs of the workflow on 2026-12-14. The pack has none of those
programs, and the viewer never reads a record. Two packs with the same fingerprint have the
same files, but for the records. The release workflow publishes a pack only when its
fingerprint differs from the latest release's, and the viewer offers an update when the
latest release's differs from its own (analysis/viewer_update.py). version.json also has
the commit, whether the release workflow made the pack on a push to master ("official"),
when it was made, the layout of the store this release reads, and the list of the pack's
files, which an update removes before it puts the next release's in their place. The same
values but the list are beside the pack in <pack>.version.json, with the pack's SHA-256 and
size, for the workflow.

PyInstaller packs in its one-folder mode: its one-file mode unpacks the program into the
system's temporary folder every time it starts. The release leaves out pyarrow, which only
publish uses. It is packed with DuckDB's extension for r2://, httpfs, which DuckDB's package
does not hold. Without it DuckDB would download httpfs into the user's home folder the first
time it reads R2. So this script installs httpfs into a folder of its own with this Python's
DuckDB, the same version that is packed, and the release loads it from there (sc_db.py,
duckdb_connect). runtime_hook.py runs first when the release starts."""
import datetime
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path, PurePosixPath

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / "build" / "db-viewer-release"
WINDOWS = os.name == "nt"
SYSTEM = "windows" if WINDOWS else "linux"
PACK = f"db-viewer-{SYSTEM}.zip" if WINDOWS else f"db-viewer-{SYSTEM}.tar.gz"
FOLDER = "db-viewer"  # the pack's one folder
VERSION = "version.json"  # beside the program: what the pack is
REPRODUCIBLE = {"PYTHONHASHSEED": "0", "SOURCE_DATE_EPOCH": "0"}  # the same pack from the same inputs


def install_httpfs(extensions):
    """httpfs installed into the folder `extensions`, laid out as DuckDB looks for it there:
    v<version>/<platform>/httpfs.duckdb_extension. It is loaded once, so a file that DuckDB
    refuses, such as one with a bad signature, fails here and not in the release."""
    import duckdb
    connection = duckdb.connect(config={"extension_directory": str(extensions)})
    connection.execute("INSTALL httpfs")
    connection.execute("LOAD httpfs")
    platform = connection.execute("PRAGMA platform").fetchone()[0]
    found = extensions / f"v{duckdb.__version__}" / platform / "httpfs.duckdb_extension"
    if not found.is_file():
        raise SystemExit(f"DuckDB {duckdb.__version__} installed httpfs, but not at {found}")
    print(f"httpfs for DuckDB {duckdb.__version__} on {platform}: {found.stat().st_size:,} bytes")


def commit():
    """The commit packed: the workflow's, else the clone's, else unknown."""
    if os.environ.get("GITHUB_SHA"):
        return os.environ["GITHUB_SHA"]
    try:
        return subprocess.run(["git", "-C", str(ROOT), "rev-parse", "HEAD"], capture_output=True, text=True,
                              check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return "unknown"


def official():
    """Whether the release workflow makes this pack on a push to master: the packs it publishes.
    A pack made anywhere else, or by the workflow started by hand, looks for no newer release."""
    return (os.environ.get("GITHUB_ACTIONS") == "true" and os.environ.get("GITHUB_EVENT_NAME") == "push"
            and os.environ.get("GITHUB_REF") == "refs/heads/master")


def install_record(name):
    """Whether a file of the pack, named by its path in the pack's folder, is a package's
    install record, which the fingerprint leaves out (see above)."""
    path = PurePosixPath(name)
    return path.name == "RECORD" and path.parent.name.endswith(".dist-info")


def write_version(made):
    """version.json in the folder PyInstaller made, and what it says."""
    sys.path.insert(0, str(ROOT / "scripts"))
    import sc_db  # its top imports the standard library only
    files = sorted(path.relative_to(made).as_posix() for path in made.rglob("*") if path.is_file())
    digest = hashlib.sha256()
    for name in files:
        if not install_record(name):
            digest.update(f"{name}\t{hashlib.sha256((made / name).read_bytes()).hexdigest()}\n".encode("utf-8"))
    version = {
        "commit": commit(),
        "official": official(),
        "made": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
        "system": SYSTEM,
        "pack": PACK,
        "layout": sc_db.LAYOUT,
        "fingerprint": digest.hexdigest(),
        "files": files + [VERSION],
    }
    (made / VERSION).write_text(json.dumps(version, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"{len(files):,} files; fingerprint {version['fingerprint']}")
    return version


def pack(made):
    """The pack of the folder PyInstaller made, with the folder named FOLDER inside it, and
    its SHA-256 in <pack>.sha256, in the form sha256sum writes and checks. The folder is not
    renamed on the disk: Windows refuses that while its virus scanner is still reading the
    new files. Its SHA-256 and its size in bytes."""
    archive = OUT / PACK
    if WINDOWS:
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED) as packed:
            for path in sorted(made.rglob("*")):
                packed.write(path, f"{FOLDER}/{path.relative_to(made).as_posix()}")
    else:
        with tarfile.open(archive, "w:gz") as packed:
            packed.add(made, arcname=FOLDER)  # with the program's permission to run
    digest = hashlib.sha256(archive.read_bytes()).hexdigest()
    (OUT / f"{PACK}.sha256").write_text(f"{digest}  {PACK}\n", encoding="utf-8", newline="\n")
    size = sum(f.stat().st_size for f in made.rglob("*") if f.is_file())
    print(f"{archive}: {archive.stat().st_size / 1e6:.1f} MB, {size / 1e6:.1f} MB unpacked; SHA-256 {digest}")
    return digest, archive.stat().st_size


def main():
    if sys.version_info < (3, 11):
        raise SystemExit("the release is packed with Python 3.11 or later, as sc_db.py runs in")
    if any(os.environ.get(name) != value for name, value in REPRODUCIBLE.items()):
        # Python reads PYTHONHASHSEED only as it starts, so the packing is done by a Python
        # started with both set.
        sys.exit(subprocess.run([sys.executable, str(Path(__file__).resolve())] + sys.argv[1:],
                                env=dict(os.environ, **REPRODUCIBLE)).returncode)
    import PyInstaller.__main__
    if OUT.exists():
        shutil.rmtree(OUT)
    extensions = OUT / "duckdb_extensions"
    install_httpfs(extensions)
    PyInstaller.__main__.run([
        str(ROOT / "analysis" / "db_viewer.py"),
        "--name", "db_viewer",
        "--onedir",
        "--windowed",  # on Windows a program with no console window; Linux has no such kind
        "--noupx",
        "--noconfirm",
        "--clean",
        "--paths", str(ROOT / "scripts"),  # sc_db.py, which the viewer imports
        "--exclude-module", "pyarrow",
        "--add-data", f"{extensions}{os.pathsep}duckdb_extensions",
        "--runtime-hook", str(HERE / "runtime_hook.py"),
        "--distpath", str(OUT / "dist"),
        "--workpath", str(OUT / "work"),
        "--specpath", str(OUT),
        "--log-level", "WARN",
    ])
    made = OUT / "dist" / "db_viewer"
    version = write_version(made)
    digest, size = pack(made)
    beside = {name: value for name, value in version.items() if name != "files"}
    (OUT / f"{PACK}.version.json").write_text(json.dumps(dict(beside, sha256=digest, bytes=size), indent=1) + "\n",
                                              encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
