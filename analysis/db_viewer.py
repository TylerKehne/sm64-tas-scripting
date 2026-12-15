#!/usr/bin/env python3
"""The database viewer (ROADMAP 4.7; its spec is docs/viewers.md, its design
docs/solutions-database.md, "The database viewer"): the squish cancels of the solutions
database, filtered, drawn as arrows and made into movies.

    python analysis/db_viewer.py [--store <store>] [--exe <bitfs-turn>] [--config <file>]

No argument is needed, and a double click starts it: on analysis/db_viewer.cmd on Windows,
which starts it with no console window once its environment is made, and on
analysis/db_viewer.sh elsewhere. The store is a folder, a mirror among them, or
r2://<bucket>[/<folder>]. The first window is the store window, and it waits for the
reader (the maintainer, 2026-12-05). Its box starts with the store last chosen in it, kept
in this machine's settings (sc_db.py, settings_path()); before any, the one the environment
variable SC_DB_STORE names, else the store on R2, with the key from the user's key file
(sc_db.py, r2_key()). Open or Enter opens it,
or another; a store that cannot be opened is refused there, with the reason. --store opens
a store at once, for one start, and is not kept. The viewer runs in sc_db.py's environment,
scripts/.sc_db-venv, and makes it on its first start as sc_db.py does, from a Python of
3.11 or later. It opens the store as `sc_db.py sql` does.

The release (ROADMAP 4.52; README.md, "The database viewer as a download") is this file
packed by PyInstaller with its own Python and packages, for a reader without a clone:
db_viewer.exe on Windows, db_viewer on Linux (analysis/release/). It runs sc_db.py's
commands itself, as db_viewer sc-db <command>, since it has no Python to start. Every file
it writes goes into the data folder beside its program: the settings, the key file, the
mirrors New mirror... makes unless told another folder, matplotlib's font cache and the
temporary files (release_start; analysis/release/runtime_hook.py). It has no bitfs-turn
and no game, so it writes a row's movie itself, unchecked, and plays no push. Its store
window says which release it is and whether a newer one is out, and Update puts the newer
one in its place, keeping the data folder (analysis/viewer_update.py); db_viewer update
does the same from a command line.

The store line at the top names the store, and for a mirror the store it copies, its filter
and when it was last brought up to date. Change... opens the store window: this machine's
mirrors, the store on R2 and a box for any store, with what the store in the box is under
it; Folder... to pick a folder; Open, which opens the chosen store in a new window of the
viewer and keeps it for the next start; Delete mirror, which deletes the mirror in the
box after asking, unless the viewer has it open; and Key..., for a store on R2 (the
maintainer, 2026-12-12). Key... opens the key window: the key for the store's bucket typed
in, checked with one read of the bucket, and saved in the key file only if R2 takes it. The
line under the box says whether the key file has a key for the bucket, and never shows one.
Each Run reads the store's manifest first.
When the store has changed since the views were made (a publish, a merge or a retraction,
or for a mirror a sync), the views are made again, so a query reads the store as it is when
it runs (the maintainer, 2026-12-09).

The mirror operations (the maintainer, 2026-12-09; docs/solutions-database.md, "Mirrors"). A
mirror is a folder that holds the squish cancels of a store that pass a filter, with what
their movies need; the viewer reads it like any store, with no key and no network. New
mirror... makes one: of the store open, or for a mirror of the store it copies; by the
panel's filter, shown to be edited; in a new folder under analysis/mirrors/, or any new or
empty one. Making it reads the store's rows once, and the folder keeps only those the filter
passes. A mirror is brought up to date only when the reader asks: Sync, on the store line
while a mirror is open, adds what its store has gained since, by the mirror's own filter.
Both run `sc_db.py mirror` in a process of their own, whose output they show as it comes,
and Stop ends it; a mirror whose sync was stopped holds what it held before. The viewer goes
on with its queries while a mirror is made, and waits for a Sync of the mirror it reads.

The window has, on the left, the partition section over the filter panel (viewer_shared.py,
the viewer's); then the plot, the query box under it and a table of the result's rows. The
partition section (the maintainer, 2026-12-12) has checkboxes for the main ways the store
divides its squish cancels, each a level of its folders: Platform, the pyramid the squish
cancels are on (the maintainer, 2026-12-14), X- (slot 83, home x -2866) or X+ (slot 84,
home x -1945); Corner, the corner of the pyramid
the squish cancels are at (the maintainer, 2026-12-13), laid out as the level lies on the
plot, X- and X+ over two columns and Z- and Z+ beside two rows; Axis, the squish edge along x
or along z; and Track platform, unassisted (Mario did not touch it) or assisted (he did).
The store's corner is another: the corner the oscillations ran in. It is a neighbour of the
squish cancels' corner, and which neighbour depends on the axis, so the section works it out
from the two lines. Any of them may be checked together. A row passes a line when its value
is checked there; a line with all its boxes checked, or none, passes every row, a row with no
record of the track platform among them. The section is always shown, and at every start it
has X+, the box X- Z+, along x and unassisted checked (the pyramid at slot 84, the store's
corner 3 along x): the work in hand. Its conditions come first in
the query, the panel's counts and ranges are made under them, and New mirror... takes them;
Clear all leaves them. The panel lists the other columns of squish_cancels: checkboxes with
counts for a column schema.json marks categorical; a least and a
greatest value for any other. After pushLongest it lists
a push's distance and angle, push_distance and push_angle (the maintainer, 2026-12-08), two
macros of the store's that give a push's values in the table of pushes from its number. A
squish cancel passes their filter when one of its pushes is within both ranges, and the query
filters its list of pushes for it (list_filter). Its Pyramid on a frame offset group (the
maintainer, 2026-12-13), open at every start, has the pyramid's normal on a frame near the
squish, normX, normY and normZ, and three values at a point: floorHeight, the height of its
top there, and ceilHeight and ceilNormY, the height of the side over the point and the y of
that side's normal. sc_db.py's macros work them out from a row's own columns, bit for bit as
the game does, on the assumption that Mario is off the pyramid on every frame
(docs/solutions-database.md, "The pyramid on a frame"). The frame is frameOffset frames
after the row's squishFrame, and its values are the ones at its start (the maintainer,
2026-12-13), so at 0 they are the row's own. At 1 the pyramid is the one the squish cancel
uses: the game moves the pyramid first in every frame. The frame offset and the point,
pointX and pointZ, are not filters but values those filters use, each in a box of its own,
the point's two on one row. Enter in any box of the panel applies every box, so that a
frame offset, a point and the filters that use them go in together. The frame offset takes
only the offsets at which some row that the rest of the filter passes has a normal, as the
last Run found them: from the earliest departure to the first frame on which every such
row's pyramid is flat. Before the first Run it is 1. A row has no normal before its own
departure and no value at a point off
the top, and passes no filter on them there. Last, in its Run config group (the
maintainer, 2026-12-12), it lists the settings of the runs' configs, from the config column
of the runs table. It lists those that differ between the runs with squish cancels, and
finds them at the first Run. A setting is named by its keys in the config, sweepRun.tilt,
and a stage's by the stage's name first: dr-final: args.normalSpecs.startXzSum. A setting
whose values are numbers has a min and a max; the stages' titles and the sweep's run names
have a box for text they contain; any other has a checkbox for each value, with the squish
cancels of the runs whose config has it (the maintainer, 2026-12-12). A squish cancel
passes their filter when its run's config passes it: the query joins each squish cancel to
its run's config, JOIN (SELECT run, config FROM runs) USING (run), and has the settings'
conditions in its WHERE. Each filtered setting is a column of the result too, after the
store's, with its name in the panel: the value the row's run was made with (the maintainer,
2026-12-15). A mirror's filter has to be a condition, so New mirror... is given
the same filter as run IN (SELECT run FROM runs WHERE ...). It writes the query into the
box. The query can be edited, or written from scratch, and Run sends it; nothing is queried
before. While the box holds a query of the reader's own, the panel says so, and Apply, beside
Clear all, puts the panel's query back. Reset, beside Run, puts the panel, the partition
section and the box back as at every start: no filter, the section's boxes checked as at start,
frame offset 1 and no point, and the query those write (the maintainer, 2026-12-14). Run on the
panel's own query also counts the panel's values and ranges: a column's
values over the rows that pass every filter but its own, and its range over the rows that
pass the whole filter; for the push columns, over the pushes that pass, of those rows.

The plot draws an arrow for each row of the result, as the viewer draws a run's states: along
a direction, from behind Mario's place to his place, where the tip of its head is. The plot
shows the level from above: marioX across, -x on the left, and marioZ down, -z at the top
(the maintainer, 2026-12-09; until then marioZ was across and marioX up). How far behind
is the Arrow length box times a speed: half of it at start, all of it at 1, and at 0 only
the heads are drawn (the maintainer, 2026-12-08, who also had the
arrows end at his place, in a head in place of a dot: until then they went on one unit past
it). The Arrows buttons choose the
direction and the speed (the maintainer, 2026-12-08): Facing, at start, draws his facing and
forward speed (faceYaw, fSpd); Velocity draws his velocity over the ground (xzYaw, xzSpeed).
Under Velocity a Mario with no velocity has no direction of his own, so his arrow points the
way he faces, faceYaw (the maintainer, 2026-12-08).
A change draws the last Run's result again, by a query: its query runs again, without the
panel's counts, and a binning in it is made again by the new columns, from its sizes. A row
of a run made before 2026-12-07 has no velocity and is not drawn under Velocity. It draws
200,000 arrows at the most, as the
viewer does (the maintainer, 2026-12-04). A result with more rows than that is binned by a
query. The database viewer writes that query into the box and runs it: it groups the rows by
place, direction and speed, and each of its rows is a bin, with the bin's centre and its
count. The bins start from the
viewer's smallest and are doubled until there are 200,000 or fewer, and their sizes are on a
line of their own in the query, to read and to change. Zooming only magnifies. Clicking an
arrow, its shaft or its head, shows its rows in the table: the row it is drawn for, or the
rows of its bin. Above the
plot stand the base query's rows (of a binning in the box, the query it bins), the binned
result's bins and the bins' size. With Equal scale ticked, as it is at start, a unit is as
long across the plot as up it. A resize redraws the plot once, when it has ended.

The table shows the first 1,000 rows of the result. A right click on a cell copies the cell,
or the rows selected, with or without the column names. Ctrl+C copies the rows selected, or
the cell a double click highlighted, in amber within its selected row. A copy has the values
as the table shows them, each text whole, separated by tabs, a line for each row, so that a
spreadsheet puts each value in a cell of its own. Movies are made for the rows selected in
the table, or for the first rows of the result (of a binned result, the first rows of the
query it bins), by `sc_db.py m64`. In a clone each is played in the game and checked, so
they need bitfs-turn and the game's DLL, and the first movie of a run that stores no inputs
makes the run again with its official build, as long as the run took; the status line says
so. The release writes each movie without the game, from the run's source movie in the
store, and refuses a row of a run that stores no inputs (sc_db.py, m64_without_game).
"""
import argparse
import json
import math
import os
import queue
import re
import subprocess
import sys
import textwrap
import threading
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "scripts"))
import sc_db  # noqa: E402  (its top imports the standard library only, so it loads before the bootstrap)
del sys.path[0]
ROOT = sc_db.ROOT  # the clone's root, or the release's folder (ROADMAP 4.52)
SC_DB = ROOT / "scripts" / "sc_db.py"  # in a clone; the release has it packed in, and runs it itself (sc_db_command)
MIRRORS = (sc_db.DATA if sc_db.FROZEN else HERE) / "mirrors"  # where New mirror... puts a mirror, unless told another folder

from viewer_shared import (FACET_VALUES_CAP, ArrowLength, Arrows, ArrowSource, FilterPanel, format_number, number,  # noqa: E402
                           redraw_when_resized, set_equal_scale)
import viewer_update  # noqa: E402  (the release's update: its top imports the standard library only)

TABLE_ROWS = 1000  # the table shows this many rows of a result
MARKED_CELL = "#ffd27f"  # the cell a double click highlights: amber, apart from the rows selected, which are the system's blue on Windows
MAX_ARROWS = 200_000  # the plot draws this many arrows at the most, the viewer's maxSegments; a result with more rows is binned
FACING_COLUMNS = ("marioZ", "marioX", "faceYaw", "fSpd")  # an arrow's place, down and across (took_plot), its direction and its speed under Facing: Mario's facing and forward speed
VELOCITY_COLUMNS = ("marioZ", "marioX", "xzYaw", "xzSpeed")  # under Velocity: his velocity over the ground, as the viewer draws a run's
# What the status line adds under Velocity while rows of a result lack the arrow's direction or speed.
OLDER_ROWS = ("A row of a run made before these two were stored (2026-12-07) has neither. Facing draws such rows, by Mario's "
              "facing and forward speed.")
BIN_SIZES = (0.1, 0.1, 16, 0.1)  # the smallest bins along those columns, the viewer's (binX, binY, binAngle, binSpeed)
ESTIMATED_DOUBLINGS = 20  # one pass estimates the bins of this many doublings of the sizes; past them a binning doubles a pass at a time
MOVIE_COLUMNS = ("run", "ordinal")  # what names a row's movie
ARROW_COLOUR = "darkgreen"  # every arrow one colour (the maintainer, 2026-12-03)
HEX_COLUMNS = set(sc_db.ACTION_COLUMNS)  # Mario's actions, shown in hex as the stages' CSVs write them
# The push columns: a push's distance and angle, which the panel filters on (the maintainer,
# 2026-12-08), named as its query names them. They are the two macros of sc_db.py (push_macros),
# which give a push's values in the table of pushes from its number, each beside that column of
# the table. A squish cancel passes them when one of its pushes is in all their ranges.
PUSH_COLUMNS = {"push_distance": "distance", "push_angle": "angle"}
# The partition section, above the filter panel (the maintainer, 2026-12-12): the main ways the
# store divides its squish cancels, each a level of its folders, as checkboxes that are always
# shown. Its columns, each with its values in the order the section lists them. The pyramid's
# values are its object slots: 83 is the pyramid at home x -2866, the box X-, and 84 the one at
# -1945, the box X+ (BitFsObjects.hpp; the maintainer, 2026-12-14). The corner line's values
# are not the column's: they are the corner the squish cancels are at (SQUISH_CORNER).
PARTITION_VALUES = {"pyramid": (83, 84), "corner": (1, 2, 3, 4), "edge": ("x", "z"), sc_db.CONTACT: (False, True)}
# The corner the squish cancels are at, from the store's corner and edge. The store's corner is
# the corner the oscillations ran in. The final run goes from there to the neighbouring corner
# that is on the squish edge, and the squish is at that corner. For an edge along x the two
# corners differ in z, for an edge along z in x (the ending's targetQuadrant, Stages.cpp). So
# the setup 84/3/x has its squish cancels at corner 4, -x +z. The section's corner boxes are
# that corner (the maintainer, 2026-12-13): the box the reader checks is where the plot shows
# the squish cancels. Each table works both ways: given the squish cancels' corner, it gives
# the store's.
SQUISH_CORNER = {"x": {1: 2, 2: 1, 3: 4, 4: 3}, "z": {1: 4, 4: 1, 2: 3, 3: 2}}
# What the section has checked at every start: the work in hand (the maintainer, 2026-12-12),
# the pyramid at slot 84, the store's corner 3 along x, whose squish cancels are at corner 4,
# and squish cancels whose Mario did not touch the track platform.
PARTITION_START = {"pyramid": {84}, "corner": {4}, "edge": {"x"}, sc_db.CONTACT: {False}}
# The corners as the section lays them out, as the plot shows the level: -x on the left and -z
# at the top. Corner 3 is -x -z, 2 is +x -z, 4 is -x +z and 1 is +x +z.
CORNER_GRID = (("Z-", (3, 2)), ("Z+", (4, 1)))
# A file's folder values in its path (sc_db's setup_folder and contact_folder): pyramid=84,
# corner=3, edge=x, trackPlatformContact=false.
FOLDER_VALUE = re.compile(r"[\\/](pyramid|corner|edge|trackPlatformContact)=([^\\/]+)(?=[\\/])")
# The filter panel's groups and their columns in order (the maintainer, 2026-12-08). A column
# named in none, one added to sc_db.py since, goes into the panel's last group, "Other columns".
# The partition section's columns are in none: the panel does not list them.
FILTER_GROUPS = [
    ("Mario at the squish", ["marioX", "marioY", "marioZ", "faceYaw", "fSpd", "xzYaw", "xzSpeed", "xSpeed", "zSpeed", "ySpeed",
                             "squishAction", "squishFrame"]),
    ("Place at the squish edge", ["edgeAlong", "edgeOutside", "heightAboveLava", "edgeFacing"]),
    ("Pyramid", ["pyraNormX", "pyraNormY", "pyraNormZ", "xzSum", "probeNormX", "probeNormZ", "framesToSpare"]),
    ("Pyramid on a frame offset", ["frameOffset", "normX", "normY", "normZ", "pointX", "pointZ", "floorHeight", "ceilHeight", "ceilNormY"]),
    ("Approach, leave and fall", ["approach", "boosted", "departureFrame", "leaveAction", "leaveSpeed", "leaveYaw", "leaveFirstPerson", "quickturn",
                                  "leaveEdgeDistance", "strainBackFrames", "nutLandings", "ceilingStop"]),
    ("Bully pushes", ["pushCount", "pushShortest", "pushLongest", *PUSH_COLUMNS, "placementsPlayed", "probeIndex", "probeDx", "probeDz",
                      "probeSpeed", "probeHeight"]),
    ("Track platform", ["trackPlatformIndex"]),
    ("Run", ["run", "ordinal", "checkedOnGame", "deterministic", "inputsStored", "inputsParent"]),
    ("Run config", []),  # CONFIG_GROUP, whose columns come with the first Run
]
# The settings of the runs' configs, which the panel filters on in a group of their own (the
# maintainer, 2026-12-12). They come from the config column of the runs table, and the panel
# learns them at the first Run of its query (Queries.config_settings).
CONFIG_GROUP = "Run config"
# The settings the panel searches by the text they contain, in a box in place of checkboxes,
# named by their last key: the stages' titles and the sweep's run names, which have a value
# for each run (the maintainer, 2026-12-12). A setting whose values are numbers has a min and
# a max instead, and any other a checkbox for each value (setting_form).
CONFIG_SEARCHED = ("title", "run")
# The pyramid on a frame (the maintainer, 2026-12-13): the pyramid's normal on a frame near the
# squish, and at a point the height of its top and the height and the normal's y of the side
# over the point, as sc_db.py's macros work them out (pyramid_macros), bit for bit as the game
# does, on the assumption that Mario is off the pyramid on every frame. The panel filters them
# as ranges. The frame offset and the point are its parameters: not filters, but values those
# filters use, here with their values at every start. A frame offset counts frames from the
# row's squishFrame, and its values are the ones at the frame's start: at 1 the pyramid is the
# one the squish cancel uses. AT_POINT names the macro of each column taken at the point.
FRAME_PARAMETERS = {"frameOffset": 1, "pointX": None, "pointZ": None}
AT_POINT = {"floorHeight": "pyramid_floor_height", "ceilHeight": "pyramid_ceil_height", "ceilNormY": "pyramid_ceil_normal_y"}
FRAME_COLUMNS = ("normX", "normY", "normZ", *AT_POINT)
# The panel's Pyramid on a frame offset group is open at every start, and the point's two boxes
# share a row (the maintainer, 2026-12-13).
PANEL_OPENED = ("Pyramid on a frame offset",)
PANEL_PAIRED = (("pointX", "pointZ"),)
# How the panel's counts and ranges take the filters on the pyramid on a frame: a row passes
# when its set of values passes them, in the table StoreData.frame_sets makes before them.
FRAME_SETS_MATCH = ("EXISTS (SELECT 1 FROM frame_sets WHERE frame_sets.passes AND frame_sets.pyramid = squish_cancels.pyramid "
                    "AND frame_sets.pyraNormX = squish_cancels.pyraNormX AND frame_sets.pyraNormY = squish_cancels.pyraNormY "
                    "AND frame_sets.pyraNormZ = squish_cancels.pyraNormZ "
                    "AND frame_sets.departure = squish_cancels.departureFrame - squish_cancels.squishFrame)")
OWN_QUERY = ("The query box holds a query of your own, so the panel's filters are not in it, and Run does not "
             "count the panel's values. Apply puts the panel's query back.")


def literal(value):
    """A value as SQL writes it."""
    if isinstance(value, bool):
        return "true" if value else "false"
    if isinstance(value, str):
        return "'" + value.replace("'", "''") + "'"
    return format_number(value)


def quoted(name):
    """A column's name as SQL writes it, whatever it holds."""
    return '"' + name.replace('"', '""') + '"'


