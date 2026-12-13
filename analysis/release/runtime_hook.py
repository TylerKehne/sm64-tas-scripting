"""The first code the database viewer's release runs when it starts (ROADMAP 4.52), packed in
as a PyInstaller run-time hook by build.py.

The release writes nothing outside its own folder (the maintainer, 2026-12-12). This hook
runs before any package is imported, and before PyInstaller's own hooks, so it can send the
temporary folder into the release's data folder first. PyInstaller's hook for matplotlib
makes a folder in the temporary folder at every start, and Python's tempfile module uses it
too. The release's commands, which it runs as programs of their own, get the same folder. On
Linux the hook also sends the cache folder there: fontconfig keeps its cache in it when Tk
and matplotlib look for the system's fonts. db_viewer.py does the rest (release_start)."""
import os
import sys
import tempfile
from pathlib import Path


def _send_writes_into_data():
    data = Path(sys.executable).resolve().parent / "data"
    temporary = data / "tmp"
    try:
        temporary.mkdir(parents=True, exist_ok=True)
    except OSError:
        return  # a folder that cannot be written to: the viewer says so and stops (db_viewer.py, release_start)
    for name in ("TEMP", "TMP", "TMPDIR"):
        os.environ[name] = str(temporary)
    tempfile.tempdir = str(temporary)
    if sys.platform != "win32":
        os.environ["XDG_CACHE_HOME"] = str(data / "cache")


_send_writes_into_data()
del _send_writes_into_data
