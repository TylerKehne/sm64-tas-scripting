#!/usr/bin/env python3
"""The solutions database (ROADMAP 4.7; docs/solutions-database.md).

Publishes an ending run's squish cancels into the store, opens the store in DuckDB, and
makes a squish cancel's movie from its row. The store is Parquet files that DuckDB reads
where they are: on Cloudflare R2, in the bucket r2://sm64-bitfs-squish-cancels, or in a
folder on a disk, a mirror of the store on R2 among them.

    python scripts/sc_db.py publish <output directory or run manifest> [--store <store>] [--inputs stored|none] [--by <name>] [--yes]
    python scripts/sc_db.py sql [--store <store>] [<query>]
    python scripts/sc_db.py m64 <run> <ordinal> -o <out.m64> [--store <store>] [--exe <bitfs-turn>] [--config <file>]
    python scripts/sc_db.py mirror <folder> [--store <store>] [--where <condition>] [--setup <pyramid>/<corner>/<edge>[/<contact>]]...
    python scripts/sc_db.py mirror <folder> --delete [--yes]
    python scripts/sc_db.py retract [<run>...] [--commit <sha>] [--reason <text>] [--store <store>] [--by <name>] [--yes]
    python scripts/sc_db.py merge [--store <store>] [--yes] [--keep-hours <24>] [--file-mb <1024>]
    python scripts/sc_db.py migrate [--store <store or mirror>] [--yes]
    python scripts/sc_db.py fetch [<commit>]

publish reads the run manifest bitfs-turn writes beside a stage's solutions
(solutions/<stage>.run.json), checks the run, the binary that made it among the checks: it
has to be the official build of its commit, CI's, from the commit's release. It leaves out
the run's duplicates: a squish cancel with the same state as a row of the setup's in the
store, or as an earlier one of the run, unless the two differ in whether Mario touched the
track platform. A copy that has values in columns where the stored row has none replaces
that row instead. It builds the run's input tree, writes the run's rows, tree and run row
as Parquet, the rows in a folder for each answer on the track platform, shows what it is
about to add and asks, then adds the files to the store's manifest. It exits 0 only when
the run is in the store; the pipeline,
which runs publish itself after each ending stage of the official build when its config
names it, goes by that. Once the run is in the store with its inputs, publish removes the
run's solutions file: the store has all of it, and no second copy of that size is kept.
Given a run that is in the store already, it removes that run's file and then refuses the
run. sql prints the
statements that open the store in DuckDB, or runs a query after them. They make the macros
a query can use: a push's distance and angle from its number (push_macros), and the
pyramid's normal on a frame near the squish, the height of its top at a point and the
height and the normal's y of its ceiling there, bit for bit as the game works them out
(pyramid_macros). m64 makes a row's
movie: from a run that stores its inputs it joins the row's inputs from the run's tree and
has bitfs-turn play them on the game, compare the state with the row's and write the movie
(--export-row). From a run that does not, it makes the run again with the run's official
build (--export-solution), checks the row's squish cancel against the row, and keeps the
rerun's solutions in analysis/reruns/<run>/ for the run's other movies. mirror makes a
mirror in a new or empty folder: the squish cancels of the store that pass a filter (--where,
which may ask the runs table about a row's run, and --setup; every one without), with the
input trees, the configs and hand-overs and the source movies their movies need, and the
runs table whole.
Run again on the mirror's folder, it brings the mirror
up to date by the same filter, reading only the store's files that hold runs the mirror has
not checked. Nothing else does: a publish leaves the mirrors as they are. --delete deletes a
mirror. A mirror's folder goes on this machine's list of mirrors, which the database viewer
lists. retract withdraws
runs: their rows are left out from then on. merge combines small files into large ones, and
writes a file that holds rows to drop again on its own: the retracted runs' rows, the
replaced rows, and any repeats of a squish cancel. It fills in the runs table's config for
the runs published before that column, from their files under configs/. migrate moves a
store or a mirror from the squish cancels' first layout of folders, a folder for each setup,
to the second, which has a folder for each answer on the track platform inside each setup's
(docs/solutions-database.md, "The store"). Every other command refuses a store or a mirror
in the first layout.

fetch gets the official build of a commit ready to run, the commit checked out unless
another is named. It downloads bitfs-turn.exe from the commit's release into
build/releases/<commit>/ and checks it against the SHA-256 the release lists. Beside the
binary it writes the config committed at that commit, with its baseDirectory in this
clone, so that the binary runs with no --config. Into it go the changes made to the config
of the latest earlier build, the first build before the commit in its history that has
one: every setting and every stage that differs from the config committed at that build's
commit. The new config keeps its comments and the new commit's own changes. Where both
changed a setting, the earlier config's value is kept, and fetch says so. fetch lists every
change it carried over and every one it could not carry (a setting the new commit's config
no longer has), then has the binary read the config (--list). A config already there is
kept: it may have been edited for a run. A binary already there that is not the release's
file is refused.

The store is --store, r2://<bucket>[/<folder>] or a folder; else the environment variable
SC_DB_STORE; else the store on R2. An upload to R2 that leaves the price over $20 a month, or
the environment variable SC_DB_ASK_ABOVE's figure, is asked about even with --yes
(docs/solutions-database.md, "No cap on the bill").

Two files of the user's are in a folder named tasfw: in %APPDATA% on Windows, in
~/Library/Application Support on macOS, and in $XDG_CONFIG_HOME or else ~/.config elsewhere.
sc_db.json holds this machine's settings of the tool and of the database viewer: the list of
mirrors and the store last chosen in the viewer. The environment variable SC_DB_SETTINGS
names another file. sc_db_keys.json, the key file, holds the key for R2: for each bucket, the
accountId, accessKeyId and secretAccessKey of the bucket's token. A reader's key reads, a
publisher's also writes. The environment variable SC_DB_KEY_FILE names another file. The user
makes the key file, in an editor or with Key... in the database viewer's store window, which
saves a key once R2 takes it. No command of the tool writes it, and none prints the key. On
Linux and macOS the tool refuses the file while other users can read it (the maintainer,
2026-12-12; docs/solutions-database.md, "Setting up the store on R2").

The tool runs in its own
environment, scripts/.sc_db-venv, which it makes on first start from
scripts/sc_db_requirements.txt with the Python it was started with (3.11 or later); later
starts go into it from any Python. SC_DB_NO_BOOTSTRAP=1 uses the current Python's packages.
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

# The database viewer's release (ROADMAP 4.52) runs this file packed by PyInstaller, with no
# clone of the repository: FROZEN. ROOT is then the release's folder, and every file the
# release writes goes into DATA, the data folder beside its program (the maintainer,
# 2026-12-12: nothing outside the release's own folder).
FROZEN = bool(getattr(sys, "frozen", False))
ROOT = Path(sys.executable).resolve().parent if FROZEN else Path(__file__).resolve().parent.parent
DATA = ROOT / "data"  # the release's own files; a clone has none
VENV = ROOT / "scripts" / ".sc_db-venv"
REQUIREMENTS = ROOT / "scripts" / "sc_db_requirements.txt"

# The official build of bitfs-turn (README.md, "The official build"): CI's build of a pushed
# commit, released as bitfs-turn-<commit> in this repository and never replaced. A download
# is kept in build/releases/<commit>/ and checked by its SHA-256 at every use. Not in
# build/Official, the official preset's build folder: Windows takes the two for one name.
OFFICIAL_RELEASES = "https://github.com/TylerKehne/sm64-tas-scripting/releases/download"
OFFICIAL_EXE = "bitfs-turn.exe"
BUILDS = ROOT / "build" / "releases"
RERUNS = ROOT / "analysis" / "reruns"  # a rerun's output directory for each run, kept for the run's other movies

FRAME = struct.Struct(">Hbb")  # a frame of input as an .m64 file holds it: the buttons, big-endian, then the stick's x and y
PADDING_FRAMES = 150  # the frames of no input at the end of a row's movie, ExportRow::PaddingFrames: five seconds (the maintainer, 2026-12-12)
ROW_GROUP_ROWS = 122880
R2_DOLLARS_PER_GB_MONTH = 0.015  # R2's Standard class, past its free 10 GB (docs/solutions-database.md, "Growth")
R2_FREE_GB = 10

# The squish cancels' table (docs/solutions-database.md, "A row"): each column's name,
# type, unit and meaning, and whether its values are categories (the database viewer's
# checkboxes). The ending's metrics keep their names, and each number has the game's own
# type. A column is never renamed and never changes type or meaning; a new one goes at the
# end. A column that is dropped, by the maintainer's decision, leaves this list for
# DROPPED_COLUMNS below. A flag that builds once set for more rows than it means keeps its
# name and its meaning, and its values are corrected (CORRECTED_FLAGS below).
SQUISH_CANCELS = [
    ("run", "string", "", "the run that found it", False),
    ("ordinal", "uint32", "", "its number in the run's solutions file, from 0; with run, the row's name", False),
    ("marioX", "float32", "units", "Mario's x on the frame before the squish, where the row's inputs end", False),
    ("marioY", "float32", "units", "Mario's height on the frame before the squish", False),
    ("marioZ", "float32", "units", "Mario's z on the frame before the squish", False),
    ("fSpd", "float32", "units a frame", "Mario's forward speed on the frame before the squish", False),
    ("ySpeed", "float32", "units a frame", "Mario's vertical speed on the frame before the squish", False),
    ("faceYaw", "int16", "angle units", "Mario's facing on the frame before the squish", False),
    ("pyraNormX", "float32", "", "the pyramid's normal on the frame before the squish: x", False),
    ("pyraNormY", "float32", "", "the pyramid's normal on the frame before the squish: y", False),
    ("pyraNormZ", "float32", "", "the pyramid's normal on the frame before the squish: z", False),
    ("xzSum", "float32", "", "the tilt on the frame before the squish: the normal's |x| + |z|", False),
    ("edgeAlong", "float32", "units", "Mario along the squish edge from the pyramid's home, positive away from the target corner", False),
    ("edgeOutside", "float32", "units", "how far Mario is past the squish edge as it stands on that frame", False),
    ("heightAboveLava", "float32", "units", "Mario's height above the lava", False),
    ("edgeFacing", "int16", "angle units", "Mario's facing from straight off the squish edge, positive turned away from the target corner", False),
    ("squishFrame", "int32", "frame", "the frame before the squish, where the row's inputs end", False),
    ("probeNormX", "float32", "", "the pyramid's normal on the squish's frame: x", False),
    ("probeNormZ", "float32", "", "the pyramid's normal on the squish's frame: z", False),
    ("probeIndex", "int16", "", "the probe's placement of the bully for the first push that cancels the squish", False),
    ("probeDx", "float32", "units", "the bully's place for that push, from Mario: x", False),
    ("probeDz", "float32", "units", "the bully's place for that push, from Mario: z", False),
    ("probeSpeed", "float32", "units a frame", "Mario's speed after that push", False),
    ("probeHeight", "float32", "units", "Mario's height after that push", False),
    ("pushes", "list<uint32>", "", "the pushes that cancel the squish, as their rows in the table of pushes; empty for a run that did not work them out", False),
    ("pushCount", "uint16", "", "how many pushes cancel the squish", False),
    ("pushShortest", "float32", "units", "the shortest push that cancels the squish", False),
    ("pushLongest", "float32", "units", "the longest push that cancels the squish", False),
    ("placementsPlayed", "uint16", "", "how many placements of the bully were played", False),
    ("framesToSpare", "int8", "frames", "the frames after the squish's own on which the side under the squish edge would still have been steep", True),
    ("ceilingStop", "bool", "", "whether the fall ended in a ceiling stop", True),
    ("approach", "int8", "", "how Mario came to the squish edge; the names are in schema.json", True),
    ("boosted", "bool", "", "whether a boost came before the approach", True),
    ("departureFrame", "int32", "frame", "the first frame at whose end the pyramid is not Mario's platform", False),
    ("leaveAction", "uint32", "", "Mario's action on the frame before the departure; the names are in schema.json", True),
    ("leaveSpeed", "float32", "units a frame", "Mario's forward speed on the frame before the departure", False),
    ("leaveYaw", "int16", "angle units", "Mario's facing on the frame before the departure", False),
    ("quickturn", "bool", "", "whether the leave walked from a stop and went to idle on the next frame", True),
    ("leaveEdgeDistance", "float32", "units", "Mario's distance from the top's nearest edge when he left", False),
    ("strainBackFrames", "int8", "frames", "frames after the departure with the pyramid his platform again while he is in the air", True),
    ("nutLandings", "int8", "", "landings on the platform after the departure", True),
    ("checkedOnGame", "bool", "", "whether the squish cancel was played on the game before it was kept: by a stage on the game, or by a corner stage's replay check", True),
    ("deterministic", "bool", "", "whether the run was made in the search's deterministic mode, so it can be made again from its seed", True),
    ("inputsStored", "bool", "", "whether the row's inputs are in the store", True),
    ("inputsParent", "uint32", "", "the row's parent node in its run's input tree", False),
    ("inputsTail", "binary", "", "the row's own last frames of input, after its parent node's, 4 bytes a frame as in an .m64 file", False),
    ("trackPlatformContact", "bool", "", "whether Mario touched the track platform with the platform's index at 100 or more: one of his collision "
     "checks found a floor, a wall or a ceiling of it, on a frame the stage played up to the squish, or on the squish's frame under one of the "
     "row's pushes; empty where the run kept no record (a stage on the game, or a corner without the platform)", True),
    ("trackPlatformIndex", "int32", "", "the track platform's index on the frame before the squish: how many times it has updated since its last "
     "frame at rest, 0 for a platform that has not started; empty where the run had no platform", False),
    ("xSpeed", "float32", "units a frame", "Mario's velocity along x on the frame before the squish; this and the three after it are empty in a row "
     "of a run made before 2026-12-07", False),
    ("zSpeed", "float32", "units a frame", "Mario's velocity along z on the frame before the squish", False),
    ("xzSpeed", "float32", "units a frame", "Mario's speed over the ground on the frame before the squish: the length of xSpeed and zSpeed. In a "
     "fall it is not fSpd, since a stick held across his facing moves him sideways", False),
    ("xzYaw", "int16", "angle units", "the direction Mario moves in over the ground on the frame before the squish, counted as faceYaw is: the "
     "game's atan2s of zSpeed and xSpeed, 0 with no velocity", False),
    ("squishAction", "uint32", "", "Mario's action on the frame before the squish, squishFrame; the names are in schema.json. Empty in a row "
     "of a run made before 2026-12-08", True),
    ("leaveFirstPerson", "bool", "", "whether Mario left the platform by the C-up NUT spot trick: in first person he began a frame walking "
     "or slowing down at 1 of speed or under, with no floor within 100 under him, so the slowdown stopped him and he fell on that frame with "
     "no step of his own on the ground. His vertical speed at that frame's end, -4, shows it. He need not depart on that frame: the fall's "
     "first frame may be a hover, or land him back on a NUT spot, which drops him again a frame later. "
     "A build from before 2026-12-16 set it for every departure in first person, and those values are corrected. Empty in a row of a run "
     "made before 2026-12-09", True),
]

# The runs table (docs/solutions-database.md, "A run"): one row for each published run.
RUNS = [
    ("run", "string", "", "the run's id: its start time, UTC, and 8 digits of its manifest's SHA-256, so ids sort by time", False),
    ("commit", "string", "", "the commit the official build was made from; empty for a build that is not one", False),
    ("branch", "string", "", "the branch of that commit", False),
    ("exeSha256", "string", "", "the SHA-256 of the bitfs-turn that ran", False),
    ("compiler", "string", "", "the compiler that built it", True),
    ("platform", "string", "", "the system and processor it was built for", True),
    ("game", "string", "", "the game's version: jp or us", True),
    ("dllSha256", "string", "", "the SHA-256 of the game's DLL", True),
    ("movie", "string", "", "the source movie, as a path in the repository", True),
    ("movieSha256", "string", "", "the SHA-256 of the source movie", False),
    ("stage", "string", "", "the stage's name in its config", True),
    ("stageType", "string", "", "the stage's type", True),
    ("startFrame", "int32", "frame", "the frame the stage's inputs start at", False),
    ("seed", "int32", "", "the search's seed", False),
    ("threads", "int16", "", "the search's threads", False),
    ("deterministic", "bool", "", "whether the search ran in its deterministic mode", True),
    ("shots", "int64", "", "the shots the search was given (maxShots)", False),
    ("maxSolutions", "int32", "", "the most solutions the search keeps", False),
    ("inputsStored", "bool", "", "whether the rows' inputs are in the store", True),
    ("pushesStored", "bool", "", "whether the rows' pushes were worked out", True),
    ("pyramid", "int16", "", "the pyramid's object slot", True),
    ("corner", "int8", "", "the corner the oscillations ran in, 1 to 4", True),
    ("edge", "string", "", "the squish edge: x or z, the axis it runs along", True),
    ("targetNx", "float64", "", "the setup's target normal in the config: x", False),
    ("targetNz", "float64", "", "the setup's target normal in the config: z", False),
    ("configSha256", "string", "", "the config, kept once under configs/<sha256>.json", False),
    ("inputSha256", "string", "", "the hand-overs the run started from, kept once under handovers/<sha256>.json", False),
    ("inputRun", "string", "", "the run that made the hand-overs, when that run is published", False),
    ("handOvers", "int32", "", "how many hand-overs the run started from", False),
    ("solutions", "int32", "", "how many squish cancels the run kept", False),
    ("replayedOnGame", "bool", "", "whether the solutions were replayed on the game before they counted (a stage on the corner)", True),
    ("checkedOnGame", "bool", "", "whether the squish cancels were played on the game before they were kept: by a stage on the game, or by a corner stage's replay check", True),
    ("seconds", "float64", "s", "the stage's wall time", False),
    ("frameAdvances", "int64", "", "the frames the stage advanced, over every thread", False),
    ("sweep", "string", "", "the sweep the run belongs to: the sweep's name and the time it started; empty for a run that is not a sweep's", False),
    ("mode", "string", "", "pipeline or targeted; empty until the targeted mode exists", False),
    ("publishedBy", "string", "", "who published it", False),
    ("publishedAt", "string", "", "when, UTC", False),
    ("retracted", "bool", "", "whether it was withdrawn", True),
    ("sweepRun", "string", "", "the run's name in its sweep: its number, the tilt it tested and, in a sweep over the axis difference too, "
     "the difference it set, as 03-t0.6432 or 03-t0.6432-d0.39 (a sweep made before 2026-12-15 has the floor of the run's window after the "
     "number, as 03-w0.63-t0.6432-d0.39); empty for a run that is not a sweep's (a new column goes at the end, as in the squish cancels' "
     "table)", False),
    ("minCrossingAxisDiff", "float64", "", "the least difference between |nX| and |nZ| at a crossing, in the oscillation stage that made the "
     "hand-overs (the config's minCrossingAxisDiff of the ending's input stage; 0: none). The differences a crossing can have lie 0.02 apart, "
     "so the hand-overs have the first of them at or above it, or more. Empty for a run whose manifest does not have it: a run made by a "
     "bitfs-turn from before the column, the first official sweep's (2026-12-08) among them", False),
    ("config", "json", "", "the run's config as JSON, for filters on its settings: the file under configs/ without its comments, // and /* */, "
     "and without its keys that start with _, which bitfs-turn ignores. Empty in a run published before the column until a merge "
     "rewrites the run's row", False),
]

# The input trees (docs/solutions-database.md, "The input tree's table").
INPUTS = [
    ("run", "string", "", "whose tree", False),
    ("node", "uint32", "", "the node's number in its run's tree, from 1; node 0 is the root, the run's start frame", False),
    ("parent", "uint32", "", "the parent node's number, 0 for the root", False),
    ("start", "uint16", "frames", "how many frames after the run's start frame this node's frames begin", False),
    ("frames", "binary", "", "the frames the node adds to its parent, 4 bytes a frame as in an .m64 file", False),
]

# The table of pushes (docs/solutions-database.md, "The table of pushes, and a squish
# cancel's pushes"): a row for every push the ending's probe can make. A squish cancel's
# pushes column lists the rows whose push cancels its squish. One file, bully_pushes.parquet,
# written by the first publish to a store that lacks it.
BULLY_PUSHES = [
    ("push", "uint32", "", "the push's number: its distance's step times 4096, plus its angle's HAU", False),
    ("distanceStep", "int8", "", "which of the 26 push distances, 0 the shortest", False),
    ("distance", "float32", "units", "how far the knockback moves Mario: 52.1 at the shortest, 2.512 more a step, 114.9 at the longest", False),
    ("hau", "uint16", "", "the angle of collision's HAU, the angle divided by 16: 0 to 4095", False),
    ("angle", "int16", "angle units", "the angle of collision, the direction from the bully to Mario, in the game's units: the HAU times 16", False),
]

TABLES = {"squish_cancels": SQUISH_CANCELS, "runs": RUNS, "inputs": INPUTS, "bully_pushes": BULLY_PUSHES}

# The columns dropped from a table, each by the maintainer's decision (docs/solutions-database.md,
# "A dropped column"). The files published before keep their values, and nothing reads them: the
# views and merge leave the column out, schema.json loses it at the next publish, and publish
# takes no metric of that name from a run of an earlier build. leaveCUp said whether C-up was
# held on the input that made the departure frame. That tells nothing: a press changes Mario a
# frame later, and only where it turns the camera's C-up mode on (the maintainer, 2026-12-09).
# leaveFirstPerson says what does.
DROPPED_COLUMNS = {"squish_cancels": ["leaveCUp"]}

# The flags whose stored values are corrected, each by the maintainer's decision
# (docs/solutions-database.md, "A corrected flag"). Such a flag was set by some builds for more
# rows than it means. Its rule is a condition, in SQL, on the row's other columns, each named
# in double quotes: a true value is kept only where the condition holds. A false or an empty
# value stays as it is, so a row is never marked by the rule, and applying the rule twice
# changes nothing. The views apply it to every row they read (squish_cancels_view), publish to
# a run's rows (correct_flags), and merge writes a file again where the rule changes a row of
# it (holding_uncorrected), so that a reader without the rule gets the right values too.
#
# leaveFirstPerson is whether Mario left by the C-up NUT spot trick (the glossary in
# AGENTS.md). A build from before 2026-12-16 set it for every departure in first person, and a
# departure in first person is nearly always a plain step off the edge (the maintainer,
# 2026-12-16). The trick's departure is one of three kinds, which the row's leave tells apart
# from such a step. Either Mario began the departure's frame walking or slowing down at 1 of
# speed or under: faster than that he takes his step first. Or the fall's first frame was a
# hover, so that he departed later, from the air, which no step off an edge does in first
# person. Or that frame landed him back on the top, on a NUT spot, which dropped him again:
# he then departed from the landing that a fall ends in (ACT_FREEFALL_LAND), a NUT spot
# chained from the trick. A leave from that landing can also be no trick at all, and a build
# from before that day would have marked one made in first person. The store on R2 had no
# marked row with that leave: one row had it, from a run before the flag existed.
ACT_WALKING, ACT_DECELERATING, ACT_FREEFALL_LAND, ACT_FLAG_AIR = 0x04000440, 0x0400044A, 0x04000471, 0x00000800  # the game's, as tasfw-core's Sm64.hpp has them
CORRECTED_FLAGS = {"squish_cancels": {
    "leaveFirstPerson": f'("leaveAction" IN ({ACT_WALKING}, {ACT_DECELERATING}) AND abs("leaveSpeed") <= 1) OR ("leaveAction" & {ACT_FLAG_AIR}) != 0 '
                        f'OR "leaveAction" = {ACT_FREEFALL_LAND}',
}}


def corrected_flag(name, condition):
    """A corrected flag's value as an SQL expression: a true kept only where the flag's
    condition holds, a false and an empty value as they are (CORRECTED_FLAGS). It is written
    as the stored flag AND a second part, not as a CASE, which has the same values: DuckDB
    takes a filter on it apart at the AND and gives the stored flag to its scan of the files,
    so a query for the marked rows still skips the row groups that hold none. The second part
    is true for an empty flag, so that an empty flag stays empty and does not become false."""
    return f'("{name}" AND (({condition}) OR "{name}" IS NULL))'


def flag_columns(name, condition):
    """The columns a corrected flag's value is worked out from: the flag itself, and the ones
    its condition names."""
    return {name, *re.findall(r'"(\w+)"', condition)}


def kept_columns(table):
    """What a view takes of a table's files: every column but those dropped from the table.
    DuckDB's COLUMNS with a lambda, since a file published after the drop has no such column,
    and a SELECT * EXCLUDE that names a column no file has is an error."""
    dropped = DROPPED_COLUMNS.get(table)
    if not dropped:
        return "*"
    return f"COLUMNS(lambda c: c NOT IN ({', '.join(sql_text(name) for name in dropped)}))"


def file_columns(table):
    """A table's columns as its files hold them: all of them, but for the squish cancels the
    one the names of their folders give (FOLDER_COLUMNS), whether Mario touched the track
    platform."""
    return [column for column in TABLES[table] if table != "squish_cancels" or column[0] not in FOLDER_COLUMNS]

# The push numbers (BitfsScEndingPushes::Number): a distance's step times ANGLES_PER_STEP,
# plus the angle's HAU, of the probe's PUSH_STEPS distances.
ANGLES_PER_STEP = 4096
PUSH_STEPS = 26
BULLY_PUSHES_FILE = "bully_pushes.parquet"

# The columns the names of the squish cancels' folders give, in the order of the folders
# (docs/solutions-database.md, "The store"): the setup's, which the squish_cancels view adds
# to the table's own, and whether Mario touched the track platform, a column of the table
# whose value is its row's folder (the maintainer, 2026-12-12). The files do not hold them.
# A filter on them reads only the folders whose names pass it, and the database viewer lists
# them as categories. Each numbered kind gets a column with its names beside it,
# <column>Name, from schema.json. Mario's actions are stored as their numbers, and shown in
# hex, as the game's header and the stages' CSVs write them.
SETUP_COLUMNS = {"pyramid": "SMALLINT", "corner": "TINYINT", "edge": "VARCHAR"}
FOLDER_COLUMNS = {**SETUP_COLUMNS, "trackPlatformContact": "BOOLEAN"}
CONTACT = "trackPlatformContact"
ACTION_COLUMNS = ["leaveAction", "squishAction"]
NAMED_COLUMNS = ["approach"] + ACTION_COLUMNS

# The columns' types as DuckDB names them.
DUCKDB_TYPES = {"string": "VARCHAR", "binary": "BLOB", "bool": "BOOLEAN", "int8": "TINYINT", "int16": "SMALLINT", "int32": "INTEGER",
                "int64": "BIGINT", "uint16": "USMALLINT", "uint32": "UINTEGER", "float32": "FLOAT", "float64": "DOUBLE",
                "list<uint32>": "UINTEGER[]", "json": "JSON"}

# The row's state: what bitfs-turn --export-row compares with the game's, bit for bit. Two
# squish cancels of one setup with the same state are duplicates, and the store keeps one of
# them, unless both say whether Mario touched the track platform and the two answers differ
# (publish; docs/solutions-database.md, "Duplicates").
EXPORT_STATE = ["squishFrame", "marioX", "marioY", "marioZ", "fSpd", "ySpeed", "faceYaw", "pyraNormX", "pyraNormY", "pyraNormZ"]


def push_distances():
    """The probe's push distances in its own 32-bit floats (CatchPlacements in
    BitfsScEndingMetrics.cpp): the bully from 0.1 inside its reach of Mario, 63 units at most,
    to 0.1 from his centre, in 25 even steps, and the push 115 less that."""
    import numpy as np
    f = np.float32
    longest, shortest, margin = f(115), f(52), f(0.1)
    farthest = longest - shortest - margin
    nearest = margin
    return [longest - (farthest - (farthest - nearest) * f(step) / f(PUSH_STEPS - 1)) for step in range(PUSH_STEPS)]


def push_macros():
    """Two DuckDB macros that give a push's distance and angle from its number, the values the
    table of pushes has for it: push_distance(push), a FLOAT, and push_angle(push), a SMALLINT.
    A query can then filter a row's list of pushes with list_filter, with no join to the table
    (the maintainer, 2026-12-09). DuckDB runs a join on unnest(pushes) as a join on the lists
    themselves, and on 22 million squish cancels that took about 40 times as long (ROADMAP
    4.7). The
    distances are push_distances()'s, each written as the shortest text that is the same 32-bit
    float, which DuckDB reads to that float exactly."""
    import numpy as np
    texts = ", ".join(sql_text(np.format_float_positional(np.float32(d), unique=True, trim="-")) for d in push_distances())
    hau = f"push::INTEGER % {ANGLES_PER_STEP}"
    return [f"CREATE OR REPLACE MACRO push_distance(push) AS (CAST([{texts}] AS FLOAT[]))[push // {ANGLES_PER_STEP} + 1];",
            f"CREATE OR REPLACE MACRO push_angle(push) AS CAST({hau} * 16 - CASE WHEN {hau} >= {ANGLES_PER_STEP // 2} THEN 65536 ELSE 0 END"
            " AS SMALLINT);"]


# The pyramid on a frame near the squish (the maintainer, 2026-12-13): its normal, the height
# of its top at a point, and the height and the normal's y of its ceiling there, worked out as
# the game works them out, bit for bit, on the assumption that Mario is off the pyramid on
# every frame. Each part of the normal then steps 0.01 toward flat, (0, 1, 0), on each frame. A
# frame is named by its offset from the row's squishFrame, and its values are the ones at the
# frame's start (the maintainer, 2026-12-13), so at 0 they are the row's own: the normal is
# the row's pyraNormX, pyraNormY and pyraNormZ. At 1 the pyramid is the one the squish cancel
# uses: the game moves the pyramid first in every frame, before Mario and the bully, so the
# collision data a frame uses is there at the start of the next frame. A row has a normal from
# its departure on, and none before (docs/solutions-database.md, "The pyramid on a frame").
PYRAMID_HOMES = {84: (-1945, -3225, -715), 83: (-2866, -3225, -715)}  # the two pyramids' slots and homes (BitFsObjects.hpp)
# The pyramid's collision model, as the game's collision data has it
# (bitfs_seg7_collision_inverted_pyramid). Its five corners around its home: the top's four,
# A (+x -z), D (-x -z), B (-x +z) and C (+x +z), and its tip, O, at the home itself, which it
# tilts about. The top's two triangles, ADB and ABC, face up and are floors. Its four sides,
# BDO (-x), OCB (+z), AOD (-z) and OAC (+x), face down and are ceilings. Each list is in the
# order the game loads them. The floor search tests floors from the highest first corner down,
# and the ceiling search tests ceilings from the lowest first corner up; both take those with
# the same first corner in the order loaded (add_surface_to_cell). Both top triangles start at
# A, so the floor search tests them as loaded. Which side the ceiling search tests first
# depends on the tilt. The order matters only on a line that two triangles share: from A to B
# on the top, and from O to a corner of the top between two sides. scripts/sc_db_pyramid_test.py
# reads both orders from the game.
PYRAMID_CORNERS = [(307, 307, -306), (-306, 307, -306), (-306, 307, 307), (307, 307, 307), (0, 0, 0)]
PYRAMID_FLOOR_TRIANGLES = [(0, 1, 2), (0, 2, 3)]
PYRAMID_SIDE_TRIANGLES = [(2, 1, 4), (4, 3, 2), (0, 4, 1), (4, 0, 3)]
PYRAMID_MOST_STEPS = 201  # steps that take any part of a normal from -1 to 1 or back, and one more
AXES = ("x", "y", "z")


def pyramid_macros():
    """The DuckDB macros for the pyramid on a frame near the squish, made with the views in every
    session, as push_macros are:

    - pyramid_step(v, goal): one frame of one part of the normal, the game's
      approach_by_increment(goal, v, 0.01f): v moved 0.01 toward goal, or to goal from nearer.
    - pyramid_step_back(w, goal): the frame before: the one value that pyramid_step takes to w.
      NULL where no value does, or more than one: at the goal itself, which every value within
      0.01 of it steps to, and on the few 32-bit floats that no float steps to.
    - pyramid_steps(v, goal, frames): that many frames on, or back for a negative number.
    - pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, frameOffset):
      the normal at the start of the frame frameOffset frames after squishFrame, a STRUCT(x, y,
      z) of FLOATs, from a row's columns: at 0 the row's pyraNormX, pyraNormY and pyraNormZ, at
      1 the pyramid the squish cancel uses. NULL below departureFrame - squishFrame, the offset
      of the first frame that starts with Mario off the pyramid, and where a step back has no
      one value.
    - pyramid_flat_frame_offset(pyraNormX, pyraNormY, pyraNormZ): the offset of the first frame
      that starts with the normal flat.
    - pyramid_floor_height(pyramid, normal, x, z): the height of the top at the point, as the
      game's find_floor works it out. The top's corners go through the matrix the game makes
      from the normal (mtxf_align_terrain_normal), each corner's place is cut to whole units,
      and the top's two triangles are made from those (read_surface_data). The point is cut
      to whole units too, as find_floor cuts it, and the first triangle that holds it gives
      the height. NULL where neither does. find_floor's other two tests are left out: it
      takes a floor only up to 78 units above the height it searches from, and it takes
      the lava, the static floor, where that is higher than the top.
    - pyramid_ceil_height(pyramid, normal, x, z): the height of the pyramid's ceiling at the
      point, as the game's find_ceil works it out: the side under the top that holds the
      point, made as the top's triangles are. A side counts as a ceiling as the game counts
      one, with its normal's y under -0.01. Where two sides hold the point, the one the
      ceiling search tests first gives the height. NULL where no side holds it, which is
      where the top is not over the point. find_ceil's other tests are left out: it takes
      no ceiling more than 78 units below the height it searches from, and it takes the
      lowest of all the ceilings over the point, the level's and its objects' among them.
    - pyramid_ceil_normal_y(pyramid, normal, x, z): the y of that ceiling's normal, the
      side's that gives pyramid_ceil_height; NULL where it is.
    - pyramid_floor_triangles(pyramid, normal): the top's two triangles as the game stores them:
      each corner's x1 to z3, the normal nx, ny and nz, and the originOffset.
    - pyramid_ceil_triangles(pyramid, normal): the four sides, as pyramid_floor_triangles gives
      the top's, each with its index, its place in the order the game loads them, in the
      order the ceiling search tests them in.

    pyramid is the pyramid's slot, the column of that name. The normal is any STRUCT with x, y
    and z, such as pyramid_normal's. x and z are any numbers, such as constants. Every value
    goes through the game's 32-bit floats and integers, operation by operation in the game's
    order, so the result is the game's to the bit: scripts/sc_db_pyramid_test.py compares
    them with the game's own pyramid frame by frame.

    DuckDB has no let: a value is named by a list of one element mapped with a lambda
    (let). Each such level doubles the time DuckDB takes to plan a query that uses the macro,
    so pyramid_floor_height has six, and works out the small values inline instead: with the
    twenty-odd levels its first form had, a query of ten rows took 47 s, all of it planning.
    It takes 50 ms to plan now, and filters a million rows in about 0.5 s on 32 threads
    (docs/viewers.md, "What it costs"). The ceiling's macros have the same six levels: the
    side the ceiling search takes is the least of the sides that hold the point, by their
    first corner's height and then their index (list_min), which needs no lambda."""
    def f32(text):
        return f"CAST({text} AS FLOAT)"

    def let(value, name, body):
        return f"list_transform([{value}], lambda {name}:\n  {body})[1]"

    def unit(v):
        """vec3f_normalize of a triple of expressions: each part times 1.0f / sqrtf(x*x + y*y + z*z)"""
        inverse = f"({f32(1)} / {f32(f'sqrt(({v[0]} * {v[0]} + {v[1]} * {v[1]}) + {v[2]} * {v[2]})')})"
        return "{" + ", ".join(f"'{a}': {c} * {inverse}" for a, c in zip(AXES, v)) + "}"

    def cross(a, b):
        """vec3f_cross of two triples of expressions"""
        return (f"({a[1]} * {b[2]} - {b[1]} * {a[2]})", f"({a[2]} * {b[0]} - {b[2]} * {a[0]})",
                f"({a[0]} * {b[1]} - {b[0]} * {a[1]})")

    def s16(v):
        """(s16) of a float as the game's x64 code makes it: cut to a 32-bit integer, whose low 16 bits are kept"""
        whole = (f"CASE WHEN isnan({v}) OR {v} >= 2147483648 OR {v} < -2147483648 THEN -2147483648 "
                 f"ELSE CAST(trunc({v}) AS BIGINT) END")
        return f"((({whole}) + 32768) & 65535) - 32768"

    inc = f32("0.01")
    step = (f"CREATE OR REPLACE MACRO pyramid_step(v, goal) AS CASE WHEN v <= goal THEN "
            f"(CASE WHEN goal - v < {inc} THEN goal ELSE v + {inc} END) "
            f"WHEN goal - v > -{inc} THEN goal ELSE v - {inc} END;")
    # The value a step comes from is within two floats of w less the step: the values it could
    # be are tried, and kept when exactly one of them steps to w.
    down, up = f32("'-infinity'"), f32("'infinity'")
    tried = ["pyr_s", f"nextafter(pyr_s, {down})", f"nextafter(pyr_s, {up})",
             f"nextafter(nextafter(pyr_s, {down}), {down})", f"nextafter(nextafter(pyr_s, {up}), {up})"]
    steps_to_w = [f"pyramid_step({c}, goal) = w" for c in tried]
    found = " + ".join(f"CAST({s} AS INTEGER)" for s in steps_to_w)
    which = "CASE " + " ".join(f"WHEN {s} THEN {c}" for s, c in zip(steps_to_w, tried)) + " END"
    step_back = ("CREATE OR REPLACE MACRO pyramid_step_back(w, goal) AS CASE WHEN w <> goal THEN "
                 + let(f"CASE WHEN w < goal THEN w - {inc} ELSE w + {inc} END", "pyr_s", f"CASE WHEN {found} = 1 THEN {which} END")
                 + " END;")
    steps = ("CREATE OR REPLACE MACRO pyramid_steps(v, goal, frames) AS CASE WHEN frames >= 0 "
             f"THEN list_reduce(range(frames), lambda pyr_v, pyr_i: pyramid_step(pyr_v, {f32('goal')}), {f32('v')}) "
             f"ELSE list_reduce(range(-frames), lambda pyr_v, pyr_i: pyramid_step_back(pyr_v, {f32('goal')}), {f32('v')}) END;")
    normal = ("CREATE OR REPLACE MACRO pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, frameOffset) AS "
              "CASE WHEN frameOffset >= departureFrame - squishFrame THEN "
              + let("{'x': pyramid_steps(pyraNormX, 0, frameOffset), 'y': pyramid_steps(pyraNormY, 1, frameOffset), "
                    "'z': pyramid_steps(pyraNormZ, 0, frameOffset)}", "pyr_n",
                    "CASE WHEN pyr_n.x IS NOT NULL AND pyr_n.y IS NOT NULL AND pyr_n.z IS NOT NULL THEN pyr_n END")
              + " END;")
    # The steps a part takes to its goal, counted by stepping it until it is there.
    counted = {a: (f"list_reduce(range({PYRAMID_MOST_STEPS}), lambda pyr_s, pyr_i: CASE WHEN pyr_s.v = {f32(goal)} THEN pyr_s "
                   f"ELSE {{'v': pyramid_step(pyr_s.v, {f32(goal)}), 'n': pyr_s.n + 1}} END, {{'v': {f32(column)}, 'n': 0}})")
               for a, column, goal in (("x", "pyraNormX", 0), ("y", "pyraNormY", 1), ("z", "pyraNormZ", 0))}
    flat = ("CREATE OR REPLACE MACRO pyramid_flat_frame_offset(pyraNormX, pyraNormY, pyraNormZ) AS "
            + let("{" + ", ".join(f"'{a}': {counted[a]}" for a in AXES) + "}", "pyr_c",
                  "CASE WHEN pyr_c.x.v = 0 AND pyr_c.y.v = 1 AND pyr_c.z.v = 0 THEN greatest(pyr_c.x.n, pyr_c.y.n, pyr_c.z.n) END")
            + ";")

    # A set of the pyramid's triangles on the frame, one level for each step of the game's:
    # create_transform_from_normals (mtxf_align_terrain_normal, yaw 0), whose rows are left, up
    # and forward, made in that order; the corners the triangles use through it
    # (transform_object_vertices); the triangles' cross products and unit normals
    # (read_surface_data). The point, cut as find_floor and find_ceil cut it, goes in with the
    # corners. The triangles are t0, t1 and on, in the order of the list they come from.
    n = tuple(f"CAST(pyr_a.n.{a} AS FLOAT)" for a in AXES)
    u, l, f = (tuple(f"{name}.{a}" for a in AXES) for name in ("pyr_u", "pyr_l", "pyr_f"))
    home = {"x": f32(" ".join(["CASE pyr_a.p"] + [f"WHEN {p} THEN {h[0]}" for p, h in PYRAMID_HOMES.items()] + ["END"])),
            "y": f32(PYRAMID_HOMES[84][1]), "z": f32(PYRAMID_HOMES[84][2])}

    def corner(k):
        return tuple(f"pyr_w.{a}{k}" for a in AXES)

    def made(triangles, body):
        used = sorted({k for t in triangles for k in t})
        corners = [f"'{a}{k}': CAST(trunc((({f32(vx)} * {l[i]} + {f32(vy)} * {u[i]}) + {f32(vz)} * {f[i]}) + {home[a]}) AS INTEGER)"
                   for k in used for vx, vy, vz in [PYRAMID_CORNERS[k]] for i, a in enumerate(AXES)]
        corners += [f"'px': {s16('pyr_a.x')}", f"'pz': {s16('pyr_a.z')}"]
        products, normals = [], []
        for i, t in enumerate(triangles):
            (x1, y1, z1), (x2, y2, z2), (x3, y3, z3) = (corner(k) for k in t)
            products += [f"'t{i}x': {f32(f'({y2} - {y1}) * ({z3} - {z2}) - ({z2} - {z1}) * ({y3} - {y2})')}",
                         f"'t{i}y': {f32(f'({z2} - {z1}) * ({x3} - {x2}) - ({x2} - {x1}) * ({z3} - {z2})')}",
                         f"'t{i}z': {f32(f'({x2} - {x1}) * ({y3} - {y2}) - ({y2} - {y1}) * ({x3} - {x2})')}"]
            c = tuple(f"pyr_c.t{i}{a}" for a in AXES)
            size = f"CAST(1::DOUBLE / CAST({f32(f'sqrt(({c[0]} * {c[0]} + {c[1]} * {c[1]}) + {c[2]} * {c[2]})')} AS DOUBLE) AS FLOAT)"
            normals += [f"'t{i}{a}': {ci} * {size}" for a, ci in zip(AXES, c)]
        levels = [(unit(n), "pyr_u"), (unit(cross(u, (f32(0), f32(0), f32(1)))), "pyr_l"), (unit(cross(l, u)), "pyr_f"),
                  ("{" + ", ".join(corners) + "}", "pyr_w"), ("{" + ", ".join(products) + "}", "pyr_c"),
                  ("{" + ", ".join(normals) + "}", "pyr_t")]
        for value, name in reversed(levels):
            body = let(value, name, body)
        return body

    def offset(i, t):
        x1, y1, z1 = corner(t[0])
        return f"-((pyr_t.t{i}x * {f32(x1)} + pyr_t.t{i}y * {f32(y1)}) + pyr_t.t{i}z * {f32(z1)})"

    def holds(t, side):
        """The point is over the triangle by find_floor's tests (side ">=") or find_ceil's ("<=")."""
        (x1, _, z1), (x2, _, z2), (x3, _, z3) = (corner(k) for k in t)
        x, z = "pyr_w.px", "pyr_w.pz"
        return (f"({z1} - {z}) * ({x2} - {x1}) - ({x1} - {x}) * ({z2} - {z1}) {side} 0 AND "
                f"({z2} - {z}) * ({x3} - {x2}) - ({x2} - {x}) * ({z3} - {z2}) {side} 0 AND "
                f"({z3} - {z}) * ({x1} - {x3}) - ({x3} - {x}) * ({z1} - {z3}) {side} 0")

    def height_of(i, t):
        return f"-(({f32('pyr_w.px')} * pyr_t.t{i}x + pyr_t.t{i}z * {f32('pyr_w.pz')}) + {offset(i, t)}) / pyr_t.t{i}y"

    def listed(i, t):
        fields = [f"'{a}{j + 1}': pyr_w.{a}{k}" for j, k in enumerate(t) for a in AXES]
        fields += [f"'n{a}': pyr_t.t{i}{a}" for a in AXES] + [f"'originOffset': {offset(i, t)}"]
        return fields

    known = f"pyr_a.p IN ({', '.join(str(p) for p in PYRAMID_HOMES)}) AND pyr_a.n IS NOT NULL"
    at_point = "{'p': pyramid, 'n': normal, 'x': CAST(x AS FLOAT), 'z': CAST(z AS FLOAT)}"
    no_point = f"{{'p': pyramid, 'n': normal, 'x': {f32(0)}, 'z': {f32(0)}}}"

    def macro(head, args, triangles, body):
        return f"CREATE OR REPLACE MACRO {head} AS " + let(args, "pyr_a", f"CASE WHEN {known} THEN {made(triangles, body)} END") + ";"

    tops = PYRAMID_FLOOR_TRIANGLES
    first = ("CASE " + " ".join(f"WHEN {holds(t, '>=')} AND pyr_t.t{i}y <> 0 THEN {height_of(i, t)}" for i, t in enumerate(tops))
             + " END")
    height = macro("pyramid_floor_height(pyramid, normal, x, z)", at_point, tops, first)
    triangles = macro("pyramid_floor_triangles(pyramid, normal)", no_point, tops,
                      "[" + ", ".join("{" + ", ".join(listed(i, t)) + "}" for i, t in enumerate(tops)) + "]")
    # The ceiling search's side: of the sides that are ceilings and hold the point, the one with
    # the lowest first corner, and of those the first loaded. A side is a ceiling, as
    # add_surface_to_cell sorts it, while its normal's y, in 64 bits, is under -0.01.
    sides = PYRAMID_SIDE_TRIANGLES
    ceiling = ("list_min([" + ", ".join(
        f"CASE WHEN CAST(pyr_t.t{i}y AS DOUBLE) < CAST(-0.01 AS DOUBLE) AND {holds(t, '<=')} "
        f"THEN {{'k': pyr_w.y{t[0]}, 'i': {i}, 'h': {height_of(i, t)}, 'ny': pyr_t.t{i}y}} END" for i, t in enumerate(sides)) + "])")
    ceil_height = macro("pyramid_ceil_height(pyramid, normal, x, z)", at_point, sides, f"{ceiling}.h")
    ceil_normal_y = macro("pyramid_ceil_normal_y(pyramid, normal, x, z)", at_point, sides, f"{ceiling}.ny")
    ordered = ("list_transform(list_sort([" + ", ".join(
        f"{{'k': pyr_w.y{t[0]}, 'i': {i}, 't': {{'index': {i}, {', '.join(listed(i, t))}}}}}" for i, t in enumerate(sides))
        + "]), lambda pyr_s: pyr_s.t)")
    ceil_triangles = macro("pyramid_ceil_triangles(pyramid, normal)", no_point, sides, ordered)
    return [step, step_back, steps, normal, flat, height, ceil_height, ceil_normal_y, triangles, ceil_triangles]