def find_columns(names, wanted):
    """The result's names for the wanted columns, matched as DuckDB matches them (case aside),
    and the wanted ones it lacks."""
    lower = {name.lower(): name for name in names}
    found = [lower.get(column.lower()) for column in wanted]
    return found, [column for column, name in zip(wanted, found) if name is None]


def cell(value, action=False, whole=False):
    """A value as the table shows it: a 32-bit float with the 9 digits that tell it from its
    neighbours, and Mario's action in hex, as `sc_db.py sql` prints them. A text over 80
    characters is cut short, unless whole: a copy has the whole text."""
    if value is None:
        return "NULL"
    if isinstance(value, bool):
        return "true" if value else "false"
    if action and isinstance(value, int):
        return sc_db.action_text(value)
    if isinstance(value, float):
        return f"{value:.9g}"
    if isinstance(value, (bytes, bytearray, memoryview)):
        return f"<{len(value)} bytes>"
    text = str(value)
    return text if whole or len(text) <= 80 else text[:77] + "..."


def plural(count, noun):
    return f"{count:,} {noun}{'' if count == 1 else 's'}"


def config_settings(config):
    """A run's config as its settings: (name, stage, keys, value) for each value in it that is
    not an object. The stage is None for a setting outside the stages, and the keys lead from
    the config, or from the stage, to the value. A stage is found by its name, since stages is
    a list whose order a config may change, and its setting is named by the stage's name and
    its keys, dr-final: args.normalSpecs.startXzSum. The space after the colon is where the
    panel breaks a name too long for one line. Any other list is one value."""
    def walk(mapping, keys):
        for key, value in mapping.items():
            if isinstance(value, dict) and value:
                yield from walk(value, keys + [key])
            else:
                yield keys + [key], value

    for keys, value in walk({key: item for key, item in config.items() if key != "stages"}, []):
        yield ".".join(keys), None, keys, value
    for stage in config.get("stages") or []:
        if isinstance(stage, dict) and isinstance(stage.get("name"), str):
            for keys, value in walk({key: item for key, item in stage.items() if key != "name"}, []):
                yield f"{stage['name']}: {'.'.join(keys)}", stage["name"], keys, value


def setting_kind(values):
    """The type a setting's values are compared as in SQL: DOUBLE for numbers, BOOLEAN for
    flags, and text for the rest, a list's JSON text among them, or for values of more than
    one kind."""
    kinds = {type(value) for value in values if value is not None}
    if kinds == {bool}:
        return "BOOLEAN"
    if kinds and kinds <= {int, float}:
        return "DOUBLE"
    return "VARCHAR"


def setting_form(keys, kind):
    """How the panel filters a setting (the maintainer, 2026-12-12): "range", a min and a max,
    for numbers; "contains", a box for text the value contains, for text whose last key
    CONFIG_SEARCHED names; "values", a checkbox for each value, for the rest: other text, and
    true and false."""
    if kind == "DOUBLE":
        return "range"
    return "contains" if kind == "VARCHAR" and keys[-1] in CONFIG_SEARCHED else "values"


def setting_sql(stage, keys, kind):
    """A setting's value in a run's config, as SQL on the runs table: the stage's object, found
    by its name, then the value at the keys as text (->>), cast for a number or a flag. A run
    whose config lacks the stage or the setting has NULL."""
    base = "config" if stage is None else f"list_filter(CAST(config->'$.stages' AS JSON[]), lambda s: s->>'$.name' = {literal(stage)})[1]"
    path = "$." + ".".join(key if re.fullmatch(r"[A-Za-z_]\w*", key) else f'"{key}"' for key in keys)
    value = f"{base}->>{literal(path)}"
    return f"({value})::{kind}" if kind in ("DOUBLE", "BOOLEAN") else value


# ------------------------------------------------------------------------- the panel's data

class StoreData:
    """The squish_cancels view as the filter panel shows it: its columns, the filter in force,
    the query the panel writes from it, and the counts and ranges of the last Run of that
    query. The panel's interface is viewer_shared.FilterPanel's. A checked value is its text
    in the panel; the value it stands for is in `values`, from the Run that listed it.

    The panel also filters on the push columns (PUSH_COLUMNS), a push's distance and angle.
    A squish cancel's pushes are a list of push numbers, and the macros give each number's
    distance and angle. One condition holds the filters on all the push columns: a squish
    cancel passes when one of its pushes is in every range, the same push for the distance and
    the angle. The query keeps one row for each squish cancel, however many of its pushes
    pass.

    And it filters on the settings of the runs' configs (the maintainer, 2026-12-12), which
    the first Run of the panel's query finds (Queries.config_settings) and take adds after
    the view's columns, each in its form (setting_form). A setting whose values are numbers
    has a range. One whose last key CONFIG_SEARCHED names is in `searched`, which the panel
    shows as a box for text the value contains: its filter is {"contains": text}, with case
    ignored. Any other is categorical: a value's count is the squish cancels of the runs
    whose config has it. The panel's query joins each squish cancel to its run's config,
    filters on it, and has each filtered setting as a column (query). Everywhere else one
    condition holds the filters on all of them:
    the squish cancel's run is one of the runs whose config passes them, a query on the runs
    table (conditions).

    It filters on the pyramid on a frame as well (FRAME_COLUMNS; the maintainer, 2026-12-13):
    the pyramid's normal on a frame, and at a point the height of its top and the height and
    the normal's y of the side over the point (AT_POINT), which sc_db.py's macros work out
    from a row's own columns (frame_sql). The frame offset and the point are
    parameters, values those filters use, which the panel shows each in a box of its own
    (parameters, set_parameter). The frame offset takes only the offsets at which some row
    that the rest of the filter passes has a normal, from the earliest departure to the frame
    by which every such row's pyramid is flat, as the last Run of the panel's query found
    them; before any, it is 1, the pyramid the squish cancel uses, which every row has a
    normal at.

    The partition section's columns (PARTITION_VALUES) are not the panel's: the section above
    it filters them, and partition holds the values checked there. Their conditions come
    first in every list of conditions, so the query, the panel's counts and ranges and a new
    mirror's filter all take them."""

    def __init__(self, columns, names):
        columns = [column for column in columns if column[0] not in PARTITION_VALUES]
        columns += [(name, "INTEGER" if name == "frameOffset" else "FLOAT", False) for name in (*FRAME_PARAMETERS, *FRAME_COLUMNS)]
        self.reset()  # the filter, the partition section's values and the parameters, as at every start
        # (name, DuckDB type, categorical) for each column a filter can name, in the view's order, then the pyramid on a
        # frame's, its parameters among them, then the settings
        self.columns = columns
        self.types = {name: kind for name, kind, _ in columns}
        self.categorical = [name for name, _, categorical in columns if categorical]
        self.push_columns = [name for name, _, _ in columns if name in PUSH_COLUMNS]
        self.settings = {}  # a config setting's name -> its value in a run's config as SQL (setting_sql), from the first Run on
        self.searched = set()  # the settings with a box for text they contain (setting_form), which the panel shows so
        self.names = names  # schema.json's: column -> {value: its name}, for the numbered kinds
        self.overflowed = set()
        self.counts = {name: {} for name in self.categorical}  # value text -> rows, from the last Run of the panel's query
        self.values = {name: {} for name in self.categorical}  # value text -> the value it stands for
        self.lo = {}
        self.hi = {}

    def facets(self):
        return [(name, self.counts[name] if categorical and name not in self.overflowed else None, self.lo.get(name), self.hi.get(name))
                for name, _, categorical in self.columns]

    def format(self, column, value):
        """A value as the panel shows it: Mario's action in hex, a flag as true or false."""
        if value is None:
            return "NULL"
        if isinstance(value, bool):
            return "true" if value else "false"
        if isinstance(value, str):
            return value
        if column in HEX_COLUMNS and value == int(value):
            return f"0x{int(value):08X}"
        return format_number(value)

    def text(self, column, value):
        """A categorical value's text in the panel: as format shows it, with its name after it
        for a numbered kind, `1 (DIVE_RECOVER)`."""
        name = self.names.get(column, {}).get(str(value))
        shown = self.format(column, value)
        return f"{shown} ({name})" if name else shown

    def facet_order(self, column):
        values = self.values.get(column, {})
        def key(text):
            value = values.get(text)
            return (value is None, 0 if value is None else value)
        return key

    def parse_bound(self, column, text):
        """A bound typed into a range box: text for a text column, else a number, hex included."""
        return text if self.types[column] == "VARCHAR" else number(text)

    def describe(self, column, part):
        """One column's filter as the panel's list shows it: its condition in the query, and a
        setting's by its name, not by the SQL that finds it in a config. Text it contains is
        said so: dr-final: visualize.title contains 'd0.3'. A column of the pyramid on a frame
        is named too, with its frame offset and its point: floorHeight >= -2930, on frame
        offset 1 at x -1900, z -500."""
        if part.get("contains"):
            return f"{column} contains {literal(part['contains'])}"
        if column in FRAME_COLUMNS:
            x, z = self.point()
            at = f" at x {format_number(x)}, z {format_number(z)}" if column in AT_POINT else ""
            return f"{self.condition(column, part, column)}, on frame offset {self.parameters['frameOffset']}{at}"
        return self.condition(column, part, column if column in self.settings else None)

    def set_filter(self, spec):
        """Replace the filter; the message when a min is above its max, or when a column taken
        at the point (AT_POINT) is filtered with no point. A text of spaces alone is no
        filter."""
        spec = {column: {k: v for k, v in part.items() if v is not None and v != set() and not (isinstance(v, str) and not v.strip())}
                for column, part in spec.items()}
        spec = {column: part for column, part in spec.items() if part}
        for column, part in spec.items():
            if "min" in part and "max" in part and part["min"] > part["max"]:
                return f"{column}: the min is above the max"
        at_point = [column for column in spec if column in AT_POINT]
        if at_point and None in self.point():
            return f"{at_point[0]}: the point comes first, in pointX and pointZ"
        self.filter = spec
        return None

    def reset(self):
        """No filter, the partition section's values as at every start (PARTITION_START), and
        the parameters as at every start (FRAME_PARAMETERS): what the window's Reset puts
        back."""
        self.filter = {}
        self.partition = {column: set(values) for column, values in PARTITION_START.items()}  # the values the section has checked
        self.parameters = dict(FRAME_PARAMETERS)  # the frame offset and the point that the filters on FRAME_COLUMNS use

    def at_start(self):
        """Whether the filter, the partition section's values and the parameters are as reset
        leaves them."""
        return not self.filter and self.partition == PARTITION_START and self.parameters == FRAME_PARAMETERS

    def set_parameter(self, name, text):
        """Set the frame offset or one of the point's two values from the text typed in its
        box; the message when it is refused. The frame offset is a whole number, and one of the
        offsets the last Run of the panel's query found a normal at (frame_offset_hint); until a
        Run has looked, it stays 1. A value of the point is a number, or nothing for no point;
        the point of a filter on a column taken at it cannot be taken away."""
        if name == "frameOffset":
            value = number(text)
            if value is None or not math.isfinite(value) or value != int(value):
                return f"frameOffset: '{text}' is not a whole number"
            value = int(value)
            low, high = self.lo.get("frameOffset"), self.hi.get("frameOffset")
            if value != self.parameters["frameOffset"]:
                if "frameOffset" not in self.lo:
                    return f"frameOffset {value}: the first Run of the panel's query finds the offsets that have a normal; until then it stays 1"
                if low is None:
                    return f"frameOffset {value}: no row passes the rest of the filter, so no offset has a normal"
                if not low <= value <= high:
                    return f"frameOffset {value}: only offsets {low} to {high} have a normal, in the rows the rest of the filter passes"
        else:
            value = number(text) if text else None
            if text and (value is None or not math.isfinite(value)):
                return f"{name}: '{text}' is not a number"
            at_point = [column for column in self.filter if column in AT_POINT]
            if value is None and at_point:
                return f"{name}: the filter on {at_point[0]} needs the point, so it stays; drop that filter first"
        self.parameters[name] = value
        return None

    def point(self):
        """The point the columns of AT_POINT are taken at, (x, z), with None for a value not
        given."""
        return self.parameters["pointX"], self.parameters["pointZ"]

    def parameter_hint(self, name):
        """The line under a parameter's box: the offsets there are under the frame offset's, and
        none under the point's (the maintainer, 2026-12-13)."""
        return self.frame_offset_hint() if name == "frameOffset" else None

    def frame_offset_hint(self):
        """The frame offsets that have a normal, as the last Run of the panel's query found
        them, and whether the offset in force is among them."""
        if "frameOffset" not in self.lo:
            return "1 has the pyramid the squish cancel uses. The first Run of the panel's query finds the other offsets that have a normal."
        low, high = self.lo["frameOffset"], self.hi["frameOffset"]
        if low is None:
            return "No row passes the rest of the filter, so no offset has a normal."
        offset = self.parameters["frameOffset"]
        outside = "" if low <= offset <= high else f" Offset {offset} is not among them."
        return (f"{low} to {high}: from the earliest departure to the first frame on which every pyramid is flat, in the rows "
                f"the rest of the filter passes. 1 has the pyramid the squish cancel uses.{outside}")

    def named(self, column):
        """A column as the query names it: a push column as its macro on a push of the list,
        push_distance(push), a setting as its value in the runs table's config, a column of
        the pyramid on a frame as its macro on the row's columns (frame_sql), and any other by
        its name."""
        if column in self.settings:
            return self.settings[column]
        if column in FRAME_COLUMNS:
            return self.frame_sql(column)
        return f"{column}(push)" if column in self.push_columns else column

    def frame_sql(self, column, normal=None):
        """A column of the pyramid on a frame as SQL, at the frame offset and the point in force:
        normX as pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame,
        1).x, and a column taken at the point as its macro on that normal (AT_POINT),
        floorHeight as pyramid_floor_height(pyramid, <that normal>, -1900, -500). normal is SQL
        for the normal in place of that macro."""
        normal = normal or f"pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, {self.parameters['frameOffset']})"
        if column in AT_POINT:
            x, z = self.point()
            return f"{AT_POINT[column]}(pyramid, {normal}, {literal(x)}, {literal(z)})"
        return f"{normal}.{column[-1].lower()}"

    def condition(self, column, part, name=None):
        """One column's filter as SQL, the column named as the query names it unless name is
        given."""
        terms = []
        low, high = part.get("min"), part.get("max")
        name = name or self.named(column)
        if low is not None and high is not None:
            terms.append(f"{name} BETWEEN {literal(low)} AND {literal(high)}")
        elif low is not None:
            terms.append(f"{name} >= {literal(low)}")
        elif high is not None:
            terms.append(f"{name} <= {literal(high)}")
        if part.get("values"):
            chosen = [self.values[column][text] for text in sorted(part["values"], key=self.facet_order(column))]
            known = [literal(value) for value in chosen if value is not None]
            either = [f"{name} = {known[0]}"] if len(known) == 1 else [f"{name} IN ({', '.join(known)})"] if known else []
            if None in chosen:
                either.append(f"{name} IS NULL")
            terms.append(either[0] if len(either) == 1 else "(" + " OR ".join(either) + ")")
        if part.get("contains"):
            terms.append(f"contains(lower({name}), {literal(part['contains'].lower())})")  # case ignored
        return " AND ".join(terms)

    def partition_checked(self):
        """The partition section's lines that have some of their values checked but not all:
        column -> the values checked. A line with all of them checked, or none, passes every
        row, as a categorical column of the panel with none checked does, so a row of a run
        that kept no record of the track platform passes too. With corners checked, "corner"
        holds the store's corners instead, worked out from the boxes for each axis passed:
        edge -> the store's corners. An axis line that passes both axes gets an entry for
        each, since a box is a different corner of the store on each axis (SQUISH_CORNER)."""
        checked = {column: [value for value in values if value in self.partition[column]]
                   for column, values in PARTITION_VALUES.items() if 0 < len(self.partition[column]) < len(values)}
        if "corner" in checked:
            edges = checked.get("edge", PARTITION_VALUES["edge"])
            checked["corner"] = {edge: sorted(SQUISH_CORNER[edge][corner] for corner in checked["corner"]) for edge in edges}
        return checked

    def partition_conditions(self):
        """The partition section's filter as SQL, one condition for each of its lines that has
        some of its values checked but not all (partition_checked): pyramid = 84, corner = 3,
        corner IN (2, 3), edge = 'x'. The corners in it are the store's, worked out from the boxes.
        Under both axes a box is a different corner of the store on each axis, and the
        condition names each axis's: ((edge = 'x' AND corner = 3) OR (edge = 'z' AND corner
        = 1)). Two opposite boxes are the same two corners of the store on both axes, and
        give corner IN (1, 3) alone."""
        def one_of(column, values):
            values = [literal(value) for value in values]
            return f"{column} = {values[0]}" if len(values) == 1 else f"{column} IN ({', '.join(values)})"
        found = []
        for column, values in self.partition_checked().items():
            if column != "corner":
                found.append(one_of(column, values))
            elif len({tuple(corners) for corners in values.values()}) == 1:
                found.append(one_of(column, next(iter(values.values()))))
            else:
                found.append("(" + " OR ".join(f"(edge = {literal(edge)} AND {one_of(column, corners)})" for edge, corners in values.items()) + ")")
        return found

    def partition_folders(self):
        """The folders the partition section passes, by the names the folders give their
        values (FOLDER_VALUE): a list of choices, each column -> the names passed, for each
        line with a condition (partition_checked). A file passes when its folders pass one of
        the choices: one for each axis passed when corners are checked, since the store's
        corners differ by axis; one otherwise."""
        def names(values):
            return {"true" if value is True else "false" if value is False else str(value) for value in values}
        checked = self.partition_checked()
        corners = checked.pop("corner", None)
        common = {column: names(values) for column, values in checked.items() if column != "edge"}
        if corners is None:
            return [common | ({"edge": names(checked["edge"])} if "edge" in checked else {})]
        return [common | {"corner": names(values), "edge": {edge}} for edge, values in corners.items()]

    def own_conditions(self, leave_out=(), by_set=False):
        """The filter on squish_cancels' own columns, one condition each, but those left out:
        the partition section's first, then the panel's. With by_set the filters on the
        pyramid on a frame are one condition instead, on the table frame_sets makes
        (FRAME_SETS_MATCH), unless one of them is left out."""
        on_frame = by_set and not set(leave_out) & set(FRAME_COLUMNS) and any(column in FRAME_COLUMNS for column in self.filter)
        found = self.partition_conditions() + [self.condition(column, part) for column, part in self.filter.items()
                                               if column not in leave_out and column not in self.push_columns and column not in self.settings
                                               and not (on_frame and column in FRAME_COLUMNS)]
        return found + [FRAME_SETS_MATCH] if on_frame else found

    def push_conditions(self):
        """The filter on the push columns, one condition each, on one push of the list, push."""
        return [self.condition(column, part) for column, part in self.filter.items() if column in self.push_columns]

    def squish_conditions(self, leave_out=(), by_set=False):
        """The filter on the squish cancels' own values, as conditions of a WHERE on
        squish_cancels, but for the columns left out: one for each of its own columns filtered,
        and one for the push columns together. That one keeps the squish cancel's pushes that
        meet every push column's condition (list_filter), and passes it when one is kept. It is
        laid out for the query box, where it follows `WHERE ` or `  AND `.

        Until 2026-12-09 that condition joined the pushes to the table of pushes, `EXISTS
        (SELECT 1 FROM unnest(squish_cancels.pushes) ... JOIN bully_pushes ...)`. DuckDB runs
        that as a join on the lists themselves, and on 22 million squish cancels a count with
        it took 33 to 41 s, where this takes 0.9 s (docs/viewers.md, "What it costs"). by_set
        is own_conditions'."""
        found = self.own_conditions(leave_out, by_set)
        pushes = self.push_conditions()
        if pushes:
            found.append("len(list_filter(pushes, lambda push:\n"
                         "              " + "\n              AND ".join(pushes) + ")) > 0")
        return found

    def setting_conditions(self, leave_out=()):
        """The filter on the settings of the runs' configs, one condition each on the runs
        table, but those left out."""
        return [self.condition(column, part) for column, part in self.filter.items() if column in self.settings and column not in leave_out]

    def conditions(self, leave_out=(), by_set=False):
        """The whole filter as the conditions of a WHERE on squish_cancels, but for the columns
        left out: the squish cancels' own (squish_conditions), and one for the settings of the
        runs' configs together. That one passes a squish cancel whose run is one of the runs
        whose config passes every setting's condition:

            run IN (SELECT run FROM runs
                    WHERE (config->>'$.sweepRun.tilt')::DOUBLE BETWEEN 0.66 AND 0.68)

        The panel's counts take the filter so, and so does New mirror…, since a mirror's
        filter has to be a condition (sc_db.py mirror). The query box joins the runs instead
        (query).

        Measured on the store on R2 (2026-12-12, 2.16 million squish cancels of 124 runs), a
        count with such a condition took 0.04 s once the run column was fetched, where one
        without it took 0.01 to 0.02 s. The first, which fetched that column, took 1.9 s.
        DuckDB runs the condition as a join (a semi join), and a JOIN of the runs table took
        as long. So did the runs found first and written into the condition as a list of
        their names, but for a count made again in the same connection, 0.018 s against
        0.03 s. Such a list would also keep a mirror's filter to the runs of the day it was
        made (docs/viewers.md, "What it costs"). by_set is own_conditions'."""
        found = self.squish_conditions(leave_out, by_set)
        settings = self.setting_conditions(leave_out)
        if settings:
            found.append("run IN (SELECT run FROM runs\n"
                         "              WHERE " + "\n                AND ".join(settings) + ")")
        return found

    def query(self):
        """The panel's query: every row of squish_cancels the filter passes, once. With a filter
        on the settings of the runs' configs, it joins each squish cancel to its run's config,
        and the settings' conditions are in its WHERE with the others (the maintainer,
        2026-12-12: a join reads more easily than the condition of conditions()). Only the
        runs' run and config are joined, so that no column the runs table shares with
        squish_cancels, such as deterministic, is ambiguous in the WHERE, and squish_cancels.*
        keeps the whole config out of the result. The runs table has one row for each run, so the
        join keeps one row for each squish cancel. Over R2 it found the same rows as the
        condition, as fast (docs/viewers.md, "What it costs").

        With the point given, the result has the pyramid on a frame offset's six values as
        columns after the store's, at the frame offset and the point in force, whether or not
        a filter names them (the maintainer, 2026-12-13): normX, normY, normZ, floorHeight,
        ceilHeight and ceilNormY, each as its macro (frame_sql).

        Each setting of the runs' configs that has a filter is a column of the result as
        well, after those (the maintainer, 2026-12-15): the value the squish cancel's run was
        made with. The column has the setting's name in the panel, "dr-final:
        args.normalSpecs.minXzSum", and the value as the filter compares it (setting_sql). A
        setting with no filter is no column: the panel lists dozens of them. If the store
        ever has a column with a setting's name, the store's keeps the name: the plot and
        the table read the query as a subquery, and there DuckDB names the second name_1."""
        settings = self.setting_conditions()
        conditions = self.squish_conditions() + settings
        values = [] if None in self.point() else [f",\n       {self.frame_sql(column)} AS {column}" for column in FRAME_COLUMNS]
        values += [f",\n       {self.settings[column]} AS {quoted(column)}" for column in self.filter if column in self.settings]
        head = ("SELECT " + ("squish_cancels.*" if settings else "*") + "".join(values) + "\nFROM squish_cancels"
                + ("\nJOIN (SELECT run, config FROM runs) USING (run)" if settings else ""))
        return head + ("\nWHERE " + "\n  AND ".join(conditions) if conditions else "")

    def facet_queries(self):
        """What counts and ranges the panel's columns under the filter in force, as the
        viewer's are: a column's values over the rows that pass the filter on every other
        column, and its range over the rows that pass the whole filter. For each categorical
        column, a query that lists every value it holds with its count over all rows, and,
        when a filter names other columns, one that counts its values under that filter. For
        the least and greatest values, one query for every column, over the rows the whole
        filter passes (the maintainer, 2026-12-07: a filtered column's range is over the
        rows its own bounds pass too). Each column's counts are given as the conditions it
        is counted under, and Queries.facets counts the columns that share them with one
        query (counts_query): every column the filter does not name is counted under the
        whole filter. A range query under no filter but the partition section's is marked with
        the folders the section passes and its conditions, for Queries.whole_bounds, which
        takes most of its ranges from those folders' files. The push columns' range comes from a query of its own: over the
        pushes that pass the push columns' filter, in the squish cancels that pass the rest. It
        keeps those squish cancels first and unnests their lists after, a row for each push,
        and so reads the pushes of every row the rest of the filter passes, with no filter all
        of them. Until 2026-12-09 it unnested every list and filtered after, which DuckDB runs
        as a join on the lists themselves: 29 to 40 s under a filter on the speed, on 22
        million squish cancels, where this takes 0.6 s (docs/viewers.md, "What it costs").

        The settings of the runs' configs are counted by Queries.setting_facets, from what it
        is given here: the filter on the squish cancels' own values, each filtered setting's
        condition on the runs table, and the settings the panel lists, with their types, SQL
        and forms. The pyramid on a frame has two range queries of its own (frame_ranges).

        Each of these queries takes the filters on the pyramid on a frame from a table that
        a statement given with them makes first (frame_sets), not from the macros on every
        row, as the panel's query does (by_set). Measured on 2.16 million rows in memory, a
        query with a filter on floorHeight took 0.54 s at frame offset 1 and 1.2 s at frame
        offset -5 with the macros, and 0.02 to 0.05 s with the table, which took 0.1 to 0.5 s
        to make. The
        panel's counts and ranges run five such queries (docs/viewers.md, "What it costs").

        Every filter is a WHERE, so DuckDB skips the row groups it cannot pass: over R2 a
        `count(*) FILTER (WHERE ...)` for each value read the filter's columns for every row
        (docs/viewers.md, "The filter panel and the query it writes"). One query with a
        FILTER clause for each column's range took 25 times as long as these, on a disk."""
        def where(conditions):
            return f" WHERE {' AND '.join(conditions)}" if conditions else ""
        values = []
        for column in self.categorical:
            if column not in self.settings:
                values.append((column, f"SELECT {column}, count(*) FROM squish_cancels GROUP BY {column} LIMIT {FACET_VALUES_CAP + 1}",
                               tuple(self.conditions(leave_out=(column,), by_set=True))))
        names = [name for name, _, _ in self.columns
                 if name not in self.push_columns and name not in self.settings and name not in self.parameters and name not in FRAME_COLUMNS]
        whole = self.conditions(by_set=True)
        partition = self.partition_conditions()
        alone = (self.partition_folders(), partition) if whole == partition else None  # no filter but the partition section's
        ranges = [(names, "SELECT " + ", ".join(f"min({c}), max({c})" for c in names) + " FROM squish_cancels" + where(whole), alone)]
        if self.push_columns:
            bounds = ", ".join(f"min({self.named(c)}), max({self.named(c)})" for c in self.push_columns)
            ranges.append((self.push_columns, f"SELECT {bounds} FROM (SELECT unnest(pushes) AS push FROM squish_cancels"
                           + where(self.own_conditions(by_set=True)) + ")" + where(self.push_conditions()), None))
        ranges += self.frame_ranges(whole)
        forms = {name: "values" if name in self.categorical else "contains" if name in self.searched else "range" for name in self.settings}
        settings = (tuple(self.squish_conditions(by_set=True)),
                    {column: self.condition(column, part) for column, part in self.filter.items() if column in self.settings},
                    {name: (self.types[name], sql, forms[name]) for name, sql in self.settings.items()})
        return self.frame_sets(), values, ranges, settings

    def frame_sets(self):
        """The statement that makes the table frame_sets, from which the panel's counts and
        ranges take the filters on the pyramid on a frame (FRAME_SETS_MATCH), or None when
        there is no such filter. A row's values on a frame depend only on its pyramid, its
        pyraNormX, pyraNormY and pyraNormZ, and how many frames before the squish it departed,
        so the table has one row for each such set that the partition section passes, and
        whether the set passes the filters. The macros work out each set once there, not each
        row (frame_ranges).

        It is a table because DuckDB would work them out for every row again in any one
        query. A filter on a set's values in a subquery of DISTINCT sets, matched to the rows
        by IN or EXISTS, took as long as the macros on every row: DuckDB moves such a filter
        below the DISTINCT, onto the rows themselves, even out of a MATERIALIZED common table
        expression (measured on 2.16 million rows). In the table it is a column, which
        nothing can move."""
        normal = f"pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, 0, departure, {self.parameters['frameOffset']})"
        passes = [self.condition(column, part, self.frame_sql(column, normal)) for column, part in self.filter.items() if column in FRAME_COLUMNS]
        if not passes:
            return None
        partition = self.partition_conditions()
        where = f" WHERE {' AND '.join(partition)}" if partition else ""
        return ("CREATE OR REPLACE TEMP TABLE frame_sets AS SELECT pyramid, pyraNormX, pyraNormY, pyraNormZ, departure, "
                f"coalesce({' AND '.join(passes)}, false) AS passes FROM (SELECT DISTINCT pyramid, pyraNormX, pyraNormY, pyraNormZ, "
                f"departureFrame - squishFrame AS departure FROM squish_cancels{where})")

    def frame_ranges(self, whole):
        """The range queries of the pyramid on a frame, as StoreData.facet_queries gives them.
        One finds the least and greatest values of the columns worked out on the frame, over
        the rows the whole filter passes. The other finds the frame offsets that have a normal,
        over the rows the rest of the filter passes, the filters on those columns left out:
        from the earliest departure, departureFrame - squishFrame, to the frame by which every
        row's pyramid is flat, the greatest pyramid_flat_frame_offset. A row's values on a frame
        depend only on its pyramid, its pyraNormX, pyraNormY and pyraNormZ, and how many
        frames before the squish it departed, so the macros work out each such set once
        (SELECT DISTINCT), not each row. On 2.16 million rows with no filter on these columns,
        the two took 0.05 s for the 76 sets of the test store's rows copied, and 0.4 s with
        every row's normal made different, 825,000 sets."""
        def where(conditions):
            return f" WHERE {' AND '.join(conditions)}" if conditions else ""
        rows = "SELECT DISTINCT pyramid, pyraNormX, pyraNormY, pyraNormZ, departureFrame - squishFrame AS departure FROM squish_cancels"
        normal = f"pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, 0, departure, {self.parameters['frameOffset']})"
        at_point = ", ".join(f"{'NULL::FLOAT' if None in self.point() else self.frame_sql(column, 'n')} AS {column}" for column in AT_POINT)
        bounds = ", ".join(f"min({c}), max({c})" for c in ("n.x", "n.y", "n.z", *AT_POINT))
        on_frame = f"SELECT {bounds} FROM (SELECT n, {at_point} FROM (SELECT pyramid, {normal} AS n FROM ({rows}{where(whole)})))"
        frames = ("SELECT min(departure), max(pyramid_flat_frame_offset(pyraNormX, pyraNormY, pyraNormZ)) "
                  f"FROM ({rows}{where(self.conditions(leave_out=FRAME_COLUMNS))})")
        return [(list(FRAME_COLUMNS), on_frame, None), (["frameOffset"], frames, None)]

    def take(self, found):
        """The counts and ranges a Run of the panel's query found (Queries.run). A setting of
        the runs' configs that the panel does not list yet is added after the columns it
        lists, in its form: a range, a box for text it contains (searched), or a categorical
        column."""
        values, ranges, (settings, counted, bounds) = found
        for name, kind, sql, form in settings:
            if name not in self.settings:
                self.settings[name] = sql
                self.columns.append((name, kind, form == "values"))
                self.types[name] = kind
                if form == "values":
                    self.categorical.append(name)
                    self.counts[name], self.values[name] = {}, {}
                elif form == "contains":
                    self.searched.add(name)
        values = {**values, **counted}
        ranges = list(ranges) + [([name], bound) for name, bound in bounds.items()]
        self.overflowed = {column for column, rows in values.items() if len(rows) > FACET_VALUES_CAP}
        for column, rows in values.items():
            if column not in self.overflowed:
                self.values[column] = {self.text(column, value): value for value, _ in rows}
                self.counts[column] = {self.text(column, value): count for value, count in rows}
        for group, bounds in ranges:
            for i, column in enumerate(group):
                self.lo[column], self.hi[column] = bounds[2 * i], bounds[2 * i + 1]


