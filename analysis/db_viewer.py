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
variable SC_DB_STORE names, else the store on R2, with the key in the environment
variables R2_ACCOUNT_ID, R2_ACCESS_KEY_ID and R2_SECRET_ACCESS_KEY. Open or Enter opens it,
or another; a store that cannot be opened is refused there, with the reason. --store opens
a store at once, for one start, and is not kept. The viewer runs in sc_db.py's environment,
scripts/.sc_db-venv, and makes it on its first start as sc_db.py does, from a Python of
3.11 or later. It opens the store as `sc_db.py sql` does.

The store line at the top names the store, and for a mirror the store it copies and when it
was last brought up to date. Change... opens the store window: this machine's mirrors, the
store on R2 and a box for any store, Folder... to pick a folder, and Open, which opens the
chosen store in a new window of the viewer and keeps it for the next start.

The window has the filter panel on the left (viewer_shared.py, the viewer's), the plot, the
query box under it and a table of the result's rows. The panel lists the columns of
squish_cancels: checkboxes with counts for a column schema.json marks categorical, and for
the setup's columns; a least and a greatest value for any other. After pushLongest it lists
a push's distance and angle, push_distance and push_angle (the maintainer, 2026-12-08), two
macros of the store's that give a push's values in the table of pushes from its number. A
squish cancel passes their filter when one of its pushes is within both ranges, and the query
filters its list of pushes for it (list_filter). It writes the query into the
box. The query can be edited, or written from scratch, and Run sends it; nothing is queried
before. Run on the panel's own query also counts the panel's values and ranges: a column's
values over the rows that pass every filter but its own, and its range over the rows that
pass the whole filter; for the push columns, over the pushes that pass, of those rows.

The plot draws an arrow for each row of the result, as the viewer draws a run's states: along
a direction, from behind Mario's place (marioZ across, marioX up) to his place, where the tip
of its head is. How far behind is the Arrow length box times a speed: half of it at start, all
of it at 1, and at 0 only the heads are drawn (the maintainer, 2026-12-08, who also had the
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

The table shows the first 1,000 rows of the result. Movies are made for the rows selected in
the table, or for the first rows of the result (of a binned result, the first rows of the
query it bins), by `sc_db.py m64`, each played in the game and checked, so they need
bitfs-turn and the game's DLL. The first movie of a run that stores no inputs makes the run
again with its official build, as long as the run took, and the status line says so.
"""
import argparse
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
ROOT = HERE.parent
SC_DB = ROOT / "scripts" / "sc_db.py"
sys.path.insert(0, str(SC_DB.parent))
import sc_db  # noqa: E402  (its top imports the standard library only, so it loads before the bootstrap)
del sys.path[0]

from viewer_shared import (FACET_VALUES_CAP, ArrowLength, Arrows, ArrowSource, FilterPanel, format_number, number,  # noqa: E402
                           redraw_when_resized, set_equal_scale)

TABLE_ROWS = 1000  # the table shows this many rows of a result
MAX_ARROWS = 200_000  # the plot draws this many arrows at the most, the viewer's maxSegments; a result with more rows is binned
FACING_COLUMNS = ("marioZ", "marioX", "faceYaw", "fSpd")  # an arrow's across, up, direction and speed under Facing: Mario's facing and forward speed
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
# The filter panel's groups and their columns in order (the maintainer, 2026-12-08). A column
# named in none, one added to sc_db.py since, goes into the panel's last group, "Other columns".
FILTER_GROUPS = [
    ("Setup", ["pyramid", "corner", "edge"]),
    ("Mario at the squish", ["marioX", "marioY", "marioZ", "faceYaw", "fSpd", "xzYaw", "xzSpeed", "xSpeed", "zSpeed", "ySpeed",
                             "squishAction", "squishFrame"]),
    ("Place at the squish edge", ["edgeAlong", "edgeOutside", "heightAboveLava", "edgeFacing"]),
    ("Pyramid", ["pyraNormX", "pyraNormY", "pyraNormZ", "xzSum", "probeNormX", "probeNormZ", "framesToSpare"]),
    ("Approach, leave and fall", ["approach", "boosted", "departureFrame", "leaveAction", "leaveSpeed", "leaveYaw", "leaveCUp", "quickturn",
                                  "leaveEdgeDistance", "strainBackFrames", "nutLandings", "ceilingStop"]),
    ("Bully pushes", ["pushCount", "pushShortest", "pushLongest", *PUSH_COLUMNS, "placementsPlayed", "probeIndex", "probeDx", "probeDz",
                      "probeSpeed", "probeHeight"]),
    ("Track platform", ["trackPlatformContact", "trackPlatformIndex"]),
    ("Run", ["run", "ordinal", "checkedOnGame", "deterministic", "inputsStored", "inputsParent"]),
]
OWN_QUERY = ("The query box holds a query of your own, so the panel's filters are not in it, and Run does not "
             "count the panel's values. Reset puts the panel's query back.")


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


def cell(value, action=False):
    """A value as the table shows it: a 32-bit float with the 9 digits that tell it from its
    neighbours, and Mario's action in hex, as `sc_db.py sql` prints them."""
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
    return text if len(text) <= 80 else text[:77] + "..."


def plural(count, noun):
    return f"{count:,} {noun}{'' if count == 1 else 's'}"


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
    pass."""

    def __init__(self, columns, names):
        self.columns = columns  # (name, DuckDB type, categorical) for each column a filter can name, in the view's order
        self.types = {name: kind for name, kind, _ in columns}
        self.categorical = [name for name, _, categorical in columns if categorical]
        self.push_columns = [name for name, _, _ in columns if name in PUSH_COLUMNS]
        self.names = names  # schema.json's: column -> {value: its name}, for the numbered kinds
        self.filter = {}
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
        """One column's filter as the panel's list shows it: its condition in the query."""
        return self.condition(column, part)

    def set_filter(self, spec):
        """Replace the filter; the message when a min is above its max."""
        spec = {column: {k: v for k, v in part.items() if v is not None and v != set()} for column, part in spec.items()}
        spec = {column: part for column, part in spec.items() if part}
        for column, part in spec.items():
            if "min" in part and "max" in part and part["min"] > part["max"]:
                return f"{column}: the min is above the max"
        self.filter = spec
        return None

    def named(self, column):
        """A column as the query names it: a push column as its macro on a push of the list,
        push_distance(push), and any other by its name."""
        return f"{column}(push)" if column in self.push_columns else column

    def condition(self, column, part):
        """One column's filter as SQL."""
        terms = []
        low, high = part.get("min"), part.get("max")
        name = self.named(column)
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
        return " AND ".join(terms)

    def own_conditions(self, leave_out=None):
        """The filter on squish_cancels' own columns, one condition each, but the one left out."""
        return [self.condition(column, part) for column, part in self.filter.items()
                if column != leave_out and column not in self.push_columns]

    def push_conditions(self):
        """The filter on the push columns, one condition each, on one push of the list, push."""
        return [self.condition(column, part) for column, part in self.filter.items() if column in self.push_columns]

    def conditions(self, leave_out=None):
        """The whole filter as the conditions of a WHERE on squish_cancels, but for the column
        left out: one for each of its own columns filtered, and one for the push columns
        together. That one keeps the squish cancel's pushes that meet every push column's
        condition (list_filter), and passes it when one is kept. It is laid out for the query
        box, where it follows `WHERE ` or `  AND `.

        Until 2026-12-09 that condition joined the pushes to the table of pushes, `EXISTS
        (SELECT 1 FROM unnest(squish_cancels.pushes) ... JOIN bully_pushes ...)`. DuckDB runs
        that as a join on the lists themselves, and on 22 million squish cancels a count with
        it took 33 to 41 s, where this takes 0.9 s (docs/viewers.md, "What it costs")."""
        found = self.own_conditions(leave_out)
        pushes = self.push_conditions()
        if pushes:
            found.append("len(list_filter(pushes, lambda push:\n"
                         "              " + "\n              AND ".join(pushes) + ")) > 0")
        return found

    def query(self):
        """The panel's query: every row of squish_cancels the filter passes, once."""
        conditions = self.conditions()
        return "SELECT *\nFROM squish_cancels" + ("\nWHERE " + "\n  AND ".join(conditions) if conditions else "")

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
        whole filter. A range query over all rows is marked, for
        Queries.whole_bounds. The push columns' range comes from a query of its own: over the
        pushes that pass the push columns' filter, in the squish cancels that pass the rest. It
        keeps those squish cancels first and unnests their lists after, a row for each push,
        and so reads the pushes of every row the rest of the filter passes, with no filter all
        of them. Until 2026-12-09 it unnested every list and filtered after, which DuckDB runs
        as a join on the lists themselves: 29 to 40 s under a filter on the speed, on 22
        million squish cancels, where this takes 0.6 s (docs/viewers.md, "What it costs").

        Every filter is a WHERE, so DuckDB skips the row groups it cannot pass: over R2 a
        `count(*) FILTER (WHERE ...)` for each value read the filter's columns for every row
        (docs/viewers.md, "The filter panel and the query it writes"). One query with a
        FILTER clause for each column's range took 25 times as long as these, on a disk."""
        def where(conditions):
            return f" WHERE {' AND '.join(conditions)}" if conditions else ""
        values = []
        for column in self.categorical:
            values.append((column, f"SELECT {column}, count(*) FROM squish_cancels GROUP BY {column} LIMIT {FACET_VALUES_CAP + 1}",
                           tuple(self.conditions(leave_out=column))))
        names = [name for name, _, _ in self.columns if name not in self.push_columns]
        whole = self.conditions()
        ranges = [(names, "SELECT " + ", ".join(f"min({c}), max({c})" for c in names) + " FROM squish_cancels" + where(whole), not whole)]
        if self.push_columns:
            bounds = ", ".join(f"min({self.named(c)}), max({self.named(c)})" for c in self.push_columns)
            ranges.append((self.push_columns, f"SELECT {bounds} FROM (SELECT unnest(pushes) AS push FROM squish_cancels"
                           + where(self.own_conditions()) + ")" + where(self.push_conditions()), False))
        return values, ranges

    def take(self, found):
        """The counts and ranges a Run of the panel's query found (Queries.run)."""
        values, ranges = found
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

    def __init__(self, cursor, results, files=None, types=None):
        self.cursor = cursor
        self.results = results
        self.files = files or ([], False)  # the squish cancels' files and whether their rows are the view's (sc_db's view_files)
        self.types = types or {}  # the view's column types
        self.listed = {}  # a categorical column's values over all rows, by its query: the store's views do not change in a session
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

    def run(self, sent, facet_queries, plot_columns):
        """A Run: the result's arrows, by plot_columns (FACING_COLUMNS or VELOCITY_COLUMNS),
        and the first rows of what they are drawn for, for the table. A result with more rows
        than the plot draws is binned first, and a binning in the box whose bins are more than
        that has its sizes doubled. A binning in the box by the other choice's columns is made
        again by these, from its sizes. With the plot go the three sizes shown above it: the
        base query's rows (of a binning in the box, the query it bins), the binned result's
        bins, and the bins' size. With the panel's own query, the panel's counts and ranges
        too."""
        began = time.perf_counter()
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
        values over every row are listed once a session; a value that the filter on the other
        columns passes no row of stays listed at 0. The columns counted under the same
        conditions are counted by one query (counts_query)."""
        values, ranges = facet_queries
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
        bounds = [(group, self.whole_bounds(group, sql) if whole else self.cursor.execute(sql).fetchone()) for group, sql, whole in ranges]
        return found, bounds

    def whole_bounds(self, group, sql):
        """The least and greatest values of columns over every row, as `sql` finds them, but
        taken from the files' statistics for the number and flag columns: then none of those
        is read whole over the network. The rest are read by a query of their own: the text
        columns, whose statistics may hold text cut short, and the setup's, which come from
        the folders' names."""
        known = self.file_bounds()
        rest = [column for column in group if column not in known]
        if len(rest) == len(group):
            return self.cursor.execute(sql).fetchone()
        found = {}
        if rest:
            row = self.cursor.execute("SELECT " + ", ".join(f"min({c}), max({c})" for c in rest) + " FROM squish_cancels").fetchone()
            found = {column: row[2 * i:2 * i + 2] for i, column in enumerate(rest)}
        return tuple(value for column in group for value in (known.get(column) or found[column]))

    def file_bounds(self):
        """Each number and flag column's least and greatest values over every row, from the
        statistics in the files' footers, which DuckDB has fetched already: column -> (least,
        greatest). Nothing when the view leaves out rows of the files (retracted runs' rows or
        replaced rows not yet merged away), and nothing for a column a row group has no
        statistics for."""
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
        found, missing, seen = {}, set(), set()
        for column, low, high, nulls, count in self.cursor.execute(
                "SELECT path_in_schema, stats_min_value, stats_max_value, stats_null_count, num_values "
                f"FROM parquet_metadata([{listed}])").fetchall():
            if self.types.get(column) not in convert:
                continue
            seen.add(column)
            if low is None or high is None:
                if nulls is None or nulls < count:  # no statistics, not a row group of NULLs
                    missing.add(column)
                continue
            low, high = convert[self.types[column]](low), convert[self.types[column]](high)
            before = found.get(column)
            found[column] = (low, high) if before is None else (min(before[0], low), max(before[1], high))
        # A column of NULLs in every row group has no least and no greatest value, as min() finds.
        self.statistics = {column: found.get(column, (None, None)) for column in seen - missing}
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
        self.queries = Queries(connection.cursor(), self.results, store.view_files("squish_cancels"), {name: kind for name, kind, _ in columns})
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

        self.root = tk.Tk()
        self.root.report_callback_exception = self.callback_failed
        self.root.title(f"TASFW solutions database: {store.location}")
        self.root.geometry("1400x950")
        self.status = tk.Label(self.root, text="", anchor="w", justify=tk.LEFT, wraplength=1350)
        self.status.pack(side=tk.BOTTOM, fill=tk.X, padx=6, pady=(0, 4))
        self.status.bind("<Configure>", lambda event: self.status.config(wraplength=max(200, event.width - 8)))  # wrapped at the window's width
        line = tk.Frame(self.root)  # the store, and Change... for another (the maintainer, 2026-12-05)
        line.pack(side=tk.TOP, fill=tk.X, padx=6, pady=(4, 2))
        tk.Label(line, text="Store", font=("TkDefaultFont", 9, "bold")).pack(side=tk.LEFT, padx=(0, 8))
        tk.Button(line, text="Change\u2026", command=self.change_store).pack(side=tk.LEFT, padx=(0, 10))  # before the text, which may run off
        tk.Label(line, text=describe_store(store), anchor="w").pack(side=tk.LEFT)
        outer = ttk.PanedWindow(self.root, orient=tk.HORIZONTAL)
        outer.pack(fill=tk.BOTH, expand=True)
        self.panel = FilterPanel(outer, self.data, self.panel_changed, FILTER_GROUPS)
        outer.add(self.panel.frame, weight=0)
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
        self.tree = ttk.Treeview(grid, show="headings", selectmode="extended")
        across = ttk.Scrollbar(grid, orient=tk.HORIZONTAL, command=self.tree.xview)
        down = ttk.Scrollbar(grid, orient=tk.VERTICAL, command=self.tree.yview)
        self.tree.configure(xscrollcommand=across.set, yscrollcommand=down.set)
        self.tree.grid(row=0, column=0, sticky="nsew")
        down.grid(row=0, column=1, sticky="ns")
        across.grid(row=1, column=0, sticky="ew")
        grid.rowconfigure(0, weight=1)
        grid.columnconfigure(0, weight=1)

        for wheel in ("<MouseWheel>", "<Button-4>", "<Button-5>"):  # Windows and macOS, then X11
            self.root.bind_all(wheel, self.wheel)
        self.set_box(self.panel_query)
        self.panel.refresh()
        self.say(note or "Nothing is queried before Run. A Run of the panel's query also counts the panel's values and ranges.",
                 error=note is not None)
        self.root.after(100, self.drain)

    def run_window(self):
        self.root.mainloop()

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
        """The box changed: the panel says so while it holds a query the panel did not write,
        and Reset is offered while it holds anything but the panel's query."""
        self.text.edit_modified(False)
        box = self.stripped(self.box_text())
        self.panel.say("" if self.panels(box) else OWN_QUERY)
        self.reset_button.config(state=self.tk.NORMAL if box != self.stripped(self.panel_query) else self.tk.DISABLED)

    def reset(self):
        self.set_box(self.panel_query)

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
        self.axes.set_xlabel(columns[0])
        self.axes.set_ylabel(columns[1])
        self.arrows.draw(arrays["z"], arrays["x"], arrays["yaw"], arrays["spd"], ARROW_COLOUR, self.autoscale.get(),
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
        self.arrows.draw(arrays["z"], arrays["x"], arrays["yaw"], arrays["spd"], ARROW_COLOUR, self.autoscale.get(), length)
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
        self.panel.refresh()

    def took_done(self, sent, drawn, source, source_names, seconds, binned, undrawn):
        self.busy = False
        self.result_query, self.result_source, self.source_names = drawn, source, source_names
        self.run_button.config(state=self.tk.NORMAL)
        self.arrow_source.enable(True)
        velocity = self.arrow_source.velocity  # the choice the Run drew by: the buttons waited for it
        text = f"The query took {seconds:.2f} s."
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
        self.run_button.config(state=self.tk.NORMAL)
        self.arrow_source.enable(True)
        self.say(message, error=True)

    # --- the table

    def show_table(self, names, rows, label, bins):
        from tkinter import font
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
        if mouse.name != "button_press_event" or self.toolbar.mode or self.busy or self.plot is None or mouse.x is None:
            return  # the wheel, zooming or panning, or a query running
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
        exe = self.exe or sc_db.default_exe()
        if not exe.exists():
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
        """Each movie by `sc_db.py m64`, which plays it in the game and checks it; the first
        that fails stops the rest, and its message is shown. --exe goes to m64 only when the
        reader named one: without it m64 takes the local build for a run that stores its
        inputs, and the run's official build for a rerun of one that does not, which any
        other file would be refused for."""
        command = (["--store", self.store.location] + (["--exe", str(self.exe)] if self.exe else [])
                   + (["--config", str(self.config)] if self.config else []))
        flags = {"creationflags": subprocess.CREATE_NO_WINDOW} if os.name == "nt" else {}
        connection = self.store.connect()  # this thread's own, for the rows of the movies' runs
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
            rerun_seconds = runs[run]["seconds"] if runs[run] and sc_db.rerun_pending(runs[run]) else None
            self.results.put(("export progress", i, len(pairs), out.name, rerun_seconds))
            done = subprocess.run([str(console_python()), str(SC_DB), "m64", str(run), str(ordinal), "-o", str(out)] + command,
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
        self.say(f"{total:,} movie{'s' if total != 1 else ''} in {folder}, each played in the game and checked.")

    def took_export_stopped(self, made, total, folder):
        self.exporting = False
        self.stop_button.config(state=self.tk.DISABLED)
        self.say(f"Stopped: {made:,} of {total:,} movies in {folder}.")

    def took_export_failed(self, made, total, name, message):
        self.exporting = False
        self.stop_button.config(state=self.tk.DISABLED)
        self.say(f"{name} was not made, so the movies stopped at {made:,} of {total:,}:\n{message}", error=True)

    # --- the store

    def change_store(self):
        """Change...: the store window, and on the store it opens a new window of the viewer in
        this one's place. Not while a query runs or movies are made, which would be left
        running unseen."""
        if self.exporting:
            self.say("Movies are being made: Stop ends them, and then the store can be changed.", error=True)
            return
        if self.busy:
            self.say("A query is running: the store can be changed once it has finished.", error=True)
            return
        chosen = StoreDialog(self.root, self.store.location)
        if chosen.opened is None:
            return
        self.next_store = (chosen.opened, chosen.note)
        self.queries.stop()
        for job in self.root.tk.splitlist(self.root.tk.call("after", "info")):  # the timers, which would fire in the next window
            self.root.after_cancel(job)
        self.root.destroy()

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
    schema = store.schema()
    categorical = ({c["name"] for c in schema["tables"].get("squish_cancels", []) if c.get("categorical")}
                   | {name for name, _, _, _, flag in sc_db.TABLES["squish_cancels"] if flag} | set(sc_db.SETUP_COLUMNS))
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

STORE_HELP = ("The store the viewer reads: a folder, a mirror made by sc_db.py mirror or a store of your own, "
              "or the store on R2, which needs your key. The store opened here is the one in this box at the "
              "viewer's next start.")


class StoreDialog:
    """The store window (the maintainer, 2026-12-05): the stores this machine knows in a list
    whose box takes a location typed in too, Folder... to pick a folder, and Open. Open opens
    the store on a thread of its own, so that the window answers meanwhile, and says why when
    the store cannot be opened. The store Open opened is kept in this machine's settings, for
    the next start. With no master the window is the viewer's first, and it waits for the
    reader like the others, with the store it is given in its box (the maintainer, 2026-12-05:
    a first window that opened its store at once closed before he could choose). open_now
    opens that store at once, for --store, and the window then stays only when that fails.
    opened is what open_viewed gave, or None when the window was closed."""

    def __init__(self, master, location, open_now=False):
        import tkinter as tk
        from tkinter import ttk
        self.tk = tk
        self.opened = None
        self.note = None  # what the viewer says first: that the choice could not be kept
        self.closed = False
        self.opening = False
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
        box = ttk.Combobox(line, textvariable=self.location, values=known_stores(location), width=80)
        box.pack(side=tk.LEFT, fill=tk.X, expand=True)
        tk.Button(line, text="Folder\u2026", command=self.browse).pack(side=tk.LEFT, padx=(6, 0))
        self.message = tk.Label(frame, text="", justify=tk.LEFT, anchor="w", wraplength=640)
        self.message.pack(fill=tk.X, pady=(10, 0))
        buttons = tk.Frame(frame)
        buttons.pack(fill=tk.X, pady=(10, 0))
        tk.Button(buttons, text="Cancel", width=10, command=self.close).pack(side=tk.RIGHT)
        self.open_button = tk.Button(buttons, text="Open", width=10, command=self.open)
        self.open_button.pack(side=tk.RIGHT, padx=(0, 6))
        self.window.bind("<Return>", lambda event: self.open())
        self.window.bind("<Escape>", lambda event: self.close())
        self.place(master)
        if open_now:
            self.start(location, chosen=False)
        if master is None:
            box.focus_set()
            self.window.mainloop()
            return
        self.window.transient(master)
        try:
            self.window.wait_visibility()  # X11 refuses a grab of a window not yet shown
            self.window.grab_set()
        except tk.TclError:
            pass
        box.focus_set()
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
        if self.opening:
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

    def show(self, text, error=False):
        self.message.config(text=text, fg="firebrick" if error else "black")

    def close(self):
        self.closed = True
        self.window.destroy()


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
    """The store line's text: where the store is, and for a mirror the store it copies, what
    of it when not all, and when it was last brought up to date."""
    manifest = getattr(store, "opened", None) or store.manifest()
    source = manifest.get("mirrorOf")
    if not source:
        return store.location
    parts = []
    setups = manifest.get("mirrorSetups") or []
    if setups:
        parts.append(("setups " if len(setups) > 1 else "setup ") + ", ".join(setups))
    if manifest.get("mirrorTables"):
        parts.append("tables " + ", ".join(manifest["mirrorTables"]))
    only = f" ({'; '.join(parts)} only)" if parts else ""
    at = manifest.get("mirroredAt") or ""
    when = f", last brought up to date on {at[:10]} at {at[11:16]} UTC" if len(at) >= 16 else ""
    return f"{store.location}: a mirror of {source}{only}{when}"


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
    args = parser.parse_args()
    exe = Path(args.exe).resolve() if args.exe else None
    config = Path(args.config).resolve() if args.config else None
    location = args.store or sc_db.read_settings().get("viewerStore") or os.environ.get("SC_DB_STORE") or sc_db.DEFAULT_STORE
    first = StoreDialog(None, location, open_now=bool(args.store))
    opened, note = first.opened, first.note
    while opened is not None:
        viewer = DbViewer(*opened, exe, config, note=note)
        viewer.run_window()
        opened, note = viewer.next_store or (None, None)


if __name__ == "__main__":
    if sys.stdout is None or sys.stderr is None:  # started by pythonw, as the launcher starts it: no console
        sys.stdout = sys.stderr = open(os.devnull, "w", encoding="utf-8")
    try:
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