def query_macros():
    """Every macro a query on the store can use: the pushes' (push_macros) and the pyramid's
    (pyramid_macros)."""
    return push_macros() + pyramid_macros()


def bully_pushes_rows():
    """The table of pushes as lists of its columns' values, in the order of the numbers."""
    distances = push_distances()
    rows = {name: [] for name, *_ in BULLY_PUSHES}
    for step in range(PUSH_STEPS):
        for hau in range(ANGLES_PER_STEP):
            rows["push"].append(step * ANGLES_PER_STEP + hau)
            rows["distanceStep"].append(step)
            rows["distance"].append(float(distances[step]))
            rows["hau"].append(hau)
            rows["angle"].append(hau * 16 - (65536 if hau >= 2048 else 0))
    return rows


# --- the tool's own environment ---------------------------------------------------------

def bootstrap(script=None, modules=()):
    """Return if the packages import, DuckDB 2 among them, and the modules the calling script
    needs besides; else make scripts/.sc_db-venv, or install what its requirements gained,
    and run the script (this one unless another is named) again from it. The database viewer
    (analysis/db_viewer.py) runs in this environment too. The database viewer's release has its
    packages packed in, and makes no environment (ROADMAP 4.52)."""
    if FROZEN:
        return
    script = Path(script or __file__).resolve()
    try:
        import importlib
        import boto3  # noqa: F401
        import certifi  # noqa: F401
        import duckdb
        import numpy  # noqa: F401
        import pyarrow  # noqa: F401
        for module in modules:
            importlib.import_module(module)
        if int(duckdb.__version__.split(".")[0]) >= 2:
            return
    except ImportError:
        pass
    if os.environ.get("SC_DB_NO_BOOTSTRAP"):
        raise SystemExit(f"{script.name} needs duckdb 2, pyarrow, numpy, boto3 and certifi{''.join(', ' + m for m in modules)} "
                         "(SC_DB_NO_BOOTSTRAP is set, so nothing is installed)")
    python = VENV / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    # Started by pythonw, with no console, as the database viewer's launcher starts it.
    windowed = os.name == "nt" and Path(sys.executable).stem.lower() == "pythonw"
    requirements = REQUIREMENTS.read_text(encoding="utf-8")
    installed = VENV / "requirements.installed"  # what pip last installed; a start with the same file skips pip
    current = python.exists() and installed.exists() and installed.read_text(encoding="utf-8") == requirements
    if current and Path(sys.prefix).resolve() == VENV.resolve():
        raise SystemExit(f"{VENV} lacks its packages; delete it and start {script.name} again")
    if not current and windowed:
        # The install is shown: the script starts again in a console, which this start lacks.
        console = python if python.exists() else Path(sys.executable).with_name("python.exe")
        raise SystemExit(subprocess.call([str(console), str(script)] + sys.argv[1:]))
    if not current:
        if not python.exists():
            if sys.version_info < (3, 11):
                raise SystemExit(f"{script.name} makes its environment with the Python it is started with, and DuckDB 2 needs 3.11 or later; "
                                 f"start it once with a newer one (on Windows: py -3.12 {script.relative_to(ROOT).as_posix()} ...)")
            print(f"{script.name}: making its environment, {VENV} (first start only)", file=sys.stderr)
            subprocess.run([sys.executable, "-m", "venv", str(VENV)], check=True)
        subprocess.run([str(python), "-m", "pip", "install", "--quiet", "--disable-pip-version-check", "-r", str(REQUIREMENTS)], check=True)
        installed.write_text(requirements, encoding="utf-8")
    runner = VENV / "Scripts" / "pythonw.exe" if windowed else python  # with no console, the environment's pythonw
    raise SystemExit(subprocess.call([str(runner), str(script)] + sys.argv[1:]))


# --- small helpers ------------------------------------------------------------------------

def sha256_file(path):
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 22), b""):
            digest.update(chunk)
    return digest.hexdigest()


def git(*args, binary=False):
    result = subprocess.run(["git", "-C", str(ROOT)] + list(args), capture_output=True)
    if result.returncode != 0:
        return None
    return result.stdout if binary else result.stdout.decode("utf-8").strip()


def utc_now():
    return datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def refuse(message):
    raise SystemExit("refused: " + message)


def duckdb_connect(database=":memory:"):
    """A DuckDB connection, as every command opens one. In the database viewer's release,
    DuckDB loads its extension for r2://, httpfs, from the release's own folder, which the
    release was packed with, and downloads none. Its home folder and the files it spills to
    disk are in the data folder. Without that, DuckDB would download httpfs into the user's
    home folder at its first read of R2, and spill into the folder it was started from
    (ROADMAP 4.52). In a clone, DuckDB's own defaults."""
    import duckdb
    if not FROZEN:
        return duckdb.connect(database)
    return duckdb.connect(database, config={
        "extension_directory": str(Path(getattr(sys, "_MEIPASS")) / "duckdb_extensions"),
        "autoinstall_known_extensions": False,
        "home_directory": str(DATA / "duckdb"),
        "secret_directory": str(DATA / "duckdb" / "secrets"),
        "temp_directory": str(DATA / "tmp" / "duckdb"),
    })


def release_file(commit, name):
    """A file of the release of a commit's official build, as bytes: bitfs-turn.exe, or
    bitfs-turn.exe.sha256, which holds its SHA-256. None when the commit has no release."""
    import urllib.error
    import urllib.request
    url = f"{OFFICIAL_RELEASES}/bitfs-turn-{commit}/{name}"
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "sc_db"}), timeout=120) as response:
            return response.read()
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return None
        raise SystemExit(f"cannot download the official build, {url}: {error}")
    except urllib.error.URLError as error:
        raise SystemExit(f"cannot download the official build, {url}: {error.reason}")


def official_build(commit):
    """The official build of a commit: bitfs-turn.exe from the commit's release, downloaded
    once into build/releases/<commit>/. None when the commit has no release."""
    exe = BUILDS / commit / OFFICIAL_EXE
    if not exe.exists():
        data = release_file(commit, OFFICIAL_EXE)
        if data is None:
            return None
        exe.parent.mkdir(parents=True, exist_ok=True)
        temporary = exe.with_name(exe.name + ".tmp")
        temporary.write_bytes(data)
        os.replace(temporary, exe)
    return exe


def strip_comments(text):
    """A bitfs-turn config's text without its // and /* */ comments, which bitfs-turn allows
    and Python's json does not."""
    out = []
    i, n = 0, len(text)
    while i < n:
        if text[i] == '"':
            j = i + 1
            while j < n and text[j] != '"':
                j += 2 if text[j] == "\\" else 1
            out.append(text[i:j + 1])
            i = j + 1
        elif text.startswith("//", i):
            end = text.find("\n", i)
            i = n if end < 0 else end
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            i = n if end < 0 else end + 2
        else:
            out.append(text[i])
            i += 1
    return "".join(out)


def run_id(started_at, manifest_bytes):
    """The run's id: its start time, UTC, and 8 digits of its manifest's SHA-256, so ids sort
    by time and can be file names (docs/solutions-database.md, "A run")."""
    when = datetime.datetime.strptime(started_at, "%Y-%m-%dT%H:%M:%SZ")
    return when.strftime("%Y%m%d-%H%M%S-") + hashlib.sha256(manifest_bytes).hexdigest()[:8]


# --- a solutions file, a solution at a time -------------------------------------------------

class _JsonStream:
    """JSON values read one at a time from a large file: a run's solutions file is over a
    gigabyte of indented JSON, too much to load whole."""

    def __init__(self, stream):
        self._stream = stream
        self._buffer = ""
        self._pos = 0
        self._ended = False
        self._decoder = json.JSONDecoder()

    def _more(self):
        chunk = self._stream.read(1 << 22)
        if not chunk:
            self._ended = True
            return False
        self._buffer = self._buffer[self._pos:] + chunk
        self._pos = 0
        return True

    def peek(self):
        """The next character that is not white space, or '' at the end."""
        while True:
            while self._pos < len(self._buffer) and self._buffer[self._pos] in " \t\r\n":
                self._pos += 1
            if self._pos < len(self._buffer):
                return self._buffer[self._pos]
            if not self._more():
                return ""

    def take(self, expected):
        found = self.peek()
        if found not in expected:
            raise ValueError(f"solutions file: expected one of {expected!r}, found {found!r}")
        self._pos += 1
        return found

    def value(self):
        self.peek()
        while True:
            try:
                value, end = self._decoder.raw_decode(self._buffer, self._pos)
            except json.JSONDecodeError:
                if self._more():
                    continue
                raise
            if end == len(self._buffer) and not self._ended and self._more():
                continue  # a number at the buffer's end may go on in the next chunk
            self._pos = end
            return value


def read_solution_set(path, on_solution):
    """Call on_solution with each solution of a solutions file (SolutionSet's JSON) in order,
    and return the file's other fields."""
    fields = {}
    with open(path, encoding="utf-8") as stream:
        reader = _JsonStream(stream)
        reader.take("{")
        if reader.peek() == "}":
            return fields
        while True:
            key = reader.value()
            reader.take(":")
            if key == "solutions":
                reader.take("[")
                if reader.peek() == "]":
                    reader.take("]")
                else:
                    while True:
                        on_solution(reader.value())
                        if reader.take(",]") == "]":
                            break
            else:
                fields[key] = reader.value()
            if reader.take(",}") == "}":
                return fields


# --- the input tree -------------------------------------------------------------------------

def shared_frames(a, b):
    """How many whole frames two rows' inputs share from their start."""
    low, high = 0, min(len(a), len(b)) // 4
    while low < high:
        middle = (low + high + 1) // 2
        if a[:middle * 4] == b[:middle * 4]:
            low = middle
        else:
            high = middle - 1
    return low


