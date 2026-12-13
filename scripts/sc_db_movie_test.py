#!/usr/bin/env python3
"""A row's movie written by sc_db.py with no game, against bitfs-turn's (ROADMAP 4.52).

    python scripts/sc_db_movie_test.py [--exe <bitfs-turn>] [--config <bitfs-turn config>]

The database viewer's release is to have neither bitfs-turn nor the game, so it writes a
row's movie itself, with sc_db.py's write_movie, and no game checks it. This test makes the movie of each row in
tasfw-tests/data/sc_db_rows.json both ways: by bitfs-turn --export-row, as `sc_db.py m64`
runs it in a clone, which plays the row's inputs on the game and writes the movie only when
the game ends in the row's state; and by write_movie. The two have to be the same file, byte
for byte. It needs bitfs-turn and the game's DLL, so CI runs it in its job that has the game.
It needs none of sc_db.py's packages.

--exe defaults to build/Release/out's bitfs-turn, and --config to the config beside it, which
says where the game's DLLs are. Exits 0 when every movie is the same both ways.
"""
import argparse
import hashlib
import json
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ROWS = ROOT / "tasfw-tests" / "data" / "sc_db_rows.json"
sys.path.insert(0, str(ROOT / "scripts"))
import sc_db  # noqa: E402  (its top imports the standard library only)


def first_difference(made, written):
    """Where two movies first differ, in words."""
    for offset, (a, b) in enumerate(zip(made, written)):
        if a != b:
            where = f"in the header, byte 0x{offset:X}" if offset < 0x400 else f"in frame {(offset - 0x400) // 4}, byte 0x{offset:X}"
            return f"{where}: bitfs-turn's has 0x{a:02X}, write_movie's 0x{b:02X}"
    return f"bitfs-turn's is {len(made):,} bytes, write_movie's {len(written):,}"


def main():
    parser = argparse.ArgumentParser(description="A row's movie written by sc_db.py with no game, against bitfs-turn --export-row's (ROADMAP 4.52).")
    parser.add_argument("--exe", help="bitfs-turn (default: build/Release/out's)")
    parser.add_argument("--config", help="its config, for where the game's DLLs are (default: the one beside it)")
    args = parser.parse_args()
    exe = Path(args.exe).resolve() if args.exe else sc_db.default_exe()
    config = Path(args.config).resolve() if args.config else None
    if not exe.exists():
        raise SystemExit(f"no bitfs-turn at {exe}: build it (scripts/build.ps1 -Config Release), or name one with --exe")

    rows = json.loads(ROWS.read_text(encoding="utf-8"))
    movie = ROOT / rows["movie"]
    source = movie.read_bytes()
    if hashlib.sha256(source).hexdigest() != rows["movieSha256"]:
        raise SystemExit(f"{movie} is not the movie the rows were played from (SHA-256 {rows['movieSha256'][:12]}...)")

    folder = Path(tempfile.mkdtemp(prefix="sc_db_movie_test_"))
    failed = 0
    try:
        for row in rows["rows"]:
            name = f"{row['run']}_{row['ordinal']}"
            inputs = bytes.fromhex(row["inputs"])
            start = row["startFrame"]
            frames = [[start + k, buttons, x, y] for k, (buttons, x, y) in enumerate(sc_db.FRAME.iter_unpack(inputs))]
            made, written = folder / f"{name}.export-row.m64", folder / f"{name}.write_movie.m64"
            run = {"stage": row["stage"], "stageType": row["stageType"], "startFrame": start}
            sc_db.export_row(exe, config, movie, run, {**row, **row["state"]}, frames, made)  # refuses a row the game does not end in
            sc_db.write_movie(source, start, inputs, written)
            a, b = made.read_bytes(), written.read_bytes()
            if a == b:
                print(f"{name}: the same, {len(a):,} bytes ({len(a) // 4 - 0x100:,} frames)")
            else:
                failed += 1
                print(f"{name}: DIFFERENT, {first_difference(a, b)}")
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    if failed:
        raise SystemExit(f"{failed} of {len(rows['rows'])} movies differ between bitfs-turn --export-row and write_movie")
    print(f"all {len(rows['rows'])} movies are the same both ways")


if __name__ == "__main__":
    main()