# ------------------------------------------------------------------------------ the binning
#
# A result with more rows than the plot draws is binned by a query that this app writes into
# the query box. It bins as the viewer bins a run's states: by place, direction and speed,
# each bin `floor(value / size)` along each of the plot's columns, those the Arrows buttons
# choose. Under Facing a binning reads
#
#     WITH result AS (
#     <the query binned>
#     ),
#     size AS (SELECT 3.2 AS marioZ, 3.2 AS marioX, 512 AS faceYaw, 3.2 AS fSpd)
#     SELECT (floor(result.marioZ::DOUBLE / size.marioZ) + 0.5) * size.marioZ AS marioZ,
#            ...
#            count(*) AS n
#     FROM result, size
#     ...
#
# under comment lines that say what it is (COMMENT). Under Velocity the direction's line bins
# a row with no velocity by his facing (plotted):
#
#            (floor((CASE WHEN result.xzSpeed = 0 THEN result.faceYaw ELSE result.xzYaw END)::DOUBLE
#                   / size.xzYaw) + 0.5) * size.xzYaw AS xzYaw,
#
# The sizes can be changed in the box: a query of that form with any sizes is a binning of the
# query it bins (read_binning).

def not_null(columns, table=""):
    """The rows that have every one of the columns, as SQL."""
    return " AND ".join(f"{table}{column} IS NOT NULL" for column in columns)


def by_velocity(columns):
    """Whether the plot's columns, by the result's names for them, are Velocity's."""
    return [column.lower() for column in columns] == [column.lower() for column in VELOCITY_COLUMNS]


def plotted(column, columns, table=""):
    """A row's value along one of the plot's columns, as SQL, table naming the row ("result."
    in a binning). It is the column's own value, except for the direction under Velocity: a
    Mario with no velocity has no direction of his own (the game gives 0), and his arrow
    points the way he faces, faceYaw (the maintainer, 2026-12-08). So such a row is drawn,
    binned and found again by a click by his facing."""
    if column == columns[2] and by_velocity(columns):
        return f"(CASE WHEN {table}{columns[3]} = 0 THEN {table}{FACING_COLUMNS[2]} ELSE {table}{column} END)"
    return f"{table}{column}"


def centre(column, columns):
    """A row's bin's centre along one of the plot's columns, as a binning writes it: in 64-bit
    arithmetic, as the viewer's are, so that a centre is 1.2 and not 1.20000005."""
    return f"(floor({plotted(column, columns, 'result.')}::DOUBLE / size.{column}) + 0.5) * size.{column}"


def with_sizes(source, columns, sizes):
    """A binning's start: the query it bins, as result, and the bins' sizes, as size."""
    return (f"WITH result AS (\n{source}\n),\n"
            + "size AS (SELECT " + ", ".join(f"{size} AS {column}" for size, column in zip(sizes, columns)) + ")\n")


def binning_query(source, columns, sizes, comment=()):
    """The query that bins source's rows: a row for each bin, with the bin's centre and n, how
    many rows are in it, the fullest first. columns are source's names for the plot's columns,
    sizes the bins' sizes along them as SQL writes them, and comment the lines above it."""
    return ("".join(f"-- {line}\n" for line in comment)
            + with_sizes(source, columns, sizes)
            + "SELECT " + ",\n       ".join(f"{centre(column, columns)} AS {column}" for column in columns) + ",\n       count(*) AS n\n"
            + "FROM result, size\n"
            + f"WHERE {not_null(columns, 'result.')}\n"
            + "GROUP BY ALL\n"
            + "ORDER BY n DESC, " + ", ".join(columns))


BINNING = re.compile(r"WITH result AS \(\n(.*)\n\),\nsize AS \(SELECT (\S+) AS (\w+), (\S+) AS (\w+), (\S+) AS (\w+), (\S+) AS (\w+)\)\n", re.S)


def read_binning(query):
    """A query as binning_query writes it, whatever its sizes and the comment lines above it,
    by either choice's columns: the query it bins, its names for the plot's columns and its
    sizes as SQL writes them. None for any other query."""
    lines = query.split("\n")
    while lines and (lines[0].startswith("--") or not lines[0].strip()):
        del lines[0]
    body = "\n".join(lines)
    match = BINNING.match(body)
    if match is None:
        return None
    source, sizes, columns = match.group(1), match.group(2, 4, 6, 8), match.group(3, 5, 7, 9)
    lower = [c.lower() for c in columns]
    if all(lower != [c.lower() for c in plot] for plot in (FACING_COLUMNS, VELOCITY_COLUMNS)) or body != binning_query(source, columns, sizes):
        return None
    try:
        if min(float(size) for size in sizes) <= 0:
            return None
    except ValueError:
        return None
    return source, list(columns), list(sizes)


def estimate(source, columns, sizes):
    """One pass over the rows of source: how many there are, how many of them have the plot's
    four columns, and for each doubling of the sizes an estimate of how many bins those fill
    (DuckDB's approx_count_distinct, within a few per cent of the count)."""
    def keys(doublings):
        return ", ".join(f"floor({plotted(column, columns)}::DOUBLE / {format_number(size * 2 ** doublings)})"
                         for column, size in zip(columns, sizes))
    drawable = not_null(columns)
    bins = ",\n       ".join(f"approx_count_distinct(CASE WHEN {drawable} THEN hash({keys(k)}) END)"
                             for k in range(ESTIMATED_DOUBLINGS + 1))
    # count_if over no rows is NULL (DuckDB 2.0.1), and an empty result is still 0 rows of each
    return f"SELECT count(*), coalesce(count_if({drawable}), 0),\n       {bins}\nFROM (\n{source}\n) AS q"


# The lines above a binning the viewer writes. They say nothing that an edit to the query could
# make untrue: how many rows it bins, and how the sizes came about, are in the window instead.
COMMENT = textwrap.wrap(f"The plot draws {MAX_ARROWS:,} arrows at the most, so this query bins the rows of the query "
                        f"in result, below. A row here is a bin: its centre, and n, how many of the rows are in it. The "
                        f"bins' sizes are on the line that begins with size. Change them and Run to bin the rows "
                        f"another way.", 92)


# ------------------------------------------------------------------------------ the queries

def counts_query(columns, conditions):
    """One query that counts each column's values over the rows that pass the conditions, a
    grouping set for each column. A row of its result is the column's place in columns, the
    columns' values (the others NULL), and the count. One query reads the filter's columns
    once: on 22 million squish cancels under a filter on the pushes, 17 columns took 2.2 s
    this way and 34 s as a query each (2026-12-09)."""
    which = "CASE " + " ".join(f"WHEN grouping({column}) = 0 THEN {i}" for i, column in enumerate(columns)) + " END"
    return (f"SELECT {which}, {', '.join(columns)}, count(*) FROM squish_cancels WHERE {' AND '.join(conditions)} "
            f"GROUP BY GROUPING SETS ({', '.join(f'({column})' for column in columns)})")


