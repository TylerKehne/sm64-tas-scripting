#!/usr/bin/env python3
"""The solutions database's pyramid macros against the game's own pyramid, value for value
(docs/solutions-database.md, "The pyramid on a frame").

    python scripts/sc_db_pyramid_test.py [--dllcheck <dllcheck>] [--dll <libsm64 DLL>]

sc_db.py's macros work out a pyramid's normal on a frame near a squish cancel, the height of
its top at a point, and the height and the normal's y of its ceiling there (pyramid_macros),
and are meant to be the game's to the bit. This test compares them with the game through
dllcheck --pyramid (the PyramidTrace script), which prints both pyramids and Mario's floor and
ceiling frame by frame:

- On every frame traced, each pyramid's top and sides: pyramid_floor_triangles(slot, the
  game's normal) has to be the game's two triangles of the top, corner for corner and bit for
  bit, and the game has to test them for a floor in that order; pyramid_ceil_triangles(slot,
  the game's normal) has to be its four sides, in the order the game tests them for a
  ceiling.
- On every frame on which Mario's floor is a pyramid's top: pyramid_floor_height(slot, the
  game's normal, his x, his z) has to be his floor height, bit for bit.
- On every frame on which Mario's ceiling is a pyramid's side: pyramid_ceil_height(slot, the
  game's normal, x, z) has to be his ceiling height, and pyramid_ceil_normal_y the y of that
  side's normal, bit for bit, at the place where the game looked for it. The game looks for
  his ceiling once a frame, before his action moves him (update_mario_geometry_inputs), and
  keeps it for the rest of the frame. So the place is where he was at the end of the frame
  before. A frame that starts with him on a platform is left out, since the platform moves
  him before the game looks, and so is a trace's first frame. Some frame has to have such a
  ceiling: a squish cancel's Mario is under a side once he is squished.
- Each squish cancel of the test store (tasfw-tests/data/sc_db_store: one run of 199, with
  its inputs), played from its movie, which sc_db.py's write_movie makes. A frame's values are
  the ones at its start, as dllcheck --pyramid prints them. The game's normal at the start of
  the row's squishFrame has to be the row's pyraNorm, and at the start of the next frame its
  probeNorm. Mario's platform has to be the pyramid on the frame before the departure and not
  on the departure's own. pyramid_normal(..., frameOffset) has to be the game's normal at the
  start of frame squishFrame + frameOffset, for every frame from the departure to 40 frames
  after the squish, as long as the pyramid is not Mario's platform on any frame between that
  frame and the squish, which the macro assumes; it has to be NULL on the frames before the
  departure. The movie has no bully, so nothing pushes Mario and the squish is not cancelled
  in it. After the squish its Mario is often back on the pyramid, and the test leaves those
  frames out. In a squish cancel the bully's push slides Mario off the platform (the
  maintainer, 2026-12-13), and the macros take no account of him on any frame.

The frames traced: each squish cancel's, from 20 frames before its departure to 41 after its
squish; the last 600 of the pyramid movie, which oscillates on pyramid 84; and the last 600 of
two of the maintainer's example movies, one on each pyramid.

It needs dllcheck and the game's DLL, so CI runs it in its Windows job that has the game, with
sc_db.py's packages installed; elsewhere it runs in sc_db.py's environment, which it makes as
sc_db.py does. --dllcheck defaults to build/Release/out's, and --dll to res/sm64_jp_0.dll.
Exits 0 when every check passes.
"""
import argparse
import hashlib
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STORE = ROOT / "tasfw-tests" / "data" / "sc_db_store"
MOVIES = [  # (movie, the pyramid it is on): their last TRACED frames are traced
    ("movies/bitfs-pyramid-jp.m64", 84),
    ("movies/pyramid_-1945_southwest_-p35726_p87575_-p20781.m64", 84),
    ("movies/pyramid_-2866_northeast.m64", 83),
]
TRACED = 600
BEFORE, AFTER = 20, 41  # a squish cancel's frames traced before its departure and after its squish
SLOTS = (83, 84)
sys.path.insert(0, str(ROOT / "scripts"))
import sc_db  # noqa: E402  (its top imports the standard library only)


HEADING = "Pyramids and Mario's floor and ceiling"  # the line of dllcheck's that the samples follow


