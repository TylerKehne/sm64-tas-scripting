"""How the database viewer's release updates itself (ROADMAP 4.52; README.md, "The database
viewer as a download").

A reader of the release should get a newer release with one click, keep everything they
have, and be left with no file of the old release. Unpacking a new pack over the old folder
does not do that: the browser renames the second download and Windows unpacks it into a new
folder, with an empty data folder; a running viewer keeps Windows from replacing its files;
and an unpack removes nothing, so the old release's packages stay beside the new ones, each
DuckDB version's 53 MB extension among them.

So the release does it itself, in four steps:

1. The release reads its own version.json, which build.py writes into every pack (this_version),
   and the latest release's version file, db-viewer-version.json, from GitHub (latest). Each
   holds a fingerprint of the pack's files, and the two differ when the latest release is not
   this one (newer_pack). The store window says which release this is and whether a newer one
   is out, and offers Update.
2. Update downloads the newer pack into data/update/, checks its SHA-256 against the version
   file, unpacks it there (fetch), and starts the new release's program to put it in place
   (start_install). Then the viewer closes.
3. The new program, as db_viewer update-install, waits for the viewer to end, moves the files
   the old release's version.json lists into data/update/old/, copies its own files into the
   release's folder, and starts the viewer there (install). If a step fails, it puts the old
   files back and offers to start the old viewer again.
4. The new viewer removes data/update/ when it starts (clean).

Nothing in data/ is touched but data/update/, so the settings, the key and the mirrors stay
where they were, and the settings' paths to the mirrors stay right. Files in the release's
folder that no pack listed, a reader's own, stay too.

Only a release that the release workflow made on a push to master looks for a newer one by
itself ("official" in its version.json): a pack made anywhere else is a test, which an update
would replace. DB_VIEWER_RELEASES names another place for the releases, for a test, and then
any release looks there. db_viewer update [--check] does what the store window does, from a
command line. A release made before this module, db-viewer-e94f349, has no version.json and no
Update: its reader puts a newer release in its place by hand, once (README.md says how), and
from then on the release updates itself.

This module imports nothing beyond the standard library at its top, and certifi where it
downloads: the release's bundled OpenSSL may not find the system's certificates on Linux, so
every download is checked against certifi's, which the release packs."""
import argparse
import hashlib
import json
import os
import queue
import shutil
import subprocess
import sys
import tarfile
import threading
import time
import urllib.error
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path, PurePosixPath

REPOSITORY = "TylerKehne/sm64-tas-scripting"
LATEST = "db-viewer-version.json"  # every release's version file (.github/workflows/db-viewer-release.yml)
VERSION = "version.json"  # beside the program, in every pack (analysis/release/build.py)
FOLDER = "db-viewer"  # the pack's one folder
SYSTEM = "windows" if os.name == "nt" else "linux"
PROGRAM = "db_viewer.exe" if os.name == "nt" else "db_viewer"
OWNER = "owner"  # in data/update/: the id of the process that works there
TITLE = "TASFW solutions database"  # every window's title begins so (db_viewer.py)


class UpdateError(Exception):
    """Why an update could not be made, in words for the reader."""


def releases():
    """Where the releases are: GitHub's page of the repository's releases, or the place
    DB_VIEWER_RELEASES names, for a test. Read at each call, so a test may set it late."""
    return (os.environ.get("DB_VIEWER_RELEASES") or f"https://github.com/{REPOSITORY}/releases").rstrip("/")


