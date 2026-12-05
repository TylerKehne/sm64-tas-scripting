#!/usr/bin/env python3
"""The database viewer (ROADMAP 4.7; its spec is docs/viewers.md, its design
docs/solutions-database.md, "The database viewer"): the squish cancels of the solutions
database, filtered, drawn as arrows and made into movies.

    python analysis/db_viewer.py [--store <store>] [--exe <bitfs-turn>] [--config <file>]

The store is taken as scripts/sc_db.py takes it: --store, r2://<bucket>[/<folder>] or a
folder, a mirror among them; else the environment variable SC_DB_STORE; else the store on
R2, with the key in the environment variables R2_ACCOUNT_ID, R2_ACCESS_KEY_ID and
R2_SECRET_ACCESS_KEY. The viewer runs in sc_db.py's environment, scripts/.sc_db-venv, and
makes it on its first start as sc_db.py does, from a Python of 3.11 or later. It opens the
store as `sc_db.py sql` does.

The window has the filter panel on the left (viewer_shared.py, the viewer's), the plot, the
query box under it and a table of the result's rows. The panel lists the columns of
squish_cancels: checkboxes with counts for a column schema.json marks categorical, and for
the setup's columns; a least and a greatest value for any other. It writes the query into the
box. The query can be edited, or written from scratch, and Run sends it; nothing is queried
before. Run on the panel's own query also counts the panel's values and ranges, each column's
over the rows that pass every filter but its own.

The plot draws an arrow for each row of the result, as the viewer draws a run's states: along
Mario's facing, from half his speed behind his place (marioZ across, marioX up) to one unit
ahead of it. It draws 200,000 arrows at the most, as the viewer does (the maintainer,
2026-12-04). A result with more rows than that is binned by a query. The database viewer
writes that query into the box and runs it: it groups the rows by place, facing and speed,
and each of its rows is a bin, with the bin's centre and its count. The bins start from the
viewer's smallest and are doubled until there are 200,000 or fewer, and their sizes are on a
line of their own in the query, to read and to change. Zooming only magnifies. Clicking an
arrow shows its rows in the table: the row it is drawn for, or the rows of its bin. Above the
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

from viewer_shared import (FACET_VALUES_CAP, Arrows, FilterPanel, format_number, number, redraw_when_resized,  # noqa: E402
                           set_equal_scale)

TABLE_ROWS = 1000  # the table shows this many rows of a result
MAX_ARROWS = 200_000  # the plot draws this many arrows at the most, the viewer's maxSegments; a result with more rows is binned
PLOT_COLUMNS = ("marioZ", "marioX", "faceYaw", "fSpd")  # an arrow's: across, up, facing, speed, as the viewer has them
BIN_SIZES = (0.1, 0.1, 16, 0.1)  # the smallest bins along those columns, the viewer's (binX, binY, binAngle, binSpeed)
ESTIMATED_DOUBLINGS = 20  # one pass estimates the bins of this many doublings of the sizes; past them a binning doubles a pass at a time
MOVIE_COLUMNS = ("run", "ordinal")  # what names a row's movie
ARROW_COLOUR = "darkgreen"  # every arrow one colour (the maintainer, 2026-12-03)
HEX_COLUMNS = {"leaveAction"}  # Mario's action, shown in hex as the stages' CSVs write it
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


def cell(value):
    """A value as the table shows it: a 32-bit float with the 9 digits that tell it from its
    neighbours, as `sc_db.py sql` prints it."""
    if value is None:
        return "NULL"
    if isinstance(value, bool):
        return "true" if value else "false"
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
    in the panel; the value it stands for is in `values`, from the Run that listed it."""

    def __init__(self, columns, names):
        self.columns = columns  # (name, DuckDB type, categorical) for each column a filter can name, in the view's order
        self.types = {name: kind for name, kind, _ in columns}
        self.categorical = [name for name, _, categorical in columns if categorical]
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

    def condition(self, column, part):
        """One column's filter as SQL."""
        terms = []
        low, high = part.get("min"), part.get("max")
        if low is not None and high is not None:
            terms.append(f"{column} BETWEEN {literal(low)} AND {literal(high)}")
        elif low is not None:
            terms.append(f"{column} >= {literal(low)}")
        elif high is not None:
            terms.append(f"{column} <= {literal(high)}")
        if part.get("values"):
            chosen = [self.values[column][text] for text in sorted(part["values"], key=self.facet_order(column))]
            known = [literal(value) for value in chosen if value is not None]
            either = [f"{column} = {known[0]}"] if len(known) == 1 else [f"{column} IN ({', '.join(known)})"] if known else []
            if None in chosen:
                either.append(f"{column} IS NULL")
            terms.append(either[0] if len(either) == 1 else "(" + " OR ".join(either) + ")")
        return " AND ".join(terms)

    def query(self):
        """The panel's query: every row of squish_cancels the filter passes."""
        conditions = [self.condition(column, part) for column, part in self.filter.items()]
        return "SELECT *\nFROM squish_cancels" + ("\nWHERE " + "\n  AND ".join(conditions) if conditions else "")

    def facet_queries(self):
        """What counts and ranges the panel's columns under the filter in force, each column
        over the rows that pass the filter on every other column, as the viewer's are. For
        each categorical column, a query that lists every value it holds with its count over
        all rows, and, when a filter names other columns, one that counts its values under
        that filter. For the least and greatest values, one query for the columns no filter
        names, over the rows the whole filter passes, and one for each filtered column's. A
        range query over all rows is marked, for Queries.whole_bounds.

        Every filter is a WHERE, so DuckDB skips the row groups it cannot pass: over R2 a
        `count(*) FILTER (WHERE ...)` for each value read the filter's columns for every row
        (docs/viewers.md, "The filter panel and the query it writes"). One query with a
        FILTER clause for each column's range took 25 times as long as these, on a disk."""
        def others(column):
            return " AND ".join(self.condition(c, part) for c, part in self.filter.items() if c != column)
        values = []
        for column in self.categorical:
            where = others(column)
            values.append((column, f"SELECT {column}, count(*) FROM squish_cancels GROUP BY {column} LIMIT {FACET_VALUES_CAP + 1}",
                           f"SELECT {column}, count(*) FROM squish_cancels WHERE {where} GROUP BY {column}" if where else None))
        names = [name for name, _, _ in self.columns]
        groups = [([c for c in names if c not in self.filter], others(None))] + [([c], others(c)) for c in names if c in self.filter]
        ranges = [(group, "SELECT " + ", ".join(f"min({c}), max({c})" for c in group) + " FROM squish_cancels"
                   + (f" WHERE {where}" if where else ""), not where) for group, where in groups if group]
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
# the query box. It bins as the viewer bins a run's states: by place, facing and speed, each
# bin `floor(value / size)` along each of the plot's columns. A binning reads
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
# under comment lines that say what it is (COMMENT). The sizes can be changed in the box: a
# query of that form with any sizes is a binning of the query it bins (read_binning).