def trace(dllcheck, dll, movie, last, frames):
    """dllcheck --pyramid's samples, the frames ending at last: one dict per frame."""
    found = subprocess.run([str(dllcheck), str(dll), str(movie), str(last), "--pyramid", str(frames)], capture_output=True, text=True)
    if found.returncode != 0 or HEADING not in found.stdout:
        raise SystemExit(f"dllcheck failed on {movie} at frame {last} (exit {found.returncode}):\n{found.stdout[-2000:]}{found.stderr[-2000:]}")
    import numpy as np

    def triangle(text):
        values = text.split(",")
        return tuple(int(v) for v in values[:9]), tuple(np.float32(v) for v in values[9:])

    def order(text):
        return [int(v) for v in text.split(",") if v]

    samples = []
    for line in found.stdout.split(HEADING, 1)[1].splitlines()[1:]:
        line = line.strip()
        if not line.startswith("frame="):
            break
        fields = dict(token.split("=", 1) for token in line.split())
        floor_slot, floor_triangle = (int(v) for v in fields["floor"].split(":"))
        ceil_slot, ceil_side = (int(v) for v in fields["ceil"].split(":"))
        sample = {"frame": int(fields["frame"]), "mario": [np.float32(v) for v in fields["marioPos"].split(",")],
                  "platform": int(fields["platform"]), "floor": (floor_slot, floor_triangle),
                  "floorHeight": np.float32(fields["floorHeight"]), "ceil": (ceil_slot, ceil_side),
                  "ceilHeight": np.float32(fields["ceilHeight"]), "pyramids": {}}
        for slot in SLOTS:
            key = f"p{slot}."
            sample["pyramids"][slot] = {"normal": tuple(np.float32(v) for v in fields[key + "normal"].split(",")),
                                        "floors": int(fields[key + "floors"]), "top": [triangle(fields[f"{key}top{t}"]) for t in range(2)],
                                        "floorOrder": order(fields[key + "floorOrder"]), "ceilings": int(fields[key + "ceilings"]),
                                        "sides": [triangle(fields[f"{key}side{t}"]) for t in range(4)],
                                        "ceilingOrder": order(fields[key + "ceilingOrder"])}
        samples.append(sample)
    if len(samples) != frames:
        raise SystemExit(f"dllcheck printed {len(samples)} frames of {movie}, not {frames}")
    return samples


def bits(value):
    import numpy as np
    return None if value is None else int(np.array(value, dtype=np.float32).view(np.uint32))


def check_pyramids(connection, samples):
    """The game's triangles of each pyramid's top and its sides against pyramid_floor_triangles and
    pyramid_ceil_triangles, for each pyramid and normal the samples hold, and the order the
    game tests the sides in against the order pyramid_ceil_triangles gives them in. Returns the
    failures, in words, and how many pyramids were compared."""
    import numpy as np
    failures, wanted = [], {}
    for sample in samples:
        for slot, pyramid in sample["pyramids"].items():
            if pyramid["floors"] == 0 and pyramid["ceilings"] == 0:
                continue  # the game loads a pyramid's collision only while Mario is within its collision distance
            if (pyramid["floors"] != 2 or pyramid["floorOrder"] != [0, 1] or pyramid["ceilings"] != 4
                    or sorted(pyramid["ceilingOrder"]) != [0, 1, 2, 3]):
                failures.append(f"frame {sample['frame']}: pyramid {slot} has {pyramid['floors']} floors, tested in the order "
                                f"{pyramid['floorOrder']}, and {pyramid['ceilings']} ceilings, tested in the order {pyramid['ceilingOrder']}")
                continue
            wanted.setdefault((slot, tuple(bits(c) for c in pyramid["normal"])), (sample["frame"], pyramid))
    keys = list(wanted)
    table = {"i": np.arange(len(keys), dtype=np.int32), "slot": np.array([k[0] for k in keys], dtype=np.int32),
             "nx": np.array([wanted[k][1]["normal"][0] for k in keys], dtype=np.float32),
             "ny": np.array([wanted[k][1]["normal"][1] for k in keys], dtype=np.float32),
             "nz": np.array([wanted[k][1]["normal"][2] for k in keys], dtype=np.float32)}
    connection.register("pyramids_wanted", table)
    made = {i: (top, sides) for i, top, sides in connection.execute(
        "SELECT i, pyramid_floor_triangles(slot, {'x': nx, 'y': ny, 'z': nz}), pyramid_ceil_triangles(slot, {'x': nx, 'y': ny, 'z': nz}) "
        "FROM pyramids_wanted").fetchall()}
    connection.unregister("pyramids_wanted")

    def compare(frame, slot, normal, what, game, mine):
        corners, floats = game
        my_corners = tuple(mine[f"{a}{v}"] for v in (1, 2, 3) for a in "xyz")
        my_floats = tuple(bits(np.float32(mine[name])) for name in ("nx", "ny", "nz", "originOffset"))
        if my_corners != corners or my_floats != tuple(bits(f) for f in floats):
            failures.append(f"frame {frame}: pyramid {slot}'s {what} at the normal {normal}: the game's {corners} {floats}, "
                            f"the macro's {my_corners} {tuple(np.float32(mine[n]) for n in ('nx', 'ny', 'nz', 'originOffset'))}")

    for i, key in enumerate(keys):
        frame, pyramid = wanted[key]
        top, sides = made[i]
        for t, (game, mine) in enumerate(zip(pyramid["top"], top)):
            compare(frame, key[0], pyramid["normal"], f"top triangle {t}", game, mine)
        if [side["index"] for side in sides] != pyramid["ceilingOrder"]:
            failures.append(f"frame {frame}: pyramid {key[0]} at the normal {pyramid['normal']}: the game tests its sides for a ceiling in "
                            f"the order {pyramid['ceilingOrder']}, the macro gives {[side['index'] for side in sides]}")
        for side in sides:
            compare(frame, key[0], pyramid["normal"], f"side {side['index']}", pyramid["sides"][side["index"]], side)
    return failures, len(keys)


