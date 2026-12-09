#!/usr/bin/env python3
"""What the squish cancels of ending runs cover (ROADMAP 4.27).

The ending stage (sc-ending) is to find every kind of squish cancel a setup allows, not many of
one kind. This reads its solution files and reports what they cover of Mario's state on the
frame before the squish: his facing, his speed, where he is beside the squish edge and how high
above the lava, and the pyramid's normal. It also counts cells, one for each combination of
those in coarse steps, and says how much of all the runs' cells each run alone has, which is how
alike two runs of the same setup are.

    python scripts/ending_coverage.py analysis/solutions/ending.json
    python scripts/ending_coverage.py run1/solutions/ending.json run2/solutions/ending.json

Each file is a run. Give the files of one setup together: the cells and the place are counted in
the squish edge's own terms, so two edges' files side by side would be read as one. A directory
stands for the ending*.json files in its solutions folder. A published run has no such file:
scripts/sc_db.py publish removes it once the store has the run, and what that run covers is read
from the solutions database (docs/solutions-database.md, "No second copy of a published run").

The facing is counted from straight off the squish edge, in degrees, positive turned away from
the target corner; "along" is the distance from the pyramid's home along the squish edge,
positive away from the target corner; "outside" is how far past the edge Mario is. "Frames to
spare" is the tilt a squish cancel had left: the frames after the squish's own on which the side
under the squish edge would still have been steep. At 0 the squish cancel came on the last frame
the tilt allowed, and then nothing about it could have been different: a run whose squish
cancels all have 0 covers little, whatever the search does.

An approach that came after a boost is named with it, "boosted brake": a dive recover taken
early for its speed, whose landing was turned into a run at that speed (ROADMAP 4.33).

A "ceiling stop" is a fall that a side face of the pyramid stopped at the squish edge: Mario
has no speed on the frame before the squish (ROADMAP 4.34; the glossary in AGENTS.md). The
table by approach counts them beside the squish cancels that had a frame of tilt to spare. A
"run off" is a leave from a run at over 16 of speed; a file from before 2026-12-01 has those
under "brake" or "no approach".

The pushes are the pushes of the bully that cancel a squish, as the game played them on the
frame before the squish (ROADMAP 4.31). A push is a distance and an angle of collision; its
number is its row in the solutions database's table of pushes (scripts/sc_db.py,
bully_pushes). The pipeline works them out after an ending's search, so a file from a run
before 2026-12-04 has none. The script counts how many each squish cancel has, how far apart
its shortest and longest push are (the room it leaves the bully), the squish cancels whose
pushes all lie within a unit, which the maintainer wants tracked, and how wide the angles of
collision are at the shortest push and at the longest.

The stage writes these with every solution (edgeFacing, edgeAlong, edgeOutside,
heightAboveLava, framesToSpare, ceilingStop). A file from before it did has no place and no
ceiling stops; its facing is read from
the leave's yaw when --straight-off-yaw gives the yaw of straight off the squish edge (0 for the
+z edge), and its frames to spare are worked out from the normal when --squish-edge names the
edge (+z for the committed setup).
"""
import argparse
import glob
import json
import math
import os
from collections import Counter

APPROACH = {0: "no approach", 1: "dive recover", 2: "brake", 3: "dive slide", 4: "crouch slide", 5: "run off"}

# A push's number: its distance's step times ANGLES_PER_STEP, plus the angle of collision's
# HAU (BitfsScEndingPushes::Number; scripts/sc_db.py).
ANGLES_PER_STEP = 4096


def signed16(value):
    value = int(value) & 0xFFFF
    return value - 0x10000 if value >= 0x8000 else value


