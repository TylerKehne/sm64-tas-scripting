#!/usr/bin/env python3
"""The official build's determinism check (.github/workflows/official-build.yml; README.md,
"The official build"): runs of tasfw-bruteforcers/bitfs-turnaround/determinism-check.json,
each made on another machine by the same binary, must be the same run.

    python scripts/determinism_check.py <folder> <folder> [<folder> ...]

Each folder holds one run's manifest as run.json (bitfs-turn writes it as
solutions/ending.run.json) and the movie of the run's first squish cancel as check.m64
(bitfs-turn --stage ending --export-solution 0), and may hold machine.txt, which says what
the machine was. Compared: the solutions file, by its SHA-256 and its count; the work
counts, which are exact with the cost model off; the binary, its commit and branch; the
game; the source movie; and the movie the run made. Not compared: the times and the paths.
Exits 1 when anything compared differs.
"""
import hashlib
import json
import sys
from pathlib import Path

COMPARED = ["solutions.sha256", "solutions.count", "frameAdvances", "saves", "loads", "exe.sha256", "commit", "branch",
            "dll.sha256", "movie.sha256"]


def read(folder):
    manifest = json.loads((folder / "run.json").read_text(encoding="utf-8"))
    values = {}
    for name in COMPARED:
        value = manifest
        for key in name.split("."):
            value = value[key]
        values[name] = value
    values["check.m64"] = hashlib.sha256((folder / "check.m64").read_bytes()).hexdigest()
    return values


def main():
    folders = [Path(argument) for argument in sys.argv[1:]]
    if len(folders) < 2:
        raise SystemExit(__doc__)
    runs = [read(folder) for folder in folders]
    for folder in folders:
        machine = folder / "machine.txt"
        lines = [line.strip() for line in machine.read_text(encoding="utf-8-sig").splitlines()] if machine.exists() else ["no machine.txt"]
        print(f"{folder}: " + "; ".join(line for line in lines if line))
    differ = []
    for name in runs[0]:
        values = [run[name] for run in runs]
        same = all(value == values[0] for value in values)
        print(f"  {'same' if same else 'DIFFERS'}  {name}: " + (str(values[0]) if same else ", ".join(str(value) for value in values)))
        if not same:
            differ.append(name)
    if differ:
        print(f"the runs differ in {', '.join(differ)}")
        sys.exit(1)
    print(f"the {len(runs)} runs are the same")


if __name__ == "__main__":
    main()