def check_floors(connection, samples):
    """Mario's floor height against pyramid_floor_height, on each frame his floor is a pyramid's
    top. Returns the failures and how many frames were compared."""
    import numpy as np
    on = [s for s in samples if s["floor"][0] in SLOTS]
    if not on:
        return [], 0
    table = {"i": np.arange(len(on), dtype=np.int32), "slot": np.array([s["floor"][0] for s in on], dtype=np.int32),
             "nx": np.array([s["pyramids"][s["floor"][0]]["normal"][0] for s in on], dtype=np.float32),
             "ny": np.array([s["pyramids"][s["floor"][0]]["normal"][1] for s in on], dtype=np.float32),
             "nz": np.array([s["pyramids"][s["floor"][0]]["normal"][2] for s in on], dtype=np.float32),
             "x": np.array([s["mario"][0] for s in on], dtype=np.float32), "z": np.array([s["mario"][2] for s in on], dtype=np.float32)}
    connection.register("floors_wanted", table)
    heights = dict(connection.execute("SELECT i, pyramid_floor_height(slot, {'x': nx, 'y': ny, 'z': nz}, x, z) FROM floors_wanted").fetchall())
    connection.unregister("floors_wanted")
    failures = [f"frame {s['frame']}: Mario at ({s['mario'][0]}, {s['mario'][2]}) on pyramid {s['floor'][0]}'s triangle {s['floor'][1]}: "
                f"the game's floor height {s['floorHeight']}, the macro's {heights[i]}"
                for i, s in enumerate(on) if bits(heights[i]) != bits(s["floorHeight"])]
    return failures, len(on)


def check_ceilings(connection, samples):
    """Mario's ceiling height against pyramid_ceil_height, and the y of his ceiling's normal
    against pyramid_ceil_normal_y, on each frame his ceiling is a pyramid's side, at his place
    at the end of the frame before, where the game looked for it (the docstring at the top has
    why). Returns the failures, how many frames were compared, and how many were left out
    because they started with Mario on a platform."""
    import numpy as np
    under, on_platform = [], 0
    for before, s in zip(samples, samples[1:]):
        if s["ceil"][0] not in SLOTS:
            continue
        if before["platform"] != -1:
            on_platform += 1
        else:
            under.append((before, s))
    if not under:
        return [], 0, on_platform
    table = {"i": np.arange(len(under), dtype=np.int32), "slot": np.array([s["ceil"][0] for _, s in under], dtype=np.int32),
             "nx": np.array([s["pyramids"][s["ceil"][0]]["normal"][0] for _, s in under], dtype=np.float32),
             "ny": np.array([s["pyramids"][s["ceil"][0]]["normal"][1] for _, s in under], dtype=np.float32),
             "nz": np.array([s["pyramids"][s["ceil"][0]]["normal"][2] for _, s in under], dtype=np.float32),
             "x": np.array([before["mario"][0] for before, _ in under], dtype=np.float32),
             "z": np.array([before["mario"][2] for before, _ in under], dtype=np.float32)}
    connection.register("ceilings_wanted", table)
    found = {i: (height, normal_y) for i, height, normal_y in connection.execute(
        "SELECT i, pyramid_ceil_height(slot, {'x': nx, 'y': ny, 'z': nz}, x, z), pyramid_ceil_normal_y(slot, {'x': nx, 'y': ny, 'z': nz}, x, z) "
        "FROM ceilings_wanted").fetchall()}
    connection.unregister("ceilings_wanted")
    failures = []
    for i, (before, s) in enumerate(under):
        slot, side = s["ceil"]
        normal_y = s["pyramids"][slot]["sides"][side][1][1]
        height, my_normal_y = found[i]
        if bits(height) != bits(s["ceilHeight"]) or bits(my_normal_y) != bits(normal_y):
            failures.append(f"frame {s['frame']}: Mario at ({before['mario'][0]}, {before['mario'][2]}) as the frame starts, under pyramid "
                            f"{slot}'s side {side}: the game's ceiling height {s['ceilHeight']} and normal y {normal_y}, the macros' {height} "
                            f"and {my_normal_y}")
    return failures, len(under), on_platform