def not_null(columns, table=""):
    """The rows that have every one of the columns, as SQL."""
    return " AND ".join(f"{table}{column} IS NOT NULL" for column in columns)


def centre(column):
    """A row's bin's centre along one of the plot's columns, as a binning writes it: in 64-bit
    arithmetic, as the viewer's are, so that a centre is 1.2 and not 1.20000005."""
    return f"(floor(result.{column}::DOUBLE / size.{column}) + 0.5) * size.{column}"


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
            + "SELECT " + ",\n       ".join(f"{centre(column)} AS {column}" for column in columns) + ",\n       count(*) AS n\n"
            + "FROM result, size\n"
            + f"WHERE {not_null(columns, 'result.')}\n"
            + "GROUP BY ALL\n"
            + "ORDER BY n DESC, " + ", ".join(columns))


BINNING = re.compile(r"WITH result AS \(\n(.*)\n\),\nsize AS \(SELECT (\S+) AS (\w+), (\S+) AS (\w+), (\S+) AS (\w+), (\S+) AS (\w+)\)\n", re.S)


def read_binning(query):
    """A query as binning_query writes it, whatever its sizes and the comment lines above it: the
    query it bins, its names for the plot's columns and its sizes as SQL writes them. None for
    any other query."""
    lines = query.split("\n")
    while lines and (lines[0].startswith("--") or not lines[0].strip()):
        del lines[0]
    body = "\n".join(lines)
    match = BINNING.match(body)
    if match is None:
        return None
    source, sizes, columns = match.group(1), match.group(2, 4, 6, 8), match.group(3, 5, 7, 9)
    if [c.lower() for c in columns] != [c.lower() for c in PLOT_COLUMNS] or body != binning_query(source, columns, sizes):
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
        return ", ".join(f"floor({column}::DOUBLE / {format_number(size * 2 ** doublings)})" for column, size in zip(columns, sizes))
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

    def _loop(self):
        while True:
            job, args = self.jobs.get()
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

    def run(self, sent, facet_queries):
        """A Run: the result's arrows, and the first rows of what they are drawn for, for the
        table. A result with more rows than the plot draws is binned first, and a binning in
        the box whose bins are more than that has its sizes doubled. With the plot go the
        three sizes shown above it: the base query's rows (of a binning in the box, the query
        it bins), the binned result's bins, and the bins' size. With the panel's own query, the
        panel's counts and ranges too."""
        began = time.perf_counter()
        drawn = source = sent
        asked = read_binning(sent)  # a binning in the box, the viewer's or with sizes of the reader's
        names = self._names(sent)
        columns, missing = find_columns(names, PLOT_COLUMNS)
        if asked:
            source, in_source = asked[0], asked[1]
            base = [float(size) for size in asked[2]]
        else:
            in_source, base = columns, BIN_SIZES
        source_names = self._names(source) if asked else names
        table, binned = None, None
        if missing:
            total = self.cursor.execute(f"SELECT count(*) FROM (\n{sent}\n) AS q").fetchone()[0]
            self.results.put(("no arrows", f"the result has no {', '.join(missing)}", (plural(total, "row"), "-", "-")))
        else:
            total, rows, *estimates = self.cursor.execute(estimate(source, in_source, base)).fetchone()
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
                    if asked and doublings == 0:  # the reader's own sizes, as written
                        sizes, drawn = asked[2], sent
                    else:
                        sizes = [format_number(size * 2 ** doublings) for size in base]
                        drawn = binning_query(source, in_source, sizes, COMMENT)
                    fetched = self.cursor.execute(drawn).fetchnumpy()  # every bin, the fullest first
                    if len(fetched["n"]) <= MAX_ARROWS:
                        break
                    doublings += 1
                if drawn != sent:
                    binned = (rows, doublings, bool(asked))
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
                    f"SELECT CAST({z} AS DOUBLE) AS z, CAST({x} AS DOUBLE) AS x, CAST({yaw} AS DOUBLE) AS yaw, "
                    f"CAST({speed} AS DOUBLE) AS spd FROM (\n{sent}\n) AS q WHERE {not_null(columns)}").fetchnumpy()
                self.results.put(("plot", columns, arrays, None, (counted, "not binned: an arrow for each row", "-")))
        if table is None:
            shown, first, more = self._rows(f"SELECT * FROM (\n{sent}\n) AS q LIMIT {TABLE_ROWS + 1}")
            table = (shown, first, more, f"The result's first {len(first):,} rows" if more else f"The result's {plural(len(first), 'row')}", False)
        self.results.put(("table",) + table)
        if facet_queries:
            self.results.put(("facets", self.facets(facet_queries)))
        self.results.put(("done", sent, drawn, source, source_names, time.perf_counter() - began, binned))

    def facets(self, facet_queries):
        """The panel's counts and ranges, by the queries of StoreData.facet_queries. A column's
        values over every row are listed once a session; a value that the filter on the other
        columns passes no row of stays listed at 0."""
        values, ranges = facet_queries
        found = {}
        for column, listing, counting in values:
            if listing not in self.listed:
                self.listed[listing] = self.cursor.execute(listing).fetchall()
            found[column] = self.listed[listing]
            if counting and len(found[column]) <= FACET_VALUES_CAP:
                counted = dict(self.cursor.execute(counting).fetchall())
                found[column] = [(value, counted.get(value, 0)) for value, _ in found[column]]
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
        greatest). Nothing when the view leaves out rows of the files (retracted runs not yet
        merged away), and nothing for a column a row group has no statistics for."""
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
                                       + " AND ".join(f"CAST({column} AS DOUBLE) = ?" for column in columns)
                                       + f" LIMIT {TABLE_ROWS + 1}", values)
        count = f"over {TABLE_ROWS:,} rows, the first {TABLE_ROWS:,} shown" if more else plural(len(rows), "row")
        self.results.put(("rows", names, rows, f"The arrow at {place}: {count}"))

    def bin_rows(self, binning, centres, place, count):
        """The rows of one bin, for the table: the rows whose centres, by the binning's own
        expressions, are the bin's, so they are the rows counted for it."""
        source, columns, sizes = binning
        names, rows, more = self._rows(with_sizes(source, columns, sizes) + "SELECT result.*\nFROM result, size\nWHERE "
                                       + " AND ".join(f"{centre(column)} = ?" for column in columns)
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
    def __init__(self, store, connection, columns, names, exe, config):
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

        self.root = tk.Tk()
        self.root.title(f"TASFW solutions database: {store.location}")
        self.root.geometry("1400x950")
        self.status = tk.Label(self.root, text="", anchor="w", justify=tk.LEFT, wraplength=1350)
        self.status.pack(side=tk.BOTTOM, fill=tk.X, padx=6, pady=(0, 4))
        self.status.bind("<Configure>", lambda event: self.status.config(wraplength=max(200, event.width - 8)))  # wrapped at the window's width
        outer = ttk.PanedWindow(self.root, orient=tk.HORIZONTAL)
        outer.pack(fill=tk.BOTH, expand=True)
        self.panel = FilterPanel(outer, self.data, self.panel_changed)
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
        self.say("Nothing is queried before Run. A Run of the panel's query also counts the panel's values and ranges.")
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
        self.busy = True
        self.run_button.config(state=self.tk.DISABLED)
        self.say("Running the query..." + ("" if facets is None else " The panel's counts come after the rows."))
        self.queries.submit(self.queries.run, query, facets)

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
        self.arrows.draw(arrays["z"], arrays["x"], arrays["yaw"], arrays["spd"], ARROW_COLOUR, self.autoscale.get())
        if self.autoscale.get():
            self.toolbar.update()  # the toolbar's Home goes back to this view
        self.axes.set_title("")  # the sizes are above the plot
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

    def took_done(self, sent, drawn, source, source_names, seconds, binned):
        self.busy = False
        self.result_query, self.result_source, self.source_names = drawn, source, source_names
        self.run_button.config(state=self.tk.NORMAL)
        text = f"The query took {seconds:.2f} s."
        box = self.stripped(self.box_text())
        if binned is not None:
            rows, doublings, asked = binned
            if asked:
                text += f" Bins of the sizes asked for were more than {MAX_ARROWS:,}, so the sizes are doubled {plural(doublings, 'time')}."
            else:
                smallest = f"{format_number(BIN_SIZES[0])} units of place, {format_number(BIN_SIZES[2])} of facing and {format_number(BIN_SIZES[3])} of speed"
                text += (f" Its {rows:,} rows are more than the plot's {MAX_ARROWS:,} arrows, so they are binned: an arrow "
                         "and a row of the table for each bin."
                         + (f" The smallest bins, {smallest}, made more than {MAX_ARROWS:,}, so the sizes are doubled "
                            f"{plural(doublings, 'time')}." if doublings else f" The bins are the smallest, {smallest}.")
                         + " A click on an arrow lists its bin's rows.")
            text += (" The query box holds the query that bins them; the sizes are on the line that begins with size." if box == drawn
                     else " The query box changed during the Run, so the query that bins them is not in it.")
        elif box != drawn:
            text += " The query box has changed since; Run sends it."
        self.say(text)

    def took_error(self, message):
        self.busy = False
        self.run_button.config(state=self.tk.NORMAL)
        self.say(message, error=True)

    # --- the table

    def show_table(self, names, rows, label, bins):
        from tkinter import font
        self.tree.delete(*self.tree.get_children())
        ids = [str(i) for i in range(len(names))]  # a column's id is its place: a query's names may repeat
        self.tree.configure(columns=ids)
        measure = font.nametofont("TkDefaultFont").measure
        texts = [[cell(value) for value in row] for row in rows]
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
        its bin."""
        mouse = event.mouseevent
        if self.toolbar.mode or self.busy or self.plot is None or mouse.x is None:
            return  # zooming or panning, or a query running
        columns, arrays, binning = self.plot
        i = self.arrows.nearest(event.ind, mouse.x, mouse.y)
        values = [float(arrays[key][i]) for key in ("z", "x", "yaw", "spd")]
        place = ", ".join(f"{columns[j]} {values[j]:.6g}" for j in (1, 0, 2, 3))
        self.busy = True
        if binning is None:
            self.queries.submit(self.queries.arrow_rows, self.result_query, columns, values, place)
        else:
            self.queries.submit(self.queries.bin_rows, binning, values, place, int(arrays["n"][i]))

    def took_rows(self, names, rows, label):
        self.busy = False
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
            done = subprocess.run([sys.executable, str(SC_DB), "m64", str(run), str(ordinal), "-o", str(out)] + command,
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

    # --- the rest

    def say(self, text, error=False):
        self.status.config(text=text, fg="firebrick" if error else "black")

    def wheel(self, event):
        if self.panel.contains(event.x_root, event.y_root):
            self.panel.scroll(event)


def view_columns(store, connection):
    """The view's columns a filter can name, in its order, (name, DuckDB type, categorical),
    and schema.json's names of the numbered kinds. A numbered kind's names are shown beside
    its numbers, so the view's <column>Name columns are left out, and so are lists and bytes."""
    schema = store.schema()
    categorical = {c["name"] for c in schema["tables"].get("squish_cancels", []) if c.get("categorical")} | set(sc_db.SETUP_COLUMNS)
    named = {f"{column}Name" for column in sc_db.NAMED_COLUMNS}
    columns = []
    for name, kind, *_ in connection.execute("DESCRIBE squish_cancels").fetchall():
        if name in named or kind == "BLOB" or kind.endswith("[]"):
            continue
        columns.append((name, kind, name in categorical))
    return columns, schema.get("names", {})


def main():
    parser = argparse.ArgumentParser(description="The database viewer: the squish cancels of the solutions database, "
                                                 "filtered, drawn and made into movies (docs/solutions-database.md).")
    parser.add_argument("--store", help=f"the store: r2://<bucket>[/<folder>], or a folder, a mirror among them "
                                        f"(default: the environment variable SC_DB_STORE, else {sc_db.DEFAULT_STORE})")
    parser.add_argument("--exe", help="bitfs-turn, for the movies (default: build/Release/out's)")
    parser.add_argument("--config", help="bitfs-turn's config, for its game DLL (default: the one beside the executable)")
    args = parser.parse_args()
    store = sc_db.open_store(args.store)
    connection = store.connect()
    columns, names = view_columns(store, connection)
    DbViewer(store, connection, columns, names, Path(args.exe).resolve() if args.exe else None,
             Path(args.config).resolve() if args.config else None).run_window()


if __name__ == "__main__":
    sc_db.bootstrap(script=__file__, modules=("matplotlib",))
    sc_db.redacted(main)
