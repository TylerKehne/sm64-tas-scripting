#!/usr/bin/env python3
"""Packs the database viewer's release (ROADMAP 4.52) for the system it runs on: Windows or
Linux.

    python analysis/release/build.py

It runs in a Python of 3.11 or later with sc_db.py's packages and PyInstaller:

    python -m pip install -r scripts/sc_db_requirements.txt pyinstaller==6.22.3

The workflow .github/workflows/db-viewer-release.yml does that, and then checks the pack with
smoke_test.py. Everything this writes is under build/db-viewer-release/, which it empties
first. The pack is db-viewer-windows.zip or db-viewer-linux.tar.gz there, with its SHA-256
beside it in <pack>.sha256. Inside it is one folder, db-viewer/: the program, db_viewer.exe
or db_viewer, and beside it _internal/, its own Python and the packages. The pack has no
data/ folder, so a new release unzipped over an old one keeps the old one's.

PyInstaller packs in its one-folder mode: its one-file mode unpacks the program into the
system's temporary folder every time it starts. The release leaves out pyarrow, which only
publish uses. It is packed with DuckDB's extension for r2://, httpfs, which DuckDB's package
does not hold. Without it DuckDB would download httpfs into the user's home folder the first
time it reads R2. So this script installs httpfs into a folder of its own with this Python's
DuckDB, the same version that is packed, and the release loads it from there (sc_db.py,
duckdb_connect). runtime_hook.py runs first when the release starts."""
import hashlib
import os
import shutil
import sys
import tarfile
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
OUT = ROOT / "build" / "db-viewer-release"
WINDOWS = os.name == "nt"
PACK = "db-viewer-windows.zip" if WINDOWS else "db-viewer-linux.tar.gz"
FOLDER = "db-viewer"  # the pack's one folder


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


def pack(made):
    """The pack of the folder PyInstaller made, with the folder named FOLDER inside it, and
    its SHA-256 in <pack>.sha256, in the form sha256sum writes and checks. The folder is not
    renamed on the disk: Windows refuses that while its virus scanner is still reading the
    new files."""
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


def main():
    if sys.version_info < (3, 11):
        raise SystemExit("the release is packed with Python 3.11 or later, as sc_db.py runs in")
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
    pack(OUT / "dist" / "db_viewer")


if __name__ == "__main__":
    main()
