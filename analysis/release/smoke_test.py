#!/usr/bin/env python3
"""The check of a pack of the database viewer's release (ROADMAP 4.52). The workflow
.github/workflows/db-viewer-release.yml makes it on each pack before the pack is published.

    python analysis/release/smoke_test.py build/db-viewer-release/<pack>

On Linux it needs a screen for the window, which xvfb-run gives, and xdotool to find the
window: xvfb-run -a python analysis/release/smoke_test.py <pack>.

It unpacks the pack into a new folder and runs the release on a small store in a folder,
tasfw-tests/data/sc_db_store: one run of 199 squish cancels, made by the official build of
1052c63 from the track movie. The check adds the run's source movie to its copy of the
store, from movies/. The release:

1. opens the store, and loads DuckDB's extension for r2:// from its own folder;
2. makes a mirror of three of the squish cancels, in its data folder as New mirror... does,
   and opens the mirror;
3. writes the three rows' movies from the mirror, without the game. Each must be the file
   that bitfs-turn --export-row wrote for its row in a clone, where the game checked it
   (EXPECTED below);
4. refuses to play a push;
5. reads the store on R2 with a key of made-up values. R2 refuses the key, or cannot be
   reached, and either answer shows that the release asked R2 through boto3. This step
   needs the network;
6. opens its window on the mirror, then closes it.

All the while, the temporary folder, the home folder, the user's settings folders and the
folder the release starts in are empty folders of the check's own. At the end they must
still be empty: the release writes nothing outside its own folder (the maintainer,
2026-12-12). Its own folder must be unchanged but for data/, where its settings must be.

The three movies' SHA-256s come from a clone: sc_db.py m64 on the fixture store, which ran
bitfs-turn --export-row, which played each row on the game and wrote its movie only when the
game reached the row's state (2026-12-13)."""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tarfile
import tempfile
import textwrap
import time
import zipfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
FIXTURE = ROOT / "tasfw-tests" / "data" / "sc_db_store"
MOVIE = ROOT / "movies" / "bitfs-pyramid-track-jp.m64"  # the fixture run's source movie
RUN = "20261213-053322-394dc069"  # the fixture's one run
EXPECTED = {  # the SHA-256 of each row's movie, by its ordinal
    0: "fd6ae29bd758e56abf0fa2d265febcae01a099b9a97108dc93582623978a5245",
    100: "d7a55ab02aff1dacaa34a41c67e2032d081972378f1e03490001e74a9e706efc",
    198: "e604477e42a4b8fba6b038966e1c49f1f6e6ace1fe7c05a618a3b425d3d62fe0",
}
WINDOWS = os.name == "nt"
TITLE = "TASFW solutions database"  # every window's title begins so (db_viewer.py)
DIALOGS = ("the store", "the key for R2", "a new mirror")  # the titles of the other windows, after TITLE and ": "
# The environment's folders the release must not write to. Each system reads its own, and
# setting the others does no harm.
USER_FOLDERS = ("TEMP", "TMP", "TMPDIR", "HOME", "USERPROFILE", "APPDATA", "LOCALAPPDATA",
                "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME")
MADE_UP_KEY = {"accountId": "0123456789abcdef0123456789abcdef", "accessKeyId": "made-up-access-key-id",
               "secretAccessKey": "made-up-secret-access-key"}