class Queries:
    """The window's queries, one at a time on a thread of their own with a cursor of the
    store's connection, so that the window answers while DuckDB works. Each job puts what it
    found on the results queue, which the window empties; a job that fails puts its error."""

    def __init__(self, store, cursor, results, types=None):
        self.store = store
        self.cursor = cursor
        self.results = results
        self.files = store.view_files("squish_cancels")  # the squish cancels' files and whether their rows are the view's
        self.types = types or {}  # the view's column types
        self.listed = {}  # a categorical column's values over all rows, by its query, until the store changes
        self.configs = None  # the settings of the runs' configs that differ, and each run's squish cancels, until the store changes
        self.statistics = None
        self.jobs = queue.Queue()
        threading.Thread(target=self._loop, daemon=True).start()

    def submit(self, job, *args):
        self.jobs.put((job, args))

    def stop(self):
        """Ends the thread once its job is done: its window is closing."""
        self.jobs.put((None, ()))

    def _loop(self):
        while True:
            job, args = self.jobs.get()
            if job is None:
                return
            try:
                job(*args)
            except Exception as e:  # a query that fails, or a bug: the window says which
                self.results.put(("error", sc_db.redact(str(e) if "duckdb" in type(e).__module__ else f"{type(e).__name__}: {e}")))

    def _names(self, query):
        return [d[0] for d in self.cursor.execute(f"SELECT * FROM (\n{query}\n) AS q LIMIT 0").description]

    def _rows(self, sql, parameters=None):
        found = self.cursor.execute(sql, parameters)
        names = [d[0] for d in found.description]
        rows = found.fetchall()
        return names, rows[:TABLE_ROWS], len(rows) > TABLE_ROWS

    def refresh(self, quiet=False):
        """Makes the views again when the store has changed since they were made (sc_db's
        Store.refresh): a publish, a merge or a retraction, or a sync of a mirror. Reading
        the manifest is all it costs when nothing changed: one request to R2. What was found
        from the views before goes with them, the categorical columns' values and the files'
        statistics. The window is told, quiet after a Sync, whose own message says so."""
        if self.store.refresh(self.cursor):
            self.files = self.store.view_files("squish_cancels")
            self.listed = {}
            self.configs = None
            self.statistics = None
            self.results.put(("store changed", quiet))

    def run(self, sent, facet_queries, plot_columns):
        """A Run: the result's arrows, by plot_columns (FACING_COLUMNS or VELOCITY_COLUMNS),
        and the first rows of what they are drawn for, for the table. A result with more rows
        than the plot draws is binned first, and a binning in the box whose bins are more than
        that has its sizes doubled. A binning in the box by the other choice's columns is made
        again by these, from its sizes. With the plot go the three sizes shown above it: the
        base query's rows (of a binning in the box, the query it bins), the binned result's
        bins, and the bins' size. With the panel's own query, the panel's counts and ranges
        too. It reads the store as it is: the views are made again first if it has changed."""
        began = time.perf_counter()
        self.refresh()
        drawn = source = sent
        asked = read_binning(sent)  # a binning in the box, the viewer's or with sizes of the reader's
        names = self._names(sent)
        source_names = self._names(asked[0]) if asked else names
        columns, missing = find_columns(names, plot_columns)
        rebinned = False  # the binning in the box is by the other choice's columns, and is made again by these
        if asked:
            source, in_source = asked[0], asked[1]
            base = [float(size) for size in asked[2]]
            if missing:  # its bins lack these columns, so they are the other choice's
                columns, missing = find_columns(source_names, plot_columns)
                in_source, rebinned = columns, True
        else:
            in_source, base = columns, BIN_SIZES
        why = ""
        if not missing and by_velocity(in_source) and find_columns(source_names, FACING_COLUMNS[2:3])[1]:
            missing, why = [FACING_COLUMNS[2]], ", which Velocity needs for the rows with no velocity: their arrows point the way he faces"
        table, binned = None, None
        undrawn = 0  # the result's rows that lack one of the plot's columns
        if missing:
            total = self.cursor.execute(f"SELECT count(*) FROM (\n{source}\n) AS q").fetchone()[0]
            self.results.put(("no arrows", f"the result has no {', '.join(missing)}{why}", (plural(total, "row"), "-", "-")))
        else:
            total, rows, *estimates = self.cursor.execute(estimate(source, in_source, base)).fetchone()
            undrawn = total - rows
            counted = plural(total, "row") + (f", {total - rows:,} of them without {', '.join(columns[:3])} or {columns[3]}, "
                                               "which are not drawn" if rows < total else "")
            if rows == 0:
                self.results.put(("no arrows", f"no row of the result has {', '.join(columns[:3])} and {columns[3]}", (counted, "-", "-")))
            elif asked or rows > MAX_ARROWS:
                # The estimates are off by up to a tenth (measured: 5% low to 8% high), so a doubling estimated at up
                # to a quarter over the cap is fetched to see: the first whose bins fit is the least, unless an
                # estimate is 25% high.
                doublings = next((k for k, bins in enumerate(estimates) if bins <= MAX_ARROWS * 1.25), ESTIMATED_DOUBLINGS)
                while True:
                    if asked and doublings == 0 and not rebinned:  # the reader's own sizes, as written
                        sizes, drawn = asked[2], sent
                    else:
                        sizes = [format_number(size * 2 ** doublings) for size in base]
                        drawn = binning_query(source, in_source, sizes, COMMENT)
                    fetched = self.cursor.execute(drawn).fetchnumpy()  # every bin, the fullest first
                    if len(fetched["n"]) <= MAX_ARROWS:
                        break
                    doublings += 1
                if drawn != sent:
                    binned = (rows, doublings, bool(asked), rebinned)
                    self.results.put(("binned", sent, drawn))
                bins = len(fetched["n"])
                arrays = {key: fetched[column].astype(float) for key, column in zip(("z", "x", "yaw", "spd"), columns)}
                arrays["n"] = fetched["n"]
                how = ("as asked" if asked else "the smallest") + (f", doubled {plural(doublings, 'time')}" if doublings else "")
                self.results.put(("plot", columns, arrays, (source, in_source, sizes),
                                  (counted, plural(bins, "bin"),
                                   ", ".join(f"{column} {size}" for column, size in zip(columns, sizes)) + f" ({how})")))
                shown = list(fetched)
                table = (shown, list(zip(*(fetched[name][:TABLE_ROWS].tolist() for name in shown))), bins > TABLE_ROWS,
                         f"The first {TABLE_ROWS:,} of {bins:,} bins, the fullest first" if bins > TABLE_ROWS
                         else f"The {plural(bins, 'bin')}, the fullest first", True)
            else:
                z, x, yaw, speed = columns
                arrays = self.cursor.execute(
                    f"SELECT CAST({z} AS DOUBLE) AS z, CAST({x} AS DOUBLE) AS x, CAST({plotted(yaw, columns)} AS DOUBLE) AS yaw, "
                    f"CAST({speed} AS DOUBLE) AS spd FROM (\n{sent}\n) AS q WHERE {not_null(columns)}").fetchnumpy()
                self.results.put(("plot", columns, arrays, None, (counted, "not binned: an arrow for each row", "-")))
        if table is None:
            shown, first, more = self._rows(f"SELECT * FROM (\n{sent}\n) AS q LIMIT {TABLE_ROWS + 1}")
            table = (shown, first, more, f"The result's first {len(first):,} rows" if more else f"The result's {plural(len(first), 'row')}", False)
        self.results.put(("table",) + table)
        if facet_queries:
            self.results.put(("facets", self.facets(facet_queries)))
        self.results.put(("done", sent, drawn, source, source_names, time.perf_counter() - began, binned, undrawn))

    def facets(self, facet_queries):
        """The panel's counts and ranges, by the queries of StoreData.facet_queries. A column's
        values over every row are listed once, until the store changes (refresh); a value
        that the filter on the other columns passes no row of stays listed at 0. The columns
        counted under the same conditions are counted by one query (counts_query). The
        settings of the runs' configs are counted by setting_facets. The table of the filters
        on the pyramid on a frame is made first (StoreData.frame_sets), when there is one."""
        prepare, values, ranges, settings = facet_queries
        if prepare:
            self.cursor.execute(prepare)
        found = {}
        counting = {}  # conditions -> the columns counted under them
        for column, listing, conditions in values:
            if listing not in self.listed:
                self.listed[listing] = self.cursor.execute(listing).fetchall()
            found[column] = self.listed[listing]
            if conditions and len(found[column]) <= FACET_VALUES_CAP:
                counting.setdefault(conditions, []).append(column)
        for conditions, columns in counting.items():
            counted = {column: {} for column in columns}
            for i, *row in self.cursor.execute(counts_query(columns, conditions)).fetchall():
                counted[columns[i]][row[i]] = row[-1]
            for column in columns:
                found[column] = [(value, counted[column].get(value, 0)) for value, _ in found[column]]
        bounds = [(group, self.whole_bounds(group, sql, *alone) if alone else self.cursor.execute(sql).fetchone())
                  for group, sql, alone in ranges]
        return found, bounds, self.setting_facets(*settings)

    def config_settings(self):
        """The settings of the runs' configs that the panel lists, as [(name, DuckDB type,
        SQL, form)], and each run's squish cancels in the view, run -> rows. A setting is listed when
        its value differs between the runs that have squish cancels, or some of them lack it:
        a setting that is the same in every run filters nothing (on 2026-12-12, 26 of the 178
        settings of the store on R2). A run whose config the runs table does not have takes no
        part in that test: such a run was published before the column, and no merge has
        rewritten its row since. Found once, until the store changes."""
        if self.configs is None:
            rows = dict(self.cursor.execute("SELECT run, count(*) FROM squish_cancels GROUP BY run").fetchall())
            found = {}  # name -> (stage, keys, run -> value)
            configured = 0
            for run, text in self.cursor.execute("SELECT run, config FROM runs WHERE config IS NOT NULL ORDER BY run").fetchall():
                if run in rows:
                    configured += 1
                    for name, stage, keys, value in config_settings(json.loads(text)):
                        found.setdefault(name, (stage, keys, {}))[2][run] = value
            listed = []
            for name, (stage, keys, values) in found.items():
                if len(values) < configured or len({json.dumps(value, sort_keys=True) for value in values.values()}) > 1:
                    kind = setting_kind(values.values())
                    listed.append((name, kind, setting_sql(stage, keys, kind), setting_form(keys, kind)))
            self.configs = (listed, rows)
        return self.configs

    def setting_facets(self, squish, filtered, known):
        """The panel's counts and ranges of the settings of the runs' configs, from
        StoreData.facet_queries: the filter on the squish cancels' own values (squish), each
        filtered setting's condition on the runs table (filtered) and the settings the panel
        lists already (known, which stay listed after a change of the store). A categorical
        setting's count of a value is the squish cancels the squish filter passes, of the runs
        whose config has the value and passes every other setting's filter, as for any
        categorical column. A range, for a setting whose values are numbers or for one with too
        many values, is over the runs that pass the whole filter. A box for text the value
        contains needs neither. That takes one query of each run's squish cancels under the
        squish filter, with none when there is no such filter, and one of each run's values on
        the runs table, which is small. Returns the settings, name -> [(value, rows)] for the
        categorical ones, and name -> (least, greatest)."""
        listed, everything = self.config_settings()
        names = {name for name, *_ in listed}
        listed = listed + [(name, kind, sql, form) for name, (kind, sql, form) in known.items() if name not in names]
        if not listed:
            return [], {}, {}
        rows = everything
        if squish:
            rows = dict(self.cursor.execute(f"SELECT run, count(*) FROM squish_cancels WHERE {' AND '.join(squish)} GROUP BY run").fetchall())
        flags = list(filtered)
        selected = [sql for _, _, sql, _ in listed] + [f"coalesce({filtered[name]}, false)" for name in flags]
        runs = {run: (values[:len(listed)], dict(zip(flags, values[len(listed):])))
                for run, *values in self.cursor.execute(f"SELECT run, {', '.join(selected)} FROM runs").fetchall() if run in everything}
        counts, bounds = {}, {}
        for i, (name, _, _, form) in enumerate(listed):
            if form == "contains":
                continue
            counted, passed = {}, []
            for run, (values, passes) in runs.items():
                others = all(ok for flag, ok in passes.items() if flag != name)
                counted[values[i]] = counted.get(values[i], 0) + (rows.get(run, 0) if others else 0)
                if others and passes.get(name, True) and rows.get(run) and values[i] is not None:
                    passed.append(values[i])
            if form == "values":
                counts[name] = list(counted.items())
            bounds[name] = (min(passed), max(passed)) if passed else (None, None)
        return listed, counts, bounds

    def whole_bounds(self, group, sql, folders, conditions):
        """The least and greatest values of columns over the rows the partition section
        passes, under no other filter, as `sql` finds them, but taken from the statistics of
        the files in the folders it passes (folders, conditions: StoreData.partition_folders
        and partition_conditions) for the number and flag columns: then none of those is read
        whole over the network. The rest are read by a query of their own under the section's
        conditions: the text columns, whose statistics may hold text cut short, and a column
        that comes from the folders' names (sc_db's FOLDER_COLUMNS), which the files do not
        hold. The panel lists none of those now: the partition section has them all."""
        known = self.file_bounds(folders)
        rest = [column for column in group if column not in known]
        if len(rest) == len(group):
            return self.cursor.execute(sql).fetchone()
        found = {}
        if rest:
            where = f" WHERE {' AND '.join(conditions)}" if conditions else ""
            row = self.cursor.execute("SELECT " + ", ".join(f"min({c}), max({c})" for c in rest) + " FROM squish_cancels" + where).fetchone()
            found = {column: row[2 * i:2 * i + 2] for i, column in enumerate(rest)}
        return tuple(value for column in group for value in (known.get(column) or found[column]))

    def file_bounds(self, folders):
        """Each number and flag column's least and greatest values over the files in the
        folders passed (StoreData.partition_folders: choices, each column -> the names of its
        folders passed, every folder of a column it does not name; a file passes one of
        them), from the statistics in the files' footers: column -> (least, greatest).
        Nothing when the view leaves out rows of the files (retracted runs' rows or replaced
        rows not yet merged away), and nothing for a column a row group of those files has no
        statistics for."""
        found, missing, seen = {}, set(), set()
        for path, (bounds, lacking, present) in self.file_statistics().items():
            values = dict(FOLDER_VALUE.findall(path))
            if not any(all(values.get(column) in names for column, names in choice.items()) for choice in folders):
                continue
            missing |= lacking
            seen |= present
            for column, (low, high) in bounds.items():
                before = found.get(column)
                found[column] = (low, high) if before is None else (min(before[0], low), max(before[1], high))
        # A column of NULLs in every row group has no least and no greatest value, as min() finds.
        return {column: found.get(column, (None, None)) for column in seen - missing}

    def file_statistics(self):
        """Each file's statistics, from its footer, which DuckDB has fetched already: path ->
        (column -> (least, greatest), the columns a row group that is not all NULLs has no
        statistics for, the columns seen), for the number and flag columns. Read once, until
        the store changes (refresh); none when the view leaves out rows of the files."""
        if self.statistics is not None:
            return self.statistics
        self.statistics = {}
        paths, exact = self.files
        if not exact or not paths:
            return self.statistics
        import numpy
        convert = {"FLOAT": lambda text: float(numpy.float32(text)), "DOUBLE": float, "BOOLEAN": lambda text: text.lower() == "true"}
        for kind in ("TINYINT", "SMALLINT", "INTEGER", "BIGINT", "UTINYINT", "USMALLINT", "UINTEGER", "UBIGINT"):
            convert[kind] = int
        listed = ", ".join(sc_db.sql_text(path) for path in paths)
        for path, column, low, high, nulls, count in self.cursor.execute(
                "SELECT file_name, path_in_schema, stats_min_value, stats_max_value, stats_null_count, num_values "
                f"FROM parquet_metadata([{listed}])").fetchall():
            if self.types.get(column) not in convert:
                continue
            found, missing, seen = self.statistics.setdefault(path, ({}, set(), set()))
            seen.add(column)
            if low is None or high is None:
                if nulls is None or nulls < count:  # no statistics, not a row group of NULLs
                    missing.add(column)
                continue
            low, high = convert[self.types[column]](low), convert[self.types[column]](high)
            before = found.get(column)
            found[column] = (low, high) if before is None else (min(before[0], low), max(before[1], high))
        return self.statistics

    def arrow_rows(self, query, columns, values, place):
        """The rows an arrow is drawn for, for the table: the result's rows with its values."""
        names, rows, more = self._rows(f"SELECT * FROM (\n{query}\n) AS q WHERE "
                                       + " AND ".join(f"CAST({plotted(column, columns)} AS DOUBLE) = ?" for column in columns)
                                       + f" LIMIT {TABLE_ROWS + 1}", values)
        count = f"over {TABLE_ROWS:,} rows, the first {TABLE_ROWS:,} shown" if more else plural(len(rows), "row")
        self.results.put(("rows", names, rows, f"The arrow at {place}: {count}"))

    def bin_rows(self, binning, centres, place, count):
        """The rows of one bin, for the table: the rows whose centres, by the binning's own
        expressions, are the bin's, so they are the rows counted for it."""
        source, columns, sizes = binning
        names, rows, more = self._rows(with_sizes(source, columns, sizes) + "SELECT result.*\nFROM result, size\nWHERE "
                                       + " AND ".join(f"{centre(column, columns)} = ?" for column in columns)
                                       + f"\nLIMIT {TABLE_ROWS + 1}", centres)
        shown = f", the first {TABLE_ROWS:,} shown" if more else ""
        self.results.put(("rows", names, rows, f"The bin at {place}: {plural(count, 'row')}{shown}"))

    def movie_rows(self, query, columns, limit):
        """The run and ordinal of the query's first rows, for their movies."""
        run, ordinal = (quoted(c) for c in columns)
        rows = self.cursor.execute(f"SELECT {run}, {ordinal} FROM (\n{query}\n) AS q LIMIT {int(limit)}").fetchall()
        self.results.put(("movie rows", rows))


# ------------------------------------------------------------------------------ the window

