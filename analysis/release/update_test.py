#!/usr/bin/env python3
"""The check of the database viewer's update (analysis/viewer_update.py; ROADMAP 4.52), on
small folders made here, without a pack and without the network:

    python analysis/release/update_test.py

It serves made-up releases from a web server of its own on this machine, as GitHub serves
the real ones, and checks:

1. the look for a newer release: a version file, a release without one, and a newer pack
   found by its fingerprint;
2. a download: checked by its SHA-256 and unpacked, from a zip and from a tar.gz; a download
   whose SHA-256 is wrong is refused, and leaves nothing behind;
3. the swap: the old release's files gone, the new one's in place, empty folders removed, a
   reader's own file and the data folder untouched, data/update/ cleaned;
4. a swap that fails on a file the system holds: every old file back, no new file left;
5. names in a version file that point outside the release's folder, or into data/, are never
   touched.

PR CI runs it on Windows and on Linux (.github/workflows/build.yml). The check of a real pack,
smoke_test.py, updates an unpacked release the same way, with the release's own program."""
import functools
import hashlib
import http.server
import io
import json
import os
import subprocess
import sys
import tarfile
import tempfile
import threading
import zipfile
from contextlib import redirect_stdout
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
import viewer_update as vu  # noqa: E402

TAG = "db-viewer-made-up"


def fail(message):
    raise SystemExit(f"FAILED: {message}")


def release_files(folder, files, fingerprint, commit):
    """A release's folder: its files, each holding its own name and the commit, and its
    version.json, which lists them."""
    for name in files:
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(f"{name} of {commit}\n", encoding="utf-8")
    version = {"commit": commit, "official": True, "made": "2026-12-14T00:00:00Z", "system": vu.SYSTEM, "layout": 2,
               "fingerprint": fingerprint, "files": sorted(files) + [vu.VERSION]}
    (folder / vu.VERSION).write_text(json.dumps(version), encoding="utf-8")
    return version


def archive(folder, path):
    """A pack of the folder, with its one folder db-viewer/ inside, as a zip or a tar.gz by the
    path's name; its SHA-256."""
    if path.name.endswith(".zip"):
        with zipfile.ZipFile(path, "w") as packed:
            for file in sorted(folder.rglob("*")):
                packed.write(file, f"{vu.FOLDER}/{file.relative_to(folder).as_posix()}")
    else:
        with tarfile.open(path, "w:gz") as packed:
            packed.add(folder, arcname=vu.FOLDER)
    return hashlib.sha256(path.read_bytes()).hexdigest()


def serve(root):
    """A web server for the folder `root`, on this machine, on a thread; its address."""
    handler = functools.partial(Quiet, directory=str(root))
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return server, f"http://127.0.0.1:{server.server_port}"


class Quiet(http.server.SimpleHTTPRequestHandler):
    def log_message(self, *arguments):
        pass


def publish(web, version, pack_path, sha256):
    """The made-up latest release: its version file and its pack, where GitHub's links put them."""
    download = web / "releases" / "download" / TAG
    download.mkdir(parents=True, exist_ok=True)
    (download / pack_path.name).write_bytes(pack_path.read_bytes())
    latest = web / "releases" / "latest" / "download"
    latest.mkdir(parents=True, exist_ok=True)
    found = {"commit": version["commit"], "tag": TAG, "made": version["made"],
             "packs": {vu.SYSTEM: {"name": pack_path.name, "sha256": sha256, "bytes": pack_path.stat().st_size,
                                   "fingerprint": version["fingerprint"], "layout": 2}}}
    (latest / vu.LATEST).write_text(json.dumps(found), encoding="utf-8")
    return found


def ended_process():
    """The id of a process that has ended."""
    finished = subprocess.Popen([sys.executable, "-c", "pass"])
    finished.wait()
    return finished.pid


def files_of(folder):
    return sorted(path.relative_to(folder).as_posix() for path in folder.rglob("*") if path.is_file())