def check_row(connection, row, samples):
    """One squish cancel's normals and departure against the game's. Returns the failures, then
    two pairs of counts, each before the squish's frame and from it on: the frames whose normal
    was compared, and the frames left out because the pyramid was Mario's platform on a frame
    between them and the squish."""
    import numpy as np
    squish, departure, slot = row["squishFrame"], row["departureFrame"], row["pyramid"]
    at = {s["frame"]: s for s in samples}
    name = f"row {row['ordinal']}"
    failures = []
    stored = (row["pyraNormX"], row["pyraNormY"], row["pyraNormZ"])
    if tuple(bits(c) for c in at[squish]["pyramids"][slot]["normal"]) != tuple(bits(np.float32(c)) for c in stored):
        failures.append(f"{name}: the game's normal at frame {squish}, the row's squishFrame, is "
                        f"{at[squish]['pyramids'][slot]['normal']}, the row's pyraNorm {stored}")
    probe = at[squish + 1]["pyramids"][slot]["normal"]
    if (bits(probe[0]), bits(probe[2])) != (bits(np.float32(row["probeNormX"])), bits(np.float32(row["probeNormZ"]))):
        failures.append(f"{name}: the game's normal at frame {squish + 1}, after the row's squishFrame, is {probe}, the row's probeNorm "
                        f"({row['probeNormX']}, {row['probeNormZ']})")
    if at[departure - 1]["platform"] != slot or at[departure]["platform"] == slot:
        failures.append(f"{name}: Mario's platform is {at[departure - 1]['platform']} on the frame before the departure and "
                        f"{at[departure]['platform']} on the departure's ({departure}); the pyramid is {slot}")
    frames = sorted(at)
    asked = {frame: frame - squish for frame in frames}  # each frame's offset from the row's squishFrame
    found = dict(connection.execute(
        "SELECT frameOffset, pyramid_normal(?, ?, ?, ?, ?, frameOffset) FROM (SELECT unnest(?::INTEGER[]) AS frameOffset)",
        [*stored, squish, departure, list(asked.values())]).fetchall())
    before = after = out_before = out_after = 0
    for frame in frames:
        mine = found[asked[frame]]
        if frame < departure:
            if mine is not None:
                failures.append(f"{name}: frame offset {asked[frame]} is before the departure, and the macro gives it the normal {mine}")
            continue
        # The pyramid's normal steps toward flat on a frame when the pyramid was not Mario's
        # platform at the end of the frame before. The macro assumes that of every frame between
        # this one and the squish.
        between = range(frame, squish) if frame <= squish else range(squish, frame)
        if any(at[f]["platform"] == slot for f in between):
            if frame <= squish:
                out_before += 1
            else:
                out_after += 1
            continue
        if frame <= squish:
            before += 1
        else:
            after += 1
        game = at[frame]["pyramids"][slot]["normal"]
        if mine is None or tuple(bits(np.float32(mine[a])) for a in "xyz") != tuple(bits(c) for c in game):
            failures.append(f"{name}: at frame offset {asked[frame]} the game's normal is {game}, the macro's {mine}")
    return failures, (before, after), (out_before, out_after)