class DbViewer:
    def __init__(self, store, connection, columns, names, exe, config, note=None):
        import tkinter as tk
        from tkinter import ttk
        from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg, NavigationToolbar2Tk
        from matplotlib.figure import Figure
        self.tk = tk
        self.store = store
        self.exe = exe
        self.config = config
        self.results = queue.Queue()
        self.queries = Queries(store, connection.cursor(), self.results, {name: kind for name, kind, _ in columns})
        self.data = StoreData(columns, names)
        self.panel_query = self.data.query()
        self.result_query = None  # the query of the result the plot and the table show
        self.result_source = None  # the query whose rows the result's movies are made of: of a binned result, the query it bins
        self.source_names = None  # that query's names
        self.plot = None  # the arrows drawn: the result's names for the plot's columns, the arrows' arrays, and the binning, if they are bins
        self.table = ([], [])  # the table's names and rows
        self.table_bins = False  # the table lists bins, which have no movies
        self.result_table = None  # the result's names, rows, label and whether they are bins, for Back to the result
        self.busy = False
        self.exporting = False
        self.stopping = False
        self.folder = None
        self.next_store = None  # what the store window opened, for the window that follows this one, and its note
        self.update = None  # the new release's folder, when the store window's Update fetched one: main puts it in place
        self.sync_command = None  # the Sync running, an ScDbCommand
        self.sync_lines = []  # what it has printed
        self.mirror_dialog = None  # the New mirror... window, while it is open
        self.store_changed = False  # the last Run made the views again, and its message says so

        self.root = tk.Tk()
        self.root.report_callback_exception = self.callback_failed
        self.root.title(f"TASFW solutions database: {store.location}")
        self.root.geometry("1400x950")
        self.status = tk.Label(self.root, text="", anchor="w", justify=tk.LEFT, wraplength=1350)
        self.status.pack(side=tk.BOTTOM, fill=tk.X, padx=6, pady=(0, 4))
        self.status.bind("<Configure>", lambda event: self.status.config(wraplength=max(200, event.width - 8)))  # wrapped at the window's width
        # The store, Change... for another (the maintainer, 2026-12-05), and the mirror
        # operations (the maintainer, 2026-12-09); the buttons before the text, which may be long.
        line = tk.Frame(self.root)
        line.pack(side=tk.TOP, fill=tk.X, padx=6, pady=(4, 2))
        tk.Label(line, text="Store", font=("TkDefaultFont", 9, "bold")).pack(side=tk.LEFT, padx=(0, 8))
        tk.Button(line, text="Change\u2026", command=lambda: self.change_store()).pack(side=tk.LEFT, padx=(0, 6))
        tk.Button(line, text="New mirror\u2026", command=self.new_mirror).pack(side=tk.LEFT, padx=(0, 6))
        self.sync_button = tk.Button(line, text="Sync", width=6, command=self.sync, state=tk.NORMAL if is_mirror(store) else tk.DISABLED)
        self.sync_button.pack(side=tk.LEFT, padx=(0, 10))
        self.store_label = tk.Label(line, text=describe_store(store), anchor="w", justify=tk.LEFT)
        self.store_label.pack(side=tk.LEFT, fill=tk.X, expand=True)
        self.store_label.bind("<Configure>", lambda event: self.store_label.config(wraplength=max(200, event.width - 8)))
        outer = ttk.PanedWindow(self.root, orient=tk.HORIZONTAL)
        outer.pack(fill=tk.BOTH, expand=True)
        left = tk.Frame(outer)  # the partition section over the filter panel
        outer.add(left, weight=0)
        self.partition_boxes = {}  # (column, value) -> the variable of its checkbox in the partition section
        self.partition_section(left).pack(fill=tk.X, padx=6, pady=(6, 0))
        ttk.Separator(left, orient=tk.HORIZONTAL).pack(fill=tk.X, padx=6, pady=(6, 0))
        self.panel = FilterPanel(left, self.data, self.panel_changed, FILTER_GROUPS, self.parameter_changed, PANEL_OPENED, PANEL_PAIRED,
                                 on_apply=self.apply)
        self.panel.frame.pack(fill=tk.BOTH, expand=True)
        right = ttk.PanedWindow(outer, orient=tk.VERTICAL)
        outer.add(right, weight=1)

        plot = tk.Frame(right)
        right.add(plot, weight=3)
        sizes = tk.Frame(plot)  # what the plot shows, in so many words (the maintainer, 2026-12-04)
        sizes.pack(side=tk.TOP, fill=tk.X, padx=4, pady=(4, 0))
        self.sizes = []  # the base query's rows, the binned result's bins, the bins' size, a line each so none is cut off
        for line, caption in enumerate(("Base query", "Binned result", "Bin size")):
            tk.Label(sizes, text=caption, font=("TkDefaultFont", 9, "bold"), pady=0).grid(row=line, column=0, sticky="w", padx=(0, 8))
            self.sizes.append(tk.Label(sizes, text="-", anchor="w", pady=0))
            self.sizes[-1].grid(row=line, column=1, sticky="w")
        figure = Figure(figsize=(9, 6), dpi=100)
        self.canvas = FigureCanvasTkAgg(figure, master=plot)
        redraw_when_resized(self.canvas)
        self.toolbar = NavigationToolbar2Tk(self.canvas, plot)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)
        self.axes = figure.add_subplot()
        self.axes.set_title("Run sends the query", fontsize=9)
        set_equal_scale(self.axes, True)
        self.arrows = Arrows(self.axes, picker=True)
        self.canvas.mpl_connect("pick_event", self.picked)

        box = tk.Frame(right)
        right.add(box, weight=1)
        bar = tk.Frame(box)
        bar.pack(fill=tk.X, pady=(2, 2))
        tk.Label(bar, text="Query", font=("TkDefaultFont", 9, "bold")).pack(side=tk.LEFT, padx=(4, 8))
        self.run_button = tk.Button(bar, text="Run", width=8, command=self.run)
        self.run_button.pack(side=tk.LEFT)
        self.reset_button = tk.Button(bar, text="Reset", state=tk.DISABLED, command=self.reset)
        self.reset_button.pack(side=tk.LEFT, padx=(6, 0))
        self.autoscale = tk.BooleanVar(value=True)
        tk.Checkbutton(bar, text="Autoscale", variable=self.autoscale).pack(side=tk.LEFT, padx=(12, 0))
        self.equal = tk.BooleanVar(value=True)
        tk.Checkbutton(bar, text="Equal scale", variable=self.equal, command=self.equal_changed).pack(side=tk.LEFT, padx=(8, 0))
        self.arrow_length = ArrowLength(bar, self.length_changed, lambda text: self.say(text, error=True))  # 0.5 at every start
        self.arrow_length.frame.pack(side=tk.LEFT, padx=(12, 0))
        self.arrow_source = ArrowSource(bar, self.arrows_changed)  # Facing at every start
        self.arrow_source.frame.pack(side=tk.LEFT, padx=(12, 0))
        tk.Label(bar, text="Ctrl+Enter runs it", fg="gray").pack(side=tk.LEFT, padx=(12, 0))
        self.text = tk.Text(box, height=6, font="TkFixedFont", undo=True, wrap=tk.NONE)
        lines = ttk.Scrollbar(box, orient=tk.VERTICAL, command=self.text.yview)
        self.text.configure(yscrollcommand=lines.set)
        lines.pack(side=tk.RIGHT, fill=tk.Y)
        self.text.pack(fill=tk.BOTH, expand=True, padx=(4, 0))
        self.text.bind("<<Modified>>", self.box_modified)
        self.text.bind("<Control-Return>", lambda event: (self.run(), "break")[1])

        table = tk.Frame(right)
        right.add(table, weight=2)
        head = tk.Frame(table)
        head.pack(fill=tk.X, pady=(2, 2))
        self.table_label = tk.Label(head, text="", anchor="w")
        self.table_label.pack(side=tk.LEFT, padx=4)
        self.back_button = tk.Button(head, text="Back to the result", state=tk.DISABLED, command=self.back_to_result)
        self.back_button.pack(side=tk.LEFT, padx=(8, 0))
        movies = tk.Frame(table)
        movies.pack(side=tk.BOTTOM, fill=tk.X, pady=(2, 2))
        tk.Label(movies, text="Movies", font=("TkDefaultFont", 9, "bold")).pack(side=tk.LEFT, padx=(4, 8))
        tk.Button(movies, text="Of the selected rows", command=self.export_selected).pack(side=tk.LEFT)
        tk.Label(movies, text="Of the result's first").pack(side=tk.LEFT, padx=(16, 2))
        self.movie_limit = tk.StringVar(value="100")
        tk.Entry(movies, textvariable=self.movie_limit, width=7).pack(side=tk.LEFT)
        tk.Label(movies, text="rows").pack(side=tk.LEFT, padx=(2, 4))
        tk.Button(movies, text="Make", command=self.export_result).pack(side=tk.LEFT)
        self.stop_button = tk.Button(movies, text="Stop", state=tk.DISABLED, command=self.stop_export)
        self.stop_button.pack(side=tk.LEFT, padx=(8, 0))
        grid = tk.Frame(table)
        grid.pack(fill=tk.BOTH, expand=True)
        self.marked = None  # the cell a double click highlighted: its row's id and its column's place
        self.tree = ttk.Treeview(grid, show="headings", selectmode="extended")
        across = ttk.Scrollbar(grid, orient=tk.HORIZONTAL, command=self.tree.xview)
        down = ttk.Scrollbar(grid, orient=tk.VERTICAL, command=self.tree.yview)
        # The scrollbars follow the table, and so does the highlighted cell.
        self.tree.configure(xscrollcommand=lambda *view: (across.set(*view), self.place_mark()),
                            yscrollcommand=lambda *view: (down.set(*view), self.place_mark()))
        self.tree.grid(row=0, column=0, sticky="nsew")
        down.grid(row=0, column=1, sticky="ns")
        across.grid(row=1, column=0, sticky="ew")
        grid.rowconfigure(0, weight=1)
        grid.columnconfigure(0, weight=1)
        self.copy_menu = tk.Menu(self.root, tearoff=0)  # a right click on a cell of the table
        self.tree.bind("<Button-3>", self.table_menu)
        self.tree.bind("<<Copy>>", lambda event: self.copy_table())  # Ctrl+C
        # A double click highlights a cell. The highlight is a label over the cell, since the
        # table colours only whole rows; a click or a turn of the wheel on it goes to the table.
        self.mark = tk.Label(self.tree, bg=MARKED_CELL, fg="black", anchor="e", padx=4, borderwidth=0)
        for sequence in ("<ButtonPress-1>", "<ButtonPress-3>", "<MouseWheel>", "<Button-4>", "<Button-5>"):
            self.mark.bind(sequence, lambda event, sequence=sequence: self.forward(event, sequence))
        self.tree.bind("<Double-ButtonPress-1>", self.mark_cell)
        self.tree.bind("<ButtonPress-1>", self.cell_pressed)
        self.tree.bind("<<TreeviewSelect>>", self.selection_changed)
        self.tree.bind("<Configure>", lambda event: self.place_mark())
        self.tree.bind("<B1-Motion>", lambda event: self.tree.after_idle(self.place_mark))  # a column made wider or narrower

        for wheel in ("<MouseWheel>", "<Button-4>", "<Button-5>"):  # Windows and macOS, then X11
            self.root.bind_all(wheel, self.wheel)
        self.set_box(self.panel_query)
        self.panel.refresh()
        self.say(note or "Nothing is queried before Run. A Run of the panel's query also counts the panel's values and ranges.",
                 error=note is not None)
        self.root.after(100, self.drain)

    def run_window(self):
        self.root.mainloop()
        # The window is closed. A Sync or a mirror being made would go on with nobody to see
        # it end: it is stopped, and the mirror holds what it held before it.
        for command in (self.sync_command, self.mirror_dialog and self.mirror_dialog.command):
            if command is not None:
                command.stop()

    # --- the partition section

    def partition_section(self, parent):
        """The partition section (the maintainer, 2026-12-12): the main ways the store divides
        its squish cancels, as checkboxes that are always shown. Platform, the pyramid the
        squish cancels are on, X- or X+ (the maintainer, 2026-12-14); Corner, the corner of the
        pyramid the squish cancels are at (SQUISH_CORNER), laid out as the level lies on the
        plot, X- and X+ over its columns and Z- and Z+ beside its rows (CORNER_GRID); Axis,
        the squish edge along x or along z; Track platform, unassisted,
        Mario did not touch it, or assisted, he did. Any of them may be checked together. At
        every start the section has PARTITION_START checked."""
        tk = self.tk
        frame = tk.Frame(parent)
        bold = ("TkDefaultFont", 9, "bold")

        def box(master, column, value, text=""):
            var = tk.BooleanVar(value=value in self.data.partition[column])
            self.partition_boxes[(column, value)] = var
            return tk.Checkbutton(master, text=text, variable=var, command=lambda: self.partition_changed(column))

        def line(row, title, column, texts, pady=0):
            """A line of boxes side by side, each with its value's text beside it."""
            tk.Label(frame, text=title, font=bold).grid(row=row, column=0, sticky="w", padx=(0, 10), pady=pady)
            boxes = tk.Frame(frame)
            boxes.grid(row=row, column=1, sticky="w", pady=pady)
            for value, text in zip(PARTITION_VALUES[column], texts):
                box(boxes, column, value, text).pack(side=tk.LEFT)

        tk.Label(frame, text="Partitions", font=("TkDefaultFont", 10, "bold")).grid(row=0, column=0, columnspan=2, sticky="w")
        line(1, "Platform", "pyramid", ("X-", "X+"), pady=(0, 6))  # apart from the corners' X- and X+, which are not the pyramids
        tk.Label(frame, text="Corner", font=bold).grid(row=2, column=0, sticky="w", padx=(0, 10))
        corners = tk.Frame(frame)
        corners.grid(row=2, column=1, sticky="w")
        for column, x in enumerate(("X-", "X+")):
            tk.Label(corners, text=x).grid(row=0, column=column)
        for row, (z, pair) in enumerate(CORNER_GRID, start=1):
            for column, corner in enumerate(pair):
                box(corners, "corner", corner).grid(row=row, column=column)
            tk.Label(corners, text=z).grid(row=row, column=2, padx=(2, 0))
        line(3, "Axis", "edge", ("along x", "along z"))
        line(4, "Track platform", sc_db.CONTACT, ("unassisted", "assisted"))
        return frame

    def partition_changed(self, column):
        """A checkbox of the partition section changed: the section's filter is set again, and
        the panel's query goes into the box as after a change in the panel, unless the box
        holds a query of the reader's own. Nothing is queried."""
        self.data.partition[column] = {value for (name, value), var in self.partition_boxes.items() if name == column and var.get()}
        self.panel.say(self.panel_changed(self.data.filter) or "")

    # --- the query box

    def box_text(self):
        return self.text.get("1.0", "end-1c")

    @staticmethod
    def stripped(query):
        return query.strip().rstrip(";").strip()

    def panels(self, query):
        """The query is the panel's, or a binning of it: its filters are the panel's, so a Run
        counts the panel's values and ranges."""
        if query == self.stripped(self.panel_query):
            return True
        binned = read_binning(query)
        return binned is not None and binned[0] == self.stripped(self.panel_query)

    def own_query(self):
        return not self.panels(self.stripped(self.box_text()))

    def set_box(self, query):
        self.text.delete("1.0", self.tk.END)
        self.text.insert("1.0", query)
        self.box_modified()

    def box_modified(self, event=None):
        """The box changed. While it holds a query the panel did not write, the panel says so
        and offers Apply. Reset is offered while the box, the panel or the partition section
        is not as at every start: a binning of the start query in the box counts as not."""
        self.text.edit_modified(False)
        box = self.stripped(self.box_text())
        own = not self.panels(box)
        self.panel.say(OWN_QUERY if own else "")
        self.panel.offer_apply(own)
        start = self.data.at_start() and box == self.stripped(self.panel_query)
        self.reset_button.config(state=self.tk.DISABLED if start else self.tk.NORMAL)

    def reset(self):
        """Reset (the maintainer, 2026-12-14): the panel, the partition section and the box as
        at every start. The filters go, the section's boxes and the frame offset and point go
        back to their start, and the query they write goes into the box, over a query of the
        reader's own too. Nothing is queried."""
        self.data.reset()
        for (column, value), var in self.partition_boxes.items():
            var.set(value in self.data.partition[column])
        self.panel_query = self.data.query()
        self.set_box(self.panel_query)
        self.panel.refresh()
        self.say("The filters and the query are as at start. Run sends the query.")

    def apply(self):
        """Apply, in the panel (the maintainer, 2026-12-14): the panel's query back in the box,
        in place of a query of the reader's own. The panel offers it only while the box holds
        one. The filters stay as they are."""
        self.set_box(self.panel_query)
        self.say("The panel's query is back in the box. Run sends it.")

    def parameter_changed(self, name, text):
        """The frame offset or the point of the pyramid on a frame offset changed in the
        panel: as after a change of the filter, whose conditions on the pyramid on a frame
        offset it changes. The message when it is refused."""
        return self.data.set_parameter(name, text) or self.panel_changed(self.data.filter)

    def panel_changed(self, spec):
        """The panel changed its filter: its query goes into the box, unless the box holds a
        query of the reader's own. Nothing is queried. The message when it is refused."""
        error = self.data.set_filter(spec)
        if error:
            return error
        own = self.own_query()
        self.panel_query = self.data.query()
        if own:
            return OWN_QUERY
        self.set_box(self.panel_query)
        self.say("The filter changed. Run sends the query.")
        return None

    # --- running a query

    def run(self):
        if self.busy:
            return
        if self.sync_command is not None:
            self.say("The mirror is being brought up to date: Run once that has ended, or Stop it.", error=True)
            return
        query = self.stripped(self.box_text())
        if not query:
            self.say("The query box is empty.", error=True)
            return
        facets = self.data.facet_queries() if self.panels(query) else None
        self.start(query, facets, "Running the query..." + ("" if facets is None else " The panel's counts come after the rows."))

    def arrows_changed(self, velocity):
        """The Arrows buttons changed: the last Run's result is drawn again by the new
        direction and speed. That takes a query, since the arrows come from the result's rows
        and a binned result's bins are by direction and speed. The query whose result is on
        the plot runs again, with the new columns, without the panel's counts, which do not
        change; a binning is made again by the new columns. Before any Run nothing is drawn,
        and the first Run draws by the choice in force."""
        if self.result_query is not None:
            self.start(self.result_query, None, f"Drawing the result's arrows by {'velocity' if velocity else 'facing'}...")

    def start(self, query, facets, message):
        """Run a query on the queries' thread. The Run button and the Arrows buttons wait for
        it: the arrows are drawn by the choice the Run began with."""
        self.busy = True
        self.run_button.config(state=self.tk.DISABLED)
        self.arrow_source.enable(False)
        self.say(message)
        self.queries.submit(self.queries.run, query, facets, VELOCITY_COLUMNS if self.arrow_source.velocity else FACING_COLUMNS)

    def drain(self):
        """Take what the queries and the movies found, and show it."""
        while True:
            try:
                item = self.results.get_nowait()
            except queue.Empty:
                break
            getattr(self, "took_" + item[0].replace(" ", "_"))(*item[1:])
        self.root.after(100, self.drain)

    def show_sizes(self, sizes):
        """The base query's rows, the binned result's bins and the bins' size, above the plot."""
        for label, text in zip(self.sizes, sizes):
            label.config(text=text)

    def took_no_arrows(self, message, sizes):
        self.plot = None
        self.arrows.clear()
        self.show_sizes(sizes)
        self.axes.set_title(f"No arrows: {message}", fontsize=9)
        self.canvas.draw_idle()

    def took_plot(self, columns, arrays, binning, sizes):
        """A Run's arrows, one for each row of its result or for each bin, as the viewer draws
        them; with Autoscale, the axes fitted to them."""
        self.plot = (columns, arrays, binning)
        self.show_sizes(sizes)
        self.axes.set_xlabel(columns[1])  # the level from above: marioX across, marioZ down (Arrows)
        self.axes.set_ylabel(columns[0])
        self.arrows.draw(arrays["x"], arrays["z"], arrays["yaw"], arrays["spd"], ARROW_COLOUR, self.autoscale.get(),
                         self.arrow_length.value)
        if self.autoscale.get():
            self.toolbar.update()  # the toolbar's Home goes back to this view
        self.axes.set_title("")  # the sizes are above the plot
        self.canvas.draw_idle()

    def length_changed(self, length):
        """The arrow length changed: the arrows drawn are drawn again at it. With Autoscale
        ticked the plot is fitted to them again, as for a change of Equal scale; without it,
        the view stays."""
        if self.plot is None:
            return
        arrays = self.plot[1]
        self.arrows.draw(arrays["x"], arrays["z"], arrays["yaw"], arrays["spd"], ARROW_COLOUR, self.autoscale.get(), length)
        if self.autoscale.get():
            self.toolbar.update()
        self.canvas.draw_idle()

    def equal_changed(self):
        """The Equal scale box changed. With Autoscale ticked the plot is fitted to its arrows
        again; without it, the plot keeps its centre."""
        set_equal_scale(self.axes, self.equal.get())
        if self.autoscale.get():
            self.arrows.fit()
            self.toolbar.update()
        self.canvas.draw_idle()

    def took_binned(self, sent, binning):
        """A Run binned its result: the binning goes into the box, unless the box has changed
        since the Run began."""
        if self.stripped(self.box_text()) == sent:
            self.set_box(binning)

    def took_table(self, names, rows, more, label, bins):
        self.show_table(names, rows, label, bins)
        self.back_button.config(state=self.tk.DISABLED)
        self.result_table = (names, rows, label, bins)

    def took_facets(self, found):
        self.data.take(found)
        self.panel.group_of.update((name, CONFIG_GROUP) for name in self.data.settings)  # the settings come with the first Run
        self.panel.refresh()

    def took_done(self, sent, drawn, source, source_names, seconds, binned, undrawn):
        self.busy = False
        self.result_query, self.result_source, self.source_names = drawn, source, source_names
        self.run_button.config(state=self.tk.NORMAL)
        self.arrow_source.enable(True)
        velocity = self.arrow_source.velocity  # the choice the Run drew by: the buttons waited for it
        text = ("The store had changed since the last query, so the views were made again and the query read it as it is now. "
                if self.store_changed else "") + f"The query took {seconds:.2f} s."
        self.store_changed = False
        if undrawn:
            text += f" {plural(undrawn, 'row')} of the result {'is' if undrawn == 1 else 'are'} not drawn." + (f" {OLDER_ROWS}" if velocity else "")
        box = self.stripped(self.box_text())
        if binned is not None:
            rows, doublings, asked, rebinned = binned
            if rebinned:
                text += (f" The binning in the query box was by {'facing' if velocity else 'velocity'}, so it is made again by "
                         f"{'velocity' if velocity else 'facing'}, from its sizes"
                         + (f", doubled {plural(doublings, 'time')}: there were more than {MAX_ARROWS:,} bins." if doublings else "."))
            elif asked:
                text += f" Bins of the sizes asked for were more than {MAX_ARROWS:,}, so the sizes are doubled {plural(doublings, 'time')}."
            else:
                smallest = f"{format_number(BIN_SIZES[0])} units of place, {format_number(BIN_SIZES[2])} of direction and {format_number(BIN_SIZES[3])} of speed"
                text += (f" Its {rows:,} rows are more than the plot's {MAX_ARROWS:,} arrows, so they are binned: an arrow "
                         "and a row of the table for each bin."
                         + (f" The smallest bins, {smallest}, made more than {MAX_ARROWS:,}, so the sizes are doubled "
                            f"{plural(doublings, 'time')}." if doublings else f" The bins are the smallest, {smallest}.")
                         + " A click on an arrow lists its bin's rows.")
            text += (" The query box holds the query that bins them; the sizes are on the line that begins with size." if box == drawn
                     else " The query box holds another query, so the query that bins them is not in it.")
        elif box != drawn:
            text += " The query box has changed since; Run sends it."
        self.say(text)

    def took_error(self, message):
        self.busy = False
        self.store_changed = False
        self.run_button.config(state=self.tk.NORMAL)
        self.arrow_source.enable(True)
        self.say(message, error=True)

    def took_store_changed(self, quiet):
        """The views were made again, the store having changed (Queries.refresh): the store
        line says what it is now, and unless quiet the Run's message says why."""
        self.store_label.config(text=describe_store(self.store))
        self.store_changed = not quiet

    # --- the table

    def show_table(self, names, rows, label, bins):
        from tkinter import font
        self.unmark()
        self.tree.delete(*self.tree.get_children())
        ids = [str(i) for i in range(len(names))]  # a column's id is its place: a query's names may repeat
        self.tree.configure(columns=ids)
        measure = font.nametofont("TkDefaultFont").measure
        actions = [sc_db.is_action(name) for name in names]
        texts = [[cell(value, action) for value, action in zip(row, actions)] for row in rows]
        for i, name in enumerate(names):
            width = max([measure(name)] + [measure(row[i]) for row in texts[:100]]) + 16
            self.tree.heading(ids[i], text=name)
            self.tree.column(ids[i], width=min(width, 320), stretch=False, anchor="e")
        for j, row in enumerate(texts):
            self.tree.insert("", "end", iid=str(j), values=row)
        self.table = (names, rows)
        self.table_bins = bins
        self.table_label.config(text=label)

    def picked(self, event):
        """A click on an arrow: its rows in the table, the row it is drawn for or the rows of
        its bin. A click near both a shaft and a head sends a pick event for each: the first
        lists the rows of the arrow nearest it, and busy turns the second away. matplotlib
        sends a pick event for a turn of the mouse wheel too, which lists nothing."""
        mouse = event.mouseevent
        if (mouse.name != "button_press_event" or self.toolbar.mode or self.busy or self.sync_command is not None or self.plot is None
                or mouse.x is None):
            return  # the wheel, zooming or panning, or a query or a Sync running
        columns, arrays, binning = self.plot
        i = self.arrows.nearest(mouse)
        if i is None:
            return
        values = [float(arrays[key][i]) for key in ("z", "x", "yaw", "spd")]
        place = ", ".join(f"{columns[j]} {values[j]:.6g}" for j in (1, 0, 2, 3))
        self.busy = True
        self.arrow_source.enable(False)  # a change would draw other arrows than the rows listed are for
        if binning is None:
            self.queries.submit(self.queries.arrow_rows, self.result_query, columns, values, place)
        else:
            self.queries.submit(self.queries.bin_rows, binning, values, place, int(arrays["n"][i]))

    def took_rows(self, names, rows, label):
        self.busy = False
        self.arrow_source.enable(True)
        self.show_table(names, rows, label, False)
        self.back_button.config(state=self.tk.NORMAL)

    def back_to_result(self):
        names, rows, label, bins = self.result_table
        self.show_table(names, rows, label, bins)
        self.back_button.config(state=self.tk.DISABLED)

    def table_menu(self, event):
        """A right click on a cell of the table: a menu that copies the cell, or the rows
        selected, with or without the column names. A row that is not selected becomes the
        only row selected first, so that the menu acts on the row clicked. Like any click on
        a cell, it ends the highlight, so Ctrl+C copies the rows selected, as the menu says."""
        row, column = self.tree.identify_row(event.y), self.tree.identify_column(event.x)
        if not row or not column:
            return  # the headings, or below the last row
        self.unmark()
        if row not in self.tree.selection():
            self.tree.selection_set(row)
        self.tree.focus(row)
        self.tree.focus_set()  # so that Ctrl+C copies the rows selected
        i = int(column[1:]) - 1  # the table shows every column of its rows, in their order
        name, value = self.table[0][i], self.table[1][int(row)][i]
        menu = self.copy_menu
        menu.delete(0, self.tk.END)
        menu.add_command(label=f"Copy {name}", command=lambda: self.copy_cell(name, value))
        menu.add_command(label="Copy the selected rows", accelerator="Ctrl+C", command=lambda: self.copy_rows(False))
        menu.add_command(label="Copy the selected rows with the column names", command=lambda: self.copy_rows(True))
        try:
            menu.tk_popup(event.x_root, event.y_root)
        finally:
            menu.grab_release()

    def copy_cell(self, name, value):
        action = sc_db.is_action(name)
        self.copy(cell(value, action, whole=True))
        self.say(f"Copied {name}: {cell(value, action)}")

    def copy_rows(self, with_names):
        """The rows selected in the table, to paste elsewhere: their values as the table shows
        them, each text whole, separated by tabs, a line for each row, so that a spreadsheet
        puts each value in a cell of its own; with_names, the column names on the first line."""
        names, rows = self.table
        chosen = sorted(int(item) for item in self.tree.selection())
        if not chosen:
            self.say("Select rows in the table first.", error=True)
            return
        actions = [sc_db.is_action(name) for name in names]
        lines = ["\t".join(names)] if with_names else []
        lines += ["\t".join(cell(value, action, whole=True) for value, action in zip(rows[j], actions)) for j in chosen]
        self.copy("\n".join(lines))
        self.say(f"Copied {plural(len(chosen), 'row')} of the table" + (", with the column names." if with_names else "."))

    def copy(self, text):
        """The text onto the clipboard. Tk on Windows writes its copy there only when a program
        asks the clipboard for it, and a copy that no program asked for is gone once the viewer
        closes (Tk 8.6.15). The viewer asks for it at once itself, which makes Tk write it, so
        that it can be pasted after the viewer has closed."""
        self.root.clipboard_clear()
        self.root.clipboard_append(text)
        if os.name == "nt":
            import ctypes
            user32 = ctypes.windll.user32
            if user32.OpenClipboard(None):
                user32.GetClipboardData(13)  # CF_UNICODETEXT
                user32.CloseClipboard()

    def copy_table(self):
        """Ctrl+C: the highlighted cell, else the rows selected."""
        if self.marked is None:
            self.copy_rows(False)
            return
        row, i = self.marked
        self.copy_cell(self.table[0][i], self.table[1][int(row)][i])

    def mark_cell(self, event):
        """A double click on a cell highlights it, in another colour than the rows selected,
        and Ctrl+C then copies it. Its first click selected the row, so "Of the selected rows"
        has it. The table's own bindings run after this one: Tk takes the second click of a
        double click with Ctrl or Shift for another Ctrl or Shift click, which can take the
        row out of the selection, and selection_changed then ends the highlight."""
        row, column = self.tree.identify_row(event.y), self.tree.identify_column(event.x)
        if not row or self.tree.identify_region(event.x, event.y) != "cell":
            return
        i = int(column[1:]) - 1
        self.marked = (row, i)
        self.mark.config(text=self.tree.set(row, str(i)))
        self.place_mark()

    def place_mark(self):
        """The highlight over its cell, wherever the table is scrolled to; hidden while the
        cell is out of view."""
        if self.marked is None:
            return
        row, i = self.marked
        box = self.tree.bbox(row, str(i))
        if box:
            x, y, width, height = box
            self.mark.place(x=x, y=y, width=width, height=height)
        else:
            self.mark.place_forget()

    def unmark(self):
        self.marked = None
        self.mark.place_forget()

    def cell_pressed(self, event):
        """A click on a cell ends the highlight: the click selects rows, which Ctrl+C then
        copies. A double click makes its highlight after this, on its second click."""
        if self.tree.identify_region(event.x, event.y) == "cell":
            self.unmark()

    def selection_changed(self, event):
        """The highlight ends when its row is no longer selected, as after a key that moves the
        selection."""
        if self.marked is not None and self.marked[0] not in self.tree.selection():
            self.unmark()

    def forward(self, event, sequence):
        """A click or a turn of the wheel on the highlight, for the table under it."""
        options = {"x": event.x + self.mark.winfo_x(), "y": event.y + self.mark.winfo_y(), "rootx": event.x_root,
                   "rooty": event.y_root, "state": event.state, "time": event.time}
        if sequence == "<MouseWheel>":
            options["delta"] = event.delta
        self.tree.event_generate(sequence, **options)

    # --- movies

    def export_selected(self):
        names, rows = self.table
        columns, missing = find_columns(names, MOVIE_COLUMNS)
        if missing:
            self.say("The table lists bins, which have no movies: click an arrow to list its bin's rows, and select among those."
                     if self.table_bins else f"Movies need the columns run and ordinal; the rows have no {', '.join(missing)}.",
                     error=True)
            return
        chosen = [rows[int(item)] for item in self.tree.selection()]
        if not chosen:
            self.say("Select rows in the table first.", error=True)
            return
        indices = [names.index(c) for c in columns]
        self.start_export([(row[indices[0]], row[indices[1]]) for row in chosen])

    def export_result(self):
        if self.result_query is None:
            self.say("Run a query first.", error=True)
            return
        columns, missing = find_columns(self.source_names, MOVIE_COLUMNS)
        if missing:
            whose = "the query binned" if self.result_source != self.result_query else "the result"
            self.say(f"Movies need the columns run and ordinal; {whose} has no {', '.join(missing)}.", error=True)
            return
        try:
            limit = int(self.movie_limit.get())
        except ValueError:
            limit = 0
        if limit <= 0:
            self.say("The number of movies is a whole number above 0.", error=True)
            return
        self.queries.submit(self.queries.movie_rows, self.result_source, columns, limit)

    def took_movie_rows(self, rows):
        self.start_export(rows)

    def start_export(self, pairs):
        from tkinter import filedialog
        if self.exporting:
            self.say("Movies are being made already; Stop ends them.", error=True)
            return
        if self.sync_command is not None:
            self.say("The mirror is being brought up to date: the movies can be made once that has ended.", error=True)
            return
        exe = self.exe or sc_db.default_exe()
        if not sc_db.FROZEN and not exe.exists():  # the release writes its movies without the game (sc_db.py, m64_without_game)
            self.say(f"No bitfs-turn at {exe}. A movie is played in the game and checked, so it needs bitfs-turn and the "
                     "game's DLL: build it (scripts/build.ps1 -Config Release), or name one with --exe.", error=True)
            return
        folder = filedialog.askdirectory(parent=self.root, title=f"The folder for {len(pairs):,} movies",
                                         initialdir=self.folder or str(ROOT), mustexist=False)
        if not folder:
            return
        self.folder = folder
        Path(folder).mkdir(parents=True, exist_ok=True)
        self.exporting = True
        self.stopping = False
        self.stop_button.config(state=self.tk.NORMAL)
        threading.Thread(target=self.export, args=(pairs, Path(folder)), daemon=True).start()

    def export(self, pairs, folder):
        """Each movie by `sc_db.py m64`, which in a clone plays it in the game and checks it,
        and in the release writes it without the game; the first that fails stops the rest,
        and its message is shown. --exe goes to m64 only when the
        reader named one: without it m64 takes the local build for a run that stores its
        inputs, and the run's official build for a rerun of one that does not, which any
        other file would be refused for."""
        command = (["--store", self.store.location] + (["--exe", str(self.exe)] if self.exe else [])
                   + (["--config", str(self.config)] if self.config else []))
        flags = {"creationflags": subprocess.CREATE_NO_WINDOW} if os.name == "nt" else {}
        # This thread's own connection, for the rows of the movies' runs, from a store of its
        # own: the window's keeps the manifest its views were made from (Queries.refresh).
        connection = sc_db.open_store(self.store.location).connect()
        runs = {}
        for i, (run, ordinal) in enumerate(pairs):
            if self.stopping:
                self.results.put(("export stopped", i, len(pairs), str(folder)))
                return
            out = folder / f"{run}_{ordinal}.m64"
            if run not in runs:
                found = connection.execute("SELECT * FROM runs WHERE run = ?", [run])
                values = found.fetchone()
                runs[run] = dict(zip([d[0] for d in found.description], values)) if values else None
            rerun = runs[run] and sc_db.rerun_pending(runs[run]) and not sc_db.FROZEN  # the release makes no rerun, and refuses the row
            self.results.put(("export progress", i, len(pairs), out.name, runs[run]["seconds"] if rerun else None))
            done = subprocess.run(sc_db_command(["m64", str(run), str(ordinal), "-o", str(out)] + command),
                                  capture_output=True, text=True, encoding="utf-8", errors="replace", **flags)
            if done.returncode != 0:
                self.results.put(("export failed", i, len(pairs), out.name, (done.stderr.strip() or done.stdout.strip())))
                return
        self.results.put(("export done", len(pairs), str(folder)))

    def stop_export(self):
        self.stopping = True

    def took_export_progress(self, i, total, name, rerun_seconds=None):
        rerun = "" if rerun_seconds is None else (
            f". Its run stores no inputs, so the run is made again first, which took {rerun_seconds:,.0f} s when it was made; "
            "its other movies then take seconds")
        self.say(f"Making movie {i + 1:,} of {total:,}: {name}{rerun}")

    def took_export_done(self, total, folder):
        self.exporting = False
        self.stop_button.config(state=self.tk.DISABLED)
        made = f"{total:,} movie{'s' if total != 1 else ''} in {folder}"
        self.say(f"{made}. This release of the viewer has no game, so no game has checked them." if sc_db.FROZEN
                 else f"{made}, each played in the game and checked.")

    def took_export_stopped(self, made, total, folder):
        self.exporting = False
        self.stop_button.config(state=self.tk.DISABLED)
        self.say(f"Stopped: {made:,} of {total:,} movies in {folder}.")

    def took_export_failed(self, made, total, name, message):
        self.exporting = False
        self.stop_button.config(state=self.tk.DISABLED)
        self.say(f"{name} was not made, so the movies stopped at {made:,} of {total:,}:\n{message}", error=True)

    # --- the store

    def change_store(self, location=None):
        """Change...: the store window, and on the store it opens a new window of the viewer in
        this one's place. With a location, the mirror New mirror... made, the store window
        opens it at once and stays only when it cannot be opened. When the store window's
        Update has fetched a newer release, the viewer ends instead, and main puts the new
        release in place. Not while a query runs, movies are made, or a mirror is made or
        brought up to date, which would be left running unseen."""
        if self.exporting:
            self.say("Movies are being made: Stop ends them, and then the store can be changed.", error=True)
            return
        if self.busy:
            self.say("A query is running: the store can be changed once it has finished.", error=True)
            return
        if self.sync_command is not None:
            self.say("The mirror is being brought up to date: the store can be changed once that has ended, or Stop it.", error=True)
            return
        if self.mirror_dialog is not None and self.mirror_dialog.command is not None:
            self.say("A mirror is being made: the store can be changed once that has ended, or Stop it in its window.", error=True)
            self.mirror_dialog.window.lift()
            return
        chosen = StoreDialog(self.root, location or self.store.location, open_now=location is not None, keep=True,
                             current=self.store.location)
        if chosen.update is not None:  # the release's Update: the viewer ends, and main puts the new release in place
            self.update = chosen.update
        elif chosen.opened is not None:
            self.next_store = (chosen.opened, chosen.note)
        else:
            return
        self.queries.stop()
        for job in self.root.tk.splitlist(self.root.tk.call("after", "info")):  # the timers, which would fire in the next window
            self.root.after_cancel(job)
        self.root.destroy()

    # --- the mirrors

    def new_mirror(self):
        """New mirror...: the window that makes a mirror (MirrorDialog), one at a time. Of the
        store open, or for a mirror of the store it copies, the other offered beside it; by the
        panel's filter. Open it, in that window, opens the mirror made in this one's place."""
        if self.mirror_dialog is not None and not self.mirror_dialog.closed:
            self.mirror_dialog.window.lift()
            return
        copied = self.store.opened.get("mirrorOf")
        sources = sc_db.listed_once([copied or self.store.location, self.store.location])
        self.mirror_dialog = MirrorDialog(self.root, sources, "\nAND ".join(self.data.conditions()), self.change_store)

    def sync(self):
        """Sync, on the store line of a mirror (the maintainer, 2026-12-09): brings the mirror
        up to date with its store by its own filter, with `sc_db.py mirror <folder>` in a
        process of its own (ScDbCommand). The button reads Stop meanwhile, and ends it. Each
        line it prints goes on the status line as it comes. Queries and movies wait for it,
        since it may delete files the views read: the files of the runs table that a merge of
        the store replaced. The views are made again after it."""
        if self.sync_command is not None:
            self.sync_command.stop()
            return
        if self.exporting:
            self.say("Movies are being made: Stop ends them, and then the mirror can be brought up to date.", error=True)
            return
        if self.busy:
            self.say("A query is running: the mirror can be brought up to date once it has finished.", error=True)
            return
        self.sync_command = ScDbCommand(["mirror", self.store.location])
        self.sync_lines = []
        self.sync_button.config(text="Stop")
        self.run_button.config(state=self.tk.DISABLED)
        self.arrow_source.enable(False)
        self.say(f"Bringing the mirror up to date with {self.store.opened.get('mirrorOf')}...")
        self.root.after(100, self.poll_sync)

    def poll_sync(self):
        """What the Sync has printed since, on the status line; and its end."""
        lines, code = self.sync_command.take()
        self.sync_lines += lines
        if lines:
            self.say(f"Bringing the mirror up to date: {lines[-1]}")
        if code is None:
            self.root.after(100, self.poll_sync)
            return
        stopped = self.sync_command.stopped
        self.sync_command = None
        self.sync_button.config(text="Sync")
        self.run_button.config(state=self.tk.NORMAL)
        self.arrow_source.enable(True)
        last = self.sync_lines[-1] if self.sync_lines else ""
        if stopped:
            self.say("Sync stopped. The mirror holds what it held before it; Sync brings it up to date.", error=True)
        elif code == 0:
            self.say(f"{last[:1].upper()}{last[1:]}. Run reads the mirror as it is now.")
        else:
            self.say(f"The sync ended with an error, and the mirror holds what it held before it:\n{ScDbCommand.why(self.sync_lines)}",
                     error=True)
        self.queries.submit(self.queries.refresh, True)

    # --- the rest

    def callback_failed(self, kind, error, trace):
        """An error of the window's own code, a bug: on the status line, which a start with no
        console shows, and on the console when there is one."""
        import traceback
        print(sc_db.redact("".join(traceback.format_exception(kind, error, trace))), file=sys.stderr)
        self.say(sc_db.redact(f"An error in the viewer: {kind.__name__}: {error}"), error=True)

    def say(self, text, error=False):
        self.status.config(text=text, fg="firebrick" if error else "black")

    def wheel(self, event):
        if self.panel.contains(event.x_root, event.y_root):
            self.panel.scroll(event)