def this_version(folder):
    """What the release in a folder is: its version.json, or None for a folder without one."""
    try:
        found = json.loads((Path(folder) / VERSION).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    return found if isinstance(found, dict) else None


def looks_for_updates(this):
    """Whether a release looks for a newer one by itself: one the release workflow made on a
    push to master, or any when a test names the place of the releases."""
    return this is not None and (bool(this.get("official")) or bool(os.environ.get("DB_VIEWER_RELEASES")))


def describe(this):
    """Which release this is, in words: its commit and the day it was made."""
    if this is None:
        return "This release has no version.json, so it does not know which release it is"
    made = f", of {this['made'][:10]}" if this.get("made") else ""
    local = "" if this.get("official") else ", packed outside the release workflow"
    return f"This release is {str(this.get('commit'))[:7]}{made}{local}"


def read_url(url, timeout):
    """An answer from a web address, checked against certifi's certificates when the release
    has them (see above)."""
    import ssl
    try:
        import certifi
        context = ssl.create_default_context(cafile=certifi.where())
    except ImportError:
        context = ssl.create_default_context()
    request = urllib.request.Request(url, headers={"User-Agent": "tasfw-db-viewer"})
    return urllib.request.urlopen(request, timeout=timeout, context=context)


def failure(url, error):
    """A failed download in words, with the host it was asked of."""
    host = urllib.parse.urlsplit(url).netloc
    if isinstance(error, urllib.error.HTTPError):
        return f"{host} answered {error.code} {error.reason}"
    if isinstance(error, urllib.error.URLError):
        return f"{host} could not be reached ({error.reason})"
    return f"{host}: {error or type(error).__name__}"


def latest(timeout=10):
    """The latest release's version file, or None when the latest release has none: it is older
    than this module. One small download, from a link that always names the latest release.
    UpdateError when it cannot be had."""
    url = f"{releases()}/latest/download/{LATEST}"
    try:
        with read_url(url, timeout) as answer:
            found = json.loads(answer.read().decode("utf-8"))
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return None
        raise UpdateError(failure(url, error)) from None
    except (urllib.error.URLError, OSError, ValueError) as error:
        raise UpdateError(failure(url, error)) from None
    if not isinstance(found, dict) or not isinstance(found.get("packs"), dict) or not found.get("tag"):
        raise UpdateError(f"{url} is not a version file this release reads")
    return found


def newer_pack(this, found):
    """The pack for this system in the latest release, when it is not this release's: its
    fingerprint differs. None when this is the latest release, or the latest has no pack for
    this system."""
    if found is None:
        return None
    pack = found["packs"].get(SYSTEM)
    if not isinstance(pack, dict) or not pack.get("fingerprint"):
        return None
    return pack if pack["fingerprint"] != (this or {}).get("fingerprint") else None


def fetch(folder, found, progress=None, stopped=None):
    """The latest release's pack for this system, downloaded into data/update/, checked by its
    SHA-256 and unpacked there: the folder of the release it holds. progress is told the bytes
    so far and the size, stopped is asked between pieces whether to stop. Leaves nothing on a
    failure but data/update/ itself, which the next start removes."""
    pack = newer_pack(None, found)
    if pack is None:
        raise UpdateError(f"the latest release has no pack for {SYSTEM}")
    name = pack.get("name") or ""
    if not name or PurePosixPath(name).name != name or "\\" in name:
        raise UpdateError(f"the latest release's version file names a pack that is no file name: {name!r}")
    update = Path(folder) / "data" / "update"
    clear(update)
    update.mkdir(parents=True)
    (update / OWNER).write_text(str(os.getpid()), encoding="utf-8")
    archive = update / name
    url = f"{releases()}/download/{found['tag']}/{name}"
    digest = hashlib.sha256()
    try:
        with read_url(url, 60) as answer, open(archive, "wb") as out:
            total = int(answer.headers.get("Content-Length") or pack.get("bytes") or 0)
            done = 0
            while True:
                piece = answer.read(1 << 20)
                if not piece:
                    break
                if stopped is not None and stopped():
                    raise UpdateError("the update was stopped")
                out.write(piece)
                digest.update(piece)
                done += len(piece)
                if progress is not None:
                    progress(done, total)
        if digest.hexdigest() != pack.get("sha256"):
            raise UpdateError(f"the pack downloaded from {url} has the SHA-256 {digest.hexdigest()}, where the release's version file "
                              f"says {pack.get('sha256')}: it is not the pack the release workflow made")
        if progress is not None:
            progress(None, None)  # unpacking
        unpacked = update / "new"
        if name.endswith(".zip"):
            with zipfile.ZipFile(archive) as packed:
                packed.extractall(unpacked)
        else:
            with tarfile.open(archive) as packed:
                packed.extractall(unpacked, filter="data")  # keeps the program's permission to run
        archive.unlink()
        staged = unpacked / FOLDER
        version = this_version(staged)
        if version is None or version.get("fingerprint") != pack["fingerprint"]:
            raise UpdateError("the pack's version.json is not the one the release's version file names")
        return staged
    except (urllib.error.URLError, OSError, tarfile.TarError, zipfile.BadZipFile) as error:
        clear(update)
        raise UpdateError(failure(url, error)) from None
    except UpdateError:
        clear(update)
        raise


def start_install(folder, staged, commit):
    """Starts the new release's program, which waits for this process to end and then puts the
    new release in the place of the one in `folder` (install_main). commit is the old release's,
    which the new viewer names when it starts."""
    detached(Path(staged) / PROGRAM, ["update-install", str(Path(folder)), str(os.getpid()), str(commit or "unknown")])


def install_main(argv):
    """db_viewer update-install <folder> <process> <commit>: what the new release's program does,
    started by start_install from data/update/new/db-viewer/. A small window says what it does
    meanwhile; without a screen it does it all the same."""
    folder, process, commit = Path(argv[0]), int(argv[1]), argv[2]
    staged = Path(sys.executable).resolve().parent
    said = queue.Queue()
    ended = []

    def work():
        try:
            install(folder, staged, process, said.put)
            ended.append(None)
        except UpdateError as error:
            ended.append(str(error))
        except Exception as error:  # anything else, said rather than lost in a window with no console
            ended.append(f"{type(error).__name__}: {error}")

    try:
        import tkinter as tk
        root = tk.Tk()
    except Exception:
        work()
        if ended[0] is None:
            detached(folder / PROGRAM, ["--updated-from", commit])
        return
    root.title(f"{TITLE}: updating")
    text = tk.Label(root, text="Updating the database viewer...", justify=tk.LEFT, anchor="w", wraplength=520, padx=16, pady=14)
    text.pack(fill=tk.X)
    button = tk.Button(root, text="Start the viewer", command=lambda: (detached(folder / PROGRAM, []), root.destroy()))
    root.protocol("WM_DELETE_WINDOW", lambda: None)  # it ends by itself, or by its button once it has failed
    root.update_idletasks()
    root.geometry(f"+{max((root.winfo_screenwidth() - 560) // 2, 0)}+{max(root.winfo_screenheight() // 3, 0)}")
    threading.Thread(target=work, daemon=True).start()

    def poll():
        while not said.empty():
            text.config(text=said.get())
        if not ended:
            root.after(100, poll)
        elif ended[0] is None:
            detached(folder / PROGRAM, ["--updated-from", commit])
            root.destroy()
        else:
            text.config(text=f"The update could not be put in place: {ended[0]}", fg="firebrick")
            button.pack(pady=(0, 12))
            root.protocol("WM_DELETE_WINDOW", root.destroy)

    root.after(100, poll)
    root.mainloop()


def install(folder, staged, process, show=print, tries=20):
    """Puts the release in `staged` in the place of the one in `folder`, once the process
    `process`, the old viewer, has ended. The old release's files, as its version.json lists
    them, are moved into data/update/old/ first, its program first, so that nothing starts the
    old program while its files go. Then the new release's files are copied in, its program and
    version.json last, and the old files are deleted. On a failure, the files copied are deleted
    and the old ones moved back: UpdateError says why. A file Windows holds a moment longer, as
    its virus scanner does with a new file, is tried again, `tries` times a quarter second apart."""
    folder, staged = Path(folder), Path(staged)
    update = folder / "data" / "update"
    update.mkdir(parents=True, exist_ok=True)
    (update / OWNER).write_text(str(os.getpid()), encoding="utf-8")
    show("Waiting for the viewer to close...")
    if not wait_for_end(process, 120):
        raise UpdateError("the viewer did not close within two minutes, so the new release was not put in place. This release is as "
                          "it was")
    new = this_version(staged)
    if new is None:
        raise UpdateError(f"{staged} has no version.json. This release is as it was")
    old_files = sorted(program_files((this_version(folder) or {}).get("files", [])), key=lambda name: (name != PROGRAM, name))
    new_files = sorted(program_files(new.get("files", [])), key=lambda name: (name in (PROGRAM, VERSION), name == VERSION, name))
    aside = update / "old"
    moved, copied = [], []
    try:
        show(f"Moving the old release's {len(old_files):,} files aside...")
        for name in old_files:
            source = folder / name
            if not (source.exists() or source.is_symlink()):
                continue
            target = aside / name
            target.parent.mkdir(parents=True, exist_ok=True)
            patiently(lambda: os.replace(source, target), tries)
            moved.append(name)
        show(f"Putting the new release's {len(new_files):,} files in place...")
        for name in new_files:
            target = folder / name
            target.parent.mkdir(parents=True, exist_ok=True)
            patiently(lambda: shutil.copy2(staged / name, target, follow_symlinks=False), tries)
            copied.append(name)
    except OSError as error:
        show("The update failed: putting the old release back...")
        for name in reversed(copied):
            try:
                (folder / name).unlink()
            except OSError:
                pass
        lost = []
        for name in reversed(moved):
            try:
                os.replace(aside / name, folder / name)
            except OSError:
                lost.append(name)
        remove_empty_folders(folder, copied)
        where = getattr(error, "filename", None)
        why = f"{error.strerror or error} ({where})" if where else str(error)
        if lost:
            raise UpdateError(f"{why}. {len(lost):,} of the old release's files could not be put back and are in {aside}: unpack the "
                              "newest pack into the release's folder, and the data folder stays as it is") from None
        if isinstance(error, PermissionError):
            why += (". Another window of the viewer started from this folder may still be open: close it, start the viewer and "
                    "click Update again")
        raise UpdateError(f"{why}. This release is as it was") from None
    remove_empty_folders(folder, moved)
    show("Removing the old release's files...")
    shutil.rmtree(aside, ignore_errors=True)
    try:
        (update / OWNER).unlink()
    except OSError:
        pass


def program_files(names):
    """The names of a version.json's list that are a release's own files: relative, inside the
    release's folder, and not in data/, which no update touches."""
    found = []
    for name in names:
        path = PurePosixPath(str(name))
        if not path.parts or path.is_absolute() or ".." in path.parts or path.parts[0] == "data" or "\\" in str(name) or ":" in str(name):
            continue
        found.append(str(path))
    return found


def patiently(action, tries):
    """The action, tried again a quarter second later while Windows holds the file."""
    for attempt in range(tries):
        try:
            return action()
        except PermissionError:
            if attempt == tries - 1:
                raise
            time.sleep(0.25)


def remove_empty_folders(folder, names):
    """The folders the named files were in, deepest first, where they are left empty."""
    folders = {parent for name in names for parent in (folder / name).parents if parent != folder and folder in parent.parents}
    for path in sorted(folders, key=lambda path: len(path.parts), reverse=True):
        try:
            path.rmdir()
        except OSError:
            pass


def clean(folder, wait=5.0):
    """Removes data/update/, which an update leaves, when no process still works in it: the
    one that downloads a pack there, or the new release's program while it puts the release in
    place. Right after an update that program may take a moment to end, so the removal is tried
    for `wait` seconds; what is left then, the next start removes."""
    update = Path(folder) / "data" / "update"
    if not update.exists():
        return
    try:
        owner = int((update / OWNER).read_text(encoding="utf-8"))
    except (OSError, ValueError):
        owner = None
    if owner is not None and running(owner):
        return
    deadline = time.monotonic() + wait
    while True:
        try:
            clear(update)
            return
        except UpdateError:
            if time.monotonic() > deadline:
                return
            time.sleep(0.25)


def clear(update):
    """Removes a folder that an update made, or says why it cannot."""
    if not update.exists():
        return
    try:
        shutil.rmtree(update)
    except OSError as error:
        raise UpdateError(f"the files of an earlier update, in {update}, cannot be removed ({error})") from None


def detached(program, arguments):
    """Starts a program that goes on after this process ends, with no input or output of its
    own: a test that reads this process's output would otherwise wait for it too."""
    flags = ({"creationflags": subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP} if os.name == "nt"
             else {"start_new_session": True})
    subprocess.Popen([str(program)] + [str(a) for a in arguments], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                     stderr=subprocess.DEVNULL, close_fds=True, **flags)


def running(process):
    """Whether a process is still running."""
    if os.name == "nt":
        import ctypes
        kernel32 = ctypes.windll.kernel32
        handle = kernel32.OpenProcess(0x1000, False, process)  # PROCESS_QUERY_LIMITED_INFORMATION
        if not handle:
            return False
        try:
            code = ctypes.c_ulong()
            return bool(kernel32.GetExitCodeProcess(handle, ctypes.byref(code))) and code.value == 259  # STILL_ACTIVE
        finally:
            kernel32.CloseHandle(handle)
    try:
        os.kill(process, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    try:  # a process that has ended and is not yet waited for keeps its id: a zombie
        return Path(f"/proc/{process}/stat").read_text().rsplit(")", 1)[1].split()[0] != "Z"
    except (OSError, IndexError):
        return True


def wait_for_end(process, seconds):
    """Whether the process ended within so many seconds."""
    deadline = time.monotonic() + seconds
    while running(process):
        if time.monotonic() > deadline:
            return False
        time.sleep(0.1)
    return True


def command_line(folder, argv):
    """db_viewer update [--check]: what the store window does, from a command line. It says which
    release this is and whether a newer one is out, and without --check downloads it and starts
    its program, which puts it in place once this process has ended and starts the viewer."""
    parser = argparse.ArgumentParser(prog="db_viewer update", description="Updates this release of the database viewer to the "
                                     "latest, as Update in its store window does (README.md, \"The database viewer as a download\").")
    parser.add_argument("--check", action="store_true", help="only say whether a newer release is out")
    args = parser.parse_args(argv)
    this = this_version(folder)
    print(f"{describe(this)}.")
    try:
        found = latest()
    except UpdateError as error:
        raise SystemExit(f"could not look for a newer release: {error}")
    if found is None:
        print(f"The latest release, at {releases()}/latest, has no version file: it is older than any release that has one.")
        return
    pack = newer_pack(this, found)
    if pack is None:
        print(f"This is the latest release, {str(found.get('commit'))[:7]}.")
        return
    print(f"A newer release is out: {str(found.get('commit'))[:7]}, of {str(found.get('made'))[:10]}, {pack.get('bytes', 0) / 1e6:.0f} MB.")
    if args.check:
        return
    shown = [-1]

    def progress(done, total):
        if done is None:
            print("Unpacking it...")
        elif total and done * 10 // total > shown[0]:
            shown[0] = done * 10 // total
            print(f"Downloaded {done / 1e6:.0f} of {total / 1e6:.0f} MB")

    try:
        staged = fetch(folder, found, progress)
    except UpdateError as error:
        raise SystemExit(f"the update stopped: {error}")
    start_install(folder, staged, (this or {}).get("commit"))
    print("The new release's program puts it in place once this one has ended, and starts the viewer.")