def build_tree(inputs):
    """A run's input tree from its rows' inputs, bytes of 4 a frame (docs/solutions-database.md,
    "The input tree's table"). Returns the nodes, (parent, start, frames) for node 1 on, and
    each row's parent node and tail.

    A node is where the inputs of two rows part, or where one row's inputs end partway
    through another's. Sorted, the inputs that share the most frames are neighbours, and a
    row's inputs come before any that go on from them, so the tree is built by comparing
    each row's inputs with the ones before them in that order. The nodes are numbered so
    that a node comes after its parent."""
    order = sorted(range(len(inputs)), key=inputs.__getitem__)
    # The tree as it is built, index 0 the root: each node's depth in frames, its parent, and
    # the place in `order` of the first row through it.
    depth, parent, first = [0], [-1], [0]
    row_node = [0] * len(inputs)
    path = [0]  # the nodes from the root to the previous row's end
    previous = None
    for place, row in enumerate(order):
        data = inputs[row]
        length = len(data) // 4
        shared = 0 if previous is None else shared_frames(previous, data)
        popped = -1
        while depth[path[-1]] > shared:
            popped = path.pop()
        if depth[path[-1]] < shared:
            # The two part partway through the frames that lead to `popped`: a new node
            # where they part, between `popped` and its parent.
            node = len(depth)
            depth.append(shared)
            parent.append(path[-1])
            first.append(first[popped])
            parent[popped] = node
            path.append(node)
        if depth[path[-1]] == length:
            row_node[row] = path[-1]  # the same inputs as the row before
        else:
            node = len(depth)
            depth.append(length)
            parent.append(path[-1])
            first.append(place)
            path.append(node)
            row_node[row] = node
        previous = data

    has_child = [False] * len(depth)
    for node in range(1, len(depth)):
        has_child[parent[node]] = True
    kept = sorted((node for node in range(1, len(depth)) if has_child[node]), key=lambda node: (first[node], depth[node]))
    number = {0: 0}
    for i, node in enumerate(kept):
        number[node] = i + 1
    nodes = []
    for node in kept:
        start = depth[parent[node]]
        nodes.append((number[parent[node]], start, inputs[order[first[node]]][start * 4:depth[node] * 4]))
    row_parent, row_tail = [], []
    for row, node in enumerate(row_node):
        if has_child[node] or node == 0:
            row_parent.append(number[node])
            row_tail.append(b"")
        else:
            row_parent.append(number[parent[node]])
            row_tail.append(inputs[row][depth[parent[node]] * 4:])
    return nodes, row_parent, row_tail


def rebuild_inputs(nodes, parent, tail):
    """A row's inputs from its run's tree: the nodes from the root to its parent, in order of
    start, then its tail. `nodes` maps a node's number to (parent, start, frames). Each
    node's frames have to begin where the ones before them end."""
    chain = []
    node = parent
    while node != 0:
        if node not in nodes:
            raise ValueError(f"the tree has no node {node}")
        up, start, frames = nodes[node]
        chain.append((node, start, frames))
        node = up
    data = bytearray()
    for node, start, frames in reversed(chain):
        if start * 4 != len(data):
            raise ValueError(f"node {node} starts {start} frames in, but the frames before it end at {len(data) // 4}")
        data += frames
    return bytes(data + tail)


# --- this machine's settings and the key file -----------------------------------------------

def user_folder():
    """The folder of the user's own files of the tool, the settings and the key file: tasfw in
    the place each system keeps such files. In the database viewer's release, its data folder
    (ROADMAP 4.52)."""
    if FROZEN:
        return DATA
    if os.name == "nt":
        folder = Path(os.environ.get("APPDATA") or Path.home() / "AppData" / "Roaming")
    elif sys.platform == "darwin":
        folder = Path.home() / "Library" / "Application Support"
    else:
        folder = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config")
    return folder / "tasfw"


def settings_path():
    """The file of this machine's settings of the tool and of the database viewer, the user's
    own: SC_DB_SETTINGS, else sc_db.json in user_folder()."""
    if os.environ.get("SC_DB_SETTINGS"):
        return Path(os.environ["SC_DB_SETTINGS"])
    return user_folder() / "sc_db.json"


def key_file_path():
    """The key file, which holds the key for R2 (r2_key): SC_DB_KEY_FILE, else sc_db_keys.json
    in user_folder(). A file of its own, apart from the settings, which the tool rewrites and
    which people and agents open to look at the list of mirrors."""
    if os.environ.get("SC_DB_KEY_FILE"):
        return Path(os.environ["SC_DB_KEY_FILE"])
    return user_folder() / "sc_db_keys.json"


def read_settings():
    """This machine's settings: "mirrors", the folders mirror made, and "viewerStore", the
    store last chosen in the database viewer. Empty before the first is kept."""
    path = settings_path()
    try:
        settings = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        return {}
    except ValueError as error:
        raise SystemExit(f"{path}, this machine's settings of the solutions database, is not JSON ({error}): mend it or delete it")
    if not isinstance(settings, dict):
        raise SystemExit(f"{path}, this machine's settings of the solutions database, is not a JSON object: mend it or delete it")
    return settings


def change_settings(change):
    """Replaces the settings with change(the settings), written whole and at once."""
    path = settings_path()
    settings = change(read_settings())
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(json.dumps(settings, indent=1) + "\n", encoding="utf-8")
    os.replace(temporary, path)


def listed_once(folders):
    """The folders in their order, each once: two names of one folder are one."""
    seen = set()
    kept = []
    for folder in folders:
        name = os.path.normcase(os.path.normpath(folder))
        if name not in seen:
            seen.add(name)
            kept.append(folder)
    return kept


# --- the store ------------------------------------------------------------------------------

DEFAULT_STORE = "r2://sm64-bitfs-squish-cancels"  # the bucket of "Setting up the store on R2" (docs/solutions-database.md)
KEY_FIELDS = ("accountId", "accessKeyId", "secretAccessKey")  # a bucket's key in the key file: its account's id, and its token's key id and secret
ASK_ABOVE = 20.0  # dollars a month on R2 (the maintainer, 2026-12-04): an upload that leaves the price over it is asked about even with --yes
BALANCED = ["probeNormX", "probeNormZ", "edgeAlong", "fSpd", "faceYaw"]  # the columns of the squish cancels' order
MERGE_FILE_BYTES = 1 << 30  # merge writes files of about this size (docs/solutions-database.md, "Growth")
KEEP_REPLACED_HOURS = 24  # a file a merge replaced stays this long, for the readers and the syncs of mirrors that read the manifest before

# The layout of the squish cancels' folders (docs/solutions-database.md, "The store"), the
# number the manifest keeps as "store". The first had a folder for each setup. The second,
# since 2026-12-12, has inside each a folder for each answer on the track platform:
# trackPlatformContact=true, =false and =NULL, the last for a run that kept no record of it
# (the maintainer). migrate moves a store or a mirror from the first to the second, and every
# other command refuses the first (refuse_other_layout). Every command but mirror --delete
# refuses a layout newer than this one (refuse_newer_layout), which this sc_db.py does not
# know how to read (ROADMAP 4.52). An sc_db.py from before that day is
# not stopped from writing to a store in the second layout (the maintainer, 2026-12-12). Its
# publish puts the run's file in the setup's folder, and DuckDB then refuses to read the
# store; migrate repairs it (the maintainer, the same day).
LAYOUT = 2
# How DuckDB reads the squish cancels' files: the columns of FOLDER_COLUMNS from the names of
# their folders, with their types.
FOLDER_OPTIONS = (", hive_partitioning = true, hive_types = {"
                  + ", ".join(f"'{column}': {kind}" for column, kind in FOLDER_COLUMNS.items()) + "}")


def r2_key(bucket, location):
    """The key for a bucket on R2, from the key file: its accountId, accessKeyId and
    secretAccessKey. No environment variable holds it (the maintainer, 2026-12-12): every
    program the user starts would get a copy, and the names would clash with other projects'.
    The user makes the file, in an editor or with the database viewer's Key... (save_r2_key).
    On Linux and macOS it is refused while other users can read it, as ssh refuses such a key;
    on Windows the folder it is in is the user's alone."""
    path = key_file_path()
    template = json.dumps({bucket: {"accountId": "<the account's id>", "accessKeyId": "<the token's Access Key ID>",
                                    "secretAccessKey": "<the token's Secret Access Key>"}}, indent=2)
    try:
        mode = path.stat().st_mode
    except FileNotFoundError:
        private = "" if os.name == "nt" else f", and make it yours alone with  chmod 600 {path}"
        raise SystemExit(f"the store at {location} needs a key for R2, and there is no key file at {path}. Make it with this text, "
                         f"the key's values in place of the <...>{private} (README.md, \"The solutions database\"):\n{template}\n"
                         "Or save the key with Key... in the database viewer's store window. A mirror needs no key: give its "
                         "folder as the store") from None
    if os.name != "nt" and mode & 0o077:
        raise SystemExit(f"{path}, the key file, can be read by other users of this machine: make it yours alone with  chmod 600 {path}")
    keys = read_key_file(path)
    if bucket not in keys:
        raise SystemExit(f"the store at {location} needs a key for R2, and {path}, the key file, has none for the bucket {bucket}. "
                         f"Add one, the key's values in place of the <...>:\n{template}\n"
                         "Or save it with Key... in the database viewer's store window")
    key = whole_key(keys, bucket)
    if key is None:
        raise SystemExit(f"the key for the bucket {bucket} in {path} needs {', '.join(KEY_FIELDS[:-1])} and {KEY_FIELDS[-1]}, "
                         "each a text that is not empty")
    return key


def read_key_file(path):
    """The keys in the key file at path, by bucket. The file is a JSON object, and may begin
    with a byte order mark, which PowerShell writes; anything else is refused."""
    try:
        keys = json.loads(path.read_text(encoding="utf-8-sig"))
    except ValueError as error:
        raise SystemExit(f"{path}, the key file, is not JSON ({error}): mend it") from None
    if not isinstance(keys, dict):
        raise SystemExit(f"{path}, the key file, is not a JSON object with a key for each bucket: mend it")
    return keys


def whole_key(keys, bucket):
    """A bucket's key among the key file's keys, its values in the order of KEY_FIELDS; None
    when the file has none for the bucket, or one without a text for each field."""
    key = keys.get(bucket)
    if not isinstance(key, dict) or not all(isinstance(key.get(field), str) and key[field] for field in KEY_FIELDS):
        return None
    return tuple(key[field] for field in KEY_FIELDS)