def step(value, width):
    """The step a value is in: its lower bound."""
    return int(value // width) * width


def steep_frames_after(nx, ny, nz, edge):
    """BitfsScEndingMetrics::SteepFramesAfter for the normal on the frame before the squish: the
    squish is on the next face, the pyramid stepping 0.01 toward flat on each component, and the
    side under the edge is steep while its normal's y is above -0.5."""
    outX = {"+x": 1, "-x": -1}.get(edge, 0)
    outZ = {"+z": 1, "-z": -1}.get(edge, 0)

    def flatter(goal, value):
        if value <= goal:
            return goal if goal - value < 0.01 else value + 0.01
        return goal if goal - value > -0.01 else value - 0.01

    def side_normal_y(nx, ny, nz):
        length = math.sqrt(nx * nx + ny * ny + nz * nz)
        ux, uy, uz = nx / length, ny / length, nz / length
        s = math.sqrt(ux * ux + uy * uy)
        k = 307.0 / (307.0 if outX + outZ > 0 else -306.0)
        return ((k * -ux / s if outX else 0.0) - uy + (k * -uy * uz / s if outZ else 0.0)) / math.sqrt(1.0 + k * k)

    frames = -1
    for _ in range(64):
        nx, ny, nz = flatter(0.0, nx), flatter(1.0, ny), flatter(0.0, nz)
        if frames >= 0 and side_normal_y(nx, ny, nz) <= -0.5:
            break
        frames += 1
    return max(frames, 0)


def read(path, straightOffYaw, squishEdge):
    with open(path) as f:
        data = json.load(f)
    rows = []
    for solution in data.get("solutions", []):
        m = solution["metrics"]
        approach = APPROACH.get(int(m.get("approach", 0)), "?")
        if int(m.get("boosted", 0)):
            approach = "boosted " + approach
        row = {
            "approach": approach,
            "speed": m["fSpd"],
            "normal": (round(m["probeNormX"], 3), round(m["probeNormZ"], 3)),
            "facing": None, "along": None, "outside": None, "height": None, "spare": None, "stop": None,
        }
        if "ceilingStop" in m:
            row["stop"] = int(m["ceilingStop"]) != 0
        if "framesToSpare" in m:
            row["spare"] = int(m["framesToSpare"])
        elif squishEdge is not None:
            row["spare"] = steep_frames_after(m["pyraNormX"], m["pyraNormY"], m["pyraNormZ"], squishEdge)
        if "edgeFacing" in m:
            row["facing"] = signed16(m["edgeFacing"]) * 360.0 / 65536.0
            row["along"] = m["edgeAlong"]
            row["outside"] = m["edgeOutside"]
            row["height"] = m["heightAboveLava"]
        elif straightOffYaw is not None:
            row["facing"] = signed16(m["leaveYaw"] - straightOffYaw) * 360.0 / 65536.0
        row["pushes"] = None
        if solution.get("pushes"):
            row["pushes"] = [int(n) for n in solution["pushes"]]
            row["shortest"] = m["pushShortest"]
            row["longest"] = m["pushLongest"]
        # A lineage: the inputs up to the departure. Squish cancels that share them differ only
        # in the fall.
        departure = m.get("departureFrame", -1)
        row["lineage"] = tuple(tuple(frame) for frame in solution["frames"] if frame[0] < departure)
        rows.append(row)
    return path, rows


def arc_degrees(haus):
    """The narrowest arc that holds every angle given in HAU, in degrees."""
    values = sorted(set(haus))
    if len(values) < 2:
        return 0.0
    gaps = [b - a for a, b in zip(values, values[1:])] + [values[0] + ANGLES_PER_STEP - values[-1]]
    return (ANGLES_PER_STEP - max(gaps)) * 360.0 / ANGLES_PER_STEP


def angles_at(pushes, step_of):
    """The angles of collision, in HAU, of the pushes at one distance's step."""
    return [n % ANGLES_PER_STEP for n in pushes if n // ANGLES_PER_STEP == step_of]


def spread(values, width, unit=""):
    """The steps hit, each with its count, from the lowest to the highest."""
    counts = Counter(step(v, width) for v in values)
    return "  ".join("%g%s:%d" % (k, unit, counts[k]) for k in sorted(counts))


def cell(row, args):
    """A coverage cell: the normal, and the facing, speed, along and height in coarse steps."""
    return (row["normal"],
            None if row["facing"] is None else step(row["facing"], args.facing_step),
            step(row["speed"], args.speed_step),
            None if row["along"] is None else step(row["along"], args.along_step),
            None if row["height"] is None else step(row["height"], args.height_step))


def main():
    parser = argparse.ArgumentParser(description="What the squish cancels of ending runs cover.")
    parser.add_argument("files", nargs="+", help="solution files of the ending, or directories holding solutions/ending*.json")
    parser.add_argument("--straight-off-yaw", type=int, default=None,
                        help="for files without edgeFacing: the yaw of straight off the squish edge (0 for the +z edge)")
    parser.add_argument("--squish-edge", choices=("+x", "-x", "+z", "-z"), default=None,
                        help="for files without framesToSpare: the squish edge, to work the frames to spare out from the normal")
    parser.add_argument("--facing-step", type=float, default=10.0, help="degrees (default 10)")
    parser.add_argument("--speed-step", type=float, default=2.0, help="default 2")
    parser.add_argument("--along-step", type=float, default=10.0, help="units along the edge (default 10)")
    parser.add_argument("--height-step", type=float, default=8.0, help="units above the lava (default 8)")
    args = parser.parse_args()

    files = []
    for path in args.files:
        if os.path.isdir(path):
            found = sorted(glob.glob(os.path.join(path, "solutions", "ending*.json")))
            if not found:
                parser.error("no solutions/ending*.json in " + path)
            files += found
        else:
            files.append(path)
    runs = [read(path, args.straight_off_yaw, args.squish_edge) for path in files]
    rows = [row for _, part in runs for row in part]
    print("%d squish cancel(s) in %d run(s), %d lineage(s) (the same inputs up to the departure)"
          % (len(rows), len(runs), len(set(row["lineage"] for row in rows))))
    if not rows:
        return

    # By approach: the squish cancels, and the two kinds a setting can be short of: those with
    # a frame of tilt to spare and those that end in a ceiling stop. Each with its lineages.
    def counted(part):
        return "%6d (%4d)" % (len(part), len(set(r["lineage"] for r in part)))

    kinds = Counter(row["approach"] for row in rows)
    haveSpare = any(row["spare"] is not None for row in rows)
    haveStop = any(row["stop"] is not None for row in rows)
    print("by approach, each count with its lineages in brackets:")
    print(("  %-22s %-16s %-16s %-16s" % ("", "squish cancels", "tilt to spare" if haveSpare else "", "ceiling stops" if haveStop else "")).rstrip())
    for k, v in kinds.most_common():
        part = [r for r in rows if r["approach"] == k]
        print(("  %-22s %-16s %-16s %-16s" % (k, counted(part),
                                               counted([r for r in part if r["spare"]]) if haveSpare else "",
                                               counted([r for r in part if r["stop"]]) if haveStop else "")).rstrip())
    if not haveStop:
        print("  ceiling stops: not in these files (they predate ceilingStop)")

    spare = [row["spare"] for row in rows if row["spare"] is not None]
    if spare:
        counts = Counter(spare)
        print("\nframes of tilt to spare at the squish: " + "  ".join("%d:%d" % (k, counts[k]) for k in sorted(counts)))
        print("  %d of %d squish cancels came on the last frame the tilt allowed" % (counts[0], len(spare)))
    else:
        print("\nframes of tilt to spare: not in these files (they predate framesToSpare; --squish-edge works it out)")

    facing = [row["facing"] for row in rows if row["facing"] is not None]
    if facing:
        steps = set(step(v, args.facing_step) for v in facing)
        print("\nfacing, degrees from straight off the squish edge (+ away from the target corner), steps of %g:" % args.facing_step)
        print("  " + spread(facing, args.facing_step))
        print("  %d of the %d steps of the whole turn, from %.1f to %.1f; within 10 degrees of the edge's line: %d away from the corner, %d toward it; facing the platform: %d"
              % (len(steps), round(360.0 / args.facing_step), min(facing), max(facing),
                 sum(1 for v in facing if 80.0 <= v <= 100.0), sum(1 for v in facing if -100.0 <= v <= -80.0),
                 sum(1 for v in facing if abs(v) > 100.0)))
    else:
        print("\nfacing: not in these files (they predate edgeFacing; --straight-off-yaw reads it from the leave's yaw)")

    speed = [row["speed"] for row in rows]
    print("\nspeed on the frame before the squish, steps of %g:" % args.speed_step)
    print("  " + spread(speed, args.speed_step))
    print("  from %.2f to %.2f; exactly 0: %d; under 1: %d; 20 or more: %d; backward: %d"
          % (min(speed), max(speed), sum(1 for v in speed if v == 0.0), sum(1 for v in speed if abs(v) < 1.0),
             sum(1 for v in speed if v >= 20.0), sum(1 for v in speed if v < 0.0)))

    placed = [row for row in rows if row["along"] is not None]
    if placed:
        along = [row["along"] for row in placed]
        outside = [row["outside"] for row in placed]
        height = [row["height"] for row in placed]
        print("\nplace (%d squish cancels have it):" % len(placed))
        print("  along the edge, steps of %g: %s" % (args.along_step, spread(along, args.along_step)))
        print("  outside the edge, steps of 1: " + spread(outside, 1.0))
        print("  height above the lava, steps of %g: %s" % (args.height_step, spread(height, args.height_step)))
        squares = set((step(a, 1.0), step(o, 1.0)) for a, o in zip(along, outside))
        alongUnits = set(step(a, 1.0) for a in along)
        heightUnits = set(step(h, 1.0) for h in height)
        print("  unit squares (along, outside): %d; units along the edge: %d of the %d from %g to %g; units of height: %d of the %d from %g to %g"
              % (len(squares), len(alongUnits), int(max(alongUnits) - min(alongUnits)) + 1, min(alongUnits), max(alongUnits),
                 len(heightUnits), int(max(heightUnits) - min(heightUnits)) + 1, min(heightUnits), max(heightUnits)))
    else:
        print("\nplace: not in these files (they predate edgeAlong)")

    # The pushes: how many, how far apart the shortest and the longest are, and how wide the
    # angles of collision are at each of those two distances.
    pushed = [row for row in rows if row["pushes"] is not None]
    if pushed:
        counts = [len(row["pushes"]) for row in pushed]
        room = [row["longest"] - row["shortest"] for row in pushed]
        print("\npushes that cancel the squish (%d squish cancels have them):" % len(pushed))
        print("  pushes each, steps of 10: " + spread(counts, 10))
        print("  from %d to %d, %.1f on average" % (min(counts), max(counts), sum(counts) / len(counts)))
        print("  units from the shortest push to the longest, steps of 5: " + spread(room, 5.0))
        print("  every push within a unit of the shortest: %s squish cancels (lineages in brackets)"
              % counted([row for row in pushed if row["longest"] - row["shortest"] < 1.0]).strip())
        print("  the shortest push, units, steps of 5: " + spread([row["shortest"] for row in pushed], 5.0))
        print("  the longest push, units, steps of 5: " + spread([row["longest"] for row in pushed], 5.0))
        atShortest = [arc_degrees(angles_at(row["pushes"], min(row["pushes"]) // ANGLES_PER_STEP)) for row in pushed]
        atLongest = [arc_degrees(angles_at(row["pushes"], max(row["pushes"]) // ANGLES_PER_STEP)) for row in pushed]
        print("  how wide the angles are at the shortest push, degrees, steps of 1: " + spread(atShortest, 1.0))
        print("  and at the longest push: " + spread(atLongest, 1.0))
        print("  by approach: squish cancels, pushes each and units from the shortest to the longest, on average")
        for k, _ in kinds.most_common():
            part = [row for row in pushed if row["approach"] == k]
            if part:
                print("  %-22s %6d %7.1f %7.1f" % (k, len(part), sum(len(row["pushes"]) for row in part) / len(part),
                                                   sum(row["longest"] - row["shortest"] for row in part) / len(part)))
    else:
        print("\npushes: not in these files (a run's solutions carry them since 2026-12-04, ROADMAP 4.31)")

    normals = Counter(row["normal"] for row in rows)
    print("\nnormal at the squish (x, z): %d" % len(normals))
    for normal, count in sorted(normals.items(), key=lambda kv: (kv[0][1], kv[0][0])):
        part = [row for row in rows if row["normal"] == normal]
        text = "  (%.3f, %.3f): %d" % (normal[0], normal[1], count)
        text += "; " + ", ".join("%s %d" % (k, v) for k, v in Counter(row["approach"] for row in part).most_common())
        partFacing = [row["facing"] for row in part if row["facing"] is not None]
        if partFacing:
            text += "; facing %g to %g" % (step(min(partFacing), 1.0), step(max(partFacing), 1.0))
        text += "; speed %g to %g" % (step(min(row["speed"] for row in part), 1.0), step(max(row["speed"] for row in part), 1.0))
        print(text)

    # Cells: how much ground the squish cancels cover, and how alike the runs are.
    everyCell = set(cell(row, args) for row in rows)
    print("\ncells (the normal, and steps of facing %g, speed %g, along %g, height %g): %d"
          % (args.facing_step, args.speed_step, args.along_step, args.height_step, len(everyCell)))
    if len(runs) > 1:
        cellsOf = [set(cell(row, args) for row in part) for _, part in runs]
        print("  per run: squish cancels, lineages, cells, share of all the runs' cells, cells no other run has")
        for index, (path, part) in enumerate(runs):
            others = set().union(*[c for other, c in enumerate(cellsOf) if other != index])
            print("  %5d %5d %5d  %3.0f%%  %5d   %s" % (len(part), len(set(row["lineage"] for row in part)), len(cellsOf[index]),
                                                       100.0 * len(cellsOf[index]) / len(everyCell), len(cellsOf[index] - others), path))


if __name__ == "__main__":
    main()