def view_columns(store, connection):
    """The view's columns a filter can name, in its order, (name, DuckDB type, categorical),
    and schema.json's names of the numbered kinds. A numbered kind's names are shown beside
    its numbers, so the view's <column>Name columns are left out, and so are lists and bytes.
    A column is categorical when the store's schema.json or sc_db.py's says so: a column
    added to sc_db.py since the store's last publish is in the view, empty, but not yet in
    the store's schema.json. The push columns (PUSH_COLUMNS) follow pushLongest, with the
    pushes' other columns, and are ranges, each of the type of its column in the table of
    pushes."""
    schema = store.opened_schema  # the one the views were made from (sc_db's make_views)
    categorical = ({c["name"] for c in schema["tables"].get("squish_cancels", []) if c.get("categorical")}
                   | {name for name, _, _, _, flag in sc_db.TABLES["squish_cancels"] if flag} | set(sc_db.FOLDER_COLUMNS))
    named = {f"{column}Name" for column in sc_db.NAMED_COLUMNS}
    columns = []
    for name, kind, *_ in connection.execute("DESCRIBE squish_cancels").fetchall():
        if name in named or kind == "BLOB" or kind.endswith("[]"):
            continue
        columns.append((name, kind, name in categorical))
    kinds = {name: kind for name, kind, *_ in connection.execute("DESCRIBE bully_pushes").fetchall()}
    after = next((i + 1 for i, (name, _, _) in enumerate(columns) if name == "pushLongest"), len(columns))
    columns[after:after] = [(name, kinds[column], False) for name, column in PUSH_COLUMNS.items()]
    return columns, schema.get("names", {})


# ------------------------------------------------------------------------- the store window

STORE_HELP = ("The store the viewer reads: a folder, a mirror made by New mirror... or sc_db.py mirror or a store of "
              "your own, or the store on R2, which needs your key: Key... saves it. The store opened here is the one in "
              "this box at the viewer's next start.")


class LatestRelease:
    """The release's look for a newer release (viewer_update.latest), made once a start, on a
    thread of its own, so that the store window answers meanwhile; every store window of the
    start reads its answer. take() is None until it has come, then ("found", the latest
    release's version file or None) or ("failed", why)."""

    def __init__(self):
        self.thread = None
        self.answer = None

    def start(self):
        if self.thread is None:
            self.thread = threading.Thread(target=self._look, daemon=True)
            self.thread.start()

    def _look(self):
        try:
            self.answer = ("found", viewer_update.latest())
        except viewer_update.UpdateError as error:
            self.answer = ("failed", str(error))

    def take(self):
        return self.answer


LATEST_RELEASE = LatestRelease()