def main():
    sc_db.bootstrap(script=__file__)
    parser = argparse.ArgumentParser(description="The solutions database's pyramid macros against the game's own pyramid, value for value.")
    parser.add_argument("--dllcheck", help="dllcheck (default: build/Release/out's)")
    parser.add_argument("--dll", help="the game's DLL (default: res/sm64_jp_0.dll)")
    args = parser.parse_args()
    dllcheck = Path(args.dllcheck).resolve() if args.dllcheck else ROOT / "build" / "Release" / "out" / ("dllcheck.exe" if sys.platform == "win32" else "dllcheck")
    dll = Path(args.dll).resolve() if args.dll else ROOT / "res" / "sm64_jp_0.dll"
    for path, what in ((dllcheck, "dllcheck: build it (scripts/build.ps1 -Config Release), or name one with --dllcheck"),
                       (dll, "the game's DLL: scripts/unlock_libsm64.py makes it, or name one with --dll")):
        if not path.exists():
            raise SystemExit(f"no {path}, {what}")

    store = sc_db.open_store(str(STORE))
    connection = store.connect()
    failures, pyramids, floors, ceilings, on_platform, rows, before, after, out_before, out_after = [], 0, 0, 0, 0, 0, 0, 0, 0, 0

    def tally(samples):
        nonlocal pyramids, floors, ceilings, on_platform
        found, count = check_pyramids(connection, samples)
        failures.extend(found)
        pyramids += count
        found, count = check_floors(connection, samples)
        failures.extend(found)
        floors += count
        found, count, platform = check_ceilings(connection, samples)
        failures.extend(found)
        ceilings += count
        on_platform += platform

    for movie, slot in MOVIES:
        data = (ROOT / movie).read_bytes()
        last = int.from_bytes(data[0x18:0x1C], "little")  # the movie's count of inputs: the state after its last
        samples = trace(dllcheck, dll, ROOT / movie, last, TRACED)
        tally(samples)
        on = sum(1 for s in samples if s["floor"][0] == slot)
        print(f"{movie}: frames {last - TRACED + 1}..{last}, Mario's floor the top of pyramid {slot} on {on}")
        if on == 0:
            failures.append(f"{movie}: Mario's floor is never the top of pyramid {slot} in the frames traced")

    folder = Path(tempfile.mkdtemp(prefix="sc_db_pyramid_test_"))
    try:
        found = connection.execute("SELECT * FROM runs")
        names = [d[0] for d in found.description]
        for run in [dict(zip(names, values)) for values in found.fetchall()]:
            source = (ROOT / run["movie"]).read_bytes()
            if hashlib.sha256(source).hexdigest() != run["movieSha256"]:
                raise SystemExit(f"{run['movie']} is not the movie run {run['run']} was made from")
            found = connection.execute("SELECT * FROM squish_cancels WHERE run = ? ORDER BY ordinal", [run["run"]])
            columns = [d[0] for d in found.description]
            for row in [dict(zip(columns, values)) for values in found.fetchall()]:
                movie = folder / f"{row['ordinal']}.m64"
                sc_db.write_movie(source, run["startFrame"], sc_db.row_inputs(store, connection, run, row), movie)
                first, last = row["departureFrame"] - BEFORE, row["squishFrame"] + AFTER
                samples = trace(dllcheck, dll, movie, last, last - first + 1)
                tally(samples)
                found_failures, (back, on), (out_back, out_on) = check_row(connection, row, samples)
                failures.extend(found_failures)
                before += back
                after += on
                out_before += out_back
                out_after += out_on
                rows += 1
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    print(f"{rows} squish cancels: the normal compared on {before:,} frames from the departure to the row's squishFrame, and on "
          f"{after:,} after it")
    print(f"frames left out because the pyramid was Mario's platform on a frame between them and the squish: {out_before:,} up "
          f"to the row's squishFrame, and {out_after:,} after it (the movies have no bully, so no squish is cancelled in them)")
    print(f"{pyramids:,} pyramids compared, their tops and their sides; Mario's floor height on {floors:,} frames; and his "
          f"ceiling's height and the y of its normal on {ceilings:,}, where he was as each frame started ({on_platform:,} frames "
          f"that started with him on a platform left out)")
    if ceilings == 0:
        failures.append("Mario's ceiling is never a pyramid's side in the frames traced, so the ceiling's macros were not compared")
    for failure in failures[:40]:
        print("FAIL:", failure)
    if failures:
        raise SystemExit(f"{len(failures)} values differ from the game's")
    print("every value is the game's")


if __name__ == "__main__":
    main()