def sha256(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def fail(message):
    raise SystemExit(f"FAILED: {message}")


def unpack(pack, into):
    """The release's folder, unpacked from its pack."""
    if pack.name.endswith(".zip"):
        with zipfile.ZipFile(pack) as archive:
            archive.extractall(into)
    else:
        with tarfile.open(pack) as archive:
            archive.extractall(into, filter="tar")  # keeps the program's permission to run
    return into / "db-viewer"


def listing(folder):
    """Every file of the release's folder but those under data/, with its size and the time
    it was last written."""
    return {str(path.relative_to(folder)): (path.stat().st_size, path.stat().st_mtime_ns) for path in folder.rglob("*")
            if path.is_file() and path.relative_to(folder).parts[0] != "data"}


def isolated_environment(user):
    """The environment the release runs in: every folder of USER_FOLDERS an empty folder under
    `user`, and no SC_DB_ variable to name a store, a settings file or a key file."""
    environment = {name: value for name, value in os.environ.items() if not name.startswith("SC_DB_")}
    for name in USER_FOLDERS:
        folder = user / name.lower()
        folder.mkdir(parents=True)
        environment[name] = str(folder)
    return environment


class Release:
    def __init__(self, folder, environment, cwd):
        self.program = folder / ("db_viewer.exe" if WINDOWS else "db_viewer")
        self.environment = environment
        self.cwd = cwd

    def sc_db(self, *arguments, fails=False, environment=None):
        """One of sc_db.py's commands, as the release runs them for the viewer: db_viewer sc-db
        <command>. It must succeed, or with fails, fail. Its output, both streams."""
        shown = " ".join(str(a) for a in arguments)
        done = subprocess.run([str(self.program), "sc-db"] + [str(a) for a in arguments], env=environment or self.environment,
                              cwd=self.cwd, stdin=subprocess.DEVNULL, capture_output=True, text=True, encoding="utf-8",
                              errors="replace", timeout=600)
        output = (done.stdout + done.stderr).strip()
        print(f"$ db_viewer sc-db {shown}  (exit {done.returncode})\n{textwrap.indent(output, '    ')}", flush=True)
        if (done.returncode != 0) != fails:
            fail(f"db_viewer sc-db {shown} {'succeeded' if fails else 'failed'}")
        return output

    def open_window(self, store):
        """Starts the viewer on the store, waits for its window and closes it. On Windows the
        window is asked to close, as its close button does, and the viewer must end by itself;
        elsewhere the viewer is ended."""
        process = subprocess.Popen([str(self.program), "--store", str(store)], env=self.environment, cwd=self.cwd,
                                   stdin=subprocess.DEVNULL)
        seen = []
        try:
            deadline = time.monotonic() + 180
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    fail(f"the viewer ended (exit {process.returncode}) before its window opened; its windows: {seen}")
                seen = windows(process.pid)
                found = [(window, title) for window, title in seen
                         if title.startswith(TITLE + ": ") and title[len(TITLE) + 2:] not in DIALOGS]
                if found:
                    print(f"the viewer's window: {found[0][1]}", flush=True)
                    if WINDOWS:
                        close_window(found[0][0])
                        try:
                            code = process.wait(60)
                        except subprocess.TimeoutExpired:
                            fail("the viewer did not end within 60 s of its window being closed")
                        if code != 0:
                            fail(f"the viewer ended with exit {code} when its window was closed")
                    return
                time.sleep(1)
            fail(f"no window of the viewer within 180 s; its windows: {seen}")
        finally:
            if process.poll() is None:
                process.terminate()
                process.wait(30)


def windows(pid):
    """The titles of the windows the viewer shows, as (window, title) pairs. On Windows those
    of its process, with the text of a message box's lines after its title, which says why
    when the viewer could not start. Elsewhere those of the screen, which only the viewer
    uses (xvfb-run -a gives the check a screen of its own)."""
    if not WINDOWS:
        found = subprocess.run(["xdotool", "search", "--name", TITLE], capture_output=True, text=True)
        names = []
        for window in found.stdout.split():
            name = subprocess.run(["xdotool", "getwindowname", window], capture_output=True, text=True).stdout.strip()
            names.append((window, name))
        return names
    import ctypes
    from ctypes import wintypes
    user32 = ctypes.windll.user32
    callback = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)

    def text(window):
        buffer = ctypes.create_unicode_buffer(user32.GetWindowTextLengthW(window) + 1)
        user32.GetWindowTextW(window, buffer, len(buffer))
        return buffer.value

    found = []

    def each(window, _):
        owner = wintypes.DWORD()
        user32.GetWindowThreadProcessId(window, ctypes.byref(owner))
        if owner.value == pid and user32.IsWindowVisible(window):
            lines = []
            user32.EnumChildWindows(window, callback(lambda child, _: lines.append(text(child)) or True), 0)
            title = text(window)
            found.append((window, title + "".join(f" | {line}" for line in lines if line) if title == TITLE else title))
        return True

    user32.EnumWindows(callback(each), 0)
    return found


def close_window(window):
    """Asks a window to close, as its close button does."""
    import ctypes
    ctypes.windll.user32.PostMessageW(window, 0x0010, 0, 0)  # WM_CLOSE