def save_r2_key(bucket, key):
    """Writes a bucket's key into the key file, its values in the order of KEY_FIELDS, and
    returns the file's path. The file's keys for other buckets stay. This is for the database
    viewer's Key..., which saves a key only once R2 takes it (the maintainer, 2026-12-12); no
    command of the tool writes the file. The file is written whole and at once, and on Linux
    and macOS it is the user's alone (0600) before the key is in it. A file that cannot be
    read is refused, since it may hold keys the user wants to keep."""
    path = key_file_path()
    try:
        keys = read_key_file(path)
    except FileNotFoundError:
        keys = {}
    keys[bucket] = dict(zip(KEY_FIELDS, key))
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    descriptor = os.open(temporary, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(descriptor, "w", encoding="utf-8") as file:
        if os.name != "nt":
            os.fchmod(file.fileno(), 0o600)  # a file left by an earlier save keeps the mode it was made with
        file.write(json.dumps(keys, indent=2) + "\n")
    os.replace(temporary, path)
    return path


def key_values():
    """The values of every key in the key file, each with its field's name, the longest
    first; none when the file cannot be read. redact reads them whatever store the process
    opened: a child's output can hold a key that the process itself never read."""
    try:
        keys = json.loads(key_file_path().read_text(encoding="utf-8-sig"))
        found = [(value, field) for key in keys.values() if isinstance(key, dict)
                 for field, value in key.items() if field in KEY_FIELDS and isinstance(value, str) and len(value) >= 8]
    except (OSError, ValueError, AttributeError):
        return []
    return sorted(found, key=lambda pair: -len(pair[0]))


def redact(text, typed=()):
    """Text with each value of the key file's keys replaced by its field's name,
    <secretAccessKey> and the like, for every message the tool prints. An error from boto3 or
    DuckDB can hold the account's id in an address, and a statement that failed can hold the
    key. typed adds values that are not in the file, each with its name: a key typed into the
    database viewer's Key... and not saved yet."""
    text = str(text)
    found = key_values() + [(value, name) for value, name in typed if len(value) >= 8]
    for value, field in sorted(found, key=lambda pair: -len(pair[0])):
        text = text.replace(value, f"<{field}>")
    return text


def sql_text(value):
    """A string as an SQL literal."""
    return "'" + str(value).replace("'", "''") + "'"


def kept_rows(retracted, replaced_rows):
    """The condition the squish cancels' rows are kept on, in the views and in a merge: not a
    retracted run's, and not a row the manifest lists as replaced (replacedRows; publish).
    None when it keeps every row."""
    conditions = [f"run NOT IN ({', '.join(sql_text(run) for run in retracted)})"] if retracted else []
    replaced = {}
    for entry in replaced_rows:
        replaced.setdefault(entry["run"], set()).update(entry["ordinals"])
    conditions += [f"NOT (run = {sql_text(run)} AND ordinal IN ({', '.join(str(o) for o in sorted(ordinals))}))"
                   for run, ordinals in sorted(replaced.items())]
    return " AND ".join(conditions) or None


def table_files(table, paths, missing=(), options=""):
    """A table's rows from some of its files, as the views read them: the columns that none of
    the files has added, NULL in every row (missing, as (name, kind) pairs), and the columns
    dropped from the table left out (DROPPED_COLUMNS). With no files, as when no run stores its
    inputs, no rows but the table's columns, the squish cancels' in the view's order: those of
    the files, then those the names of the files' folders give (FOLDER_COLUMNS)."""
    if not paths:
        columns = [f"NULL::{DUCKDB_TYPES[kind]} AS {name}" for name, kind, _, _, _ in file_columns(table)]
        if table == "squish_cancels":
            columns += [f"NULL::{kind} AS {name}" for name, kind in FOLDER_COLUMNS.items()]
        return f"(SELECT {', '.join(columns)} WHERE false)"
    files = f"read_parquet([{', '.join(sql_text(path) for path in paths)}], union_by_name = true{options})"
    added = "".join(f", NULL::{DUCKDB_TYPES[kind]} AS {name}" for name, kind in missing)
    if not added and not DROPPED_COLUMNS.get(table):
        return files
    return f"(SELECT {kept_columns(table)}{added} FROM {files})"


def missing_columns(connection, table, paths):
    """The columns of a table that none of the files has, as (name, kind) pairs: DuckDB reads
    the files' footers for them. A column the names of the folders give is never missing."""
    if not paths:
        return []
    have = {name for name, *_ in connection.execute(f"DESCRIBE SELECT * FROM {table_files(table, paths)}").fetchall()}
    return [(name, kind) for name, kind, _, _, _ in file_columns(table) if name not in have]


def squish_cancels_view(paths, names, rows_kept=None, missing=(), corrected=True):
    """The squish cancels' view as a query over some of the table's files: their rows that
    rows_kept passes (kept_rows), every column of the table (table_files), those of
    FOLDER_COLUMNS from the names of the files' folders, and beside each numbered kind a
    column of its names, <column>Name, from schema.json's names. DuckDB opens only the files
    whose folders' names pass a filter on those columns. The store's view is this over all its
    files; a sync of a mirror reads the files that hold runs new to the mirror through it.
    The corrected flags have their corrected values (CORRECTED_FLAGS). That names their
    columns, so `missing` has to list the ones no file has; corrected is False for a view
    made before those are known, which is never read."""
    def named(column):
        table = names.get(column)
        if not table:
            return f"NULL::VARCHAR AS {column}Name"
        whens = " ".join(f"WHEN {int(value)} THEN '{name}'" for value, name in sorted(table.items(), key=lambda item: int(item[0])))
        return f"CASE {column} {whens} END AS {column}Name"

    flags = ", ".join(f'{corrected_flag(name, condition)} AS "{name}"' for name, condition in CORRECTED_FLAGS["squish_cancels"].items())
    return ("SELECT *" + (f" REPLACE ({flags})" if corrected else "") + ", " + ", ".join(named(column) for column in NAMED_COLUMNS)
            + " FROM " + table_files("squish_cancels", paths, missing, FOLDER_OPTIONS)
            + (f" WHERE {rows_kept}" if rows_kept else ""))


def runs_view(paths, retracted=(), missing=()):
    """The runs' view as a query over some of the table's files: every column of the table
    (table_files), with the retracted runs marked. The store's view is this over all its
    files. A mirror's filter may ask the runs table about a row's run, as the database
    viewer's New mirror... writes a filter on the runs' settings, so a sync of a mirror
    applies the filter with this view beside the rows, over the runs table it copied."""
    listed = ", ".join(sql_text(run) for run in retracted)
    marked = f"SELECT * REPLACE (coalesce(retracted, false) OR run IN ({listed}) AS retracted)" if retracted else "SELECT *"
    return f"{marked} FROM {table_files('runs', paths, missing)}"


def empty_manifest():
    return {"store": LAYOUT, "tables": {name: [] for name in TABLES}, "retracted": [], "replaced": [], "replacedRows": []}


def refuse_newer_layout(manifest, location):
    """Refuses a store or a mirror whose manifest is of a layout newer than this sc_db.py's
    (LAYOUT above). It does not know that layout's folders: it would read some of the squish
    cancels or none, and a command that writes the manifest would put the older layout's
    number back. A newer sc_db.py reads it, as does a newer release of the database viewer,
    which runs this file (ROADMAP 4.52)."""
    if manifest.get("store", 1) > LAYOUT:
        this = "this release of the database viewer" if FROZEN else "this sc_db.py"
        newer = ("A newer release of the database viewer reads it" if FROZEN else
                 "A newer sc_db.py reads it (git pull), as does a newer release of the database viewer")
        refuse(f"{location} is in a newer layout than {this} reads: its manifest says layout {manifest['store']}, and {this} "
               f"reads layout {LAYOUT}. {newer}")


def refuse_other_layout(manifest, location):
    """Refuses a store or a mirror whose manifest is not of this sc_db.py's layout (LAYOUT
    above): one of the first layout of the squish cancels' folders, which migrate moves to the
    second, or one of a newer layout (refuse_newer_layout). A manifest without the layout's
    number is of the first."""
    refuse_newer_layout(manifest, location)
    if manifest.get("store", 1) < LAYOUT:
        # The release has no sc_db.py to run: Move to the new layout, in its store window, runs
        # migrate on a mirror (ROADMAP 4.52).
        this = "this release of the database viewer" if FROZEN else "this sc_db.py"
        move = ("Move to the new layout, in the store window, moves a mirror to the new layout" if FROZEN else
                f"sc_db.py migrate --store {quoted_folder(location)} moves it to the new layout")
        refuse(f"{location} is in the first layout of the squish cancels' folders, a folder for each setup, which {this} "
               f"does not read: since 2026-12-12 each setup's folder has a folder for each answer on the track platform. "
               f"{move} (docs/solutions-database.md, \"The store\")")


def open_store(location=None):
    """The store at a location: r2://<bucket>[/<folder>] for one on R2, else a folder on a disk,
    a mirror among them. Without one, the environment variable SC_DB_STORE, else the store on
    R2 (docs/solutions-database.md, "The store")."""
    location = str(location or os.environ.get("SC_DB_STORE") or DEFAULT_STORE)
    if location.startswith("r2://"):
        return R2Store(location)
    if "://" in location:
        raise SystemExit(f"{location}: a store is r2://<bucket>[/<folder>], or a folder on a disk")
    return FolderStore(location)


class Store:
    """A store, wherever it is (docs/solutions-database.md, "The store"). Its two JSON files,
    the manifest, which lists the files that are live in each table, and the schema, are read
    whole and replaced whole, and only if nobody replaced them since they were read. Its data
    files are added and never changed. A subclass says where the bytes are: FolderStore on a
    disk, R2Store on R2."""

    def manifest(self):
        """The store's manifest; an empty one for a store with none yet. Refuses a store or a
        mirror in the first layout of the squish cancels' folders, or in a newer layout
        (refuse_other_layout)."""
        manifest = self.read_json("manifest.json")[0] or empty_manifest()
        refuse_other_layout(manifest, self.location)
        manifest.setdefault("retracted", [])
        manifest.setdefault("replaced", [])
        manifest.setdefault("replacedRows", [])
        return manifest

    def schema(self):
        return self.read_json("schema.json")[0] or {"tables": {}, "names": {}}

    def read_json(self, name):
        """A JSON file of the store and its version, which replace() checks; (None, None) when
        the file is not there."""
        data, version = self.read(name)
        return (json.loads(data), version) if data is not None else (None, None)

    def change_json(self, name, change):
        """Replaces a JSON file of the store with change(its value), which may refuse. The file is
        replaced only if nobody replaced it after it was read; else it is read and changed
        again. So two publishes at once both get their runs in, unless change refuses.
        publish's change refuses when the other publish added a run to the same setup,
        since its check for duplicates did not see that run's rows
        (docs/solutions-database.md, "Duplicates")."""
        while True:
            value, version = self.read_json(name)
            new = change(value)
            if self.replace(name, (json.dumps(new, indent=1) + "\n").encode("utf-8"), version):
                return new

    def mirror_of(self):
        """The store this folder is a mirror of, or None. A mirror is only read: publish, merge
        and retract go to the store itself."""
        return self.manifest().get("mirrorOf")

    def writable(self):
        """Refuses a mirror as the store to change."""
        if self.mirror_of():
            refuse(f"{self.location} is a mirror of {self.mirror_of()}, made by sc_db.py mirror, and is only read. Give --store {self.mirror_of()}")
        return self

    def published_runs(self):
        return {run for entry in self.manifest()["tables"].get("runs", []) for run in entry["runs"]}

    def open_statements(self, printable=False, missing=None, manifest=None, schema=None):
        """What opens the store in DuckDB: the key and the settings for R2 (printable puts
        placeholders where the key goes), a view over each table's live files, and the
        macros on the pushes and on the pyramid (query_macros). The views
        leave out the rows of the retracted runs, and the runs view marks those runs. The
        squish cancels' view also leaves out the rows the manifest lists as replaced
        (replacedRows; publish). The views are made from the store's manifest and schema as
        they are now, or from the ones given, as make_views gives the ones it made them from.
        missing gives, for each table, the columns that none of its files has, as make_views
        finds them. They are added to the view, NULL in every row. Without it the squish
        cancels' flags are not corrected (squish_cancels_view): make_views makes such views
        only to find those columns. None when the store has no runs."""
        manifest = manifest or self.manifest()
        corrected = missing is not None
        missing = missing or {}
        if not manifest["tables"].get("runs"):
            return None
        names = (schema or self.schema()).get("names", {})
        retracted = sorted({entry["run"] for entry in manifest["retracted"]})
        listed = ", ".join(sql_text(run) for run in retracted)

        def files(table):
            return [self.path(entry["path"]) for entry in manifest["tables"].get(table, [])]

        keep = f" WHERE run NOT IN ({listed})" if retracted else ""
        statements = [f"-- The solutions database at {self.location} (docs/solutions-database.md, \"Filtering\")."]
        if printable and isinstance(self, R2Store):
            statements.append("-- Your key goes in place of the three <...>: the values of those names for this bucket in your key file.")
        statements += self.duckdb_settings(printable)
        statements += [
            f"CREATE OR REPLACE VIEW runs AS {runs_view(files('runs'), retracted, missing.get('runs', ()))};",
            "CREATE OR REPLACE VIEW squish_cancels AS " + squish_cancels_view(
                files("squish_cancels"), names, kept_rows(retracted, manifest["replacedRows"]), missing.get("squish_cancels", ()), corrected) + ";",
            f"CREATE OR REPLACE VIEW inputs AS SELECT * FROM {table_files('inputs', files('inputs'), missing.get('inputs', ()))}{keep};",
            f"CREATE OR REPLACE VIEW bully_pushes AS SELECT * FROM {table_files('bully_pushes', files('bully_pushes'), missing.get('bully_pushes', ()))};",
            *query_macros(),
        ]
        return "\n".join(statements)

    def view_files(self, table):
        """The files a table's view reads, as DuckDB names them, from the manifest the views were
        made from, and whether the view's rows are all of the files' rows: not when rows of
        retracted runs are in them, or replaced rows, which the view leaves out."""
        manifest = getattr(self, "opened", None) or self.manifest()
        left_out = {entry["run"] for entry in manifest["retracted"]}
        if table == "squish_cancels":
            left_out |= {entry["run"] for entry in manifest.get("replacedRows", [])}
        entries = manifest["tables"].get(table, [])
        return [self.path(entry["path"]) for entry in entries], not any(set(entry["runs"]) & left_out for entry in entries)

    def connect(self):
        """A DuckDB connection with the store's views (make_views)."""
        connection = duckdb_connect()
        self.make_views(connection)
        return connection

    def make_views(self, connection, manifest=None):
        """Makes the store's views on a connection, from its manifest as it is now unless one is
        given, and keeps the manifest and the schema they were made from (opened,
        opened_schema), which view_files and refresh go by. DuckDB gives a view the columns its
        files have. A column of the table that none of them has, as one added to this script
        since the store's last publish, is then added to the view as NULL: the views are made
        again with it, and with the squish cancels' flags corrected, which needs their columns
        in the view. The files' footers are cached by then, so that fetches nothing."""
        manifest = manifest or self.manifest()
        schema = self.schema()
        statements = self.open_statements(manifest=manifest, schema=schema)
        if statements is None:
            raise SystemExit(f"the store at {self.location} has no runs yet" if self.exists("manifest.json")
                             else f"there is no store at {self.location}: it has no manifest.json")
        connection.execute(statements)
        missing = {}
        for table, columns in TABLES.items():
            have = {name for name, *_ in connection.execute(f"DESCRIBE {table}").fetchall()}
            lacking = [(name, kind) for name, kind, _, _, _ in columns if name not in have]
            if lacking:
                missing[table] = lacking
        connection.execute(self.open_statements(missing=missing, manifest=manifest, schema=schema))
        self.missing, self.opened, self.opened_schema = missing, manifest, schema

    def refresh(self, connection):
        """Makes the views on a connection again when the store's manifest has changed since
        they were made: a publish, a merge or a retraction, or for a mirror a sync. So a query
        reads the store as it is when the query runs (the maintainer, 2026-12-09: a query on R2
        reads the store as it is). True when the views were made again. Reading the manifest is
        one request to R2, and nothing more is read when it has not changed."""
        manifest = self.manifest()
        if manifest == getattr(self, "opened", None):
            return False
        self.make_views(connection, manifest)
        return True


class FolderStore(Store):
    """A store in a folder on a disk: one a publisher keeps there, or a mirror of the store on
    R2 (mirror below). A folder has one writer at a time."""

    size_label = "the store"

    def __init__(self, location):
        self.root = Path(location).resolve()
        self.location = str(self.root)

    def read(self, name):
        path = self.root / name
        if not path.exists():
            return None, None
        data = path.read_bytes()
        return data, hashlib.sha256(data).hexdigest()

    def replace(self, name, data, version):
        path = self.root / name
        current = path.read_bytes() if path.exists() else None
        if (None if current is None else hashlib.sha256(current).hexdigest()) != version:
            return False
        path.parent.mkdir(parents=True, exist_ok=True)
        temporary = path.with_name(path.name + ".tmp")
        temporary.write_bytes(data)
        os.replace(temporary, path)
        return True

    def exists(self, name):
        return (self.root / name).exists()

    def add(self, name, source, overwrite=False):
        """Copies a file in under its name in the store; False, and nothing copied, when the
        store has a file of that name already, unless overwrite."""
        target = self.root / name
        if target.exists() and not overwrite:
            return False
        target.parent.mkdir(parents=True, exist_ok=True)
        temporary = target.with_name(target.name + ".tmp")
        shutil.copyfile(source, temporary)
        os.replace(temporary, target)
        return True

    def fetch(self, name, target):
        shutil.copyfile(self.root / name, target)

    def delete(self, names):
        for name in names:
            (self.root / name).unlink(missing_ok=True)

    def size(self):
        """The store's bytes: every file in its folder but a publish's staging, which the first
        builds kept there."""
        if not self.root.exists():
            return 0
        return sum(path.stat().st_size for path in self.root.rglob("*")
                   if path.is_file() and not path.relative_to(self.root).parts[0].startswith(".staging-"))

    def path(self, name):
        return (self.root / name).as_posix()

    def duckdb_settings(self, printable=False):
        return ["SET parquet_metadata_cache = true;"]


class R2Store(Store):
    """The store on R2, r2://<bucket>[/<folder>] (docs/solutions-database.md, "The host:
    Cloudflare R2"). The key is a reader's or a publisher's, the bucket's in the key file
    (r2_key), and is never printed; key gives another, its values in the order of KEY_FIELDS,
    as the database viewer's Key... does to check a key before saving it. DuckDB reads the
    tables; boto3 reads and writes the files, with R2's conditional writes: a data file is
    written only where there is none, and the manifest and the schema only if they did not
    change since they were read."""

    size_label = "the bucket"

    def __init__(self, location, key=None):
        rest = location[len("r2://"):].strip("/")
        self.bucket, _, self.prefix = rest.partition("/")
        if not self.bucket:
            raise SystemExit(f"{location}: no bucket; the store on R2 is r2://<bucket>[/<folder>]")
        self.location = f"r2://{rest}"
        if key is None:
            self.account, self.key_id, self.secret = r2_key(self.bucket, self.location)
            self.whose = f"the key for the bucket {self.bucket} in {key_file_path()}"
        else:
            self.account, self.key_id, self.secret = key
            self.whose = "the key given"
        self._client = None

    def key(self, name):
        return f"{self.prefix}/{name}" if self.prefix else name

    @property
    def client(self):
        if self._client is None:
            self._client = self.new_client(attempts=5)
        return self._client

    def new_client(self, attempts):
        """A boto3 client of the bucket's account with the key, which makes each request up to
        attempts times."""
        import boto3
        from botocore.config import Config
        # Checksums only where a request needs one: R2 does not take the ones boto3 adds to
        # every upload since 1.36.
        return boto3.client("s3", endpoint_url=f"https://{self.account}.r2.cloudflarestorage.com", region_name="auto",
                            aws_access_key_id=self.key_id, aws_secret_access_key=self.secret,
                            config=Config(retries={"max_attempts": attempts, "mode": "standard"},
                                          request_checksum_calculation="when_required",
                                          response_checksum_validation="when_required"))

    @staticmethod
    def status(error):
        return error.response.get("ResponseMetadata", {}).get("HTTPStatusCode")

    def read(self, name):
        from botocore.exceptions import ClientError
        try:
            answer = self.client.get_object(Bucket=self.bucket, Key=self.key(name))
        except ClientError as error:
            if self.status(error) == 404:
                return None, None
            self.refused(error, name)
            raise
        return answer["Body"].read(), answer["ETag"]

    def put(self, name, body, condition):
        """One upload; False when R2 refuses it for its condition (412)."""
        from botocore.exceptions import ClientError
        try:
            self.client.put_object(Bucket=self.bucket, Key=self.key(name), Body=body, **condition)
        except ClientError as error:
            if self.status(error) == 412:
                return False
            self.refused(error, name, writing=True)
            raise
        return True

    def refused(self, error, name, writing=False):
        """R2's refusals of the key, said plainly (refusal). Any other error is left to the
        caller."""
        why = self.refusal(error, writing)
        if why is not None:
            raise SystemExit(f"R2 refused to {'write' if writing else 'read'} {name} at {self.location} with {self.whose}. {why}")

    def refusal(self, error, writing=False):
        """Why R2 refused the key, in words, from its answer; None for an answer that is not
        about the key. R2 answers 401 to an Access Key ID it does not know in the account the
        Account ID names, 403 SignatureDoesNotMatch to a Secret Access Key that is not the
        token's, and 403 AccessDenied to a key that may not do this: one for other buckets, or
        a reader's that tries to write (measured 2026-12-12)."""
        status = self.status(error)
        if status == 401:
            return ("R2 knows no token with the key's Access Key ID in the account its Account ID names: one of the two is "
                    "wrong, or the token was deleted")
        if error.response.get("Error", {}).get("Code") == "SignatureDoesNotMatch":
            return "R2 knows the key's Access Key ID, but its Secret Access Key is not that token's"
        if status == 403 and writing:
            return "The key may only read: publishing, merging and retracting need the publisher's key"
        if status == 403:
            return f"The key may not read the bucket {self.bucket}: its token is for other buckets, or the account has no such bucket"
        return None

    def check(self):
        """Whether R2 takes the key: None when it does, else why not, in words that hold none
        of the key's values. It reads one byte of the store's manifest, a manifest that is not
        there being no refusal, and tries once: a wrong Account ID is then said in a second,
        where the five tries of the commands take several. For the database viewer's Key...,
        which saves a key only once R2 takes it (the maintainer, 2026-12-12)."""
        from botocore.exceptions import BotoCoreError, ClientError, EndpointConnectionError, SSLError
        if not re.fullmatch(r"[A-Za-z0-9-]+", self.account):
            return "That Account ID cannot be right: an account's id has only letters and digits."
        try:
            answer = self.new_client(attempts=1).get_object(Bucket=self.bucket, Key=self.key("manifest.json"), Range="bytes=0-0")
        except SSLError:
            return ("R2 made no secure connection to the address of that Account ID, so the Account ID is most likely wrong. "
                    "It is the id that the R2 page of Cloudflare's dashboard shows for the account.")
        except EndpointConnectionError:
            return "R2 could not be reached. Is this machine online?"
        except ClientError as error:
            code = error.response.get("Error", {}).get("Code")
            if code in ("NoSuchKey", "InvalidRange"):
                return None
            if code == "NoSuchBucket":
                return f"The account of that Account ID has no bucket {self.bucket}."
            why = self.refusal(error)
            if why is not None:
                return why + "."
            return self.hidden(f"R2 answered {self.status(error)} {code}: {error.response.get('Error', {}).get('Message')}")
        except (BotoCoreError, ValueError) as error:
            return self.hidden(f"R2 could not be asked: {error}")
        answer["Body"].close()
        return None

    def hidden(self, text):
        """Text with the key's values replaced by their names, a key given among them."""
        return redact(text, [(self.account, "Account ID"), (self.key_id, "Access Key ID"), (self.secret, "Secret Access Key")])

    def replace(self, name, data, version):
        return self.put(name, data, {"IfMatch": version} if version else {"IfNoneMatch": "*"})

    def exists(self, name):
        from botocore.exceptions import ClientError
        try:
            self.client.head_object(Bucket=self.bucket, Key=self.key(name))
        except ClientError as error:
            if self.status(error) == 404:
                return False
            self.refused(error, name)
            raise
        return True

    def add(self, name, source, overwrite=False):
        with open(source, "rb") as body:
            return self.put(name, body, {} if overwrite else {"IfNoneMatch": "*"})

    def fetch(self, name, target):
        from botocore.exceptions import ClientError
        try:
            self.client.download_file(self.bucket, self.key(name), str(target))
        except ClientError as error:
            self.refused(error, name)
            raise

    def delete(self, names):
        from botocore.exceptions import ClientError
        names = list(names)
        for start in range(0, len(names), 1000):
            try:
                answer = self.client.delete_objects(Bucket=self.bucket, Delete={"Objects": [{"Key": self.key(name)} for name in names[start:start + 1000]],
                                                                                "Quiet": True})
            except ClientError as error:
                self.refused(error, names[start], writing=True)
                raise
            if answer.get("Errors"):
                first = answer["Errors"][0]
                raise SystemExit(f"R2 did not delete {len(answer['Errors'])} file(s) at {self.location}, {first.get('Key')} among them: "
                                 f"{first.get('Code')} {first.get('Message')}")

    def size(self):
        """The bucket's bytes, every file in it, a store in a folder of the bucket or not: what
        R2 bills for."""
        from botocore.exceptions import ClientError
        total = 0
        try:
            for page in self.client.get_paginator("list_objects_v2").paginate(Bucket=self.bucket):
                total += sum(item["Size"] for item in page.get("Contents", []))
        except ClientError as error:
            self.refused(error, "the bucket's list of files")
            raise
        return total

    def path(self, name):
        return f"r2://{self.bucket}/{self.key(name)}"

    def duckdb_settings(self, printable=False):
        """The key, and the settings of docs/solutions-database.md, "Filtering": the files never
        change, so DuckDB keeps what it fetched and asks no file whether it changed; at most 8
        requests at once; and on Windows a certificate bundle, for duckdb-httpfs issue #470."""
        if printable:
            key_id, secret, account = "'<accessKeyId>'", "'<secretAccessKey>'", "'<accountId>'"
        else:
            key_id, secret, account = sql_text(self.key_id), sql_text(self.secret), sql_text(self.account)
        settings = [f"CREATE OR REPLACE SECRET sc_db (TYPE r2, KEY_ID {key_id}, SECRET {secret}, ACCOUNT_ID {account});",
                    "SET enable_http_metadata_cache = true;", "SET parquet_metadata_cache = true;", "SET httpfs_connection_caching = true;",
                    "SET validate_external_file_cache = 'NO_VALIDATION';", "SET async_threads = 8;"]
        if os.name == "nt":
            import certifi
            settings.append(f"SET ca_cert_file = {sql_text(Path(certifi.where()).as_posix())};")
        return settings


# --- publish ----------------------------------------------------------------------------------

def find_run_manifest(where):
    path = Path(where)
    if path.is_file():
        return path
    candidates = []
    for manifest in sorted((path / "solutions").glob("*.run.json")):
        if json.loads(manifest.read_text(encoding="utf-8")).get("stageType") == "sc-ending":
            candidates.append(manifest)
    if len(candidates) == 1:
        return candidates[0]
    if not candidates:
        raise SystemExit(f"{path / 'solutions'} has no ending stage's run manifest (<stage>.run.json, which bitfs-turn writes beside the stage's solutions)")
    raise SystemExit("more than one ending stage's run manifest; name one: " + ", ".join(str(c) for c in candidates))


# wafel v0.8.1's libsm64, JP: the build docs/libsm64.md calls pinned, which every local test
# has run on. A run made on it publishes like one on bitfs-sbb's builds (the maintainer,
# 2026-12-04; docs/solutions-database.md, "Which game builds a run may be made on").
WAFEL_V081_JP_SHA256 = "5d08997dbf6d33ad3acc33896a81f0e387f41dd30d2a33ad34040ca56f9f1c64"


def accepted_dll_hashes():
    """The game builds a published run may be made on, by their SHA-256: the unlocked builds
    scripts/unlock_libsm64.py pins, which are bitfs-sbb's, and wafel v0.8.1's JP build."""
    sys.path.insert(0, str(ROOT / "scripts"))
    try:
        import unlock_libsm64
    finally:
        sys.path.pop(0)
    return {build["unlocked"] for build in unlock_libsm64.BUILDS.values()} | {WAFEL_V081_JP_SHA256}


def action_names():
    """Mario's action names by value, from the copied game header (scripts/action_names.py)."""
    sys.path.insert(0, str(ROOT / "scripts"))
    try:
        import action_names as source
    finally:
        sys.path.pop(0)
    return {value: name for name, value in source.actions(source.SOURCE.read_text(encoding="utf-8").splitlines())}


def approach_names():
    """The ending's approaches by number, from the enum in Scattershot_BitfsScEnding.hpp."""
    header = (ROOT / "tasfw-scripts" / "inc" / "Scattershot_BitfsScEnding.hpp").read_text(encoding="utf-8")
    match = re.search(r"enum class Approach\s*\{([^}]*)\}", header)
    if not match:
        raise SystemExit("cannot find the enum Approach in Scattershot_BitfsScEnding.hpp")
    return {i: name.strip() for i, name in enumerate(match.group(1).split(",")) if name.strip()}


def run_files(manifest_path, manifest):
    """The run's solutions file and the hand-overs it read: beside its manifest, where
    bitfs-turn writes them, so a run's solutions folder can be moved or copied before it is
    published. Each is checked against the hash the manifest records."""
    folder = manifest_path.parent
    record = manifest.get("input")
    return folder / f"{manifest['stage']}.json", (folder / f"{record['stage']}.json" if record else None)


def check_run(manifest, inputs_mode, solutions, handovers):
    """Every refusal publish makes before reading the solutions (docs/solutions-database.md,
    "Publishing"). Returns the movie's path in the repository."""
    if manifest.get("stageType") != "sc-ending":
        refuse(f"stage \"{manifest.get('stage')}\" is a {manifest.get('stageType')} stage; only an ending's squish cancels are published")
    if not manifest.get("setup"):
        refuse("the run manifest has no setup (pyramid, corner, edge)")
    if not solutions.exists():
        refuse(f"{solutions}, the run's solutions file, is gone. publish removes it once the run is in a store with its inputs, so the "
               "run may be in another store than this one")
    if sha256_file(solutions) != manifest["solutions"]["sha256"]:
        refuse(f"{solutions} is not the solutions file the run wrote: it has changed since")
    if manifest["solutions"]["count"] == 0:
        refuse("the run kept no squish cancel")
    if handovers and (not handovers.exists() or sha256_file(handovers) != manifest["input"]["sha256"]):
        refuse(f"{handovers}, the hand-overs the run started from, is gone or has changed since the run")

    # The game: bitfs-sbb's unlocked build or wafel v0.8.1's.
    if manifest["dll"]["sha256"] not in accepted_dll_hashes():
        refuse(f"the run's game DLL ({manifest['dll']['path']}, SHA-256 {manifest['dll']['sha256'][:12]}...) is neither an unlocked "
               "build that scripts/unlock_libsm64.py pins nor wafel v0.8.1's")

    # The build: the official build of the commit it names, the file of the commit's release
    # (docs/solutions-database.md, "Which builds may publish").
    commit = manifest.get("commit")
    if not commit:
        refuse("the run was made by a local build of bitfs-turn, which names no commit. publish takes the runs of the official build, "
               "CI's build of a pushed commit (README.md, \"The official build\")")
    official = official_build(commit)
    if official is None:
        refuse(f"commit {commit} has no official build: there is no release bitfs-turn-{commit}. The official build is made on every push to "
               "master, and by hand for a branch (README.md, \"The official build\")")
    if sha256_file(official) != manifest["exe"]["sha256"]:
        refuse(f"the bitfs-turn that made the run is not the official build of commit {commit[:12]}: its SHA-256 is "
               f"{manifest['exe']['sha256'][:12]}..., the release's {sha256_file(official)[:12]}...")

    # The movie: the file committed under that path at the run's commit.
    movie = Path(manifest["movie"]["path"]).resolve()
    try:
        relative = movie.relative_to(ROOT).as_posix()
    except ValueError:
        refuse(f"the movie {movie} is not in the repository, so a reader cannot get it")
    if git("cat-file", "-e", f"{commit}^{{commit}}") is None:
        refuse(f"commit {commit} is not in this repository, so the run's movie cannot be checked against it: fetch it first (git fetch)")
    committed = git("show", f"{commit}:{relative}", binary=True)
    if committed is None:
        refuse(f"the movie {relative} is not committed at {commit[:12]}")
    if hashlib.sha256(committed).hexdigest() != manifest["movie"]["sha256"]:
        refuse(f"the movie the run played is not the file committed as {relative} at {commit[:12]}")

    if inputs_mode == "none" and not manifest.get("deterministic"):
        refuse("--inputs none leaves no way back to the movies of a run that is not deterministic")
    return relative


def collect_rows(manifest, solutions_file):
    """The run's squish cancels as typed columns and their inputs as bytes, read from its
    solutions file, every refusal checked on the way. The pushes column is in the columns:
    each solution's list, or None for every row of a run that did not work them out."""
    import numpy as np

    start_frame = manifest["startFrame"]
    metric_columns = [c for c in SQUISH_CANCELS if c[0] not in
                      ("run", "ordinal", "pushes", "deterministic", "checkedOnGame", "inputsStored", "inputsParent", "inputsTail")]
    known = {c[0] for c in metric_columns}
    values = {c[0]: [] for c in metric_columns}
    inputs = []
    pushes_stored = bool(manifest.get("pushesStored"))
    pushes = []
    distances = push_distances()

    def take(solution):
        ordinal = len(inputs)
        frames = solution.get("frames", [])
        metrics = solution.get("metrics", {})
        unknown = set(metrics) - known - set(DROPPED_COLUMNS["squish_cancels"])  # a run of an earlier build has the dropped ones
        if unknown:
            refuse(f"solution {ordinal} has metrics with no column in sc_db.py: {', '.join(sorted(unknown))}")
        pushes.append(check_pushes(ordinal, solution.get("pushes"), metrics, pushes_stored, distances))
        array = np.asarray(frames, dtype=np.int64).reshape(-1, 4)
        if len(array) and not np.array_equal(array[:, 0], start_frame + np.arange(len(array))):
            gap = int(np.flatnonzero(array[:, 0] != start_frame + np.arange(len(array)))[0])
            refuse(f"solution {ordinal}'s inputs do not run without a gap from frame {start_frame}: its input {gap} is for frame "
                   f"{int(array[gap, 0])}, not {start_frame + gap}")
        if metrics.get("squishFrame") != start_frame + len(array):
            refuse(f"solution {ordinal}'s inputs end at frame {start_frame + len(array) - 1}, not on the frame before its squish ({metrics.get('squishFrame')})")
        packed = np.empty(len(array), dtype=[("buttons", ">u2"), ("x", "i1"), ("y", "i1")])
        packed["buttons"] = array[:, 1]
        packed["x"] = array[:, 2]
        packed["y"] = array[:, 3]
        inputs.append(packed.tobytes())
        for name in values:
            values[name].append(metrics.get(name))

    fields = read_solution_set(solutions_file, take)
    if fields.get("startFrame") != start_frame or fields.get("type") != "sc-ending":
        refuse("the solutions file's stage or start frame is not the manifest's")
    if len(inputs) != manifest["solutions"]["count"]:
        refuse(f"the solutions file has {len(inputs)} solutions, the manifest says {manifest['solutions']['count']}")

    columns = {}
    for name, kind, _, _, _ in metric_columns:
        columns[name] = typed_column(name, kind, values[name])
    columns["pushes"] = pushes
    return columns, inputs


def correct_flags(table, data):
    """The corrected flags of a table (CORRECTED_FLAGS) in rows gathered for a publish, as
    lists of the columns' values: each flag's list is replaced by its corrected values.
    DuckDB works them out, so a publish applies the very rule the views do. Returns how many
    values each flag's rule changed."""
    import pyarrow as pa
    kinds = {name: kind for name, kind, _, _, _ in TABLES[table]}
    changed = {}
    for name, condition in CORRECTED_FLAGS.get(table, {}).items():
        read = sorted(flag_columns(name, condition))
        staged = pa.table({**{column: pa.array(data[column], type=arrow_type(kinds[column])) for column in read},
                           "_row": pa.array(range(len(data[name])), type=pa.int64())})
        connection = duckdb_connect()
        connection.register("staged", staged)
        values = [value for (value,) in connection.execute(f"SELECT {corrected_flag(name, condition)} FROM staged ORDER BY _row").fetchall()]
        connection.close()
        changed[name] = sum(1 for old, new in zip(data[name], values) if old != new)
        data[name] = values
    return changed


def check_pushes(ordinal, pushes, metrics, stored, distances):
    """A solution's pushes as publish stores them, refused unless they are what bitfs-turn
    writes: in a run that worked them out (its manifest's pushesStored), each solution's
    numbers in the table of pushes, ascending and none twice, as many as its pushCount, and
    its pushShortest and pushLongest the distances of the shortest and the longest of them,
    bit for bit. In a run that did not, no solution has any."""
    import numpy as np
    if not stored:
        if pushes is not None:
            refuse(f"solution {ordinal} has pushes, and the run manifest says the run did not work them out (pushesStored)")
        return None
    if not isinstance(pushes, list) or not pushes:
        refuse(f"solution {ordinal} has no pushes, and the run manifest says the run worked them out (pushesStored)")
    if any(type(n) is not int or not 0 <= n < PUSH_STEPS * ANGLES_PER_STEP for n in pushes):
        refuse(f"solution {ordinal} lists pushes that are not rows of the table of pushes (0 to {PUSH_STEPS * ANGLES_PER_STEP - 1})")
    if any(a >= b for a, b in zip(pushes, pushes[1:])):
        refuse(f"solution {ordinal}'s pushes are not in ascending order, each once")
    if metrics.get("pushCount") != len(pushes):
        refuse(f"solution {ordinal} lists {len(pushes)} pushes, and its pushCount is {metrics.get('pushCount')}")
    for name, step in (("pushShortest", pushes[0] // ANGLES_PER_STEP), ("pushLongest", pushes[-1] // ANGLES_PER_STEP)):
        value = metrics.get(name)
        if value is None or np.float32(value) != distances[step] or float(np.float32(value)) != value:
            refuse(f"solution {ordinal}'s {name} is {value}, and its pushes' {'shortest' if name == 'pushShortest' else 'longest'} "
                   f"is the table's step {step}, {float(distances[step])!r} units")
    return pushes


def typed_column(name, kind, values):
    """A metric's values in the column's type, refusing any the type does not hold exactly."""
    import numpy as np
    present = [v for v in values if v is not None]
    if kind in ("float32", "float64"):
        doubles = np.asarray(present, dtype=np.float64)
        if kind == "float32" and not np.array_equal(doubles.astype(np.float32).astype(np.float64), doubles, equal_nan=True):
            refuse(f"metric {name} has values that are not 32-bit floats, which the game's numbers are")
        return values
    limits = {"int8": (-2 ** 7, 2 ** 7 - 1), "int16": (-2 ** 15, 2 ** 15 - 1), "int32": (-2 ** 31, 2 ** 31 - 1), "uint16": (0, 2 ** 16 - 1),
              "uint32": (0, 2 ** 32 - 1), "bool": (0, 1)}[kind]
    out = []
    for v in values:
        if v is None:
            out.append(None)
            continue
        if v != int(v) or not limits[0] <= int(v) <= limits[1]:
            refuse(f"metric {name} has the value {v}, which a {kind} does not hold")
        out.append(bool(v) if kind == "bool" else int(v))
    return out


def ordered(table, source):
    """A table's rows from a relation, in the order the store keeps them. The squish cancels are
    in the balanced order: a Morton order over the normal's x and z on the squish's frame, the
    place along the squish edge, the speed and the facing. Each of those columns is ranked and
    cut into 64 equal parts, so each has an equal share of the order and a filter on any of
    them skips row groups (docs/solutions-database.md, "Filtering 102 million rows"). Ties go
    by run and ordinal, so the same rows always come in the same order. The runs are in the
    order of their ids, the input trees by run and node, the table of pushes by number."""
    if table == "runs":
        return f"SELECT * FROM {source} ORDER BY run"
    if table == "inputs":
        return f"SELECT * FROM {source} ORDER BY run, node"
    if table == "bully_pushes":
        return f"SELECT * FROM {source} ORDER BY push"
    parts = ", ".join(f"(row_number() OVER (ORDER BY \"{column}\" NULLS LAST, run, ordinal) - 1) * 64 // count(*) OVER () AS _part{k}"
                      for k, column in enumerate(BALANCED))
    key = " | ".join(f"(((_part{k} >> {bit}) & 1) << {len(BALANCED) * bit + k})" for bit in range(6) for k in range(len(BALANCED)))
    return (f"SELECT * EXCLUDE ({', '.join(f'_part{k}' for k in range(len(BALANCED)))}) FROM (SELECT *, {parts} FROM {source}) "
            f"ORDER BY {key}, run, ordinal")


def copy_to_parquet(connection, query, path, runs, replaces=(), notes=None):
    """One of the store's Parquet files, a query's rows written by DuckDB: zstd at level 9,
    Parquet's version 2 encodings (the floats byte-stream-split, the other columns in
    dictionaries), row groups of 122,880 rows, and in its notes the runs it holds and the
    files it replaced, so the manifest can be made again from the files
    (docs/solutions-database.md, "The store"). A mirror's file has notes of its own, given."""
    notes = notes or {"sc_db.runs": json.dumps(sorted(runs)), "sc_db.replaces": json.dumps(list(replaces))}
    written = "{" + ", ".join(f"{sql_text(key)}: {sql_text(value)}" for key, value in notes.items()) + "}"
    path.parent.mkdir(parents=True, exist_ok=True)
    connection.execute(f"COPY ({query}) TO {sql_text(path.as_posix())} (FORMAT parquet, COMPRESSION zstd, COMPRESSION_LEVEL 9, "
                       f"PARQUET_VERSION V2, ROW_GROUP_SIZE {ROW_GROUP_ROWS}, KV_METADATA {written})")
    return path.stat().st_size


def arrow_type(kind):
    import pyarrow as pa
    return {"string": pa.string(), "binary": pa.binary(), "bool": pa.bool_(), "int8": pa.int8(), "int16": pa.int16(), "int32": pa.int32(),
            "int64": pa.int64(), "uint16": pa.uint16(), "uint32": pa.uint32(), "float32": pa.float32(), "float64": pa.float64(),
            "list<uint32>": pa.list_(pa.uint32()), "json": pa.string()}[kind]


def write_table(path, table, data, runs):
    """A table's file from the rows publish gathered, as lists of the columns' values: typed by
    the columns the table's files hold (file_columns), in the store's order. A JSON column is
    text to Arrow, and DuckDB writes it with Parquet's JSON type, so a reader gets it as
    JSON."""
    import pyarrow as pa
    staged = pa.table({name: pa.array(data[name], type=arrow_type(kind)) for name, kind, _, _, _ in file_columns(table)})
    connection = duckdb_connect()
    connection.register("staged", staged)
    casts = ", ".join(f'CAST("{name}" AS JSON) AS "{name}"' for name, kind, _, _, _ in file_columns(table) if kind == "json")
    return copy_to_parquet(connection, ordered(table, f"(SELECT * REPLACE ({casts}) FROM staged)" if casts else "staged"), path, runs)


def column_bytes(path, names):
    """What some columns of a Parquet file take, compressed, over its row groups."""
    import pyarrow.parquet as pq
    meta = pq.ParquetFile(path).metadata
    total = 0
    for g in range(meta.num_row_groups):
        group = meta.row_group(g)
        for c in range(group.num_columns):
            if group.column(c).path_in_schema.split(".")[0] in names:
                total += group.column(c).total_compressed_size
    return total


def stored_config(text):
    """The config as the store keeps it: without the "baseDirectory" the build stamps into the
    copy beside the executable (cmake/StampConfig.cmake), which names a folder on the
    publisher's machine. For the committed config that leaves the committed file's text."""
    return re.sub(r'^(\s*\{)\s*"baseDirectory"\s*:\s*"(?:[^"\\]|\\.)*"\s*,', r"\1", text, count=1)


def config_column(text):
    """The runs table's config, from the config as the store keeps it (stored_config): its
    settings alone, as compact JSON, for filters on them. Its comments go, // and /* */, and
    so do its keys that start with _, such as the stages' _comment, which bitfs-turn ignores
    too (README.md, "Configuration"). The file under configs/ keeps all of it."""
    def settings(value):
        if isinstance(value, dict):
            return {key: settings(item) for key, item in value.items() if not key.startswith("_")}
        if isinstance(value, list):
            return [settings(item) for item in value]
        return value

    return json.dumps(settings(json.loads(strip_comments(text))), separators=(",", ":"))


def setup_folder(setup):
    """The folder of a setup's squish cancels in the store, which holds a folder for each answer
    on the track platform (contact_folder)."""
    return f"squish_cancels/pyramid={setup['pyramid']}/corner={setup['corner']}/edge={setup['edge']}"


def contact_value(contact):
    """Whether Mario touched the track platform, True, False or None for no record, as the
    name of a folder gives it: true, false or NULL, which DuckDB reads as NULL."""
    return "NULL" if contact is None else "true" if contact else "false"


def contact_folder(setup, contact):
    """The folder of a setup's squish cancels with one answer on the track platform."""
    return f"{setup_folder(setup)}/{CONTACT}={contact_value(contact)}"


def folder_of(path):
    """The folder a file of the store is in, from its path in the store."""
    return path.rsplit("/", 1)[0]


def setup_of(path):
    """The setup's folder of a file of the squish cancels (setup_folder): the folder its own
    folder is in."""
    return path.rsplit("/", 2)[0]


def duplicates(store, setup, data, count, inputs_stored):
    """Which of a run's squish cancels publish adds (docs/solutions-database.md, "Duplicates").
    Two squish cancels of one setup with the same state (EXPORT_STATE) are duplicates, and the
    store keeps one of them (the maintainer, 2026-12-05). Two that both say whether Mario
    touched the track platform, and differ, are not (the maintainer, 2026-12-12): they reached
    the state by different ways, and each is kept, in the folder of its answer. One that says
    nothing of it is a duplicate of one that does. Of the run's own, it keeps the first in the
    solutions file, or a later one that has more information (more), and of copies that say
    whether Mario touched the platform and copies that do not, the ones that do. Against the
    store, it keeps the row already there, unless the run's copy has a value in every column
    where that row has one, and in at least one where it has none, as when a column was added
    after that row was published, or the row has no answer on the track platform. Then the
    run's copy replaces the row. The rows of retracted runs, and rows replaced before, do not
    count. data holds the run's columns but the two of the inputs, which have values when
    inputs_stored.

    The store's state columns are read for the whole setup, all its folders, and its other
    columns only for the states the run has too. Returns the ordinals to add; the stored rows
    they replace, {run: [ordinal, ...]}; the ordinals left out as repeats of an earlier one of
    the run; those left out as in the store, {ordinal: a run that has it}; and the runs of the
    setup that were looked through, for the check that no publish added one meanwhile."""
    import pyarrow as pa
    kinds = {name: kind for name, kind, *_ in SQUISH_CANCELS}
    names = [name for name in kinds if name not in ("run", "ordinal")]

    def filled(i):
        return tuple(inputs_stored if name in ("inputsParent", "inputsTail") else data[name][i] is not None for name in names)

    def more(a, b):
        # a has a value wherever b has one, and b has none somewhere a has one
        return a != b and all(x or not y for x, y in zip(a, b))

    def states(ordinals):
        return pa.table({"ordinal": pa.array(ordinals, type=pa.uint32()),
                         **{name: pa.array([data[name][i] for i in ordinals], type=arrow_type(kinds[name])) for name in EXPORT_STATE + [CONTACT]}})

    state = ", ".join(f'"{name}"' for name in EXPORT_STATE)
    whole = " AND ".join(f'"{name}" IS NOT NULL' for name in EXPORT_STATE)  # a row that lacks part of its state has no duplicate
    # The two rows of one state are copies of one squish cancel unless both answer on the
    # track platform, and differently.
    agree = f"(i.{CONTACT} IS NULL OR s.{CONTACT} IS NULL OR i.{CONTACT} = s.{CONTACT})"

    # The run's own: of each state and answer on the track platform the first, or a later one
    # that has more information (more); and no copy without an answer where the state has one
    # with an answer.
    connection = duckdb_connect()
    connection.register("incoming", states(list(range(count))))
    repeats = set()
    for ordinals, contacts in connection.execute(f"SELECT list(ordinal ORDER BY ordinal), list({CONTACT} ORDER BY ordinal) FROM incoming "
                                                 f"WHERE {whole} GROUP BY {state} HAVING count(*) > 1").fetchall():
        answers = {}
        for ordinal, contact in zip(ordinals, contacts):
            answers.setdefault(contact, []).append(ordinal)
        kept_here = set()
        for contact, group in answers.items():
            if contact is None and len(answers) > 1:
                continue
            keep = group[0]
            for other in group[1:]:
                if more(filled(other), filled(keep)):
                    keep = other
            kept_here.add(keep)
        repeats |= set(ordinals) - kept_here
    connection.close()
    candidates = [i for i in range(count) if i not in repeats]

    # Against the store: the setup's rows with the same state and an answer that agrees.
    if not store.manifest()["tables"].get("runs"):
        return candidates, {}, repeats, {}, set()
    connection = store.connect()
    folder = setup_folder(setup) + "/"
    looked = {run for entry in store.opened["tables"].get("squish_cancels", []) if entry["path"].startswith(folder) for run in entry["runs"]}
    if not looked:
        return candidates, {}, repeats, {}, looked
    in_setup = f"s.pyramid = {int(setup['pyramid'])} AND s.corner = {int(setup['corner'])} AND s.edge = {sql_text(setup['edge'])}"
    connection.register("incoming", states(candidates))
    copies = {}
    for ordinal, run, stored_ordinal in connection.execute(
            f"SELECT i.ordinal, s.run, s.ordinal FROM incoming i JOIN squish_cancels s USING ({state}) WHERE {in_setup} AND {agree}").fetchall():
        copies.setdefault(ordinal, []).append((run, stored_ordinal))
    if not copies:
        return candidates, {}, repeats, {}, looked
    connection.register("found", states(sorted(copies)))
    has = ", ".join(f's."{name}" IS NOT NULL' for name in names)
    stored = {(run, ordinal): tuple(mask) for run, ordinal, mask in connection.execute(
        f"SELECT s.run, s.ordinal, [{has}] FROM found f JOIN squish_cancels s USING ({state}) WHERE {in_setup}").fetchall()}
    replaced, in_store = {}, {}
    for ordinal, found in copies.items():
        if all(more(filled(ordinal), stored[copy]) for copy in found):
            for run, stored_ordinal in found:
                replaced.setdefault(run, set()).add(stored_ordinal)
        else:
            in_store[ordinal] = min(run for run, _ in found)
    kept = [i for i in candidates if i not in in_store]
    return kept, {run: sorted(ordinals) for run, ordinals in replaced.items()}, repeats, in_store, looked


def report_duplicates(run, count, kept, replaced, repeats, in_store):
    """What publish says of the run's duplicates before it asks whether to go ahead, and its refusal when every
    squish cancel of the run is one."""
    def by_run(counts):
        return ", ".join(f"{n:,} of run {r}" for r, n in sorted(counts.items(), key=lambda item: (-item[1], item[0])))

    parts = []
    if repeats:
        parts.append(f"{len(repeats):,} have the state of another squish cancel of the run")
    if in_store:
        held = {}
        for holder in in_store.values():
            held[holder] = held.get(holder, 0) + 1
        parts.append(f"{len(in_store):,} have the state of a row in the store ({by_run(held)})")
    left_out = len(repeats) + len(in_store)
    if left_out:
        text = f"{left_out:,} of its {count:,} squish cancels are duplicates (docs/solutions-database.md, \"Duplicates\"): {'; '.join(parts)}"
        if not kept:
            refuse(f"every squish cancel of run {run} is a duplicate, so there is nothing to publish. {text}")
        print(f"{text}. They are not added")
    if replaced:
        print(f"{sum(len(o) for o in replaced.values()):,} rows of the store are replaced by this run's copies of the same squish "
              f"cancels, which have values in columns those rows have empty ({by_run({r: len(o) for r, o in replaced.items()})}). "
              "The views leave the replaced rows out from now on, and the next merge deletes them")


def publish(args):
    store = open_store(args.store).writable()
    manifest_path = find_run_manifest(args.run)
    manifest_bytes = manifest_path.read_bytes()
    manifest = json.loads(manifest_bytes)
    run = run_id(manifest["startedAt"], manifest_bytes)
    solutions_file, handovers_file = run_files(manifest_path, manifest)
    listed = store.manifest()
    if any(run in entry["runs"] for entry in listed["tables"].get("runs", [])):
        remove_solutions(listed, run, manifest, solutions_file)  # a publish before this rule, or one stopped before it got here
        refuse(f"run {run} is already in the store")
    movie = check_run(manifest, args.inputs, solutions_file, handovers_file)
    print(f"run {run}: stage {manifest['stage']} of {manifest['startedAt']}, {manifest['solutions']['count']:,} squish cancels, "
          f"by the official build of commit {manifest['commit'][:12]} on {manifest['branch']}. Its files, its build and its settings "
          "pass the checks; reading its solutions")
    # A stage on the game found its squish cancels there; a stage on the corner played them on
    # the game in its replay check, unless its config turned the check off ("replayOnGame").
    checked = manifest.get("resource") == "game" or bool(manifest.get("replayedOnGame"))
    if not checked:
        print("its squish cancels were not played on the game: the stage ran on the corner with its replay check off "
              "(\"replayOnGame\": false), so checkedOnGame is false on every row")

    columns, inputs = collect_rows(manifest, solutions_file)
    for name, changed in correct_flags("squish_cancels", columns).items():
        if changed:
            print(f"{name}: corrected in {changed:,} row(s), which the run's build marked and the column's meaning does not cover "
                  "(docs/solutions-database.md, \"A corrected flag\")")
    count = len(inputs)
    stored = args.inputs == "stored"
    data = dict(columns)
    data["run"] = [run] * count
    data["ordinal"] = list(range(count))
    pushes_stored = bool(manifest.get("pushesStored"))
    data["deterministic"] = [bool(manifest["deterministic"])] * count
    data["checkedOnGame"] = [checked] * count
    data["inputsStored"] = [stored] * count
    setup = manifest["setup"]
    kept, replaced, repeats, in_store, looked = duplicates(store, setup, data, count, stored)
    report_duplicates(run, count, kept, replaced, repeats, in_store)
    # The rows keep their numbers in the solutions file, which a rerun's movie goes by.
    data = {name: [values[i] for i in kept] for name, values in data.items()}
    inputs = [inputs[i] for i in kept]
    count = len(kept)
    tree = None
    if stored:
        nodes, parents, tails = build_tree(inputs)
        by_number = {i + 1: node for i, node in enumerate(nodes)}
        for i in range(count):
            if rebuild_inputs(by_number, parents[i], tails[i]) != inputs[i]:
                refuse(f"the input tree does not give back solution {data['ordinal'][i]}'s inputs")
        data["inputsParent"] = parents
        data["inputsTail"] = tails
        tree = {"run": [run] * len(nodes), "node": list(range(1, len(nodes) + 1)), "parent": [n[0] for n in nodes],
                "start": [n[1] for n in nodes], "frames": [n[2] for n in nodes]}
        print(f"input tree: {len(nodes):,} nodes; every row's inputs rebuilt from it and the same")
    else:
        data["inputsParent"] = [None] * count
        data["inputsTail"] = [None] * count

    config_text = stored_config(manifest["config"]["text"])
    config_sha = hashlib.sha256(config_text.encode("utf-8")).hexdigest()
    record = manifest.get("input")
    run_row = {
        "run": run, "commit": manifest.get("commit"), "branch": manifest.get("branch"), "exeSha256": manifest["exe"]["sha256"],
        "compiler": manifest["compiler"], "platform": manifest["platform"], "game": manifest["game"], "dllSha256": manifest["dll"]["sha256"],
        "movie": movie, "movieSha256": manifest["movie"]["sha256"], "stage": manifest["stage"], "stageType": manifest["stageType"],
        "startFrame": manifest["startFrame"], "seed": manifest["seed"], "threads": manifest["threads"], "deterministic": manifest["deterministic"],
        "shots": manifest["maxShots"], "maxSolutions": manifest["maxSolutions"], "inputsStored": stored, "pushesStored": pushes_stored,
        "pyramid": setup["pyramid"], "corner": setup["corner"], "edge": setup["edge"], "targetNx": manifest.get("targetNx"),
        "targetNz": manifest.get("targetNz"), "configSha256": config_sha, "inputSha256": record["sha256"] if record else None,
        "inputRun": None, "handOvers": record["count"] if record else None, "solutions": manifest["solutions"]["count"],
        "replayedOnGame": manifest["replayedOnGame"],
        "checkedOnGame": checked, "seconds": manifest["seconds"], "frameAdvances": manifest["frameAdvances"],
        "sweep": manifest.get("sweep"), "sweepRun": manifest.get("sweepRun"), "mode": None,  # a sweep's run names both in its manifest (bitfs-turn, "Sweeps")
        "minCrossingAxisDiff": manifest.get("minCrossingAxisDiff"),  # the hand-overs' stage's, which bitfs-turn writes into the manifest
        "publishedBy": args.by or git("config", "user.name") or "", "publishedAt": utc_now(), "retracted": False,
        "config": config_column(config_text),
    }

    # Everything is written to a folder of its own first, then shown, then added to the store.
    staging = Path(tempfile.mkdtemp(prefix=f"sc_db_publish_{run}_"))
    try:
        folder = setup_folder(setup)
        # The rows go into the folder of their answer on the track platform: a file for each
        # answer the run has (docs/solutions-database.md, "The store").
        written = []  # (table, path, rows) of each file
        for contact in (True, False, None):
            rows = [i for i in range(count) if data[CONTACT][i] is contact]
            if rows:
                written.append(("squish_cancels", f"{contact_folder(setup, contact)}/part-{run}.parquet", len(rows)))
                write_table(staging / written[-1][1], "squish_cancels", {name: [values[i] for i in rows] for name, values in data.items()}, [run])
        squish_files = [path for table, path, _ in written]
        written.append(("runs", f"runs/part-{run}.parquet", 1))
        write_table(staging / written[-1][1], "runs", {k: [v] for k, v in run_row.items()}, [run])
        if tree is not None:
            written.append(("inputs", f"inputs/part-{run}.parquet", len(tree["node"])))
            write_table(staging / written[-1][1], "inputs", tree, [run])
        # The table of pushes, once a store: it holds no run's rows, so no run is noted in it.
        add_pushes_table = not store.manifest()["tables"].get("bully_pushes")
        if add_pushes_table:
            written.append(("bully_pushes", BULLY_PUSHES_FILE, PUSH_STEPS * ANGLES_PER_STEP))
            write_table(staging / BULLY_PUSHES_FILE, "bully_pushes", bully_pushes_rows(), [])
        extras = {f"configs/{config_sha}.json": config_text.encode("utf-8")}
        if record:
            extras[f"handovers/{record['sha256']}.json"] = handovers_file.read_bytes()
        # The run's source movie, with which the database viewer's release begins a row's movie
        # (ROADMAP 4.52): the file committed under its path at the run's commit, which check_run
        # compared with the run's.
        extras[f"movies/{manifest['movie']['sha256']}.m64"] = git("show", f"{manifest['commit']}:{movie}", binary=True)
        extras = {name: content for name, content in extras.items() if not store.exists(name)}
        for name, content in extras.items():
            (staging / name).parent.mkdir(parents=True, exist_ok=True)
            (staging / name).write_bytes(content)

        sizes = {path: (staging / path).stat().st_size for _, path, _ in written}
        new_bytes = sum(sizes.values()) + sum(len(c) for c in extras.values())
        tree_bytes = sizes.get(f"inputs/part-{run}.parquet", 0)
        input_bytes = sum(column_bytes(staging / path, {"inputsParent", "inputsTail"}) for path in squish_files) + tree_bytes
        print(f"to add to {store.location}:")
        for table, path, rows in written:
            if table == "squish_cancels":
                print(f"  {rows:,} rows in {path}: {sizes[path]:,} bytes, {sizes[path] / rows:.1f} a row")
        if tree is not None:
            print(f"  the input tree, {len(tree['node']):,} nodes: {tree_bytes:,} bytes; the run's inputs take {input_bytes / count:.1f} bytes a row")
        if pushes_stored:
            push_bytes = sum(column_bytes(staging / path, {"pushes", "pushCount", "pushShortest", "pushLongest", "placementsPlayed"})
                             for path in squish_files)
            listed = sum(len(p) for p in data["pushes"])
            print(f"  the pushes that cancel each squish, {listed / count:.1f} on average: {push_bytes / count:.1f} bytes a row with their summary columns")
        if add_pushes_table:
            print(f"  the table of pushes, which the store has not got yet, {BULLY_PUSHES_FILE}: {sizes[BULLY_PUSHES_FILE]:,} bytes")
        print(f"  the run's row, and {len(extras)} file(s) under configs/, handovers/ and movies/: {new_bytes:,} bytes in all")
        if not confirm_upload(store, new_bytes, args.yes, "add them?"):
            # An error's exit status: publish exits 0 only when the run is in the store, which the
            # pipeline goes by when it publishes (README.md, "Publishing from the pipeline").
            raise SystemExit("nothing added")

        for table, path, _ in written:
            if not store.add(path, staging / path):
                if table == "bully_pushes":
                    # The same table, left by a publish stopped half way or added by one beside
                    # this: kept, since a reader may be reading it, and listed at its own size.
                    sizes[path] = len(store.read(path)[0])
                    continue
                # A file of this run's name with no run in the manifest: what an upload stopped
                # half way leaves. It is replaced, unless the run was published meanwhile.
                if run in store.published_runs():
                    refuse(f"run {run} was published while this publish ran")
                store.add(path, staging / path, overwrite=True)
        for name in extras:
            store.add(name, staging / name)  # a file named by its SHA-256 that is there already is the same file
    finally:
        shutil.rmtree(staging, ignore_errors=True)
    update_schema(store, data)

    at = utc_now()

    def add_entries(manifest):
        manifest = manifest or empty_manifest()
        if any(run in entry["runs"] for entry in manifest["tables"].get("runs", [])):
            refuse(f"run {run} was published while this publish ran")
        # The duplicates were looked for among the setup's runs as they were then.
        added = {other for entry in manifest["tables"].get("squish_cancels", []) if entry["path"].startswith(folder + "/")
                 for other in entry["runs"]} - looked - {run}
        if added:
            refuse(f"another publish added {'runs' if len(added) > 1 else 'run'} {', '.join(sorted(added))} to this setup while this one ran, so "
                   f"this run was not checked for duplicates against {'their' if len(added) > 1 else 'its'} rows. Nothing was published: this "
                   "run's files are in the store but in no list, so no reader sees them. Publish it again, which replaces them")
        for table, path, rows in written:
            if table == "bully_pushes":
                if not manifest["tables"].get(table):  # else a publish beside this one listed it
                    manifest["tables"][table] = [{"path": path, "rows": rows, "bytes": sizes[path], "runs": []}]
                continue
            manifest["tables"].setdefault(table, []).append({"path": path, "rows": rows, "bytes": sizes[path], "runs": [run]})
        manifest["replacedRows"] = manifest.get("replacedRows", []) + [
            {"run": other, "ordinals": ordinals, "by": run, "at": at} for other, ordinals in sorted(replaced.items())]
        return manifest

    listed = store.change_json("manifest.json", add_entries)
    print(f"published run {run} to {store.location}")
    remove_solutions(listed, run, manifest, solutions_file)
    # A mirror of the store is not brought up to date here: only by sc_db.py mirror, or Sync in
    # the database viewer, when its reader asks (the maintainer, 2026-12-09).


def remove_solutions(listed, run, manifest, solutions_file):
    """Removes a published run's solutions file when the store has all of it (the maintainer,
    2026-12-08; docs/solutions-database.md, "No second copy of a published run"). The file is
    the largest a run writes, and its squish cancels and their inputs are in the store by
    then, so it would be a second copy of the same size. `listed` is the store's manifest
    with the run in it. The file stays, and this says why, when the store has not got the
    run's inputs (--inputs none), when the run was retracted, and when the file is not the
    one the run wrote. The run manifest and the hand-overs stay too: they are small, and the
    stage is run again from them."""
    if not solutions_file.exists():
        return
    if any(entry["run"] == run for entry in listed.get("retracted", [])):
        print(f"{solutions_file} stays: run {run} was retracted, so the store's rows of it are left out")
    elif not any(run in entry["runs"] for entry in listed["tables"].get("inputs", [])):
        print(f"{solutions_file} stays: the store has not got the run's inputs (--inputs none), so the file is their only copy")
    else:
        # A file another program holds cannot be read or deleted. The run is in the store
        # all the same, so that is said and publish ends as it would have.
        try:
            if sha256_file(solutions_file) != manifest["solutions"]["sha256"]:
                print(f"{solutions_file} stays: it is not the solutions file the run wrote, it has changed since")
                return
            size = solutions_file.stat().st_size
            solutions_file.unlink()
        except OSError as error:
            print(f"{solutions_file} could not be removed ({error}). The store has all of it, so it can be deleted by hand")
            return
        print(f"removed {solutions_file}, {size:,} bytes: the store has its squish cancels and their inputs, and no second copy "
              "is kept (docs/solutions-database.md, \"No second copy of a published run\")")


def r2_price(stored_bytes):
    """R2's Standard class a month for so many bytes, its first 10 GB free."""
    return max(0.0, stored_bytes / 1e9 - R2_FREE_GB) * R2_DOLLARS_PER_GB_MONTH


def ask_above():
    """The price a month past which an upload is asked about even with --yes: $20, the
    maintainer's figure (2026-12-04), or the environment variable SC_DB_ASK_ABOVE."""
    value = os.environ.get("SC_DB_ASK_ABOVE")
    try:
        return float(value) if value else ASK_ABOVE
    except ValueError:
        raise SystemExit(f"SC_DB_ASK_ABOVE is {value!r}, not a number of dollars")


def confirm_upload(store, new_bytes, yes, question):
    """Shows what an upload leaves stored and its price a month, and asks, unless --yes. On R2
    an upload that leaves the price over the figure of ask_above() is asked about even with
    --yes, and refused when there is nobody to answer (docs/solutions-database.md, "No cap on
    the bill"). The figure is not a ceiling: a yes goes past it."""
    after = store.size() + new_bytes
    price = r2_price(after)
    on_r2 = isinstance(store, R2Store)
    print(f"  {store.size_label} after: {after / 1e9:.3f} GB, ${price:.2f} a month on R2's Standard class"
          + ("" if on_r2 else " (a folder costs nothing; this is what it would cost on R2)"))
    over = on_r2 and price > ask_above()
    if over:
        print(f"  that is over ${ask_above():.2f} a month, the figure past which every upload is asked about (SC_DB_ASK_ABOVE)")
        if not sys.stdin.isatty():
            refuse(f"the upload leaves R2's price at ${price:.2f} a month, over ${ask_above():.2f}, and there is nobody to ask")
    if yes and not over:
        return True
    return ask(question)


def ask(question):
    """A yes or a no from the console; no when there is nobody to answer."""
    try:
        return input(f"{question} [y/N] ").strip().lower() in ("y", "yes")
    except EOFError:
        print()
        return False


def update_schema(store, data):
    """schema.json: every column, with the commit it came with, and the names of the numbered
    kinds the store's rows hold. A column dropped from its table leaves it (DROPPED_COLUMNS)."""
    head = git("rev-parse", "HEAD")
    approaches = approach_names()
    actions = action_names()

    def add(schema):
        schema = with_corrected_meanings(without_dropped(schema or {"tables": {}, "names": {}}))
        for table, table_columns in TABLES.items():
            have = {c["name"] for c in schema["tables"].setdefault(table, [])}
            for name, kind, unit, meaning, categorical in table_columns:
                if name not in have:
                    schema["tables"][table].append({"name": name, "type": kind, "unit": unit, "meaning": meaning, "categorical": categorical,
                                                    "commit": head})
        names = schema.setdefault("names", {})
        for value in {v for v in data["approach"] if v is not None}:
            names.setdefault("approach", {})[str(value)] = approaches.get(value, "?")
        for column in ACTION_COLUMNS:
            for value in {v for v in data[column] if v is not None}:
                names.setdefault(column, {})[str(value)] = actions.get(value, "?")
        return schema

    store.change_json("schema.json", add)


def without_dropped(schema):
    """schema.json without the columns dropped from their tables (DROPPED_COLUMNS)."""
    schema = schema or {"tables": {}, "names": {}}
    for table, dropped in DROPPED_COLUMNS.items():
        if table in schema.get("tables", {}):
            schema["tables"][table] = [column for column in schema["tables"][table] if column["name"] not in dropped]
    return schema


def with_corrected_meanings(schema):
    """schema.json with the meaning this script has for each corrected flag (CORRECTED_FLAGS):
    a correction changes what the stored meaning has to say."""
    for table, flags in CORRECTED_FLAGS.items():
        meanings = {name: meaning for name, _, _, meaning, _ in TABLES[table]}
        for column in schema.get("tables", {}).get(table, []):
            if column["name"] in flags:
                column["meaning"] = meanings[column["name"]]
    return schema


# --- sql ------------------------------------------------------------------------------------

def sql(args):
    store = open_store(args.store)
    if not args.query:
        store.connect()  # for the columns that no file has yet, which the views add
        print(store.open_statements(printable=True, missing=store.missing, manifest=store.opened, schema=store.opened_schema))
        return
    connection = store.connect()
    cursor = connection.execute(args.query)
    if cursor.description is None:
        return  # a statement with no result, such as SET
    names = [column[0] for column in cursor.description]
    rows = cursor.fetchmany(args.rows + 1)
    print_table(names, rows[:args.rows])
    if len(rows) > args.rows:
        print(f"(the first {args.rows} rows; --rows shows more)")


def is_action(column):
    """Whether a result's column is one of Mario's actions, by its name as DuckDB matches it
    (case aside)."""
    return column.lower() in {name.lower() for name in ACTION_COLUMNS}


def action_text(value):
    """One of Mario's actions in hex, as the game's header writes it: 0x0C400201."""
    return f"0x{value:08X}"


def print_table(names, rows):
    """A query's result as plain text, which any console prints. A 32-bit float is shown
    with the 9 digits that tell it from its neighbours, and Mario's actions in hex."""
    def text(value, action):
        if value is None:
            return "NULL"
        if action and isinstance(value, int):
            return action_text(value)
        if isinstance(value, float):
            return f"{value:.9g}"
        if isinstance(value, (bytes, bytearray)):
            return f"<{len(value)} bytes>"
        return str(value)

    actions = [is_action(name) for name in names]
    cells = [[text(v, action) for v, action in zip(row, actions)] for row in rows]
    widths = [max([len(name)] + [len(row[i]) for row in cells]) for i, name in enumerate(names)]
    print("  ".join(name.ljust(w) for name, w in zip(names, widths)))
    print("  ".join("-" * w for w in widths))
    for row in cells:
        print("  ".join(cell.rjust(w) for cell, w in zip(row, widths)))


# --- m64 --------------------------------------------------------------------------------------

def default_exe():
    name = "bitfs-turn.exe" if os.name == "nt" else "bitfs-turn"
    return ROOT / "build" / "Release" / "out" / name


def m64(args):
    store = open_store(args.store)
    retracted = next((entry for entry in store.manifest()["retracted"] if entry["run"] == args.run), None)
    if retracted:
        raise SystemExit(f"run {args.run} was retracted on {retracted['at']} by {retracted['by']}"
                         + (f": {retracted['reason']}" if retracted.get("reason") else "") + ". Its rows are left out of the store")
    connection = store.connect()
    found = connection.execute("SELECT * FROM squish_cancels WHERE run = ? AND ordinal = ?", [args.run, args.ordinal])
    names = [d[0] for d in found.description]
    row = found.fetchone()
    if row is None:
        replaced = next((entry for entry in store.opened["replacedRows"] if entry["run"] == args.run and args.ordinal in entry["ordinals"]), None)
        if replaced:
            raise SystemExit(f"squish cancel {args.ordinal} of run {args.run} was replaced on {replaced['at']} by run {replaced['by']}'s copy of "
                             "the same squish cancel, which has values in columns where this row has none. Its row is the one in the store")
        solutions = connection.execute("SELECT solutions FROM runs WHERE run = ?", [args.run]).fetchone()
        if solutions and solutions[0] is not None and args.ordinal < solutions[0]:
            raise SystemExit(f"squish cancel {args.ordinal} of run {args.run} is not in the store at {store.location}: it was left out as a "
                             "duplicate, since the store keeps one copy of each squish cancel (docs/solutions-database.md, \"Duplicates\")")
        raise SystemExit(f"no squish cancel {args.ordinal} in run {args.run} at {store.location}")
    row = dict(zip(names, row))
    found = connection.execute("SELECT * FROM runs WHERE run = ?", [args.run])
    run = dict(zip([d[0] for d in found.description], found.fetchone()))
    out = Path(args.out).resolve()
    if FROZEN:
        m64_without_game(store, connection, run, row, args, out)
        return
    movie = ROOT / run["movie"]
    if not movie.exists() or sha256_file(movie) != run["movieSha256"]:
        raise SystemExit(f"{movie} is not the run's movie: it is missing or another file than the one the run played")
    if args.push is not None:
        if not run["pushesStored"]:
            raise SystemExit(f"run {args.run} did not work out its pushes (pushesStored), so its rows list none to play")
        if args.push not in row["pushes"]:
            raise SystemExit(f"push {args.push} does not cancel the squish of row {args.ordinal} of run {args.run}; the {len(row['pushes'])} that do: "
                             + ", ".join(str(n) for n in row["pushes"]))
    if not run["inputsStored"]:
        m64_by_rerun(store, run, row, movie, args, out)
        return

    data = row_inputs(store, connection, run, row)
    exe = Path(args.exe).resolve() if args.exe else default_exe()  # Windows starts a program by a relative path with / in it only sometimes
    if not exe.exists():
        raise SystemExit(f"{exe} does not exist; build it (scripts/build.ps1 -Config Release) or name one with --exe")
    frames = [[run["startFrame"] + k, buttons, x, y] for k, (buttons, x, y) in enumerate(FRAME.iter_unpack(data))]
    if args.push is None:
        export_row(exe, Path(args.config).resolve() if args.config else None, movie, run, row, frames, out)
        return
    # A push is played by the run's own ending stage, from the run's own config made to run on
    # this machine and with the run's own hand-overs, so the probe plays what it played in the
    # run: the stage's settings may name its input ("input:<metric>").
    folder = Path(tempfile.mkdtemp(prefix="sc_db_push_"))
    try:
        stored = stored_run_config(store, run)
        write_handovers(store, run, stored, folder)
        config = folder / "config.json"
        config.write_text(json.dumps(rerun_config(stored, run, movie, folder, reader_dlls(args.config)), indent=1) + "\n", encoding="utf-8")
        export_row(exe, config, movie, run, row, frames, out, args.push)
    finally:
        shutil.rmtree(folder, ignore_errors=True)


def row_inputs(store, connection, run, row):
    """A row's inputs from its run's start frame, four bytes a frame as a movie holds them:
    rebuilt from the run's input tree (rebuild_inputs), and checked to end on the frame before
    the row's squish."""
    nodes = {node: (parent, start, bytes(frames)) for node, parent, start, frames in
             connection.execute("SELECT node, parent, start, frames FROM inputs WHERE run = ?", [run["run"]]).fetchall()}
    # A run whose rows share no frames, as a run of one squish cancel does, has a tree with
    # no node: each row's tail holds all its inputs, and its parent is the root (0).
    if not nodes and row["inputsParent"] != 0:
        raise SystemExit(f"{store.location} holds no input tree of run {run['run']}, which the row's movie is made from")
    data = rebuild_inputs(nodes, row["inputsParent"], bytes(row["inputsTail"]))
    if run["startFrame"] + len(data) // 4 != row["squishFrame"]:
        raise SystemExit(f"the row's inputs are {len(data) // 4} frames from frame {run['startFrame']}; they should end on the frame before its squish, {row['squishFrame']}")
    return data


def m64_without_game(store, connection, run, row, args, out):
    """A row's movie in the database viewer's release, which has neither bitfs-turn nor the
    game (ROADMAP 4.52). write_movie writes it from the run's source movie, which the store
    keeps (run_file, checked by the run's movieSha256), and the row's inputs. No game plays
    it, so nothing checks that it ends in the row's squish cancel; in a clone, m64 checks
    that. A push and a run that stores no inputs need the game, and are refused."""
    if args.push is not None:
        raise SystemExit("this release of the database viewer has no game, so it plays no push: a clone of the repository plays it "
                         "(README.md, \"The database viewer as a download\")")
    if not run["inputsStored"]:
        raise SystemExit(f"run {run['run']} stores no inputs, so its movies come from running it again on the game, which this release "
                         "of the database viewer has not got: a clone of the repository makes them (README.md, \"The database viewer "
                         "as a download\")")
    data = row_inputs(store, connection, run, row)
    source = run_file(store, f"movies/{run['movieSha256']}.m64", "the movie the run was made from")
    if hashlib.sha256(source).hexdigest() != run["movieSha256"]:
        raise SystemExit(f"{store.location} has another file under the name of the movie run {run['run']} was made from")
    write_movie(source, run["startFrame"], data, out)
    print(f"wrote {out}, which no game has played")


def export_row(exe, config, movie, run, row, frames, out, push=None):
    """bitfs-turn --export-row: the row's inputs played on the game from the run's start frame,
    the state at their end compared with the row's bit for bit, and the movie written. With a
    push, the run's ending stage then plays every placement of the bully on the row's last
    frame and prints that push: where the bully was, and Mario after it. config is then the
    run's own (rerun_config)."""
    solution_set = {
        "stage": run["stage"], "type": run["stageType"], "startFrame": run["startFrame"],
        "setup": {"pyramid": row["pyramid"], "corner": row["corner"], "edge": row["edge"]},
        "solutions": [{"frames": frames, "metrics": {name: row[name] for name in EXPORT_STATE}}],
    }
    folder = Path(tempfile.mkdtemp(prefix="sc_db_m64_"))
    try:
        row_file = folder / "row.json"
        row_file.write_text(json.dumps(solution_set), encoding="utf-8")
        command = [str(exe), "--export-row", str(row_file), "--movie", str(movie), "--out", str(out)]
        if config:
            command[1:1] = ["--config", str(config)]
        if push is not None:
            command += ["--stage", run["stage"], "--push", str(push)]
        result = subprocess.run(command)
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    if result.returncode != 0:
        raise SystemExit(f"bitfs-turn --export-row failed (exit {result.returncode})" + ("; no movie" if push is None else ""))


def write_movie(source, start_frame, inputs, out):
    """A row's movie as bitfs-turn's ExportRow writes it, made with no game (ROADMAP 4.52): for
    the database viewer's release, which is to have neither bitfs-turn nor the game, so no game
    checks the movie. source is the run's source movie, as bytes, and inputs the row's inputs from the
    run's start frame, four bytes a frame as a movie holds them. The movie is the source movie's
    inputs before the start frame, then the row's, then five seconds of no input. Its header is
    the one M64::save writes into a new file, with the source movie's game: the ROM's CRC and
    the country code. A test in CI makes movies both ways and requires them to be the same file
    (scripts/sc_db_movie_test.py)."""
    if len(source) < 0x400:
        raise SystemExit(f"the run's source movie is {len(source)} bytes, too short for a movie's header")
    frames = source[0x400:]
    frames = frames[:len(frames) // 4 * 4]  # whole frames, as M64::load reads them
    # The source's frames before the start frame; a frame past the source's end has no input.
    body = frames[:4 * start_frame].ljust(4 * start_frame, b"\0") + inputs + bytes(4 * PADDING_FRAMES)
    header = bytearray(0x400)
    header[0x00:0x05] = b"M64\x1a\x03"  # the signature, and the format's version, 3
    header[0x0C:0x10] = b"\xff\xff\xff\xff"  # the count of the emulator's frames, which M64::save does not keep
    header[0x14:0x16] = bytes([60, 1])  # 60 frames a second, and one controller
    struct.pack_into("<I", header, 0x18, len(body) // 4)  # how many inputs the movie has: an emulator plays that many and stops
    header[0x1C:0x1E] = b"\x00\x02"  # how the movie starts, in M64::save's bytes
    header[0x20] = 1  # controller 1 is plugged in
    header[0xC4:0xC4 + 14] = b"SUPER MARIO 64"  # the ROM's name
    header[0xE4:0xEA] = source[0xE4:0xEA]  # the game: the ROM's CRC and the country code, as the source has them
    temporary = Path(str(out) + ".tmp")
    temporary.write_bytes(bytes(header) + body)
    os.replace(temporary, out)


def m64_by_rerun(store, run, row, movie, args, out):
    """A row's movie by a rerun of its run (docs/solutions-database.md, "Getting a row's
    movie"), for a deterministic run that does not store its inputs. The run is made again
    with its official build, its config and its hand-overs, and the row's squish cancel, found
    again at its number, is made into a movie and checked against the row bit for bit. The
    rerun's files stay in analysis/reruns/<run>/: the run's other movies are made from them
    in seconds, by --export-row."""
    if not run["deterministic"]:
        raise SystemExit(f"run {run['run']} stores no inputs and is not deterministic, so none of its movies can be made")
    exe = Path(args.exe).resolve() if args.exe else official_build(run["commit"])
    if exe is None:
        raise SystemExit(f"commit {run['commit']} has no official build (no release bitfs-turn-{run['commit']}) to make the run again with")
    if not exe.exists() or sha256_file(exe) != run["exeSha256"]:
        raise SystemExit(f"{exe} is not the official build that made the run (SHA-256 {run['exeSha256'][:12]}...)")
    folder = RERUNS / run["run"]
    config = folder / "config.json"
    solutions = folder / "solutions" / f"{run['stage']}.json"
    manifest = rerun_manifest(run)

    if rerun_kept(manifest, run):
        solution = read_solution(solutions, row["ordinal"])
        compare_with_row(run, row, solution)
        export_row(exe, config, movie, run, row, solution["frames"], out, args.push)
        return

    stored = stored_run_config(store, run)
    if folder.exists():
        shutil.rmtree(folder)
    (folder / "solutions").mkdir(parents=True)
    write_handovers(store, run, stored, folder)
    config.write_text(json.dumps(rerun_config(stored, run, movie, folder, reader_dlls(args.config)), indent=1) + "\n", encoding="utf-8")
    print(f"run {run['run']} stores no inputs, so it is made again: stage {run['stage']}, {run['shots']:,} shots on {run['threads']} threads "
          f"by the official build of commit {run['commit'][:12]}, which took {run['seconds']:.0f} s when the run was made. "
          f"Its files stay in {folder}, for the run's other movies")
    made = folder / "export-solution.m64"
    result = subprocess.run([str(exe), "--config", str(config), "--stage", run["stage"], "--export-solution", str(row["ordinal"]), "--out", str(made)])
    if not rerun_kept(manifest, run):
        count = json.loads(manifest.read_text(encoding="utf-8"))["solutions"]["count"] if manifest.exists() else "no"
        raise SystemExit(f"the rerun did not make the run again: it kept {count} squish cancels, the run {run['solutions']:,}")
    if result.returncode != 0:
        raise SystemExit(f"bitfs-turn --export-solution failed (exit {result.returncode}); no movie")
    solution = read_solution(solutions, row["ordinal"])
    compare_with_row(run, row, solution)
    shutil.move(made, out)
    print(f"wrote {out}")
    if args.push is not None:
        export_row(exe, config, movie, run, row, solution["frames"], out, args.push)  # from the rerun just kept, in seconds


def write_handovers(store, run, config, folder):
    """The hand-overs the run started from, as the store keeps them, where bitfs-turn reads
    its stage's input with `config` made to write into `folder` (rerun_config): the solutions
    folder there, under the name of the stage they came from. Nothing for a run without."""
    if not run["inputSha256"]:
        return
    handovers = run_file(store, f"handovers/{run['inputSha256']}.json", "the hand-overs the run started from")
    stage = next(stage for stage in config["stages"] if stage["name"] == run["stage"])
    (folder / "solutions").mkdir(parents=True, exist_ok=True)
    (folder / "solutions" / f"{stage['input']}.json").write_bytes(handovers)


def stored_run_config(store, run):
    """The run's config as the store keeps it, configs/<its SHA-256>.json."""
    config_bytes = run_file(store, f"configs/{run['configSha256']}.json", "the run's config")
    return json.loads(strip_comments(config_bytes.decode("utf-8")))


def run_file(store, name, what):
    """A file the store keeps for a run, under configs/, handovers/ or movies/, as bytes. A
    mirror holds the configs and the source movies of its runs, and a run's hand-overs only
    once a push or a rerun has needed them (sync_mirror). A file the mirror has not got is
    read from the store it copies, which needs that store's key for one on R2, and kept in
    the mirror for the next time. what names the file, for the refusal when neither has it."""
    data = store.read(name)[0]
    source = store.mirror_of() if data is None and isinstance(store, FolderStore) else None
    if source:
        try:
            data = open_store(source).read(name)[0]
        except SystemExit as error:
            raise SystemExit(f"the mirror at {store.location} has no {name}, {what}. A mirror reads it from its store the first "
                             f"time it is needed, and {source} could not be read: {error.code}")
        if data is not None:
            store.replace(name, data, None)  # kept, unless another process has just kept it
    if data is None:
        raise SystemExit(f"{store.location} has no {name}, {what}")
    return data


def rerun_kept(manifest, run):
    """Whether a run's rerun is in its folder whole: its manifest written, with the run's
    binary and as many squish cancels as the run kept."""
    if not manifest.exists():
        return False
    made = json.loads(manifest.read_text(encoding="utf-8"))
    return made["exe"]["sha256"] == run["exeSha256"] and made["solutions"]["count"] == run["solutions"]


def rerun_manifest(run):
    """Where the manifest of a run's rerun is written: analysis/reruns/<run>/solutions/."""
    return RERUNS / run["run"] / "solutions" / f"{run['stage']}.run.json"


def rerun_pending(run):
    """Whether a movie of the run needs the run made again first: it stores no inputs, and
    its rerun is not kept whole. The database viewer says so before such a movie."""
    return not run["inputsStored"] and not rerun_kept(rerun_manifest(run), run)


def rerun_config(config, run, movie, folder, dlls):
    """The run's config for its rerun on this machine: the run's movie in this repository, the
    reader's game DLLs, the rerun's folder for its files, and neither the viewer nor the
    export of every solution's movie. Nothing the search reads changes. A build from before
    2026-12-07 wrote a movie for every solution of a stage whose "export" was true, so that
    key is set to false where the run's config has it. A later build has no such key and
    refuses a config that names it, so it is not added."""
    config["baseDirectory"] = str(ROOT / "tasfw-bruteforcers" / "bitfs-turnaround")  # the committed config's relative paths, as the build stamps them
    config["m64"] = str(movie)
    config["outputDirectory"] = str(folder)
    config["resources"]["dllDirectory"], config["resources"]["dllPattern"] = str(dlls[0]), dlls[1]
    for key in ("visualizer", "visualize", "start"):
        config.pop(key, None)
    for stage in config["stages"]:
        stage.pop("visualize", None)
        if "export" in stage:
            stage["export"] = False
        if stage["name"] != run["stage"]:
            stage.pop("m64", None)  # a stage that does not run needs no movie
        elif "m64" in stage:
            stage["m64"] = str(movie)
    return config


def reader_dlls(config):
    """Where this machine's copies of the game are: the directory and the pattern of a
    bitfs-turn config, --config's, else the one beside the local build, else the committed
    one."""
    path = Path(config).resolve() if config else default_exe().parent / "config.json"
    if not path.exists():
        path = ROOT / "tasfw-bruteforcers" / "bitfs-turnaround" / "config.json"
    settings = json.loads(strip_comments(path.read_text(encoding="utf-8")))
    base = Path(settings.get("baseDirectory") or path.parent)
    return (base / settings["resources"]["dllDirectory"]).resolve(), settings["resources"].get("dllPattern", "sm64_{version}_{}.dll")


def read_solution(path, ordinal):
    """Solution `ordinal` of a solutions file, read no further than it."""
    class Found(Exception):
        pass

    seen = []

    def take(solution):
        if len(seen) == ordinal:
            raise Found(solution)
        seen.append(None)

    try:
        read_solution_set(path, take)
    except Found as found:
        return found.args[0]
    raise SystemExit(f"{path} has {len(seen)} solutions, so no solution {ordinal}")


def compare_with_row(run, row, solution):
    """The rerun's squish cancel against the row: the state --export-row checks, bit for bit.
    A difference means the rerun did not make the run again."""
    metrics = solution.get("metrics", {})
    differ = [f"{name}: the row has {row[name]!r}, the rerun {metrics.get(name)!r}" for name in EXPORT_STATE if metrics.get(name) != row[name]]
    if differ:
        raise SystemExit(f"the rerun did not make run {run['run']} again: its squish cancel {row['ordinal']} is not the row's. " + "; ".join(differ))


# --- mirror -------------------------------------------------------------------------------------
#
# A mirror is a copy of some of a store in a folder on this disk (the maintainer, 2026-12-09):
# the squish cancels that pass its filter and what their movies need, the input trees their
# inputs are in, and the configs, hand-overs and source movies of their runs, with the runs
# table, the table of pushes and the schema whole. It is read with no key and no network. It
# keeps the filter it was made with, and is brought up to date by that filter only when its
# reader asks: by sc_db.py mirror run on its folder, or Sync in the database viewer. A publish
# does not.

MIRROR_MEMORY = "1GB"  # what DuckDB may hold while a sync copies rows: it holds about 600 MB, and the rows go to the disk as they come (ROADMAP 4.7)
MIRROR_THREADS = 4
MIRROR_TABLE_FOLDERS = ("squish_cancels", "inputs", "runs")  # where a mirror keeps its tables' files
MIRROR_OTHER_FOLDERS = ("configs", "handovers", "movies")


def mirror(args):
    """sc_db.py mirror (docs/solutions-database.md, "Mirrors"): makes a mirror in a new or empty
    folder, of the squish cancels that pass the filter --where and --setup give, or brings the
    mirror in the folder up to date by its own filter, or deletes it (--delete). A mirror's
    folder goes on this machine's list of mirrors, which the database viewer lists."""
    target = FolderStore(args.folder)
    if args.delete:
        if args.where is not None or args.setup or args.store:
            raise SystemExit("--delete takes the mirror's folder alone, with no --where, --setup or --store")
        delete_mirror(target, args.yes)
        return
    asked = mirror_filter(args.where, args.setup)
    copy = mirror_manifest(target)
    made = copy is None
    if made:
        source = open_store(args.store)
        if isinstance(source, FolderStore) and source.root == target.root:
            refuse("a store cannot be its own mirror")
        if target.root.exists() and (not target.root.is_dir() or any(target.root.iterdir())):
            refuse(f"{target.location} is not an empty folder: a mirror is made in a new folder or an empty one")
        if not source.manifest()["tables"].get("runs"):
            raise SystemExit(f"the store at {source.location} has no runs yet")
        check_filter(asked)
        first = dict(empty_manifest(), mirrorOf=source.location, mirrorFilter=asked, mirrorRuns=[], madeAt=utc_now())
        target.replace("manifest.json", (json.dumps(first, indent=1) + "\n").encode("utf-8"), None)
        print(f"made a mirror of {source.location} at {target.location}, of {describe_filter(asked)}. Bringing it up to date")
    else:
        if (args.where is not None or args.setup) and asked != copy["mirrorFilter"]:
            refuse(f"the mirror at {target.location} keeps the filter it was made with, {describe_filter(copy['mirrorFilter'])}, "
                   f"and this asks for {describe_filter(asked)}. Make another mirror for another filter")
        source = open_store(copy["mirrorOf"])
        if args.store and open_store(args.store).location != source.location:
            refuse(f"the mirror at {target.location} is a mirror of {source.location}, not of {args.store}")
    # On the list before the sync, so that a sync that is stopped leaves a mirror the viewer
    # lists, which Sync brings up to date.
    change_settings(lambda settings: dict(settings, mirrors=listed_once(settings.get("mirrors", []) + [target.location])))
    sync_mirror(source, target)
    if made:
        print("open it in the database viewer's store window, and bring it up to date with its Sync" if FROZEN else
              f"read it with --store {quoted_folder(target.location)}, and bring it up to date with "
              f"sc_db.py mirror {quoted_folder(target.location)}")


def mirror_manifest(target):
    """The manifest of the mirror in a folder, or None when the folder has no manifest.json.
    Refuses a folder that holds a store of its own, a mirror made by an sc_db.py from before
    2026-12-09: that copied the store's files whole, and has no list of the runs it has
    checked, which a sync goes by; and a mirror in the first layout of the squish cancels'
    folders, which migrate moves to the second, or in a newer layout (refuse_other_layout)."""
    copy = target.read_json("manifest.json")[0] if target.root.is_dir() else None
    if copy is None:
        return None
    if not copy.get("mirrorOf"):
        refuse(f"{target.location} holds a store of its own, not a mirror")
    if "mirrorRuns" not in copy:
        refuse(f"{target.location} is a mirror made by an sc_db.py from before 2026-12-09, which copied the store's files whole, so it "
               f"cannot be brought up to date by a filter. Delete it (sc_db.py mirror {quoted_folder(target.location)} --delete) and "
               "make it again")
    refuse_other_layout(copy, target.location)
    return copy


def mirror_filter(where, setups):
    """A new mirror's filter as one condition on squish_cancels: --where's condition, and the
    setups --setup names, either of them or both. Empty for every squish cancel. A setup may
    name an answer on the track platform after it: true, false, or null for the rows of runs
    that kept no record of it."""
    either = []
    for setup in setups or []:
        if not re.fullmatch(r"\d+/[1-4]/[xz](/(true|false|null))?", setup, re.IGNORECASE):
            raise SystemExit(f"--setup {setup}: a setup is <pyramid>/<corner>/<edge>, such as 84/3/x, and may name an answer on the "
                             "track platform after it: 84/3/x/true, 84/3/x/false, or 84/3/x/null for no record")
        p, c, e, *contact = setup.split("/")
        terms = [f"pyramid = {int(p)}", f"corner = {int(c)}", f"edge = '{e.lower()}'"]
        if contact:
            terms.append(f"{CONTACT} IS NULL" if contact[0].lower() == "null" else f"{CONTACT} = {contact[0].lower()}")
        either.append("(" + " AND ".join(terms) + ")")
    conditions = []
    if either:
        conditions.append(either[0] if len(either) == 1 else "(" + " OR ".join(either) + ")")
    if where and where.strip():
        conditions.append(f"({where.strip()})" if conditions else where.strip())
    return " AND ".join(conditions)


def describe_filter(where):
    """A mirror's filter in words, for messages."""
    return f"the squish cancels where {' '.join(where.split())}" if where else "every squish cancel"


def check_filter(where):
    """Refuses a filter that is not a condition on squish_cancels, such as one that names a
    column the view has not got. The condition may ask the runs table about the row's run, as
    the database viewer's New mirror... writes a filter on the runs' settings: run IN (SELECT
    run FROM runs WHERE ...). Only the condition is checked, against the views' columns: no
    file is read."""
    if not where:
        return
    import duckdb
    connection = duckdb_connect()
    try:
        connection.execute("\n".join(query_macros()))
        connection.execute(f"CREATE VIEW runs AS {runs_view([])}")
        connection.execute(f"DESCRIBE SELECT * FROM ({squish_cancels_view([], {})}) WHERE ({where})")
    except duckdb.Error as error:
        refuse(f"the filter is not a condition on squish_cancels, with the runs table beside it: {error}")
    finally:
        connection.close()


def fetch_into(source, target, name, size=None, counts=None):
    """A file of the store into the mirror's folder under its own name, unless the folder has it
    already: a data file never changes, so one of the same name and size is the same file.
    counts, a list of two, gets the file and its bytes added when it is fetched."""
    path = target.root / name
    if path.exists() and (size is None or path.stat().st_size == size):
        return
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    source.fetch(name, temporary)
    os.replace(temporary, path)
    if counts is not None:
        counts[0] += 1
        counts[1] += path.stat().st_size


def sync_mirror(source, target):
    """Brings a mirror up to date with its store, by the mirror's own filter
    (docs/solutions-database.md, "Mirrors").

    The store's manifest names the runs in each of its files, and the mirror's names every run
    the mirror has checked (mirrorRuns). So a sync reads only the store's files that hold a run
    new to the mirror, and of those files only the new runs' rows: what the store has added
    since the last sync. A file that a merge wrote again only to drop rows holds runs the mirror
    has checked, and is not read. One that a merge combined from small files is read when it
    holds a new run (merge).

    For each folder of the store's squish cancels (a setup and an answer on the track
    platform), the new runs' rows that pass the filter, as the store's view gives them, go
    into a file of the mirror's own, part-mirror-<time>.parquet, in the same folder. DuckDB
    reads no row of a folder whose name the filter rules out, only the footers of its files,
    where it finds which columns they have. It streams the rows to the disk, its memory held
    to 1 GB, so the disk holds no more than the mirror. The runs table
    and the table of pushes are copied whole before that, and a filter that asks the runs
    table about a row's run reads that copy. A run's rows are filtered once, by the sync that
    first reads the run: a config that a merge fills in later, for a run published before
    that column, is not looked at. Then the sync looks for the rows of the mirror that the
    new runs replaced (publish), a setup at a time, by their state: the store keeps one copy
    of each squish cancel of a setup, so a new run's row with the state of a row the mirror
    holds is the copy that replaced it, unless the two answer differently on the track
    platform (duplicates). A copy with an answer replaces one without, which is in another
    folder of the setup. They go on the mirror's own list of replaced rows, which its views
    leave out, since its files keep them. It writes the input trees the new rows' inputs are
    in, each cut to the nodes those rows need, copies the schema, and fetches the configs of
    the runs the new rows are of, and the source movie of any run of the mirror that it lacks
    (the database viewer's release begins a row's movie with it; ROADMAP 4.52). Their
    hand-overs, 1.6 MB a run on 2026-12-09, are fetched only when a push or a rerun first
    needs them (run_file): a movie of a row whose inputs are stored needs neither. The manifest is written last, with the store's list of
    retracted runs, whose rows the views leave out. Then the files the manifest does not list
    are removed: those the store no longer lists, and any left by a sync that was stopped. A
    sync that is stopped leaves the mirror as it was."""
    copy, version = target.read_json("manifest.json")
    store = source.manifest()
    if not store["tables"].get("runs"):
        raise SystemExit(f"the store at {source.location} has no runs yet")
    where = copy.get("mirrorFilter") or ""
    seen = set(copy["mirrorRuns"])
    retracted = sorted({entry["run"] for entry in store["retracted"]})
    published = {run for entry in store["tables"]["runs"] for run in entry["runs"]}
    new_runs = published - seen - set(retracted)
    names = source.schema().get("names", {})
    # The time, and six random digits: a sync that follows a stopped one within the second
    # does not take the name of a file the stopped one left.
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d-%H%M%S-") + os.urandom(3).hex()
    notes = {"sc_db.mirrorOf": source.location, "sc_db.mirrorFilter": where}
    work = Path(tempfile.mkdtemp(prefix="sc_db_mirror_"))
    connection = duckdb_connect()
    try:
        connection.execute(f"SET memory_limit = '{MIRROR_MEMORY}'; SET threads = {MIRROR_THREADS}; SET enable_external_file_cache = false; "
                           f"SET temp_directory = {sql_text((work / 'spill').as_posix())};")
        connection.execute("\n".join(source.duckdb_settings()))
        connection.execute("\n".join(query_macros()))

        # The runs table and the table of pushes, whole: they are small, and a merge may have
        # combined their files since.
        copied = [0, 0]
        for entry in store["tables"]["runs"] + store["tables"].get("bully_pushes", []):
            fetch_into(source, target, entry["path"], entry["bytes"], copied)
        runs_paths = [target.path(entry["path"]) for entry in store["tables"]["runs"]]
        runs_files = ", ".join(sql_text(path) for path in runs_paths)
        # The runs table as the store's view has it, from that copy: the filter may ask it
        # about a row's run (check_filter).
        connection.execute(f"CREATE VIEW runs AS {runs_view(runs_paths, retracted, missing_columns(connection, 'runs', runs_paths))}")

        # The squish cancels, a folder at a time: the new runs' rows the filter passes. Then, a
        # setup at a time, the rows of the mirror that the new runs replaced.
        by_folder, by_setup, held = {}, {}, {}
        for entry in store["tables"].get("squish_cancels", []):
            if set(entry["runs"]) & new_runs:
                by_folder.setdefault(folder_of(entry["path"]), []).append(entry)
                by_setup.setdefault(setup_of(entry["path"]), []).append(entry)
        for entry in copy["tables"].get("squish_cancels", []):
            held.setdefault(setup_of(entry["path"]), []).append(entry)
        rows_kept = kept_rows(retracted, store["replacedRows"])
        columns = ", ".join(f'"{name}"' for name, *_ in file_columns("squish_cancels"))
        state = ", ".join(f'"{name}"' for name in EXPORT_STATE)
        whole = " AND ".join(f'"{name}" IS NOT NULL' for name in EXPORT_STATE)  # a row that lacks part of its state has no duplicate

        def new_rows(entries):
            """The store's view over some of its files, and the condition on its new runs."""
            paths = [source.path(entry["path"]) for entry in entries]
            runs = sorted(set().union(*(entry["runs"] for entry in entries)) & new_runs)
            return (squish_cancels_view(paths, names, rows_kept, missing_columns(connection, "squish_cancels", paths)), runs,
                    f"run IN ({', '.join(sql_text(run) for run in runs)})")

        added, replaced, read, passed_none = [], {}, [0, 0], 0
        for folder, entries in sorted(by_folder.items()):
            rows, runs, new = new_rows(entries)
            name = f"{folder}/part-mirror-{stamp}.parquet"
            path = target.root / name
            temporary = path.with_name(path.name + ".tmp")
            copy_to_parquet(connection, f"SELECT {columns} FROM ({rows}) WHERE {new}" + (f" AND ({where})" if where else ""),
                            temporary, (), notes=notes)
            counts = dict(connection.execute(f"SELECT run, count(*) FROM read_parquet({sql_text(temporary.as_posix())}) GROUP BY run").fetchall())
            if counts:
                os.replace(temporary, path)
                added.append({"path": name, "rows": sum(counts.values()), "bytes": path.stat().st_size, "runs": sorted(counts)})
            else:
                temporary.unlink()
            read[0] += len(entries)
            read[1] += sum(entry["bytes"] for entry in entries)
            # A folder whose name the filter rules out is not read, and is only counted: a store
            # has up to three folders for each of its setups.
            if counts:
                print(f"{folder}: {sum(counts.values()):,} squish cancels of {len(counts)} of the {len(runs)} new run(s) with rows in this "
                      f"folder, which are in {len(entries)} file(s) of the store, {sum(entry['bytes'] for entry in entries):,} bytes")
            else:
                passed_none += 1
        if passed_none:
            print(f"no row of the new runs passes the filter in {passed_none} {'other ' if added else ''}"
                  f"folder{'s' if passed_none > 1 else ''} of the store")
        for setup, entries in sorted(by_setup.items()):
            if not held.get(setup):
                continue
            rows, runs, new = new_rows(entries)
            mine = ", ".join(sql_text(target.path(entry["path"])) for entry in held[setup])
            for run, ordinal, by in connection.execute(
                    f"SELECT m.run, m.ordinal, n.run FROM read_parquet([{mine}], union_by_name = true{FOLDER_OPTIONS}) AS m "
                    f"JOIN (SELECT run, {state}, {CONTACT} FROM ({rows}) WHERE {new} AND {whole}) AS n USING ({state}) "
                    f"WHERE m.{CONTACT} IS NULL OR n.{CONTACT} IS NULL OR m.{CONTACT} = n.{CONTACT}").fetchall():
                replaced.setdefault((run, by), set()).add(ordinal)

        # The input trees: of each new run with rows, the nodes its rows' inputs go through,
        # from their parents up to the root, and no others. A movie is made from them alone.
        with_rows = sorted({run for entry in added for run in entry["runs"]})
        wanted = f"run IN ({', '.join(sql_text(run) for run in with_rows)})"
        trees = []
        tree_entries = [entry for entry in store["tables"].get("inputs", []) if set(entry["runs"]) & set(with_rows)]
        if tree_entries:
            tree_files = ", ".join(sql_text(source.path(entry["path"])) for entry in tree_entries)
            new_files = ", ".join(sql_text(target.path(entry["path"])) for entry in added)
            connection.execute(f"CREATE TEMP TABLE tree AS SELECT run, node, parent FROM read_parquet([{tree_files}], union_by_name = true) "
                               f"WHERE {wanted}")
            connection.execute("CREATE TEMP TABLE needed AS WITH RECURSIVE up(run, node) AS ("
                               f"SELECT DISTINCT run, inputsParent FROM read_parquet([{new_files}], union_by_name = true) WHERE inputsParent > 0 "
                               "UNION SELECT t.run, t.parent FROM tree AS t JOIN up AS u ON t.run = u.run AND t.node = u.node "
                               "WHERE t.parent > 0) SELECT run, node FROM up")
            needed, nodes = connection.execute("SELECT (SELECT count(*) FROM needed), (SELECT count(*) FROM tree)").fetchone()
            if needed:
                name = f"inputs/part-mirror-{stamp}.parquet"
                path = target.root / name
                temporary = path.with_name(path.name + ".tmp")
                tree_columns = ", ".join(f'i."{column}"' for column, *_ in INPUTS)
                copy_to_parquet(connection, f"SELECT {tree_columns} FROM read_parquet([{tree_files}], union_by_name = true) AS i "
                                "SEMI JOIN needed AS n ON i.run = n.run AND i.node = n.node ORDER BY i.run, i.node", temporary, (), notes=notes)
                os.replace(temporary, path)
                trees.append({"path": name, "rows": needed, "bytes": path.stat().st_size,
                              "runs": [run for (run,) in connection.execute("SELECT DISTINCT run FROM needed ORDER BY run").fetchall()]})
            print(f"input trees: {needed:,} of the {nodes:,} nodes of the new runs' trees, those the new rows' inputs go through"
                  + (f", {trees[0]['bytes']:,} bytes" if trees else ""))

        # The configs of the runs the new rows are of, for their reruns and their pushes, which
        # fetch the hand-overs when they need them (run_file); and when each run that replaced
        # a row of the mirror was published.
        if with_rows:
            for (config,) in connection.execute(f"SELECT DISTINCT configSha256 FROM read_parquet([{runs_files}], "
                                                f"union_by_name = true) WHERE {wanted}").fetchall():
                if config:
                    fetch_into(source, target, f"configs/{config}.json")
        # The source movies of every run the mirror has rows of, its earlier runs among them, for
        # the database viewer's release (ROADMAP 4.52). A mirror made before the store kept them
        # gets them at its next sync. A store that has not got one yet is told of: the first
        # publish of a run made from that movie uploads it.
        mirrored = sorted({run for entry in copy["tables"].get("squish_cancels", []) + added for run in entry["runs"]} - set(retracted))
        movies_lacking = []
        if mirrored:
            of_mirrored = f"run IN ({', '.join(sql_text(run) for run in mirrored)})"
            for (movie,) in connection.execute(f"SELECT DISTINCT movieSha256 FROM read_parquet([{runs_files}], "
                                               f"union_by_name = true) WHERE {of_mirrored}").fetchall():
                name = f"movies/{movie}.m64"
                if not (target.root / name).exists():
                    if source.exists(name):
                        fetch_into(source, target, name)
                    else:
                        movies_lacking.append(name)
        when = {}
        if replaced:
            replacing = ", ".join(sql_text(by) for by in sorted({by for _, by in replaced}))
            when = dict(connection.execute(f"SELECT run, publishedAt FROM read_parquet([{runs_files}], union_by_name = true) "
                                           f"WHERE run IN ({replacing})").fetchall())
    finally:
        connection.close()
        shutil.rmtree(work, ignore_errors=True)

    schema = source.read("schema.json")[0]
    if schema is not None:
        target.replace("schema.json", schema, target.read("schema.json")[1])
    replaced_rows = list(copy.get("replacedRows", []))
    listed = {(entry["run"], ordinal) for entry in replaced_rows for ordinal in entry["ordinals"]}
    found = 0
    for (run, by), ordinals in sorted(replaced.items()):
        fresh = sorted(ordinal for ordinal in ordinals if (run, ordinal) not in listed)
        if fresh:
            replaced_rows.append({"run": run, "ordinals": fresh, "by": by, "at": when.get(by) or utc_now()})
            found += len(fresh)
    synced = {
        "store": LAYOUT,
        "tables": {"squish_cancels": copy["tables"].get("squish_cancels", []) + added, "runs": store["tables"]["runs"],
                   "inputs": copy["tables"].get("inputs", []) + trees, "bully_pushes": store["tables"].get("bully_pushes", [])},
        "retracted": store["retracted"],
        "replaced": [],
        "replacedRows": replaced_rows,
        "mirrorOf": source.location,
        "mirrorFilter": where,
        "mirrorRuns": sorted(seen | published),
        "madeAt": copy.get("madeAt"),
        "mirroredAt": utc_now(),
    }
    if not target.replace("manifest.json", (json.dumps(synced, indent=1) + "\n").encode("utf-8"), version):
        refuse(f"the mirror at {target.location} changed while this sync ran: another sync of it ran at the same time. Run it again")

    listed_files = {entry["path"] for entries in synced["tables"].values() for entry in entries}
    stuck = []
    for path in mirror_files(target, tables_only=True):
        if path.relative_to(target.root).as_posix() not in listed_files:
            try:
                path.unlink()
            except OSError:
                stuck.append(path)  # open in another program, as a viewer that reads the mirror
    remove_empty_folders(target)
    count = target.connect().execute("SELECT count(*) FROM squish_cancels").fetchone()[0]
    holding = {run for entry in synced["tables"]["squish_cancels"] for run in entry["runs"]} - set(retracted)
    print(f"the mirror at {target.location} has {count:,} squish cancels of {len(holding)} run(s), of {describe_filter(where)}. "
          f"This sync checked {len(new_runs)} new run(s), which are in {read[0]} of the store's files, {read[1]:,} bytes in all, "
          f"and added {sum(entry['rows'] for entry in added):,} squish cancels"
          + (f"; {found:,} of the mirror's are replaced by a new run's copy, which has values where they have none" if found else "")
          + (f"; it copied {copied[0]} file(s) of the runs and the pushes, {copied[1]:,} bytes" if copied[0] else "")
          + (f"; the store has no copy yet of {len(movies_lacking)} source movie(s) of the mirror's runs, which the database "
             "viewer's release needs for their movies: the first publish of a run made from such a movie uploads it"
             if movies_lacking else "")
          + (f"; {len(stuck)} file(s) it no longer lists could not be removed, being open in another program: the next sync "
             "removes them" if stuck else ""))


def mirror_files(target, tables_only=False):
    """The files in a mirror's folder that are the mirror's, each with any .tmp a stop left:
    those under the folders of its tables and its table of pushes, and unless tables_only its
    configs, hand-overs and source movies, its schema and its manifest, the manifest last. A
    file the reader put in the folder is none of them."""
    found = []
    for folder in MIRROR_TABLE_FOLDERS + (() if tables_only else MIRROR_OTHER_FOLDERS):
        if (target.root / folder).is_dir():
            found += sorted(path for path in (target.root / folder).rglob("*") if path.is_file())
    for name in [BULLY_PUSHES_FILE] + ([] if tables_only else ["schema.json", "manifest.json"]):
        found += [path for path in (target.root / (name + ".tmp"), target.root / name) if path.is_file()]
    return found


def remove_empty_folders(target):
    """Removes the folders of a mirror's files that hold no file, the deepest first."""
    for folder in MIRROR_TABLE_FOLDERS + MIRROR_OTHER_FOLDERS:
        top = target.root / folder
        if not top.is_dir():
            continue
        for path in sorted((path for path in top.rglob("*") if path.is_dir()), key=lambda path: len(path.parts), reverse=True) + [top]:
            try:
                path.rmdir()
            except OSError:
                pass  # it holds files


def delete_mirror(target, yes=False):
    """sc_db.py mirror --delete: deletes a mirror, after asking unless yes (remove_mirror). The
    store it copies is not touched."""
    copy = target.read_json("manifest.json")[0] if target.root.is_dir() else None
    if copy is None:
        raise SystemExit(f"there is no mirror at {target.location}: it has no manifest.json")
    if not copy.get("mirrorOf"):
        refuse(f"{target.location} holds a store of its own, not a mirror, and is not deleted")
    files = mirror_files(target)
    print(f"the mirror at {target.location}, of {copy['mirrorOf']}: {len(files):,} files, {sum(path.stat().st_size for path in files):,} "
          "bytes. The store it copies is not touched")
    if not yes and not ask("delete it?"):
        print("nothing deleted")
        return
    count, size, stays = remove_mirror(target)
    print(f"deleted the mirror at {target.location}: {count:,} files, {size:,} bytes"
          + ("; the folder stays, since it holds files that are not the mirror's" if stays else ""))


def remove_mirror(target):
    """Deletes a mirror (the maintainer, 2026-12-09): its files (mirror_files), the manifest
    last, so that a delete that stops leaves a mirror to delete again; the folders they were in;
    and the mirror's folder itself unless it holds files that are not the mirror's. It takes
    the mirror off this machine's list of mirrors, and out of the database viewer's choice for
    its next start. Returns the files deleted, their bytes and whether the folder stays."""
    count, size = 0, 0
    for path in mirror_files(target):
        try:
            length = path.stat().st_size
            path.unlink()
        except OSError as error:
            raise SystemExit(f"could not delete {path} ({error}), as when another program has it open, such as a viewer that reads "
                             f"the mirror: close it and delete the mirror again. {count:,} of the mirror's files are deleted")
        count, size = count + 1, size + length
    remove_empty_folders(target)
    stays = target.root.is_dir() and any(target.root.iterdir())
    if target.root.is_dir() and not stays:
        target.root.rmdir()
    gone = os.path.normcase(os.path.normpath(target.location))

    def same(folder):
        return isinstance(folder, str) and "://" not in folder and os.path.normcase(os.path.normpath(os.path.abspath(folder))) == gone

    def drop(settings):
        settings = dict(settings, mirrors=[folder for folder in settings.get("mirrors", []) if not same(folder)])
        if same(settings.get("viewerStore")):
            settings.pop("viewerStore")
        return settings

    change_settings(drop)
    return count, size, stays


def quoted_folder(folder):
    """A folder as a command line takes it."""
    return f'"{folder}"' if " " in folder else folder


# --- retract ------------------------------------------------------------------------------------

def retract(args):
    """Withdraws runs: the manifest lists them as retracted, the views leave their rows out from
    then on and mark them in the runs view, and the next merge drops their rows from the files
    (docs/solutions-database.md, "A run"). --commit withdraws every run of the official build
    of a commit."""
    store = open_store(args.store).writable()
    runs = set(args.runs)
    if args.commit:
        if not re.fullmatch(r"[0-9a-f]{7,40}", args.commit):
            raise SystemExit(f"--commit {args.commit}: a commit is 7 to 40 hexadecimal digits")
        found = {run for (run,) in store.connect().execute("SELECT run FROM runs WHERE starts_with(\"commit\", ?)", [args.commit]).fetchall()}
        if not found:
            raise SystemExit(f"no run at {store.location} was made by commit {args.commit}")
        runs |= found
    if not runs:
        raise SystemExit("name the runs to retract, or a commit with --commit")
    unknown = runs - store.published_runs()
    if unknown:
        refuse(f"not runs of the store at {store.location}: {', '.join(sorted(unknown))}")
    already = {entry["run"] for entry in store.manifest()["retracted"]}
    for run in sorted(runs & already):
        print(f"run {run} is retracted already")
    new = sorted(runs - already)
    if not new:
        return
    print(f"to retract at {store.location}, their rows left out from now on and dropped from the files by the next merge:")
    for run in new:
        print(f"  {run}")
    print("Their squish cancels leave the store with them, also any that another run found too: the store keeps one copy of each "
          "squish cancel, so the other run's copy is not in it (docs/solutions-database.md, \"Duplicates\")")
    if not args.yes and not ask("retract them?"):
        print("nothing retracted")
        return
    by = args.by or git("config", "user.name") or ""
    at = utc_now()

    def add(manifest):
        manifest = manifest or empty_manifest()
        have = {entry["run"] for entry in manifest.setdefault("retracted", [])}
        manifest["retracted"] += [{"run": run, "at": at, "by": by, "reason": args.reason or ""} for run in new if run not in have]
        return manifest

    store.change_json("manifest.json", add)
    print(f"retracted {len(new)} run(s)")


# --- merge --------------------------------------------------------------------------------------

def merge(args):
    """Merges the store's files, a folder at a time, in two kinds of work kept apart (the
    maintainer, 2026-12-09; docs/solutions-database.md, "The store" and "Mirrors").

    A folder's small files are combined into large ones, in the store's order, when there are
    two or more. A file is small when it is under half the size merge writes, which is 1 GB
    unless --file-mb says otherwise. Small files that add up to more than half that size become
    files of half to all of it, which later merges leave alone, so the next merge combines only
    what was published since and what was left small. Small files that add up to less become
    one small file, which the next merge combines again. A written file can come out a little
    smaller than the files it was made from, most where rows were dropped, and one under half
    is combined again.

    A file that holds rows to drop, and is not among the small files combined, is written
    again on its own, without them: the rows of the retracted runs, the rows the manifest
    lists as replaced (replacedRows), and repeats of a squish cancel among its rows, of which
    it keeps the earliest run's row (docs/solutions-database.md, "Duplicates"). So is a file
    that still holds a column dropped from its table (DROPPED_COLUMNS), which the new file
    leaves out; schema.json loses such a column too. And so is a file with a row whose flag
    a correction changes (CORRECTED_FLAGS): the new file has the corrected values, and
    schema.json the flag's meaning as this script has it. Written on its own, such a file holds only
    runs it held before, which a mirror has checked already, so a sync of the mirror does not
    read it. Combined with other files, it would hold their runs too, and a sync would read all
    of it for a new one.

    The new files are added, then the manifest swaps them for the old ones in one write.
    The old files stay in the store for --keep-hours (24): a reader whose session opened the
    views before, or a sync of a mirror that read the manifest before, still finds them. merge
    deletes them when it runs again after that time."""
    store = open_store(args.store).writable()
    file_bytes = int(args.file_mb * (1 << 20))
    delete_replaced(store, args.keep_hours)
    manifest = store.manifest()
    retracted = sorted({entry["run"] for entry in manifest["retracted"]})
    replaced_rows = list(manifest["replacedRows"])
    replaced_runs = {entry["run"] for entry in replaced_rows}
    footers = duckdb_connect()
    footers.execute("\n".join(store.duckdb_settings()))
    plan = []
    for table in TABLES:
        if table == "bully_pushes":
            continue  # one small file, written once, with no run's rows in it
        holding = (holding_dropped(footers, store, table, manifest["tables"].get(table, []))
                   | holding_uncorrected(footers, store, table, manifest["tables"].get(table, [])))
        # A run's own row stays, marked retracted; its squish cancels and its tree go.
        left_out = set() if table == "runs" else set(retracted) | (replaced_runs if table == "squish_cancels" else set())
        folders = {}
        for entry in manifest["tables"].get(table, []):
            folders.setdefault(entry["path"].rsplit("/", 1)[0], []).append(entry)
        for folder, entries in sorted(folders.items()):
            small = [entry for entry in entries if entry["bytes"] < file_bytes / 2]
            combined = small if len(small) >= 2 else []
            if combined:
                plan.append((table, folder, combined))
            for entry in entries:
                if entry not in combined and (set(entry["runs"]) & left_out or entry["path"] in holding):
                    plan.append((table, folder, [entry]))
    footers.close()
    if not plan:
        print(f"nothing to merge at {store.location}")
        return

    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%d-%H%M%S")
    numbers = {}  # the files written into each folder, for their names
    work = Path(tempfile.mkdtemp(prefix="sc_db_merge_"))
    try:
        done = []
        for table, folder, entries in plan:
            # A database file of its own, so a sort larger than memory goes to the disk.
            connection = duckdb_connect(str(work / f"merge-{len(done)}.duckdb"))
            connection.execute(f"SET temp_directory = {sql_text((work / 'spill').as_posix())};")
            connection.execute("\n".join(store.duckdb_settings()))
            source = (f"read_parquet([{', '.join(sql_text(store.path(entry['path'])) for entry in entries)}], "
                      "union_by_name = true, hive_partitioning = false)")
            available = {name for name, *_ in connection.execute(f"DESCRIBE SELECT * FROM {source}").fetchall()}
            dropped = sorted(available & set(DROPPED_COLUMNS.get(table, [])))
            unknown = available - {column[0] for column in TABLES[table]} - set(dropped)
            if unknown:
                refuse(f"files of {folder} have columns this sc_db.py does not know, {', '.join(sorted(unknown))}: a later version "
                       "published them. Merge with that version")
            selected = merge_select(table, available, retracted, source, replaced_rows)
            if table == "runs":
                selected = with_configs(connection, store, selected)
            connection.execute(f"CREATE TABLE merged AS {ordered(table, f'({selected})')}")
            total = connection.execute("SELECT count(*) FROM merged").fetchone()[0]
            before = sum(entry["rows"] for entry in entries)
            causes, corrections = [], []
            if before > total and table != "runs":
                listed = ", ".join(sql_text(run) for run in retracted)
                live = connection.execute(f"SELECT count(*) FROM {source} WHERE run NOT IN ({listed})").fetchone()[0] if retracted else before
                kept = kept_rows(retracted, replaced_rows) if table == "squish_cancels" else None
                not_replaced = connection.execute(f"SELECT count(*) FROM {source} WHERE {kept}").fetchone()[0] if kept else live
                for number, what in ((before - live, "rows of retracted runs"), (live - not_replaced, "replaced rows"),
                                     (not_replaced - total, "repeats of a squish cancel")):
                    if number:
                        causes.append(f"{number:,} {what}")
            causes += [f"the column {name}" for name in dropped]
            for name, condition in CORRECTED_FLAGS.get(table, {}).items():
                if flag_columns(name, condition) <= available:
                    changed = connection.execute(f'SELECT count(*) FROM {source} WHERE "{name}" = true AND ({condition}) IS NOT TRUE').fetchone()[0]
                    if changed:
                        corrections.append(f"{name} in {changed:,} row(s) of the files")
            pieces = max(1, -(-sum(entry["bytes"] for entry in entries) // file_bytes))
            per = max(1, -(-total // pieces))
            new = []
            for start in range(0, total, per):
                rows = f"SELECT * FROM merged WHERE rowid >= {start} AND rowid < {start + per} ORDER BY rowid"
                runs = [run for (run,) in connection.execute(f"SELECT DISTINCT run FROM ({rows})").fetchall()]
                numbers[folder] = numbers.get(folder, -1) + 1
                name = f"{folder}/part-merged-{stamp}-{numbers[folder]:03d}.parquet"
                size = copy_to_parquet(connection, rows, work / name, runs, [entry["path"] for entry in entries])
                new.append({"path": name, "rows": min(per, total - start), "bytes": size, "runs": sorted(runs)})
            connection.close()
            what = (f"{len(entries)} small files combined" if len(entries) > 1
                    else f"{entries[0]['path'].rsplit('/', 1)[1]} written again on its own")
            print(f"{folder}: {what}, {sum(entry['bytes'] for entry in entries):,} bytes, "
                  f"{before:,} rows, into {len(new)} file(s), {sum(entry['bytes'] for entry in new):,} bytes"
                  + (f"; dropped {', '.join(causes)}" if causes else "")
                  + (f"; corrected {', '.join(corrections)}" if corrections else ""))
            done.append((table, entries, new))

        added = [entry for _, _, new in done for entry in new]
        if not confirm_upload(store, sum(entry["bytes"] for entry in added), args.yes, "merge them?"):
            print("nothing merged")
            return
        for entry in added:
            if not store.add(entry["path"], work / entry["path"]):
                refuse(f"{entry['path']} is in the store already: another merge ran in the same second")
    finally:
        shutil.rmtree(work, ignore_errors=True)
    at = utc_now()
    # Every file that held a replaced row was merged without it, so those rows are gone.
    merged_runs = {run for table, entries, _ in done if table == "squish_cancels" for entry in entries for run in entry["runs"]}
    deleted_rows = [entry for entry in replaced_rows if entry["run"] in merged_runs]

    def swap(manifest):
        for table, entries, new in done:
            live = {entry["path"] for entry in manifest["tables"].get(table, [])}
            gone = [entry["path"] for entry in entries if entry["path"] not in live]
            if gone:
                refuse(f"the store changed while this merge ran: {gone[0]} is no longer live, so nothing was merged")
            old = {entry["path"] for entry in entries}
            manifest["tables"][table] = [entry for entry in manifest["tables"][table] if entry["path"] not in old] + new
            manifest.setdefault("replaced", []).extend({"path": entry["path"], "bytes": entry["bytes"], "at": at} for entry in entries)
        manifest["replacedRows"] = [entry for entry in manifest.get("replacedRows", []) if entry not in deleted_rows]
        return manifest

    try:
        store.change_json("manifest.json", swap)
    except SystemExit:
        store.delete(entry["path"] for entry in added)
        raise
    schema = store.schema()
    if any(column["name"] in dropped for table, dropped in DROPPED_COLUMNS.items() for column in schema["tables"].get(table, [])):
        store.change_json("schema.json", without_dropped)
    if with_corrected_meanings(json.loads(json.dumps(schema))) != schema:
        store.change_json("schema.json", with_corrected_meanings)
    print(f"merged at {store.location}; the {sum(len(entries) for _, entries, _ in done)} file(s) it replaced stay for "
          f"{args.keep_hours:g} hours, until a merge after that deletes them")
    delete_replaced(store, args.keep_hours)


def holding_dropped(connection, store, table, entries):
    """The names of a table's files, among entries, that still hold a column dropped from the
    table (DROPPED_COLUMNS), as their footers list their columns."""
    dropped = DROPPED_COLUMNS.get(table)
    if not dropped or not entries:
        return set()
    names = {store.path(entry["path"]): entry["path"] for entry in entries}
    files = ", ".join(sql_text(path) for path in names)
    columns = ", ".join(sql_text(name) for name in dropped)
    found = {file for (file,) in connection.execute(
        f"SELECT DISTINCT file_name FROM parquet_schema([{files}]) WHERE name IN ({columns})").fetchall()}
    unnamed = found - set(names)
    if unnamed:
        refuse(f"DuckDB names a file {next(iter(unnamed))}, which is none of the files asked about")
    return {names[file] for file in found}


def holding_uncorrected(connection, store, table, entries):
    """The names of a table's files, among entries, that hold a row whose flag a correction
    changes (CORRECTED_FLAGS): the flag is true and its condition does not hold. Only the
    files with every column the rule reads are asked, as their footers list their columns, and
    of those DuckDB reads only the row groups that have a true value of the flag."""
    flags = CORRECTED_FLAGS.get(table)
    if not flags or not entries:
        return set()
    names = {store.path(entry["path"]): entry["path"] for entry in entries}
    files = ", ".join(sql_text(path) for path in names)
    have = {}
    for file, column in connection.execute(f"SELECT file_name, name FROM parquet_schema([{files}])").fetchall():
        have.setdefault(file, set()).add(column)
    found = set()
    for name, condition in flags.items():
        asked = sorted(file for file, columns in have.items() if flag_columns(name, condition) <= columns)
        if asked:
            found |= {file for (file,) in connection.execute(
                f"SELECT DISTINCT filename FROM read_parquet([{', '.join(sql_text(file) for file in asked)}], union_by_name = true, "
                f'hive_partitioning = false, filename = true) WHERE "{name}" = true AND ({condition}) IS NOT TRUE').fetchall()}
    unnamed = found - set(names)
    if unnamed:
        refuse(f"DuckDB names a file {next(iter(unnamed))}, which is none of the files asked about")
    return {names[file] for file in found}


def merge_select(table, available, retracted, source, replaced_rows=()):
    """The rows of a merged file from its files, with the columns its files hold
    (file_columns) in the table's order and types: a column no file has yet is NULL. The rows
    of the retracted runs are left out, but for their runs' own rows, which are kept and
    marked. Of the squish cancels, the replaced rows are left out too, and of the copies of
    one squish cancel, all but the earliest run's: repeats published before publish looked for
    duplicates. The files merged are of one folder, so of one answer on the track platform.
    A corrected flag is written with its corrected values (CORRECTED_FLAGS)."""
    listed = ", ".join(sql_text(run) for run in retracted)
    flags = {name: condition for name, condition in CORRECTED_FLAGS.get(table, {}).items() if flag_columns(name, condition) <= available}
    columns = []
    for name, kind, _, _, _ in file_columns(table):
        if table == "runs" and name == "retracted" and retracted:
            columns.append(f"coalesce(retracted, false) OR run IN ({listed}) AS retracted")
        elif name in flags:
            columns.append(f"CAST({corrected_flag(name, flags[name])} AS {DUCKDB_TYPES[kind]}) AS \"{name}\"")
        elif name in available:
            columns.append(f"CAST(\"{name}\" AS {DUCKDB_TYPES[kind]}) AS \"{name}\"")
        else:
            columns.append(f"NULL::{DUCKDB_TYPES[kind]} AS \"{name}\"")
    if table == "squish_cancels":
        kept = kept_rows(retracted, replaced_rows)
        state = ", ".join(f'"{name}"' for name in EXPORT_STATE)
        partial = " OR ".join(f'"{name}" IS NULL' for name in EXPORT_STATE)  # a row that lacks part of its state has no duplicate
        return (f"SELECT {', '.join(columns)} FROM {source}{f' WHERE {kept}' if kept else ''} "
                f"QUALIFY row_number() OVER (PARTITION BY {state} ORDER BY run, ordinal) = 1 OR {partial}")
    where = f" WHERE run NOT IN ({listed})" if retracted and table != "runs" else ""
    return f"SELECT {', '.join(columns)} FROM {source}{where}"


def with_configs(connection, store, selected):
    """The runs' rows of a merge, with the config column filled in for the runs published
    before it: each from its run's file under configs/, as publish makes it (config_column).
    A run whose file the store has not got keeps an empty config."""
    lacking = [sha for (sha,) in connection.execute(f"SELECT DISTINCT configSha256 FROM ({selected}) WHERE config IS NULL AND configSha256 IS NOT NULL").fetchall()]
    configs = {}
    for sha in lacking:
        text = store.read(f"configs/{sha}.json")[0]
        if text is not None:
            configs[sha] = config_column(text.decode("utf-8"))
    if not configs:
        return selected
    filled = connection.execute(f"SELECT count(*) FROM ({selected}) WHERE config IS NULL AND configSha256 IN ({', '.join(sql_text(sha) for sha in configs)})").fetchone()[0]
    print(f"runs: the config column filled in for {filled} run(s) published before it, from {len(configs)} file(s) under configs/")
    connection.execute("CREATE TABLE stored_configs (sha VARCHAR, config VARCHAR)")
    connection.executemany("INSERT INTO stored_configs VALUES (?, ?)", list(configs.items()))
    return (f"SELECT r.* REPLACE (coalesce(r.config, CAST(c.config AS JSON)) AS config) FROM ({selected}) r "
            "LEFT JOIN stored_configs c ON c.sha = r.configSha256")


def delete_replaced(store, hours):
    """Deletes the files that merges replaced the given hours or more before, then takes them off
    the manifest's list. A file already gone is no matter."""
    now = datetime.datetime.now(datetime.timezone.utc)

    def due(entry):
        at = datetime.datetime.strptime(entry["at"], "%Y-%m-%dT%H:%M:%SZ").replace(tzinfo=datetime.timezone.utc)
        return now - at >= datetime.timedelta(hours=hours)

    old = [entry for entry in store.manifest()["replaced"] if due(entry)]
    if not old:
        return
    store.delete(entry["path"] for entry in old)
    paths = {entry["path"] for entry in old}
    store.change_json("manifest.json", lambda manifest: dict(manifest, replaced=[e for e in manifest.get("replaced", []) if e["path"] not in paths]))
    print(f"deleted {len(old)} file(s) that merges replaced {hours:g} hours or more before, {sum(entry['bytes'] for entry in old):,} bytes")


# --- migrate ------------------------------------------------------------------------------------

def migrate(args):
    """sc_db.py migrate (docs/solutions-database.md, "The store"): moves a store or a mirror
    from the first layout of the squish cancels' folders, a folder for each setup, to the
    second, which has inside each setup's folder a folder for each answer on the track
    platform (the maintainer, 2026-12-12; LAYOUT above).

    Each file of the squish cancels is written again, as one file in the folder of each answer
    its rows have, under its own name: its rows in their order, without the column
    trackPlatformContact, which the folder's name gives from then on. A file with no such
    column goes to trackPlatformContact=NULL. The new files are added. Then manifest.json is
    written with the new files listed in place of the old and the second layout's number,
    nothing else changed, and only if nobody changed it since it was read: else the new files
    are deleted again, and the store is as it was. The old files stay in a store for 24 hours,
    as the files a merge replaces do, for a reader whose session opened the views before; a
    merge after that deletes them. In a mirror they are deleted at once. The input trees, the
    runs table and the table of pushes are the same in both layouts, and are neither read nor
    written.

    It also repairs a store or a mirror in the second layout whose manifest lists files of the
    first (the maintainer, 2026-12-12). An sc_db.py from before that day is not stopped from
    writing to the second layout, and its publish puts its file in the setup's folder, beside
    the answers' folders. DuckDB then refuses to read the store, for every reader. migrate
    moves those files as it moves a store of the first layout, and leaves the others."""
    store = open_store(args.store)
    old, version = store.read_json("manifest.json")
    if old is None:
        raise SystemExit(f"there is no store at {store.location}: it has no manifest.json")
    refuse_newer_layout(old, store.location)
    mirror = bool(old.get("mirrorOf"))
    if mirror and "mirrorRuns" not in old:
        refuse(f"{store.location} is a mirror made by an sc_db.py from before 2026-12-09, which copied the store's files whole, so it "
               f"cannot be brought up to date by a filter. Delete it (sc_db.py mirror {quoted_folder(store.location)} --delete) and "
               "make it again")
    listed = old["tables"].get("squish_cancels", [])
    entries = []  # the files of the first layout, which are moved
    for entry in listed:
        folders = [part.split("=")[0] for part in entry["path"].split("/")[1:-1]]
        if folders == list(SETUP_COLUMNS):
            entries.append(entry)
        elif folders != list(FOLDER_COLUMNS):
            refuse(f"{entry['path']}, a file the manifest lists, is in neither layout of the squish cancels' folders: "
                   "squish_cancels/pyramid=<slot>/corner=<corner>/edge=<edge>/<file>, or with trackPlatformContact=<answer>/ before <file>")
    repair = old.get("store", 1) >= LAYOUT
    if repair and not entries:
        print(f"{store.location} is in the second layout of the squish cancels' folders, and lists no file of the first: nothing to move")
        return
    notes = {"sc_db.mirrorOf": old["mirrorOf"], "sc_db.mirrorFilter": old.get("mirrorFilter") or ""} if mirror else None
    work = Path(tempfile.mkdtemp(prefix="sc_db_migrate_"))
    connection = duckdb_connect()
    try:
        connection.execute(f"SET temp_directory = {sql_text((work / 'spill').as_posix())};")
        new_entries, rows_by_folder, written_from = [], {}, {}
        for entry in entries:
            folder, name = entry["path"].rsplit("/", 1)
            # A file on R2 is downloaded once, then read on the disk: the queries below read it
            # four times or more.
            local = Path(store.path(entry["path"])) if isinstance(store, FolderStore) else work / "source.parquet"
            if not isinstance(store, FolderStore):
                store.fetch(entry["path"], local)
            source = f"read_parquet({sql_text(local.as_posix())}, hive_partitioning = false)"
            has_contact = CONTACT in {column for column, *_ in connection.execute(f"DESCRIBE SELECT * FROM {source}").fetchall()}
            found = {contact for (contact,) in connection.execute(f"SELECT DISTINCT {CONTACT} FROM {source}").fetchall()} if has_contact else {None}
            total = connection.execute(f"SELECT count(*) FROM {source}").fetchone()[0]
            written = 0
            for contact in [contact for contact in (True, False, None) if contact in found]:
                if has_contact:
                    rows = (f"SELECT * EXCLUDE ({CONTACT}) FROM {source} WHERE {CONTACT} "
                            + ("IS NULL" if contact is None else f"= {contact_value(contact)}"))
                else:
                    rows = f"SELECT * FROM {source}"
                path = f"{folder}/{CONTACT}={contact_value(contact)}/{name}"
                runs = [run for (run,) in connection.execute(f"SELECT DISTINCT run FROM ({rows}) ORDER BY run").fetchall()]
                size = copy_to_parquet(connection, rows, work / path, runs, [entry["path"]], notes)
                count = connection.execute(f"SELECT count(*) FROM read_parquet({sql_text((work / path).as_posix())})").fetchone()[0]
                new_entries.append({"path": path, "rows": count, "bytes": size, "runs": runs})
                written_from.setdefault(entry["path"], []).append(new_entries[-1])
                rows_by_folder[folder_of(path)] = rows_by_folder.get(folder_of(path), 0) + count
                written += count
            if written != total or total != entry["rows"]:
                refuse(f"{entry['path']} has {total:,} rows, its manifest says {entry['rows']:,}, and the files written from it have {written:,}")
            if not isinstance(store, FolderStore):
                local.unlink()

        print((f"to repair {store.location}, which is in the second layout of the squish cancels' folders but lists {len(entries)} "
               "file(s) of the first, as an sc_db.py from before 2026-12-12 writes them: their" if repair else
               f"to move {store.location} to the second layout of the squish cancels' folders: its {len(entries)} file(s) of squish "
               "cancels,")
              + f" {sum(entry['bytes'] for entry in entries):,} bytes, written again as {len(new_entries)} file(s), "
              f"{sum(entry['bytes'] for entry in new_entries):,} bytes:")
        for folder, count in sorted(rows_by_folder.items()):
            print(f"  {folder}: {count:,} squish cancels")
        if mirror:
            if not args.yes and not ask("move it?"):
                raise SystemExit("nothing moved")
        elif not confirm_upload(store, sum(entry["bytes"] for entry in new_entries), args.yes, "move it?"):
            raise SystemExit("nothing moved")
        for entry in new_entries:
            store.add(entry["path"], work / entry["path"], overwrite=True)  # no manifest lists it: one there is left by a migration that stopped
    finally:
        connection.close()
        shutil.rmtree(work, ignore_errors=True)

    at = utc_now()
    moving = {entry["path"] for entry in entries}
    squish = [new for entry in listed for new in (written_from.get(entry["path"], []) if entry["path"] in moving else [entry])]
    moved = dict(old, store=LAYOUT, tables=dict(old["tables"], squish_cancels=squish))
    if not mirror:
        moved["replaced"] = old.get("replaced", []) + [{"path": entry["path"], "bytes": entry["bytes"], "at": at} for entry in entries]
    if not store.replace("manifest.json", (json.dumps(moved, indent=1) + "\n").encode("utf-8"), version):
        new_paths = {entry["path"] for entry in new_entries}
        now = store.read_json("manifest.json")[0] or {}
        if new_paths & {entry["path"] for entry in now.get("tables", {}).get("squish_cancels", [])}:
            refuse(f"another migrate moved these files of {store.location} while this one ran, and lists them")
        store.delete(sorted(new_paths))
        refuse(f"the manifest of {store.location} changed while this migrate ran, as when an sc_db.py from before 2026-12-12 "
               "publishes, merges, retracts or syncs a mirror. Nothing was moved: run migrate again")
    if mirror:
        stuck = []
        for name in [entry["path"] for entry in entries]:
            try:
                store.delete([name])
            except OSError:
                stuck.append(name)  # open in another program, as a viewer that reads the mirror
        remove_empty_folders(store)
        print((f"repaired the mirror at {store.location}" if repair else f"moved the mirror at {store.location} to the second layout")
              + (f"; {len(stuck)} file(s) of the first could not be removed, being open in another program: the next sync removes "
                 "them" if stuck else ""))
        return
    print((f"repaired {store.location}" if repair else f"moved {store.location} to the second layout")
          + f". The {len(entries)} file(s) of the first layout stay for {KEEP_REPLACED_HOURS} hours, until a merge after that deletes them")


# --- fetch --------------------------------------------------------------------------------------

CONFIG = "tasfw-bruteforcers/bitfs-turnaround/config.json"  # the pipeline's config, as committed
JSONC_SCALAR = re.compile(r'"(?:[^"\\]|\\.)*"|-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?|true|false|null')


def committed_config(commit):
    """The pipeline's config as committed at a commit, as text. None when it has none."""
    committed = git("show", f"{commit}:{CONFIG}", binary=True)
    return None if committed is None else committed.decode("utf-8-sig")


def earlier_config(commit):
    """The config of the latest earlier build in this clone, with its commit: the config in
    build/releases/<c>/ of the first commit c before `commit` in its history that has one.
    Not the newest folder by date, which could be a build of another branch. None when no
    earlier build has a config."""
    folders = {path.parent.name for path in BUILDS.glob("*/config.json")} - {commit}
    for earlier in (git("rev-list", commit) or "").split() if folders else ():
        if earlier in folders:
            return earlier, BUILDS / earlier / "config.json"
    return None


def jsonc_skip(text, i):
    """The place in a config's text of the first character at or after i that is neither
    white space nor part of a // or /* */ comment."""
    while i < len(text):
        if text[i] in " \t\r\n":
            i += 1
        elif text.startswith("//", i):
            end = text.find("\n", i)
            i = len(text) if end < 0 else end
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            if end < 0:
                raise ValueError(f"the /* comment at character {i} is not closed")
            i = end + 2
        else:
            break
    return i


def jsonc_parse(text, i=0):
    """The value at place i of a config's text, JSON with // and /* */ comments as bitfs-turn
    reads it, with the place of every value in the text, so that a setting can be changed in
    the text and the comments stay. Returns the value's node and the place after it. A node
    has its start, its end and its value; an object's node also its members, each (key,
    place of the key, node), and an array's its items."""
    start = jsonc_skip(text, i)
    if text[start:start + 1] in ("{", "["):
        close = "}" if text[start] == "{" else "]"
        children, i = [], jsonc_skip(text, start + 1)
        while text[i:i + 1] != close:
            if i >= len(text):
                raise ValueError(f"the {text[start]} at character {start} is not closed")
            if close == "}":
                key = JSONC_SCALAR.match(text, i)
                if not key or text[i] != '"':
                    raise ValueError(f"a key was expected at character {i}")
                colon = jsonc_skip(text, key.end())
                if text[colon:colon + 1] != ":":
                    raise ValueError(f"a : was expected at character {colon}")
                child, i = jsonc_parse(text, colon + 1)
                children.append((json.loads(key.group()), key.start(), child))
            else:
                child, i = jsonc_parse(text, i)
                children.append(child)
            i = jsonc_skip(text, i)
            if text[i:i + 1] == ",":
                i = jsonc_skip(text, i + 1)
                if text[i:i + 1] == close:  # bitfs-turn's JSON library refuses it too
                    raise ValueError(f"a comma before the {close} at character {i}")
            elif text[i:i + 1] != close:
                raise ValueError(f"a , or {close} was expected at character {i}")
        node = {"start": start, "end": i + 1}
        if close == "}":
            node.update(members=children, value={key: child["value"] for key, _, child in children})
        else:
            node.update(items=children, value=[child["value"] for child in children])
        return node, i + 1
    match = JSONC_SCALAR.match(text, start)
    if not match:
        raise ValueError(f"a value was expected at character {start}")
    return {"start": start, "end": match.end(), "value": json.loads(match.group())}, match.end()


def jsonc_document(text):
    """A whole config's text, parsed by jsonc_parse: one value, and nothing after it but
    comments."""
    node, end = jsonc_parse(text)
    if jsonc_skip(text, end) != len(text):
        raise ValueError(f"text follows the config's end, at character {jsonc_skip(text, end)}")
    return node


def jsonc_entries(node):
    """What a node holds that has a key: an object's members, or the stages of a list of
    stages, which the pipeline tells apart by their names and not by their places. Returns
    which of the two it is and the entries, each (key or name, place where the entry begins,
    node); (None, None) for any other value, a list that is not of stages among them."""
    if node is None:
        return None, None
    if "members" in node:
        return "object", node["members"]
    items = node.get("items")
    if items and all(isinstance(item["value"], dict) and isinstance(item["value"].get("name"), str) for item in items):
        return "stages", [(item["value"]["name"], item["start"], item) for item in items]
    return None, None


def jsonc_insert(text, node, entries, texts, more):
    """The edit that puts members' or items' texts into an object or a list of a config's
    text, before its first entry. more says whether an entry of it stays after them, and so
    whether the last of them takes a comma. Each goes on a line of its own where the first
    entry has its line to itself."""
    if not entries:
        return node["start"] + 1, node["start"] + 1, ", ".join(texts)
    start = entries[0][1]
    line_start = text.rfind("\n", 0, start) + 1
    indent = text[line_start:start]
    if indent.strip():
        return start, start, ", ".join(texts) + (", " if more else "")
    return line_start, line_start, ",\n".join(indent + entry for entry in texts) + (",\n" if more else "\n")


def jsonc_append(text, item, texts):
    """The edit that puts items' texts into a list of a config's text right after one of its
    items, which stays: each on a line of its own where that item has its line to itself."""
    indent = text[text.rfind("\n", 0, item["start"]) + 1:item["start"]]
    separator = ", " if indent.strip() else ",\n" + indent
    return item["end"], item["end"], "".join(separator + entry for entry in texts)


def jsonc_remove(text, entries, keys):
    """The edits that take some entries (jsonc_entries) out of an object or a list of a
    config's text. An entry goes with the comma after it, on whichever line that is, and
    with its whole lines where nothing else is on them but comments. When every entry after
    the last one kept goes, that entry's comma goes too."""
    edits = []
    for key, start, child in entries:
        if key not in keys:
            continue
        comma = jsonc_skip(text, child["end"])
        end = comma + 1 if text[comma:comma + 1] == "," else child["end"]
        line_start = text.rfind("\n", 0, start) + 1
        line_end = text.find("\n", end) + 1 or len(text)
        rest = text[end:line_end].strip()
        if not text[line_start:start].strip() and (not rest or rest.startswith("//")):
            start, end = line_start, line_end
        edits.append((start, end, ""))
    kept = [child for key, _, child in entries if key not in keys]
    if kept and entries[-1][0] in keys:
        comma = jsonc_skip(text, kept[-1]["end"])
        if text[comma:comma + 1] == ",":
            edits.append((comma, comma + 1, ""))
    return edits


def carry_settings(text, base_text, earlier_text):
    """The settings an earlier build's config changed, carried over to the new commit's
    config. text is the config committed at the new commit, base_text the config committed
    at the earlier build's commit, earlier_text that build's config. Comments are not
    settings, and baseDirectory is left out: the new config gets its own. What the earlier
    config changed, added or removed, a setting or a whole stage, is changed, added or
    removed the same way in the new config's text, whose comments stay. An added setting
    goes first in its object; an added stage goes after the stage it follows in the earlier
    config. Where the new commit changed the same setting, the earlier config's value is
    kept, and its line says so. Not carried: a setting the new commit's config has no place
    for. Returns the new config's text, and the settings carried and those not carried,
    each as a line of text."""
    edits, carried, missed = [], [], []

    def name(path):
        return "".join(part if not index or part.startswith("[") else "." + part for index, part in enumerate(path))

    def shown(node):
        """A value as a short line: its JSON, cut off after 80 characters."""
        value = json.dumps(node["value"])
        return value if len(value) <= 80 else value[:77] + "..."

    def setting(path, base, earlier, new):
        """A setting the earlier config may have changed, as one value: a number, a string, a
        list that is not of stages, or a value of another kind than the committed one."""
        if base["value"] == earlier["value"]:
            return
        if new is None:
            missed.append(f"{name(path)}: {shown(earlier)} (the new commit's config has no such setting)")
            return
        if new["value"] != earlier["value"]:
            edits.append((new["start"], new["end"], earlier_text[earlier["start"]:earlier["end"]]))
        if new["value"] not in (base["value"], earlier["value"]):
            carried.append(f"{name(path)}: {shown(earlier)} (the new commit changed it too, from {shown(base)} to {shown(new)}; yours is kept)")
        else:
            carried.append(f"{name(path)}: {shown(earlier)}")

    def walk(path, base, earlier, new):
        """The earlier config's changes at one place, carried over to the node new of the new
        commit's config: None where that config has no such setting."""
        kind, olds = jsonc_entries(base)
        if kind is None or jsonc_entries(earlier)[0] != kind:
            setting(path, base, earlier, new)
            return
        mine = jsonc_entries(earlier)[1]
        news = jsonc_entries(new)[1] if jsonc_entries(new)[0] == kind else None
        if not path:
            olds, mine = ([entry for entry in entries if entry[0] != "baseDirectory"] for entries in (olds, mine))
        olds = {key: child for key, _, child in olds}
        by_key = {key: child for key, _, child in news or ()}
        keys = [key for key, _, _ in mine]
        gone = [key for key in olds if key not in keys]

        def label(key):
            return f"[{key}]" if kind == "stages" else key

        inserts = {}  # the added entries' texts, by the stage they go after (None: first)
        for index, (key, start, child) in enumerate(mine):
            here = path + (label(key),)
            yours = "your stage" if kind == "stages" else shown(child)
            if key in olds:
                walk(here, olds[key], child, None if news is None else by_key.get(key))
            elif news is None:
                missed.append(f"{name(here)}: {yours} (the new commit's config has no {name(path)})")
            elif key not in by_key:
                after = None if kind == "object" else next((k for k in reversed(keys[:index]) if k in by_key), None)
                inserts.setdefault(after, []).append(earlier_text[start:child["end"]])
                carried.append(f"{name(here)}: {'added' if kind == 'stages' else yours}")
            elif by_key[key]["value"] == child["value"]:
                carried.append(f"{name(here)}: {'added' if kind == 'stages' else yours}")
            else:
                edits.append((by_key[key]["start"], by_key[key]["end"], earlier_text[child["start"]:child["end"]]))
                theirs = "one of that name" if kind == "stages" else f"it as {shown(by_key[key])}"
                carried.append(f"{name(here)}: {yours} (the new commit added {theirs} too; yours is kept)")
        for after, texts in inserts.items():
            if after is None:
                edits.append(jsonc_insert(text, new, news, texts, any(key not in gone for key in by_key)))
            else:
                edits.append(jsonc_append(text, by_key[after], texts))
        if news is not None:
            edits.extend(jsonc_remove(text, news, set(gone) & set(by_key)))
        for key in gone:
            changed = key in by_key and by_key[key]["value"] != olds[key]["value"]
            carried.append(f"{name(path + (label(key),))}: removed" + (", although the new commit changed it" if changed else ""))

    walk((), jsonc_document(base_text), jsonc_document(earlier_text), jsonc_document(text))
    for start, end, replacement in sorted(edits, key=lambda edit: (edit[0], edit[1]), reverse=True):
        text = text[:start] + replacement + text[end:]
    jsonc_document(text)  # still a config bitfs-turn can read
    return text, carried, missed


def fetch(args):
    """The official build of a commit, ready to run from this clone (README.md, "The official
    build"). bitfs-turn.exe comes from the commit's release into build/releases/<commit>/ and
    is checked against the SHA-256 the release lists. Beside it goes the config committed at
    that commit, with "baseDirectory" set to the config's folder in this clone, as the build
    does for the config beside a local build: the config's relative paths then point into
    this clone, and the binary reads it when no --config is given. The changes made to the
    latest earlier build's config, its settings and stages that differ from its own
    commit's config, are carried over (carry_settings), and the binary is then asked to
    read the result (--list). A config already there is kept, since it may have been edited
    for a run. A binary already there is only checked: it may be running."""
    commit = git("rev-parse", "--verify", "--quiet", f"{args.commit}^{{commit}}")
    if commit is None:
        raise SystemExit(f"git finds no commit {args.commit} in {ROOT}. If the commit is there, git refuses the folder, "
                         f"and git -C \"{ROOT}\" status says why")
    listed = release_file(commit, OFFICIAL_EXE + ".sha256")
    if listed is None:
        raise SystemExit(f"commit {commit} has no official build yet: there is no release bitfs-turn-{commit}. The official build "
                         "is made a few minutes after each push to master, and by hand for a branch (README.md, \"The official build\")")
    expected = listed.decode("ascii").split()[0]
    exe = BUILDS / commit / OFFICIAL_EXE
    there = exe.exists()
    if official_build(commit) is None:
        raise SystemExit(f"the release bitfs-turn-{commit} has no {OFFICIAL_EXE}")
    sha = sha256_file(exe)
    if sha != expected:
        if not there:
            exe.unlink()
            raise SystemExit(f"the download of the official build of {commit[:12]} is not the release's file: its SHA-256 is "
                             f"{sha[:12]}..., the release lists {expected[:12]}.... Nothing is kept; fetch again")
        raise SystemExit(f"{exe} is not the official build of {commit[:12]}: its SHA-256 is {sha[:12]}..., the release lists "
                         f"{expected[:12]}.... Delete it and fetch again")
    print(f"{exe}: {'there already' if there else 'downloaded'}, the release's file (SHA-256 {sha[:12]}...)")

    config = exe.parent / "config.json"
    missed = []
    if config.exists():
        print(f"{config}: kept, since it was there already")
    else:
        text = committed_config(commit)
        if text is None:
            raise SystemExit(f"no config is committed as {CONFIG} at {commit[:12]}, so none is written beside the binary")
        if '"baseDirectory"' in text:
            raise SystemExit(f"the config committed at {commit[:12]} has a baseDirectory already, so none is written beside the binary")
        carried, earlier = [], earlier_config(commit)
        if earlier:
            try:
                base_text = committed_config(earlier[0])
                if base_text is None:
                    raise ValueError(f"no config is committed as {CONFIG} at {earlier[0][:12]} to compare it with")
                text, carried, missed = carry_settings(text, base_text, earlier[1].read_text(encoding="utf-8-sig"))
            except (OSError, ValueError) as error:
                missed = [f"none of them: {error}"]
        # The key goes in as text right after the opening brace, as cmake/StampConfig.cmake
        # puts it: json would drop the config's // comments.
        base = json.dumps((ROOT / "tasfw-bruteforcers" / "bitfs-turnaround").as_posix())
        stamped, stamps = re.subn(r"\A(\s*\{)", lambda match: f"{match.group(1)}\n\t\"baseDirectory\": {base},", text, count=1)
        if stamps != 1:
            raise SystemExit(f"the config committed at {commit[:12]} does not begin with {{, so none is written beside the binary")
        temporary = config.with_name(config.name + ".tmp")
        temporary.write_text(stamped, encoding="utf-8", newline="")
        os.replace(temporary, config)
        print(f"{config}: written, the config committed at {commit[:12]} with its baseDirectory in this clone")
        if not earlier:
            print("  No earlier build in build/releases has a config, so there is nothing to carry over.")
        elif carried:
            print(f"  Carried over from {earlier[1]}, where it differs from the config committed at {earlier[0][:12]}:")
            print("".join(f"    {line}\n" for line in carried), end="")
        elif not missed:
            print(f"  {earlier[1]} does not differ from the config committed at {earlier[0][:12]}, so there is nothing to carry over.")
        if missed:
            print(f"  Not carried over from {earlier[1]}:")
            print("".join(f"    {line}\n" for line in missed), end="")
        if os.name == "nt":  # the official build runs on Windows: it reads the config as a run would
            listing = subprocess.run([str(exe), "--list"], capture_output=True, encoding="utf-8", errors="replace", timeout=300)
            if listing.returncode != 0:
                said = [line for line in (listing.stderr + listing.stdout).splitlines() if "error" in line.lower()]
                raise SystemExit(f"the official build of {commit[:12]} refuses the config written for it, {config}: "
                                 f"{said[0] if said else f'bitfs-turn --list exits {listing.returncode}'}. The config is kept as "
                                 "written: fix it there" + (", most likely in one of the changes carried over (above)" if carried else ""))
            print("  The build reads it: bitfs-turn --list accepts it.")

    if git("rev-parse", "HEAD") != commit:
        print(f"This clone is not at {commit[:12]}. A run needs the clone at its build's commit (README.md, \"The official build\").")
    print(f"Run it from a terminal: \"{exe}\"")
    if missed:
        raise SystemExit(f"Some of the changes in {earlier[1]} were not carried over (above): make them by hand in {config} "
                         "if you still want them")


def main(argv=None):
    """The command line; argv is the arguments after the program's name, sys.argv's when None.
    The database viewer's release passes them, since its program runs this file's commands
    as db_viewer sc-db <command> (ROADMAP 4.52)."""
    parser = argparse.ArgumentParser(description="The solutions database (docs/solutions-database.md).")
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--store", help=f"the store: r2://<bucket>[/<folder>], or a folder, a mirror among them "
                                        f"(default: the environment variable SC_DB_STORE, else {DEFAULT_STORE})")
    commands = parser.add_subparsers(dest="command", required=True)

    p = commands.add_parser("publish", parents=[common], help="publish an ending run's squish cancels")
    p.add_argument("run", help="the pipeline's output directory, or a run manifest (solutions/<stage>.run.json)")
    p.add_argument("--inputs", choices=("stored", "none"), default="stored", help="store the rows' inputs (default), or not, for a deterministic run")
    p.add_argument("--by", help="who publishes (default: git's user.name)")
    p.add_argument("--yes", action="store_true", help="add the files without asking")
    p.set_defaults(handler=publish)

    p = commands.add_parser("sql", parents=[common], help="print what opens the store in DuckDB, or run a query after it")
    p.add_argument("query", nargs="?", help="a query over squish_cancels, runs, inputs and bully_pushes")
    p.add_argument("--rows", type=int, default=40, help="how many rows of the result to show")
    p.set_defaults(handler=sql)

    p = commands.add_parser("m64", parents=[common], help="a squish cancel's movie from its row")
    p.add_argument("run")
    p.add_argument("ordinal", type=int)
    p.add_argument("-o", "--out", required=True, help="the movie to write")
    p.add_argument("--exe", help="bitfs-turn: for a run that stores its inputs any build (default: build/Release/out's); for a rerun "
                                 "the run's official build, checked by its SHA-256 (default: downloaded from its commit's release)")
    p.add_argument("--config", help="a bitfs-turn config, for where this machine's game DLLs are (default: the one beside "
                                    "build/Release/out's bitfs-turn, else the committed one)")
    p.add_argument("--push", type=int, help="one of the row's pushes, by its number in the table of pushes: once the movie is written, "
                                            "the push is played on the row's last frame, and the bully's place and Mario after it are printed")
    p.set_defaults(handler=m64)

    p = commands.add_parser("mirror", parents=[common], help="make a mirror of the squish cancels that pass a filter, bring a mirror up to "
                                                              "date by its own filter, or delete one",
                            description="Makes a mirror in a new or empty folder, of the squish cancels of --store that pass the filter. "
                                        "Given the folder of a mirror, brings it up to date by the filter it was made with, from the store it "
                                        "copies, reading only the store's files that hold runs it has not checked.")
    p.add_argument("folder", help="the mirror's folder; read it with --store <folder>")
    p.add_argument("--where", help="a new mirror's filter: a condition on squish_cancels as a query's WHERE has it, such as \"fSpd > 30 AND "
                                   "corner = 3\" (default: every squish cancel). It may ask the runs table about the row's run, such as "
                                   "\"run IN (SELECT run FROM runs WHERE (config->>'$.sweepRun.tilt')::DOUBLE >= 0.65)\". A mirror keeps the "
                                   "filter it was made with")
    p.add_argument("--setup", action="append", help="only this setup's squish cancels, <pyramid>/<corner>/<edge> such as 84/3/x, in a new "
                                                    "mirror's filter; with an answer on the track platform after it, only those with that "
                                                    "answer: 84/3/x/true, 84/3/x/false, or 84/3/x/null for the rows of runs that kept no "
                                                    "record of it. May be given more than once")
    p.add_argument("--delete", action="store_true", help="delete the mirror: its files, and its place on this machine's list of mirrors")
    p.add_argument("--yes", action="store_true", help="with --delete, delete without asking")
    p.set_defaults(handler=mirror)

    p = commands.add_parser("retract", parents=[common], help="withdraw runs: their rows are left out, and dropped by the next merge")
    p.add_argument("runs", nargs="*", help="the runs' ids")
    p.add_argument("--commit", help="every run of the official build of this commit")
    p.add_argument("--reason", help="why, kept in the manifest beside the run")
    p.add_argument("--by", help="who retracts (default: git's user.name)")
    p.add_argument("--yes", action="store_true", help="retract without asking")
    p.set_defaults(handler=retract)

    p = commands.add_parser("merge", parents=[common], help="combine the small files into large ones, and write a file again without the rows "
                                                             "of retracted runs and the replaced rows")
    p.add_argument("--yes", action="store_true", help="add the merged files without asking")
    p.add_argument("--keep-hours", type=float, default=KEEP_REPLACED_HOURS, help="how long a replaced file stays in the store (default: 24)")
    p.add_argument("--file-mb", type=float, default=MERGE_FILE_BYTES / (1 << 20), help="the size of the files merge writes, in MB (default: 1024)")
    p.set_defaults(handler=merge)

    p = commands.add_parser("migrate", parents=[common], help="move a store or a mirror to the second layout of the squish cancels' folders, "
                                                               "with a folder for each answer on the track platform inside each setup's",
                            description="Moves a store, or a mirror given as --store <folder>, from the first layout of the squish "
                                        "cancels' folders, a folder for each setup, to the second, which has inside each setup's folder a "
                                        "folder for each answer on the track platform (docs/solutions-database.md, \"The store\").")
    p.add_argument("--yes", action="store_true", help="move it without asking")
    p.set_defaults(handler=migrate)

    p = commands.add_parser("fetch", help="the official build of a commit, ready to run: from its release into build/releases/<commit>/, "
                                          "with a config beside it whose paths point into this clone")
    p.add_argument("commit", nargs="?", default="HEAD", help="the commit (default: the one checked out)")
    p.set_defaults(handler=fetch)

    args = parser.parse_args(argv)
    redacted(args.handler, args)


def redacted(function, *args):
    """Runs a command with every message of its errors redacted: an error of boto3 or DuckDB,
    or of a bug, is shown with the R2 key's values left out."""
    try:
        return function(*args)
    except SystemExit as stop:
        if isinstance(stop.code, str):
            raise SystemExit(redact(stop.code)) from None
        raise
    except KeyboardInterrupt:
        raise SystemExit("stopped") from None
    except Exception:
        import traceback
        raise SystemExit(redact(traceback.format_exc().rstrip())) from None  # printed as a message is, and a window can show it


if __name__ == "__main__":
    bootstrap()
    main()