class StoreDialog:
    """The store window (the maintainer, 2026-12-05): the stores this machine knows in a list
    whose box takes a location typed in too, what the store in the box is under it, Folder...
    to pick a folder, Open, Delete mirror (the maintainer, 2026-12-09), Move to the new
    layout for a mirror in an older layout of the store (ROADMAP 4.52), and Key... for a
    store on R2, which saves the key for its bucket in the key file (KeyDialog; the
    maintainer, 2026-12-12). Open opens the
    store on a thread of its own, so that the window answers meanwhile, and says why when the
    store cannot be opened. The store Open opened is kept in this machine's settings, for the
    next start. With no master the window is the viewer's first, and it waits for the reader
    like the others, with the store it is given in its box (the maintainer, 2026-12-05: a
    first window that opened its store at once closed before he could choose). open_now opens
    that store at once, for --store and for a mirror just made, and the window then stays
    only when that fails; keep keeps that store for the next start too, as for the mirror.
    current is the store the viewer has open, which Delete mirror refuses. opened is what
    open_viewed gave, or None when the window was closed.

    In the release, a line at the bottom says which release this is and, for a release the
    release workflow made, whether a newer one is out; then Update downloads it, and the
    window closes with update the new release's folder, which the viewer puts in place as it
    ends (viewer_update; ROADMAP 4.52). updated_from is the release this one was updated from,
    which the line names at the first start after the update."""

    def __init__(self, master, location, open_now=False, keep=False, current=None, updated_from=None):
        import tkinter as tk
        from tkinter import ttk
        self.tk = tk
        self.opened = None
        self.update = None  # the new release's folder, once Update has fetched it
        self.note = None  # what the viewer says first: that the choice could not be kept
        self.closed = False
        self.opening = False
        self.updating = False
        self.command = None  # the ScDbCommand that moves a mirror to the new layout, while it runs
        self.modal = master is not None  # the viewer takes no clicks or keys while it is open, nor while the key window is
        self.current = current
        self.found = queue.Queue()
        self.window = tk.Tk() if master is None else tk.Toplevel(master)
        self.window.title("TASFW solutions database: the store")
        self.window.protocol("WM_DELETE_WINDOW", self.close)
        frame = tk.Frame(self.window, padx=12, pady=10)
        frame.pack(fill=tk.BOTH, expand=True)
        tk.Label(frame, text=STORE_HELP, justify=tk.LEFT, anchor="w", wraplength=640).pack(fill=tk.X)
        line = tk.Frame(frame)
        line.pack(fill=tk.X, pady=(10, 0))
        self.location = tk.StringVar(value=location)
        self.box = ttk.Combobox(line, textvariable=self.location, values=known_stores(location), width=80)
        self.box.pack(side=tk.LEFT, fill=tk.X, expand=True)
        tk.Button(line, text="Folder\u2026", command=self.browse).pack(side=tk.LEFT, padx=(6, 0))
        self.key_button = tk.Button(line, text="Key\u2026", command=self.change_key, state=tk.DISABLED)
        self.key_button.pack(side=tk.LEFT, padx=(6, 0))
        self.about = tk.Label(frame, text="", justify=tk.LEFT, anchor="w", wraplength=640, fg="gray25")
        self.about.pack(fill=tk.X, pady=(6, 0))
        self.message = tk.Label(frame, text="", justify=tk.LEFT, anchor="w", wraplength=640)
        self.message.pack(fill=tk.X, pady=(10, 0))
        buttons = tk.Frame(frame)
        buttons.pack(fill=tk.X, pady=(10, 0))
        self.delete_button = tk.Button(buttons, text="Delete mirror", command=self.delete, state=tk.DISABLED)
        self.delete_button.pack(side=tk.LEFT)
        self.migrate_button = tk.Button(buttons, text="Move to the new layout", command=self.migrate, state=tk.DISABLED)
        self.migrate_button.pack(side=tk.LEFT, padx=(6, 0))
        tk.Button(buttons, text="Cancel", width=10, command=self.close).pack(side=tk.RIGHT)
        self.open_button = tk.Button(buttons, text="Open", width=10, command=self.open)
        self.open_button.pack(side=tk.RIGHT, padx=(0, 6))
        self.this = viewer_update.this_version(ROOT) if sc_db.FROZEN else None
        self.newer = None  # the latest release's version file and its pack for this system, when it is not this release
        self.updated_from = updated_from
        if sc_db.FROZEN:
            release = tk.Frame(frame)
            release.pack(fill=tk.X, pady=(12, 0))
            self.update_button = tk.Button(release, text="Update", width=10, command=self.start_update)
            self.release_line = tk.Label(release, text="", justify=tk.LEFT, anchor="w", wraplength=540, fg="gray25")
            self.release_line.pack(side=tk.LEFT, fill=tk.X, expand=True)
            if viewer_update.looks_for_updates(self.this):
                LATEST_RELEASE.start()
                self.window.after(50, self.poll_release)
            self.show_release()
        self.window.bind("<Return>", lambda event: self.open())
        self.window.bind("<Escape>", lambda event: self.close())
        self.location.trace_add("write", lambda *changed: self.describe())
        self.describe()
        self.place(master)
        if open_now:
            self.start(location, chosen=keep)
        if master is None:
            self.box.focus_set()
            self.window.mainloop()
            return
        self.window.transient(master)
        try:
            self.window.wait_visibility()  # X11 refuses a grab of a window not yet shown
            self.window.grab_set()
        except tk.TclError:
            pass
        self.box.focus_set()
        master.wait_window(self.window)

    def place(self, master):
        """In the middle of the viewer's window, or of the screen for the first window."""
        self.window.update_idletasks()
        width, height = self.window.winfo_reqwidth(), self.window.winfo_reqheight()
        if master is None:
            x = (self.window.winfo_screenwidth() - width) // 2
            y = (self.window.winfo_screenheight() - height) // 3
        else:
            x = master.winfo_rootx() + (master.winfo_width() - width) // 2
            y = master.winfo_rooty() + (master.winfo_height() - height) // 3
        self.window.geometry(f"+{max(x, 0)}+{max(y, 0)}")

    def browse(self):
        from tkinter import filedialog
        current = self.location.get().strip()
        start = current if current and "://" not in current and Path(current).is_dir() else str(ROOT)
        folder = filedialog.askdirectory(parent=self.window, title="The store's folder", initialdir=start, mustexist=True)
        if folder:
            self.location.set(str(Path(folder)))

    def open(self):
        location = self.location.get().strip()
        if not location:
            self.show("Name a store: a folder, or r2://<bucket>[/<folder>].", error=True)
            return
        self.start(location, chosen=True)

    def start(self, location, chosen):
        if self.opening or self.updating or self.command is not None:
            return
        self.opening = True
        self.open_button.config(state=self.tk.DISABLED)
        self.show(f"Opening {location}...")
        threading.Thread(target=lambda: self.found.put(open_viewed(location)), daemon=True).start()
        self.window.after(50, self.poll, chosen)

    def poll(self, chosen):
        """What the thread found: the store opened, or why it was not."""
        if self.closed:
            return
        try:
            found = self.found.get_nowait()
        except queue.Empty:
            self.window.after(50, self.poll, chosen)
            return
        self.opening = False
        self.open_button.config(state=self.tk.NORMAL)
        if isinstance(found, str):
            self.show(found, error=True)
            return
        if chosen:
            try:
                sc_db.change_settings(lambda settings: dict(settings, viewerStore=found[0].location))
            except (OSError, SystemExit) as error:
                self.note = f"The store is open, but it is not kept for the next start: {error}"
        self.opened = found
        self.close()

    def describe(self):
        """What the store in the box is, under it. For a folder it is read from the folder's
        manifest: a mirror, of what and by which filter, or a store of its own. For a store on
        R2 it is whether the key file has a key for the bucket (key_state); nothing is read
        from R2. Delete mirror is offered for a mirror, Move to the new layout for a mirror in
        an older layout than the viewer reads, Key... for a store on R2."""
        location = self.location.get().strip()
        bucket = r2_bucket(location)
        manifest = folder_manifest(location)
        about = describe_mirror(manifest) if manifest is not None else None
        if bucket:
            text = key_state(bucket)
        elif manifest is None:
            text = ""
        else:
            text = f"{about[:1].upper()}{about[1:]}." if about else "A store of its own, in a folder."
        self.about.config(text=text)
        self.delete_button.config(state=self.tk.NORMAL if about else self.tk.DISABLED)
        self.migrate_button.config(state=self.tk.NORMAL if older_mirror(manifest) else self.tk.DISABLED)
        self.key_button.config(state=self.tk.NORMAL if bucket else self.tk.DISABLED)

    def change_key(self):
        """Key...: the key window for the bucket of the store on R2 in the box. Once a key is
        saved, the line under the box says so, and the message where it was saved."""
        location = self.location.get().strip()
        bucket = r2_bucket(location)
        if not bucket:
            return
        saved = KeyDialog(self.window, location, bucket).saved
        if self.modal:
            try:
                self.window.grab_set()  # the key window had the clicks and keys, and Tk gives them back to no window by itself
            except self.tk.TclError:
                pass
        if saved is None:
            return
        self.describe()
        if r2_bucket(self.current or "") == bucket:
            self.show(f"The key for the bucket {bucket} is saved in {saved}. The store the viewer has open keeps the key it "
                      "was opened with until it is opened again: Open does that.")
        else:
            self.show(f"The key for the bucket {bucket} is saved in {saved}. Open opens the store with it.")

    def delete(self):
        """Delete mirror: deletes the mirror in the box after asking, with how many files and
        bytes it has, by sc_db's remove_mirror, which leaves the store it copies alone and
        takes it off this machine's list. Not the store the viewer has open, whose files it
        reads."""
        from tkinter import messagebox
        location = self.location.get().strip()
        manifest = folder_manifest(location)
        if not manifest or not manifest.get("mirrorOf"):
            self.show("The box names no mirror.", error=True)
            return
        target = sc_db.FolderStore(location)
        if self.current and same_folder(target.location, self.current):
            self.show("The viewer has this mirror open. Open another store first, and then it can be deleted.", error=True)
            return
        files = sc_db.mirror_files(target)
        size = sum(path.stat().st_size for path in files)
        if not messagebox.askyesno("Delete the mirror?", f"Delete the mirror at {target.location}, of {manifest['mirrorOf']}: "
                                   f"{len(files):,} files, {size:,} bytes? The store it copies is not touched.", parent=self.window):
            return
        try:
            count, size, stays = sc_db.remove_mirror(target)
        except SystemExit as stop:
            self.show(sc_db.redact(str(stop.code)), error=True)
            return
        self.box.config(values=known_stores(self.current or ""))
        self.location.set(self.current or "")
        self.show(f"Deleted the mirror at {target.location}: {count:,} files, {size:,} bytes"
                  + ("; the folder stays, since it holds files that are not the mirror's." if stays else "."))

    def migrate(self):
        """Move to the new layout: moves the mirror in the box to the layout of the store this
        viewer reads, after asking, by `sc_db.py migrate`, in a process of its own (ScDbCommand),
        its output on the message line as it comes. A new release that reads a newer layout
        offers it for the mirrors an older release made. A migration that is stopped leaves the
        mirror in one layout, the old or the new: migrate writes the manifest that names the
        layout after the new files (sc_db.py, migrate)."""
        from tkinter import messagebox
        location = self.location.get().strip()
        if self.command is not None or self.updating:
            return
        if not older_mirror(folder_manifest(location)):
            self.show("The box names no mirror in an older layout.", error=True)
            return
        if self.current and same_folder(location, self.current):
            self.show("The viewer has this mirror open. Open another store first.", error=True)
            return
        if not messagebox.askyesno("Move the mirror?", f"Move the mirror at {location} to the layout this viewer reads? Each file of "
                                   "its squish cancels is written again in that layout, and its old files are deleted.",
                                   parent=self.window):
            return
        self.command_lines = []
        self.command = ScDbCommand(["migrate", "--store", location, "--yes"])
        for button in (self.open_button, self.migrate_button, self.delete_button):
            button.config(state=self.tk.DISABLED)
        self.show(f"Moving the mirror at {location}...")
        self.window.after(100, self.poll_migrate, location)

    def poll_migrate(self, location):
        if self.closed:
            return
        lines, code = self.command.take()
        self.command_lines += lines
        if lines:
            self.show(lines[-1])
        if code is None:
            self.window.after(100, self.poll_migrate, location)
            return
        self.command = None
        self.open_button.config(state=self.tk.NORMAL)
        self.describe()
        if code == 0:
            self.show(f"The mirror at {location} is in the layout this viewer reads: Open opens it.")
        else:
            self.show(ScDbCommand.why(self.command_lines) or f"The mirror at {location} was not moved.", error=True)

    def show_release(self):
        """The line at the bottom of the release's store window: which release this is, and what
        the look for a newer one found, with Update beside it when a newer one is out."""
        text = viewer_update.describe(self.this)
        if self.updated_from:
            text = f"Updated from {self.updated_from[:7]}. {text}"
        answer = LATEST_RELEASE.take()
        self.newer = None
        if not viewer_update.looks_for_updates(self.this):
            text += ", so it does not look for a newer release."
        elif answer is None:
            text += ". Looking for a newer release..."
        elif answer[0] == "failed":
            text += f". It could not look for a newer release: {answer[1]}."
        else:
            pack = viewer_update.newer_pack(self.this, answer[1])
            if pack is None:
                text += ", the latest." if answer[1] is not None else "."
            else:
                self.newer = (answer[1], pack)
                text += (f". A newer release is out: {str(answer[1].get('commit'))[:7]}, of {str(answer[1].get('made'))[:10]}. "
                         "Update puts it in this one's place, and keeps the data folder.")
        self.release_line.config(text=text)
        if self.newer is not None and not self.update_button.winfo_manager():
            self.update_button.pack(side=self.tk.RIGHT, padx=(6, 0), before=self.release_line)

    def poll_release(self):
        if self.closed:
            return
        if LATEST_RELEASE.take() is None:
            self.window.after(100, self.poll_release)
            return
        self.show_release()

    def start_update(self):
        """Update: downloads the newer release into the data folder, after asking, on a thread of
        its own, with how far it has come on the message line (viewer_update.fetch). Then the
        window closes, and the viewer puts the new release in place as it ends (main). Cancel, or
        closing the window, stops the download."""
        from tkinter import messagebox
        if self.newer is None or self.updating or self.opening or self.command is not None:
            return
        found, pack = self.newer
        if not messagebox.askyesno("Update the viewer?", f"Download the release {str(found.get('commit'))[:7]}, "
                                   f"{pack.get('bytes', 0) / 1e6:.0f} MB, and put it in the place of this one, in {ROOT}? The viewer "
                                   "closes while that is done, and then starts again. The data folder stays as it is: the "
                                   "settings, the key and the mirrors.", parent=self.window):
            return
        self.updating = True
        for button in (self.open_button, self.update_button, self.migrate_button, self.delete_button):
            button.config(state=self.tk.DISABLED)
        self.show("Downloading the new release...")
        progress = queue.Queue()

        def work():
            try:
                staged = viewer_update.fetch(ROOT, found, lambda done, total: progress.put((done, total)), lambda: self.closed)
                progress.put(("done", staged))
            except viewer_update.UpdateError as error:
                progress.put(("failed", str(error)))

        threading.Thread(target=work, daemon=True).start()
        self.window.after(100, self.poll_update, progress)

    def poll_update(self, progress):
        if self.closed:
            return
        while not progress.empty():
            first, second = progress.get()
            if first == "done":
                self.update = second
                self.close()
                return
            if first == "failed":
                self.updating = False
                self.open_button.config(state=self.tk.NORMAL)
                self.update_button.config(state=self.tk.NORMAL)
                self.describe()
                self.show(f"The update stopped: {second}. This release is as it was.", error=True)
                return
            if first is None:
                self.show("Unpacking the new release...")
            elif second:
                self.show(f"Downloading the new release: {first / 1e6:.0f} of {second / 1e6:.0f} MB")
        self.window.after(100, self.poll_update, progress)

    def show(self, text, error=False):
        self.message.config(text=text, fg="firebrick" if error else "black")

    def close(self):
        self.closed = True
        if self.command is not None:
            self.command.stop()  # a mirror whose migration is stopped is left in one layout, the old or the new
            self.command = None
        self.window.destroy()


def older_mirror(manifest):
    """Whether a folder's manifest is a mirror in an older layout than this viewer reads, which
    migrate moves: not one made before 2026-12-09, which a filter cannot bring up to date and
    which has to be made again."""
    return (manifest is not None and bool(manifest.get("mirrorOf")) and "mirrorRuns" in manifest
            and manifest.get("store", 1) < sc_db.LAYOUT)


# ------------------------------------------------------------------------------ the key window

KEY_HELP = ("The key for the bucket {bucket} on R2. {readers} it from your key file, {path}. Type in its three values, "
            "which whoever made the key has: Cloudflare's dashboard shows the Account ID on its R2 page, and the Access Key ID "
            "and the Secret Access Key on the page that shows them once, when the key is made. Save first reads the bucket "
            "with the key, and saves the key only if R2 takes it. The file's keys for other buckets stay as they are. A key "
            "saved before is never shown here.")


class KeyDialog:
    """Key... in the store window (the maintainer, 2026-12-12): the key for a bucket on R2,
    typed in, checked with R2 and saved in the key file. The three boxes start empty, and the
    secret's shows dots: a key saved before is never shown. Save checks the key on a thread
    of its own (R2Store.check), so that the window answers meanwhile, and saves it
    (sc_db.save_r2_key) only when R2 takes it; else it says why, and nothing is saved. saved
    is the key file's path once the key is saved, else None."""

    FIELDS = (("Account ID", ""), ("Access Key ID", ""), ("Secret Access Key", "•"))  # each box's name and what it shows for a letter

    def __init__(self, master, location, bucket):
        import tkinter as tk
        self.tk = tk
        self.location, self.bucket = location, bucket
        self.saved = None
        self.closed = False
        self.checking = False
        self.found = queue.Queue()
        self.window = tk.Toplevel(master)
        self.window.title("TASFW solutions database: the key for R2")
        self.window.protocol("WM_DELETE_WINDOW", self.close)
        frame = tk.Frame(self.window, padx=12, pady=10)
        frame.pack(fill=tk.BOTH, expand=True)
        readers = "The viewer reads" if sc_db.FROZEN else "The viewer and sc_db.py read"  # the release's key file is its own
        tk.Label(frame, text=KEY_HELP.format(bucket=bucket, path=sc_db.key_file_path(), readers=readers), justify=tk.LEFT, anchor="w",
                 wraplength=600).pack(fill=tk.X)
        grid = tk.Frame(frame)
        grid.pack(fill=tk.X, pady=(10, 0))
        grid.columnconfigure(1, weight=1)
        self.values = []
        for row, (name, shows) in enumerate(self.FIELDS):
            tk.Label(grid, text=name).grid(row=row, column=0, sticky="w", padx=(0, 8), pady=(6 if row else 0, 0))
            value = tk.StringVar()
            entry = tk.Entry(grid, textvariable=value, show=shows, width=70)
            entry.grid(row=row, column=1, sticky="ew", pady=(6 if row else 0, 0))
            if not row:
                entry.focus_set()
            self.values.append(value)
        self.message = tk.Label(frame, text="", justify=tk.LEFT, anchor="w", wraplength=600)
        self.message.pack(fill=tk.X, pady=(10, 0))
        buttons = tk.Frame(frame)
        buttons.pack(fill=tk.X, pady=(10, 0))
        tk.Button(buttons, text="Cancel", width=10, command=self.close).pack(side=tk.RIGHT)
        self.save_button = tk.Button(buttons, text="Save", width=10, command=self.save)
        self.save_button.pack(side=tk.RIGHT, padx=(0, 6))
        self.window.bind("<Return>", lambda event: self.save())
        self.window.bind("<Escape>", lambda event: self.close())
        self.window.transient(master)
        self.window.update_idletasks()
        x = master.winfo_rootx() + (master.winfo_width() - self.window.winfo_reqwidth()) // 2
        y = master.winfo_rooty() + (master.winfo_height() - self.window.winfo_reqheight()) // 3
        self.window.geometry(f"+{max(x, 0)}+{max(y, 0)}")
        try:
            self.window.wait_visibility()  # X11 refuses a grab of a window not yet shown
            self.window.grab_set()
        except tk.TclError:
            pass
        master.wait_window(self.window)

    def save(self):
        if self.checking:
            return
        key = tuple(value.get().strip() for value in self.values)
        if not all(key):
            self.show("Fill in all three: the Account ID, the Access Key ID and the Secret Access Key.", error=True)
            return
        self.checking = True
        self.save_button.config(state=self.tk.DISABLED)
        self.show(f"Asking R2 whether it takes the key: a read of the bucket {self.bucket}...")
        threading.Thread(target=lambda: self.found.put(self.check(key)), daemon=True).start()
        self.window.after(50, self.poll, key)

    def check(self, key):
        """On the thread: None when R2 takes the key, else why not. An error the check does
        not foresee is said too, so that the window never waits for an answer that will not
        come."""
        try:
            return sc_db.R2Store(self.location, key=key).check()
        except Exception as error:
            return sc_db.redact(f"{type(error).__name__}: {error}", zip(key, (name for name, _ in self.FIELDS)))

    def poll(self, key):
        """The check's answer: the key saved and the window closed, or why not."""
        if self.closed:
            return
        try:
            why = self.found.get_nowait()
        except queue.Empty:
            self.window.after(50, self.poll, key)
            return
        self.checking = False
        self.save_button.config(state=self.tk.NORMAL)
        if why is not None:
            self.show(f"Not saved. {why}", error=True)
            return
        try:
            self.saved = sc_db.save_r2_key(self.bucket, key)
        except (OSError, SystemExit) as error:
            self.show(f"R2 takes the key, but it was not saved: {error.code if isinstance(error, SystemExit) else error}", error=True)
            return
        self.close()

    def show(self, text, error=False):
        self.message.config(text=text, fg="firebrick" if error else "black")

    def close(self):
        self.closed = True
        self.window.destroy()