def main():
    if len(sys.argv) != 2:
        raise SystemExit(__doc__.split("\n\n")[1])
    pack = Path(sys.argv[1]).resolve()
    work = Path(tempfile.mkdtemp(prefix="db_viewer_check_"))
    try:
        folder = unpack(pack, work / "release")
        user = work / "user"
        cwd = user / "cwd"  # the folder the release starts in
        cwd.mkdir(parents=True)
        release = Release(folder, isolated_environment(user), cwd)
        before = listing(folder)

        store = work / "store"
        shutil.copytree(FIXTURE, store)
        (store / "movies").mkdir(exist_ok=True)
        shutil.copyfile(MOVIE, store / "movies" / f"{sha256(MOVIE)}.m64")

        # 1. The store, and DuckDB's extension for r2://, loaded from the release's folder: the
        # secret for R2 is one of its kinds.
        output = release.sc_db("sql", "LOAD httpfs; CREATE SECRET made_up (TYPE r2, KEY_ID 'a', SECRET 'b', ACCOUNT_ID 'c'); "
                                      "SELECT 'rows: ' || count(*) AS n FROM squish_cancels", "--store", store)
        if "rows: 199" not in output:
            fail("the store's 199 squish cancels were not counted")

        # 2. A mirror, where New mirror... makes one.
        mirror = folder / "data" / "mirrors" / "check"
        release.sc_db("mirror", mirror, "--store", store, "--where", f"ordinal IN ({', '.join(str(o) for o in EXPECTED)})")
        if "rows: 3" not in release.sc_db("sql", "SELECT 'rows: ' || count(*) AS n FROM squish_cancels", "--store", mirror):
            fail("the mirror does not have the three squish cancels")

        # 3. The movies, without the game.
        movies = user / "movies"  # a folder the reader picks; removed before the user's folders are checked
        for ordinal, expected in EXPECTED.items():
            out = movies / f"{RUN}_{ordinal}.m64"
            movies.mkdir(exist_ok=True)
            release.sc_db("m64", RUN, ordinal, "-o", out, "--store", mirror)
            if sha256(out) != expected:
                fail(f"the movie of row {ordinal} is not the one bitfs-turn --export-row wrote and checked on the game")
        shutil.rmtree(movies)

        # 4. No push.
        if "plays no push" not in release.sc_db("m64", RUN, 0, "-o", work / "push.m64", "--push", 0, "--store", mirror, fails=True):
            fail("the push was not refused for want of the game")

        # 5. R2, with a key of made-up values, in a key file of the check's own.
        keys = work / "made-up-keys.json"
        keys.write_text(json.dumps({"sm64-bitfs-squish-cancels": MADE_UP_KEY}), encoding="utf-8")
        keys.chmod(0o600)  # on Linux a key file that other users can read is refused
        output = release.sc_db("sql", "SELECT 1", "--store", "r2://sm64-bitfs-squish-cancels", fails=True,
                               environment=dict(release.environment, SC_DB_KEY_FILE=str(keys)))
        if any(word in output for word in ("ModuleNotFoundError", "ImportError", "No module named", "UnknownServiceError",
                                           "DataNotFoundError")):
            fail("boto3 or one of its parts is missing from the release")
        # Whatever R2 answers names the request: boto3's errors give its address or its
        # operation, and sc_db.py's refusals the file asked for.
        if not any(word in output for word in ("manifest.json", "GetObject")):
            fail("the release did not ask R2 for the store's manifest")

        # 6. The window.
        release.open_window(mirror)

        written = sorted(str(path.relative_to(user)) for name in [n.lower() for n in USER_FOLDERS] + ["cwd"]
                         for path in (user / name).rglob("*"))
        if written:
            fail("the release wrote outside its own folder:\n  " + "\n  ".join(written))
        after = listing(folder)
        changed = sorted(set(before) ^ set(after) | {name for name in before.keys() & after.keys() if before[name] != after[name]})
        if changed:
            fail("the release changed its own files outside data/:\n  " + "\n  ".join(changed))
        settings = json.loads((folder / "data" / "sc_db.json").read_text(encoding="utf-8"))
        if str(mirror.resolve()) not in settings.get("mirrors", []):
            fail(f"the release's settings in data/ do not list the mirror: {settings}")
        data = sorted(str(path.relative_to(folder / "data")) for path in (folder / "data").iterdir())
        print(f"passed: the release wrote only into its data folder, which holds {', '.join(data)}")
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