def main():
    work = Path(tempfile.mkdtemp(prefix="db_viewer_update_test_"))
    web = work / "web"
    server, address = serve(web)
    os.environ["DB_VIEWER_RELEASES"] = f"{address}/releases"
    try:
        old_files = [vu.PROGRAM, "_internal/old_only/package.py", "_internal/shared.dll", "_internal/duckdb_extensions/v1/httpfs"]
        new_files = [vu.PROGRAM, "_internal/new_only/package.py", "_internal/shared.dll", "_internal/duckdb_extensions/v2/httpfs"]
        folder = work / "release" / vu.FOLDER
        old = release_files(folder, old_files, "f-old", "1111111")
        (folder / "data" / "mirrors" / "one").mkdir(parents=True)
        (folder / "data" / "mirrors" / "one" / "manifest.json").write_text("{}", encoding="utf-8")
        (folder / "data" / "sc_db_keys.json").write_text('{"made-up": 1}', encoding="utf-8")
        (folder / "notes of the reader.txt").write_text("mine", encoding="utf-8")
        new_folder = work / "new" / vu.FOLDER
        new = release_files(new_folder, new_files, "f-new", "2222222")

        # 1. The look for a newer release.
        if vu.latest() is not None:
            fail("a latest release with no version file was not taken for one older than the update")
        pack_name = "db-viewer-made-up.zip" if vu.SYSTEM == "windows" else "db-viewer-made-up.tar.gz"
        pack = work / pack_name
        found = publish(web, new, pack, archive(new_folder, pack))
        if vu.latest() != found:
            fail("the latest release's version file was not read")
        if vu.newer_pack(old, found) is None or vu.newer_pack(new, found) is not None:
            fail("a newer release is not told from this one by the fingerprint")
        if not vu.looks_for_updates(dict(old, official=False)):  # DB_VIEWER_RELEASES is set
            fail("a test's release does not look for a newer one")
        output = io.StringIO()
        with redirect_stdout(output):
            vu.command_line(folder, ["--check"])
        if "A newer release is out: 2222222" not in output.getvalue():
            fail(f"db_viewer update --check did not find the newer release: {output.getvalue()}")

        # 2. Downloads: a wrong SHA-256 is refused, and leaves nothing; both kinds of pack unpack.
        wrong = dict(found, packs={vu.SYSTEM: dict(found["packs"][vu.SYSTEM], sha256="0" * 64)})
        try:
            vu.fetch(folder, wrong)
            fail("a pack whose SHA-256 is wrong was taken")
        except vu.UpdateError as error:
            if "SHA-256" not in str(error):
                fail(f"a wrong SHA-256 was refused for another reason: {error}")
        if (folder / "data" / "update").exists():
            fail("a refused download left data/update/ behind")
        other = work / ("db-viewer-made-up.tar.gz" if pack_name.endswith(".zip") else "db-viewer-made-up.zip")
        staged = vu.fetch(folder, publish(web, new, other, archive(new_folder, other)))
        if files_of(staged) != files_of(new_folder):
            fail(f"the {other.name} pack did not unpack as packed: {files_of(staged)}")
        seen = []
        staged = vu.fetch(folder, publish(web, new, pack, archive(new_folder, pack)), lambda done, total: seen.append((done, total)))
        if files_of(staged) != files_of(new_folder) or (None, None) not in seen or not any(done for done, _ in seen):
            fail("the pack did not unpack as packed, or its download's progress was not told")

        # 4. A swap that fails on a file the system holds: everything back as it was.
        before = {name: (folder / name).read_bytes() for name in files_of(folder)}
        held = folder / "_internal" / "shared.dll"
        if os.name == "nt":
            holding = open(held, "rb")  # Windows moves no file that is open without leave to delete it
        else:
            if os.geteuid() == 0:
                holding = None
                print("skipped the failing swap: root moves any file")
            else:
                holding = held.parent
                holding.chmod(0o555)  # nothing leaves a folder that cannot be written to
        if holding is not None:
            try:
                vu.install(folder, staged, ended_process(), show=lambda text: None, tries=2)
                fail("a swap that could not move a held file went through")
            except vu.UpdateError as error:
                if "as it was" not in str(error):
                    fail(f"the failed swap did not say that the release is as it was: {error}")
            finally:
                if os.name == "nt":
                    holding.close()
                else:
                    holding.chmod(0o755)
            after = {name: (folder / name).read_bytes() for name in files_of(folder) if not name.startswith("data/update/")}
            if after != {name: data for name, data in before.items() if not name.startswith("data/update/")}:
                fail(f"the failed swap did not put every old file back: {sorted(set(before) ^ set(after))}")

        # 3. The swap.
        said = []
        vu.install(folder, staged, ended_process(), show=said.append)
        if vu.this_version(folder) != new:
            fail("the new release's version.json is not in place")
        for name in new_files:
            if (folder / name).read_text(encoding="utf-8") != f"{name} of 2222222\n":
                fail(f"{name} is not the new release's")
        for name in ("_internal/old_only", "_internal/duckdb_extensions/v1"):
            if (folder / name).exists():
                fail(f"{name}, the old release's alone, is still there")
        if (folder / "notes of the reader.txt").read_text(encoding="utf-8") != "mine":
            fail("the reader's own file was touched")
        if (folder / "data" / "sc_db_keys.json").read_text(encoding="utf-8") != '{"made-up": 1}' or \
                not (folder / "data" / "mirrors" / "one" / "manifest.json").exists():
            fail("the data folder was touched")
        if (folder / "data" / "update" / "old").exists():
            fail("the old release's files were not removed")
        vu.clean(folder)
        if (folder / "data" / "update").exists():
            fail("clean left data/update/")
        if not said or not said[0].startswith("Waiting"):
            fail(f"the swap did not say what it did: {said}")

        # clean leaves the folder of a process still working in it.
        update = folder / "data" / "update"
        update.mkdir()
        (update / vu.OWNER).write_text(str(os.getpid()), encoding="utf-8")
        vu.clean(folder)
        if not update.exists():
            fail("clean removed data/update/ while its owner runs")
        (update / vu.OWNER).write_text(str(ended_process()), encoding="utf-8")
        vu.clean(folder)
        if update.exists():
            fail("clean left data/update/ of a process that has ended")

        # 5. Names that point outside the release's folder, or into data/.
        listed = ["../outside.txt", "/etc/passwd", "C:/Windows/notepad.exe", "data/sc_db.json", "data", "a\\..\\..\\b",
                  "_internal/fine.py", "db_viewer"]
        if vu.program_files(listed) != ["_internal/fine.py", "db_viewer"]:
            fail(f"names outside the release's own files were taken: {vu.program_files(listed)}")
        print("passed: the look, the download and its check, the swap, a failed swap put back, and the names kept inside")
    finally:
        server.shutdown()
        os.environ.pop("DB_VIEWER_RELEASES", None)
        import shutil
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