# ------------------------------------------------------------------------ the new mirror window

MIRROR_HELP = ("A mirror is a folder that holds the squish cancels of a store that pass a filter, with what their movies "
               "need. The viewer reads it like any store, with no key and no network. Making it reads the store's rows "
               "once, and the folder keeps only those the filter passes. It is brought up to date only when you ask: Sync, "
               "on the store line while the mirror is open, adds what the store has gained since, by the mirror's own "
               "filter.")


class MirrorDialog:
    """New mirror... (the maintainer, 2026-12-09): makes a mirror of a store by a filter, with
    `sc_db.py mirror` in a process of its own (ScDbCommand), whose output it shows as it
    comes. The store starts as the first of sources; the filter as the panel's, a condition
    on squish_cancels that may ask the runs table about a row's run (sc_db.check_filter):
    the query box joins the runs for a filter on the Run config, and here the same filter
    is run IN (SELECT run FROM runs WHERE ...). The filter can be edited, and it is given to
    sc_db even when empty, so
    that a folder that holds a mirror by another filter is refused; the folder as a new one
    under analysis/mirrors/. The window does not hold the viewer up: its queries go on while
    the mirror is made. Stop ends the process. The folder then holds a mirror with what it
    held before that sync, nothing for a new one, and Make with the same store, filter and
    folder brings it up to date. Open it hands the mirror made to on_open, which opens it in
    the viewer."""

    def __init__(self, master, sources, where, on_open):
        import tkinter as tk
        from tkinter import ttk
        self.tk = tk
        self.on_open = on_open
        self.command = None  # the ScDbCommand running
        self.folder_asked = None  # the folder it makes the mirror in
        self.made = None  # the mirror's folder, once it is made
        self.closed = False
        self.window = tk.Toplevel(master)
        self.window.title("TASFW solutions database: a new mirror")
        self.window.protocol("WM_DELETE_WINDOW", self.close)
        frame = tk.Frame(self.window, padx=12, pady=10)
        frame.pack(fill=tk.BOTH, expand=True)
        tk.Label(frame, text=MIRROR_HELP, justify=tk.LEFT, anchor="w", wraplength=760).pack(fill=tk.X)
        grid = tk.Frame(frame)
        grid.pack(fill=tk.X, pady=(10, 0))
        grid.columnconfigure(1, weight=1)
        tk.Label(grid, text="Of the store").grid(row=0, column=0, sticky="w", padx=(0, 8))
        self.source = tk.StringVar(value=sources[0])
        ttk.Combobox(grid, textvariable=self.source, values=sources, width=90).grid(row=0, column=1, columnspan=2, sticky="ew")
        tk.Label(grid, text="In the folder").grid(row=1, column=0, sticky="w", padx=(0, 8), pady=(6, 0))
        self.folder = tk.StringVar(value=str(MIRRORS / time.strftime("%Y%m%d-%H%M%S")))
        tk.Entry(grid, textvariable=self.folder).grid(row=1, column=1, sticky="ew", pady=(6, 0))
        tk.Button(grid, text="Folder…", command=self.browse).grid(row=1, column=2, padx=(6, 0), pady=(6, 0))
        tk.Label(frame, text="By the filter, a condition on squish_cancels: the panel's to begin with. A filter on the Run config "
                             "is written here as run IN (SELECT run FROM runs WHERE ...), where the query box joins the runs, since a "
                             "mirror's filter has to be a condition. With none, the mirror has every squish cancel of the store.",
                 justify=tk.LEFT, anchor="w", wraplength=760).pack(fill=tk.X, pady=(10, 2))
        self.filter = tk.Text(frame, height=5, font="TkFixedFont", wrap=tk.NONE, undo=True)
        self.filter.insert("1.0", where)
        self.filter.pack(fill=tk.X)
        tk.Label(frame, text="What it does", font=("TkDefaultFont", 9, "bold"), anchor="w").pack(fill=tk.X, pady=(10, 2))
        lines = tk.Frame(frame)
        lines.pack(fill=tk.BOTH, expand=True)
        self.output = tk.Text(lines, height=10, wrap=tk.WORD, state=tk.DISABLED)
        down = ttk.Scrollbar(lines, orient=tk.VERTICAL, command=self.output.yview)
        self.output.configure(yscrollcommand=down.set)
        down.pack(side=tk.RIGHT, fill=tk.Y)
        self.output.pack(fill=tk.BOTH, expand=True)
        self.message = tk.Label(frame, text="", justify=tk.LEFT, anchor="w", wraplength=760)
        self.message.pack(fill=tk.X, pady=(8, 0))
        buttons = tk.Frame(frame)
        buttons.pack(fill=tk.X, pady=(8, 0))
        tk.Button(buttons, text="Close", width=10, command=self.close).pack(side=tk.RIGHT)
        self.open_button = tk.Button(buttons, text="Open it", width=10, command=self.open_made, state=tk.DISABLED)
        self.open_button.pack(side=tk.RIGHT, padx=(0, 6))
        self.stop_button = tk.Button(buttons, text="Stop", width=10, command=self.stop, state=tk.DISABLED)
        self.stop_button.pack(side=tk.RIGHT, padx=(0, 6))
        self.make_button = tk.Button(buttons, text="Make", width=10, command=self.make)
        self.make_button.pack(side=tk.RIGHT, padx=(0, 6))
        self.window.bind("<Escape>", lambda event: self.close())
        self.window.transient(master)
        self.window.update_idletasks()
        x = master.winfo_rootx() + (master.winfo_width() - self.window.winfo_reqwidth()) // 2
        y = master.winfo_rooty() + (master.winfo_height() - self.window.winfo_reqheight()) // 3
        self.window.geometry(f"+{max(x, 0)}+{max(y, 0)}")

    def browse(self):
        from tkinter import filedialog
        start = MIRRORS if MIRRORS.is_dir() else ROOT
        folder = filedialog.askdirectory(parent=self.window, title="The mirror's folder: a new one or an empty one",
                                         initialdir=str(start), mustexist=False)
        if folder:
            self.folder.set(str(Path(folder)))

    def make(self):
        if self.command is not None:
            return
        source, folder = self.source.get().strip(), self.folder.get().strip()
        if not source or not folder:
            self.show("Name the store to mirror and the folder to make the mirror in.", error=True)
            return
        self.folder_asked = str(Path(folder).resolve())
        self.made = None
        self.output.config(state=self.tk.NORMAL)
        self.output.delete("1.0", self.tk.END)
        self.output.config(state=self.tk.DISABLED)
        self.command = ScDbCommand(["mirror", self.folder_asked, "--store", source, "--where", self.filter.get("1.0", "end-1c").strip()])
        self.make_button.config(state=self.tk.DISABLED)
        self.stop_button.config(state=self.tk.NORMAL)
        self.open_button.config(state=self.tk.DISABLED)
        self.show(f"Making the mirror of {source} in {self.folder_asked}...")
        self.window.after(100, self.poll)

    def poll(self):
        """What sc_db has printed since, in the window; and its end."""
        if self.closed:
            return
        lines, code = self.command.take()
        if lines:
            self.output.config(state=self.tk.NORMAL)
            self.output.insert(self.tk.END, "".join(line + "\n" for line in lines))
            self.output.see(self.tk.END)
            self.output.config(state=self.tk.DISABLED)
        if code is None:
            self.window.after(100, self.poll)
            return
        stopped = self.command.stopped
        self.command = None
        self.make_button.config(state=self.tk.NORMAL)
        self.stop_button.config(state=self.tk.DISABLED)
        if stopped:
            self.show("Stopped. The folder holds the mirror with what it held before this sync, nothing if it is new. Make, with "
                      "the same store, filter and folder, brings it up to date.", error=True)
        elif code == 0:
            self.made = self.folder_asked
            self.open_button.config(state=self.tk.NORMAL)
            self.show("The mirror is made. Open it opens it in the viewer; the store window lists it too.")
        else:
            self.show("The mirror was not made: the end of what it printed, above, says why.", error=True)

    def stop(self):
        if self.command is not None:
            self.command.stop()

    def open_made(self):
        folder = self.made
        self.closed = True
        self.window.destroy()
        self.on_open(folder)

    def close(self):
        """Close: while a mirror is being made, only after asking, and the making is stopped."""
        from tkinter import messagebox
        if self.command is not None:
            if not messagebox.askyesno("A mirror is being made", "Stop making the mirror, and close?", parent=self.window):
                return
            self.command.stop()
            self.command = None
        self.closed = True
        self.window.destroy()

    def show(self, text, error=False):
        self.message.config(text=text, fg="firebrick" if error else "black")


class ScDbCommand:
    """An sc_db.py command in a process of its own, for the mirror operations: its output, line
    by line as it comes, and how it ended. Its output goes to a pipe, so the console's Python
    runs it (console_python), with no window of its own. It is given no input, so a question
    it asks is answered no. stop ends the process at once: a sync changes a mirror's manifest
    only at its end, so a mirror whose sync is stopped holds what it held before, and the next
    sync removes the files the stopped one left (docs/solutions-database.md, "Mirrors")."""

    def __init__(self, arguments):
        flags = {"creationflags": subprocess.CREATE_NO_WINDOW} if os.name == "nt" else {}
        self.stopped = False
        self.lines = queue.Queue()
        self.process = subprocess.Popen(sc_db_command(arguments), stdin=subprocess.DEVNULL,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8",
                                        errors="replace", env=dict(os.environ, PYTHONIOENCODING="utf-8"), **flags)
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.process.stdout:
            self.lines.put(sc_db.redact(line.rstrip("\r\n")))
        self.lines.put(None)  # the output has ended

    def take(self):
        """The lines printed since the last call, and once the output has ended the exit
        code, else None."""
        found = []
        while True:
            try:
                line = self.lines.get_nowait()
            except queue.Empty:
                return found, None
            if line is None:
                return found, self.process.wait()
            found.append(line)

    def stop(self):
        self.stopped = True
        if self.process.poll() is None:
            self.process.terminate()

    @staticmethod
    def why(lines):
        """The end of a failed command's output that says why it failed: from its last line
        that begins a refusal or a traceback, since DuckDB's errors take several lines, else
        its last line."""
        begins = [i for i, line in enumerate(lines) if line.startswith(("refused:", "Traceback"))]
        return "\n".join(lines[begins[-1]:] if begins else lines[-1:])


def open_viewed(location):
    """A store opened for the viewer: the store, its connection, the columns a filter can
    name and the names of the numbered kinds; or why it cannot be opened, as text."""
    try:
        store = sc_db.open_store(location)
        connection = store.connect()
        columns, names = view_columns(store, connection)
        return store, connection, columns, names
    except SystemExit as stop:
        return sc_db.redact(stop.code if isinstance(stop.code, str) else f"the store at {location} could not be opened")
    except Exception as error:
        return sc_db.redact(str(error) if "duckdb" in type(error).__module__ else f"{type(error).__name__}: {error}")


def known_stores(current):
    """The stores the store window lists: the one open or asked for, the one the viewer
    opened last, this machine's mirrors that are there, the one SC_DB_STORE names and the
    store on R2."""
    try:
        settings = sc_db.read_settings()
    except SystemExit:
        settings = {}
    mirrors = [folder for folder in settings.get("mirrors", []) if Path(folder).is_dir()]
    found = [current, settings.get("viewerStore")] + mirrors + [os.environ.get("SC_DB_STORE"), sc_db.DEFAULT_STORE]
    return sc_db.listed_once([location for location in found if location])


def describe_store(store):
    """The store line's text: where the store is, and for a mirror what describe_mirror says,
    from the manifest the views were made from."""
    about = describe_mirror(store.opened)
    return f"{store.location}: {about}" if about else store.location


def describe_mirror(manifest):
    """A mirror in words, from its manifest: the store it copies, its filter and when it was
    last brought up to date. None for a store of its own. A mirror made by an sc_db.py from
    before 2026-12-09 copied whole files of its store and cannot be brought up to date by a
    filter, and the text says so. So does the text of a mirror in a layout this viewer does
    not read: the first, which migrate moves, or a newer one (ROADMAP 4.52)."""
    source = manifest.get("mirrorOf")
    if not source:
        return None
    if "mirrorRuns" not in manifest:
        return (f"a mirror of {source} made by an sc_db.py from before 2026-12-09, which Sync cannot bring up to date: delete it "
                "in the store window (Change...) and make it again with New mirror...")
    if manifest.get("store", 1) < sc_db.LAYOUT:
        return (f"a mirror of {source} in an older layout of the squish cancels' folders, which the viewer does not read: Move to "
                "the new layout, in the store window, moves it")
    if manifest.get("store", 1) > sc_db.LAYOUT:
        return (f"a mirror of {source} in a newer layout than this viewer reads (layout {manifest['store']}, where this viewer reads "
                f"layout {sc_db.LAYOUT}), which a newer " + ("release of the viewer reads" if sc_db.FROZEN else "viewer reads: git pull"))
    at = manifest.get("mirroredAt") or ""
    when = f", last brought up to date on {at[:10]} at {at[11:16]} UTC" if len(at) >= 16 else ", not brought up to date yet: Sync does it"
    return f"a mirror of {source}, of {' '.join(sc_db.describe_filter(manifest.get('mirrorFilter') or '').split())}{when}"


def is_mirror(store):
    return bool(store.opened.get("mirrorOf"))


def folder_manifest(location):
    """The manifest of the store in a folder, or None: for a store on R2, which is not read
    here, and for a folder with no store in it."""
    if not location or "://" in location:
        return None
    try:
        manifest = json.loads((Path(location) / "manifest.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    return manifest if isinstance(manifest, dict) else None


def r2_bucket(location):
    """The bucket of a store on R2, or None for a location that names none."""
    if not location.startswith("r2://"):
        return None
    return location[len("r2://"):].strip("/").partition("/")[0] or None


def key_state(bucket):
    """Whether the key file has a key for a bucket on R2, in words with none of its values,
    for the line under the store window's box. Who may read the file is not looked at: on
    Linux and macOS, Open says so when other users can."""
    path = sc_db.key_file_path()
    try:
        keys = sc_db.read_key_file(path)
    except FileNotFoundError:
        return f"There is no key file yet: Key… saves the key for the bucket {bucket} in {path}."
    except OSError as error:
        return f"The key file {path} cannot be read ({error.strerror}). Key… saves no key in it until it can."
    except SystemExit as stop:
        return f"{stop.code}. Key… saves no key in it until then."
    if bucket not in keys:
        return f"The key file has no key for the bucket {bucket}: Key… saves one in {path}."
    if sc_db.whole_key(keys, bucket) is None:
        return f"The key file's key for the bucket {bucket} lacks a value: Key… replaces it."
    return f"The key file has a key for the bucket {bucket}: Key… replaces it."


def same_folder(first, second):
    """Two names of one folder; a store on R2 is no folder."""
    def name(location):
        return os.path.normcase(os.path.normpath(os.path.abspath(location))) if "://" not in location else location
    return name(first) == name(second)


def sc_db_command(arguments):
    """The command line that runs an sc_db.py command whose output the viewer reads. In a
    clone, the console's Python runs sc_db.py, unbuffered so that each line comes as it is
    printed. The release has no Python to start: its own program runs the command, as
    db_viewer sc-db <command> (ROADMAP 4.52)."""
    if sc_db.FROZEN:
        return [sys.executable, "sc-db"] + arguments
    return [str(console_python()), "-u", str(SC_DB)] + arguments


def console_python():
    """The Python that runs sc_db.py for a movie, whose output the viewer reads: this one, or
    the python.exe beside it under pythonw, as the launcher starts the viewer."""
    python = Path(sys.executable)
    return python.with_name("python.exe") if python.stem.lower() == "pythonw" else python


def show_error(text):
    """An error that ends the viewer, in a message box too: a start with no console shows
    nothing else."""
    try:
        import tkinter as tk
        from tkinter import messagebox
        root = tk.Tk()
        root.withdraw()
        messagebox.showerror("TASFW solutions database", "\n".join(str(text).splitlines()[-40:]), parent=root)
        root.destroy()
    except Exception:
        pass  # no screen to show it on: the console has it


def main():
    parser = argparse.ArgumentParser(description="The database viewer: the squish cancels of the solutions database, "
                                                 "filtered, drawn and made into movies (docs/solutions-database.md).")
    parser.add_argument("--store", help="a store to open at once, for this start: a folder, a mirror among them, or "
                                        "r2://<bucket>[/<folder>]. Without it the store window waits for a choice, with the "
                                        "store chosen last in its box, else the one the environment variable SC_DB_STORE "
                                        f"names, else {sc_db.DEFAULT_STORE}")
    parser.add_argument("--exe", help="bitfs-turn, for the movies (default: build/Release/out's)")
    parser.add_argument("--config", help="bitfs-turn's config, for its game DLL (default: the one beside the executable)")
    parser.add_argument("--updated-from", help=argparse.SUPPRESS)  # the release's own, from the update that started it (viewer_update)
    args = parser.parse_args()
    exe = Path(args.exe).resolve() if args.exe else None
    config = Path(args.config).resolve() if args.config else None
    location = args.store or sc_db.read_settings().get("viewerStore") or os.environ.get("SC_DB_STORE") or sc_db.DEFAULT_STORE
    first = StoreDialog(None, location, open_now=bool(args.store), updated_from=args.updated_from)
    opened, note, update = first.opened, first.note, first.update
    while opened is not None:
        viewer = DbViewer(*opened, exe, config, note=note)
        viewer.run_window()
        opened, note = viewer.next_store or (None, None)
        update = viewer.update
    if update is not None:
        # The release's Update has the new release in the data folder: its program puts it in
        # this one's place once this process has ended (viewer_update).
        viewer_update.start_install(ROOT, update, (viewer_update.this_version(ROOT) or {}).get("commit"))


def release_start():
    """What the release does before its first window (ROADMAP 4.52). It keeps every file it
    writes in its data folder, so it first checks that it can write there. Then it gives
    matplotlib a folder there for its settings and its font cache. The code PyInstaller runs
    at the start gives matplotlib a new temporary folder each time, where it would build its
    font cache again at every start, which takes seconds."""
    try:
        sc_db.DATA.mkdir(exist_ok=True)
        probe = sc_db.DATA / "writable"
        probe.write_bytes(b"")
        probe.unlink()
    except OSError as error:
        raise SystemExit(f"This release of the database viewer keeps every file it writes in its data folder, {sc_db.DATA}, and it "
                         f"cannot write there ({error.strerror}). Move the release's folder to one you can write to, such as your "
                         "Documents or Downloads folder.")
    os.environ["MPLCONFIGDIR"] = str(sc_db.DATA / "matplotlib")
    viewer_update.clean(ROOT)  # what an update left in data/update/


if __name__ == "__main__":
    if sc_db.FROZEN and sys.argv[1:2] == ["update-install"]:
        # The new release's program, started by an Update from data/update/: it puts the new
        # release in place once the viewer has ended, and starts it (viewer_update).
        viewer_update.install_main(sys.argv[2:])
        sys.exit()
    if sys.argv[1:2] == ["update"] and not sc_db.FROZEN:
        raise SystemExit("db_viewer update is the release's: in a clone, git pull brings the viewer up to date")
    if sc_db.FROZEN and sys.argv[1:2] in (["sc-db"], ["update"]):
        # An sc_db.py command, which the release's program runs for the viewer (sc_db_command),
        # or db_viewer update. The viewer reads a command's output from a pipe, in UTF-8 and
        # line by line as it comes.
        for stream in (sys.stdout, sys.stderr):
            if stream is not None:
                stream.reconfigure(encoding="utf-8", errors="replace", line_buffering=True)
        if sys.argv[1] == "sc-db":
            sc_db.main(sys.argv[2:])
        else:
            viewer_update.command_line(ROOT, sys.argv[2:])
        sys.exit()
    if sys.stdout is None or sys.stderr is None:  # started by pythonw, as the launcher starts it, or as the release: no console
        sys.stdout = sys.stderr = open(os.devnull, "w", encoding="utf-8")
    try:
        if sc_db.FROZEN:
            release_start()
        sc_db.bootstrap(script=__file__, modules=("matplotlib",))
        sc_db.redacted(main)
    except SystemExit as stop:
        if isinstance(stop.code, str) and stop.code != "stopped":
            show_error(stop.code)
        raise
    except Exception:
        import traceback
        show_error(sc_db.redact(traceback.format_exc()))
        raise
