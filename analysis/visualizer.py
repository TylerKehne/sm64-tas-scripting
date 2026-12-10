#!/usr/bin/env python3
"""The scattershot viewer (ROADMAP 4.4): a live plot of a run's CSV, one tab per run.

The search launches it, detached, when a run's CSV opens (`Visualization` in
tasfw-scattershot, `.Visualize(...)` on the builders, a stage's "visualize" block in the
pipeline's config), with the run's parameters file as its one argument. The first viewer
owns a port on localhost; a later launch hands its parameters file to that viewer over the
port and exits, so every run of a pipeline is a tab in one window, and a viewer left open
collects later runs too.

It reads the CSV incrementally (a byte offset per tab, a held-back partial last line),
folds rows into a newest-per-bin table as they arrive (the R script's grouping, once per
row; the raw rows are dropped, so memory is bounded by the bins) and redraws the selected
tab when rows came in, at the refresh rate set in the window. It lowers its own priority so
the brute forcer's threads win any contested core; a tab whose run finished stops polling;
a tab past the segment cap doubles its bins. A tab's filter panel lists every CSV column:
one the run names categorical as checkboxes with counts, `Sampled` (1 for a row the sample
period chose, 0 for one the search forced) as checkboxes in every tab, and any other as a
min and a max box under the range seen. A value's count is how many of its rows pass the
filter on every other column. A range is over the rows the whole filter passes, the column's
own bounds included. The panel starts as the run's
own `filters` and keeps a row that fails the filter out of the table; since the raw rows
are gone, a changed filter re-reads the CSV from its start, as an opening tab does. The
filter panel, the arrows and the filter's text are in viewer_shared.py, which the database
viewer (db_viewer.py) uses too. So are the plot's equal scale, ticked at start, under which a
unit is as long across the plot as up it (a run's fixed view always is), its redraw after
a resize, which waits until the resize has ended, and the Arrow length box, which sets how
far behind Mario's position every tab's arrows begin: 0.5 of the speed at start, 1 for
the whole speed, 0 for the arrowheads alone. The Arrows buttons choose what every tab's arrows
show: Facing, at start, draws the run's angle and speed columns, Mario's facing and forward
speed unless the run names others; Velocity draws his velocity over the ground, MarioXzYaw
and MarioXzSpd, and a state with no velocity by the way he faces. The bins are by those columns, so a change reads every tab's CSV again from
its start, as a filter change reads its tab's. A redraw sets the plot's view only while
Autoscale is ticked: to the run's fixed view, or fitted to the arrows. Unticked, a zoom or a
pan stays through every redraw. docs/viewers.md is the two viewers' spec.

    python analysis/visualizer.py <params.json>                                  # what the search runs
    python analysis/visualizer.py --once --csv <file> [--out <png>] [--rows N] [--filter TERMS]   # headless, one PNG
    TASFW_VISUALIZER_HEADLESS=1 python analysis/visualizer.py <params.json>      # tail the run with no window

Headless following (ROADMAP 4.10) is the window's polling, binning and redraw schedule on the
Agg backend, with fixed defaults instead of the settings file, one PNG at the end, and a
summary of what it cost (CPU seconds, ticks, redraws, the longest redraw) written beside the
parameters file as <params stem>.summary.json, which the perf suite gates.

First start: when numpy and matplotlib are missing it creates analysis/.venv, installs
requirements.txt into it and re-executes itself from there (a tiny window says so).
TASFW_VISUALIZER_NO_BOOTSTRAP=1 disables that; CI installs the packages itself. The
refresh rate, port and segment cap live in analysis/visualizer/visualizer_settings.json, the
log in analysis/visualizer/visualizer.log. README.md, "The viewer".
"""
import argparse
import collections
import csv
import json
import logging
import math
import os
import queue
import socket
import subprocess
import sys
import threading
import time
from pathlib import Path

from viewer_shared import (ARROW_LENGTH, FACET_VALUES_CAP, FILTER_GRAMMAR, HEX_CELL, ArrowLength, Arrows, ArrowSource, FilterPanel,
                           format_filter, format_number, hex_number, number, parse_filter, redraw_when_resized, set_equal_scale)

HERE = Path(__file__).resolve().parent
VENV = HERE / ".venv"
REQUIREMENTS = HERE / "requirements.txt"
SETTINGS_FILE = HERE / "visualizer" / "visualizer_settings.json"  # the viewer's own files, in a folder of their own
LOG_FILE = HERE / "visualizer" / "visualizer.log"
DEFAULT_SETTINGS = {"refreshSeconds": 5.0, "port": 47323, "maxSegments": 200000, "showFilters": True}
IDLE_LIMIT_SECONDS = 600  # headless: give up on a run that stopped growing without its finished flag
REDRAW_SHARE = 0.05  # a redraw may take this share of the interval before it: the interval stretches to keep it
COST_WINDOW_SECONDS = 30  # the window's CPU readout averages over this long
VELOCITY_COLUMNS = ["MarioXzYaw", "MarioXzSpd"]  # the arrows' direction and speed under Velocity: Mario's velocity over the ground, as the stages write it
# The filter panel's groups and their columns in order, as the stages' CSVs name them (the
# maintainer, 2026-12-08). A tab shows the groups its CSV has columns of; a column named in none
# goes into the panel's last group, "Other columns".
FILTER_GROUPS = [
    ("Search", ["Shot", "Frame", "Sampled", "Phase", "Move"]),
    ("Mario", ["MarioX", "MarioY", "MarioZ", "MarioFYaw", "MarioFSpd", "MarioXzYaw", "MarioXzSpd", "MarioXVel", "MarioZVel", "MarioYVel",
               "MarioAction"]),
    ("Pyramid", ["PlatNormX", "PlatNormY", "PlatNormZ", "XzSum", "StepsX", "StepsZ"]),
    ("Oscillation", ["Oscillation", "Crossing"]),
    ("Approach, leave and fall", ["Approach", "Boosted", "LeaveAction", "Departed", "SquishEdgeDist", "CeilingStop"]),
    ("Squish probe", ["SquishCancel", "Catch", "ProbeAction", "ProbeSpeed", "ProbeHeight"]),
]


def next_interval(refresh, redraw_seconds):
    """The wait before the next tick: the refresh setting, stretched so that the redraw just
    done was at most REDRAW_SHARE of the interval, which bounds redrawing at that share of one
    core however large a tab's table grows."""
    return max(float(refresh), redraw_seconds / REDRAW_SHARE)

log = logging.getLogger("visualizer")


# ----------------------------------------------------------------------------- bootstrap

def venv_python(windowed):
    if os.name == "nt":
        return VENV / "Scripts" / ("pythonw.exe" if windowed else "python.exe")
    return VENV / "bin" / "python3"


def bootstrap(windowed):
    """Return if numpy and matplotlib import; else make analysis/.venv and re-execute from it."""
    try:
        import numpy  # noqa: F401
        import matplotlib  # noqa: F401
        return
    except ImportError:
        pass
    if os.environ.get("TASFW_VISUALIZER_NO_BOOTSTRAP"):
        raise SystemExit("numpy and matplotlib are not installed (TASFW_VISUALIZER_NO_BOOTSTRAP is set, so nothing is installed)")
    if Path(sys.prefix).resolve() == VENV.resolve():
        raise SystemExit(f"{VENV} lacks numpy or matplotlib; delete it and start the viewer again")

    python = venv_python(windowed=False)
    requirements = REQUIREMENTS.read_text(encoding="utf-8")
    installed = VENV / "requirements.installed"  # what pip last installed; a later start with the same text skips pip
    if not python.exists() or not installed.exists() or installed.read_text(encoding="utf-8") != requirements:
        status = StatusWindow("Installing the viewer's packages into analysis/.venv (first start only)...") if windowed else None
        flags = {"creationflags": subprocess.CREATE_NO_WINDOW} if os.name == "nt" else {}
        try:
            if not python.exists():
                log.info("creating %s with %s", VENV, sys.executable)
                run_and_pump(status, [sys.executable, "-m", "venv", str(VENV)], flags)
            log.info("installing %s into %s", REQUIREMENTS, VENV)
            run_and_pump(status, [str(python), "-m", "pip", "install", "--quiet", "-r", str(REQUIREMENTS)], flags)
            installed.write_text(requirements, encoding="utf-8")
        finally:
            if status:
                status.close()
    target = venv_python(windowed)
    command = [str(target), str(Path(__file__).resolve())] + sys.argv[1:]
    log.info("re-executing from %s", target)
    if os.name == "nt":
        # os.execv on Windows keeps this process alive beside the new one: spawn detached and leave.
        subprocess.Popen(command, creationflags=subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP, close_fds=True)
        sys.exit(0)
    os.execv(command[0], command)


def run_and_pump(status, command, flags):
    process = subprocess.Popen(command, **flags)
    while process.poll() is None:
        if status:
            status.pump()
        time.sleep(0.1)
    if process.returncode != 0:
        raise SystemExit(f"{command[0]} failed with {process.returncode} (see {LOG_FILE})")


class StatusWindow:
    """A label in a window while pip runs, so a first start under pythonw is not silent."""

    def __init__(self, text):
        try:
            import tkinter as tk
            self.root = tk.Tk()
            self.root.title("TASFW viewer")
            tk.Label(self.root, text=text, padx=24, pady=16).pack()
            self.root.update()
        except Exception:  # no display: the log is the status
            self.root = None

    def pump(self):
        if self.root:
            self.root.update()

    def close(self):
        if self.root:
            self.root.destroy()


# ------------------------------------------------------------------------------ settings

def load_settings():
    settings = dict(DEFAULT_SETTINGS)
    try:
        with open(SETTINGS_FILE, encoding="utf-8") as f:
            settings.update({k: v for k, v in json.load(f).items() if k in DEFAULT_SETTINGS})
    except (OSError, ValueError):
        pass
    return settings


def save_settings(settings):
    try:
        with open(SETTINGS_FILE, "w", encoding="utf-8") as f:
            json.dump(settings, f, indent=1)
    except OSError as e:
        log.warning("cannot save settings: %s", e)


def lower_priority():
    """The brute forcer's threads win any contested core."""
    try:
        if os.name == "nt":
            import ctypes
            kernel32 = ctypes.windll.kernel32
            kernel32.SetPriorityClass(kernel32.GetCurrentProcess(), 0x00004000)  # BELOW_NORMAL_PRIORITY_CLASS
        else:
            os.nice(10)
    except Exception as e:
        log.warning("cannot lower priority: %s", e)


# ------------------------------------------------------------------------- a run's data

class RunData:
    """One run's CSV, read incrementally into a newest-per-bin table of (shot, frame, x, y, angle, speed).

    The filter is a dict, column -> {"min", "max", "values"} with the keys in force: a row is
    binned when every filtered column of it lies in the range and, with "values", is one of
    them. The parameters file's `filters` ({column, min, max}) start it; the tab's panel sets
    it, and --filter from text, "MarioFSpd <= 8, Phase in SWING AIR" (FILTER_GRAMMAR). Beside
    the table the facets: per column, the least and greatest value among the rows the whole
    filter passes, and, for a column the parameters file's `categorical` names, and `Sampled`
    always, how many of the rows the filter on every other column passes hold each value. A
    cell is a
    number, decimal or hex (shown in hex then; a name after the hex in parentheses, as the
    stages write Mario's action, is shown and not compared), or, in a categorical column, a
    text, which is coded in order of first appearance and shown as written; "values" of the
    filter are numbers, compared with the cell's value, or texts, compared with the cell as
    written."""

    def __init__(self, params_path=None, params=None):
        self.params_path = Path(params_path).resolve() if params_path else None
        self.params_mtime = None
        self.params = params if params is not None else self._read_params()
        self.csv_path = Path(self.params["csv"])
        self.title = self.params.get("title") or self.csv_path.name
        self.columns = [self.params.get(k, d) for k, d in (("x", "MarioZ"), ("y", "MarioX"), ("angle", "MarioFYaw"), ("speed", "MarioFSpd"))]
        self.facing = self.columns[2:]  # the arrows' direction and speed under Facing, the run's own; set_arrows chooses
        self.base_bins = [float(self.params.get(k, d)) for k, d in (("binX", 0.1), ("binY", 0.1), ("binAngle", 16), ("binSpeed", 0.1))]
        self.filter = {}
        for f in self.params.get("filters", []):  # an open bound is an absent key
            part = {k: float(f[k]) for k in ("min", "max") if k in f}
            if part:
                self.filter.setdefault(f["column"], {}).update(part)
        self.categorical = [str(c) for c in self.params.get("categorical", [])]  # filtered by value; every other column by range
        if "Sampled" not in self.categorical:  # in every CSV: 1 a row the sample period chose, 0 one the search forced
            self.categorical.append("Sampled")
        view = self.params.get("view")  # a fixed window centered on (x, y), square to its units
        self.view = {k: float(view[k]) for k in ("x", "y", "width", "height")} if view else None
        self.finished = bool(self.params.get("finished", False))
        self.reported_rows = int(self.params.get("rows", 0))
        self.dirty = False
        self.table = {}
        self.reset()

    def reset(self):
        """Forget what was read: the next poll reads the CSV from its start (the filter changed,
        or the file was rewritten). What was drawn is stale until the table refills."""
        self.dirty |= bool(self.table)
        self.table = {}
        self.offset = 0
        self.partial = b""
        self.header = None
        self.indices = None
        self.rows = 0
        self.skipped = 0
        self.bad = 0
        self.coarsened = 0
        self.bins = list(self.base_bins)
        self.error = None
        self.drained = False  # finished and nothing left to read
        self.lo = self.hi = None  # per column, the least and greatest value among the rows the whole filter passes
        self.counts = None  # per column, value -> rows holding it for a categorical column, else None
        self.counting = []  # the (index, counts) still counted
        self.overflowed = set()  # categorical columns past FACET_VALUES_CAP distinct values, ranges from then on
        self.parsers = None  # per column, how a cell becomes a value (_parsers), from the first data row
        self.codes = None  # per column, text -> code for a categorical column, else None
        self.hex = set()  # the columns written in hex, shown in hex
        self.stats_changed = True  # the facets differ from what the panel shows

    def format(self, column, value):
        """A number of the column as the CSV writes it: hex for a hex column."""
        if self.header is not None and column in self.header and self.header.index(column) in self.hex and value == int(value):
            return f"0x{int(value):08X}"
        return format_number(value)

    def facet_order(self, column):
        """The order a categorical column's values are listed in: numbers by value, then
        texts in order of first appearance (an enum's, as the search writes them)."""
        codes = self.codes[self.header.index(column)] if self.header is not None and column in self.header and self.codes else None
        def key(text):
            value = number(text)
            return (0, value, "") if value is not None else (1, (codes or {}).get(text, 0), text)
        return key

    @staticmethod
    def parse_bound(column, text):
        """A bound typed into a range box: a number, hex included; None when it is not one."""
        return number(text)

    def describe(self, column, part):
        """One column's filter as the panel's list shows it: as the grammar reads it."""
        return format_filter({column: part}, self.format)

    def set_filter_text(self, text):
        """set_filter from text; the message when the text does not parse."""
        try:
            spec = parse_filter(text)
        except ValueError as e:
            return str(e)
        return self.set_filter(spec)

    def set_filter(self, spec):
        """Replace the filter and re-read the CSV from its start. The message when it names a
        column the CSV lacks or puts a min above its max, else None (nothing happens when the
        filter is the one in force)."""
        spec = {column: {k: v for k, v in part.items() if v is not None and v != set()} for column, part in spec.items()}
        spec = {column: part for column, part in spec.items() if part}
        if self.header is not None:
            missing = [c for c in spec if c not in self.header]
            if missing:
                return f"columns not in the CSV: {', '.join(missing)} (it has {', '.join(self.header)})"
        for column, part in spec.items():
            if "min" in part and "max" in part and part["min"] > part["max"]:
                return f"{column}: the min is above the max"
        if spec == self.filter:
            return None
        self.filter = spec
        self.reset()
        return None

    def set_arrows(self, velocity):
        """What the arrows show: Mario's velocity over the ground (VELOCITY_COLUMNS), or the
        run's angle and speed columns, his facing and forward speed unless the run names
        others. Under Velocity a state with no velocity is drawn and binned by the run's
        angle column, so that his head points the way he faces (the maintainer, 2026-12-08).
        The bins are by those columns, so a change re-reads the CSV from its start, as a
        filter change does. A CSV without the columns is an error until the choice changes
        back."""
        columns = self.columns[:2] + (VELOCITY_COLUMNS if velocity else self.facing)
        if columns != self.columns:
            self.columns = columns
            self.reset()

    def _read_params(self):
        with open(self.params_path, encoding="utf-8") as f:
            params = json.load(f)
        self.params_mtime = self.params_path.stat().st_mtime
        return params

    def _reread_params(self):
        if self.params_path is None:
            return
        try:
            mtime = self.params_path.stat().st_mtime
        except OSError:
            return
        if mtime == self.params_mtime:
            return
        try:
            params = self._read_params()
        except (OSError, ValueError):
            return
        self.finished = bool(params.get("finished", False))
        self.reported_rows = int(params.get("rows", 0))

    def poll(self, max_rows=None):
        """Read what the CSV gained since the last call. True when the table changed."""
        if self.drained or self.error:
            return False
        self._reread_params()
        try:
            size = self.csv_path.stat().st_size
        except OSError:
            return False
        if size < self.offset:  # rewritten from the start
            self.reset()
        if size == self.offset:
            self.drained = self.finished
            return False
        with open(self.csv_path, "rb") as f:
            f.seek(self.offset)
            chunk = f.read()
        self.offset += len(chunk)
        data = self.partial + chunk
        cut = data.rfind(b"\n")
        if cut < 0:
            self.partial = data
            return False
        self.partial = data[cut + 1:]
        changed = self._parse(data[:cut].decode("utf-8", "replace").splitlines(), max_rows)
        self.dirty |= changed
        return changed

    def _index(self):
        # Under Velocity a state with no velocity points the way he faces: the run's facing too.
        wanted = self.columns + (self.facing[:1] if self.columns[2:] == VELOCITY_COLUMNS else [])
        names = [self.header.index(c) if c in self.header else None for c in wanted]
        missing = [c for c, i in zip(wanted, names) if i is None]
        filters = []  # (column index, least, greatest, the numbers allowed, the texts allowed; both empty: any)
        for column, part in self.filter.items():
            if column in self.header:
                values = part.get("values") or ()
                filters.append((self.header.index(column), part.get("min", -math.inf), part.get("max", math.inf),
                                frozenset(v for v in values if not isinstance(v, str)), frozenset(v for v in values if isinstance(v, str))))
            else:
                missing.append(column)
        for fixed in ("Shot", "Frame", "Sampled"):
            if fixed not in self.header:
                missing.append(fixed)
        for column in self.categorical:
            if column not in self.header and column not in missing:
                missing.append(column)
        if missing:
            self.error = f"columns not in the CSV: {', '.join(missing)} (it has {', '.join(self.header)})"
            log.error("%s: %s", self.title, self.error)
            return
        self.indices = {
            "shot": self.header.index("Shot"), "frame": self.header.index("Frame"),
            "x": names[0], "y": names[1], "angle": names[2], "speed": names[3], "filters": filters,
            "facing": names[4] if len(names) > 4 else None,  # under Velocity, the direction of a state with no velocity
        }
        self.lo = [None] * len(self.header)
        self.hi = [None] * len(self.header)
        self.ranged = False  # every column has its range once a row has passed every filter
        self.counts = [{} if name in self.categorical else None for name in self.header]
        self.counting = [(j, counts) for j, counts in enumerate(self.counts) if counts is not None]
        self.codes = [{} if name in self.categorical else None for name in self.header]
        self.parsers = None
        self.hex = set()

    def _parsers(self, row):
        """How each column's cells become values, decided on the first data row: a number as
        it is; a hex number, a name after it in parentheses allowed and shown but not compared,
        the column shown in hex from then on; or, in a column named categorical, a text, which
        gets a code in order of first appearance and is shown as written. A text anywhere else makes its rows bad, as before: categorical columns
        are declared, never inferred (ROADMAP 4.4)."""
        parsers = []
        for j, cell in enumerate(row):
            codes = self.codes[j] if j < len(self.codes) else None
            if HEX_CELL.fullmatch(cell):
                self.hex.add(j)
                parsers.append(hex_number)
            elif codes is None or number(cell) is not None:
                parsers.append(float)
            else:
                parsers.append(lambda v, codes=codes: codes.setdefault(v, float(len(codes))))
        return parsers

    def _key(self, x, y, angle, speed):
        b = self.bins
        return (math.floor(x / b[0]), math.floor(y / b[1]), math.floor(angle / b[2]), math.floor(speed / b[3]))

    def _parse(self, lines, max_rows):
        changed = False
        for row in csv.reader(lines):
            if self.header is None:
                self.header = row
                self._index()
                if self.error:
                    return False
                continue
            if max_rows is not None and self.rows >= max_rows:
                self.drained = True
                break
            self.rows += 1
            i = self.indices
            try:
                if len(row) != len(self.header):
                    raise ValueError("row length")
                if self.parsers is None:
                    self.parsers = self._parsers(row)
                values = [parse(v) for parse, v in zip(self.parsers, row)]  # every cell a number, or a categorical text's code
                shot, frame = int(values[i["shot"]]), int(values[i["frame"]])
            except (ValueError, IndexError, OverflowError):
                self.bad += 1
                continue
            failed = [j for j, low, high, numbers, texts in i["filters"]  # the filtered columns the row fails
                      if not (low <= values[j] <= high) or ((numbers or texts) and values[j] not in numbers and row[j] not in texts)] if i["filters"] else ()
            # A column's counts take the rows that pass every filter but its own, as a shop's
            # facets do: a value's count is how many of its rows the rest of the filter passes,
            # so the values checked in a column leave its own counts alone. A value seen in any
            # row is listed, at 0 when the rest of the filter passes none of its rows. A
            # column's range takes the rows that pass the whole filter, its own bounds
            # included (the maintainer, 2026-12-07): it says what is left, and so narrows with
            # the column's own filter too.
            only = failed[0] if len(failed) == 1 else None
            lo, hi = self.lo, self.hi
            if not failed:
                if self.ranged:  # every column has its range, from an earlier row that passed every filter
                    for j, v in enumerate(values):
                        if v < lo[j]:
                            lo[j] = v
                        elif v > hi[j]:
                            hi[j] = v
                else:
                    for j, v in enumerate(values):
                        if lo[j] is None or v < lo[j]:
                            lo[j] = v
                        if hi[j] is None or v > hi[j]:
                            hi[j] = v
                    self.ranged = True
            for j, counts in self.counting:
                text = row[j]
                n = counts.get(text)
                if n is None:
                    if len(counts) >= FACET_VALUES_CAP:  # too many to list: a range from here on (the loop runs on over the old list)
                        self.counts[j] = None
                        self.overflowed.add(self.header[j])
                        self.counting = [c for c in self.counting if c[0] != j]
                        continue
                    n = counts[text] = 0
                if not failed or j == only:
                    counts[text] = n + 1
            self.stats_changed = True
            if failed:
                self.skipped += 1
                continue
            x, y, angle, speed = values[i["x"]], values[i["y"]], values[i["angle"]], values[i["speed"]]
            if speed == 0 and i["facing"] is not None:  # no velocity, so no direction of his own (the game gives 0)
                angle = values[i["facing"]]  # his head points the way he faces (the maintainer, 2026-12-08)
            key = self._key(x, y, angle, speed)
            old = self.table.get(key)
            if old is None or shot >= old[0]:  # the newest shot keeps the bin, the later row within it
                self.table[key] = (shot, frame, x, y, angle, speed)
                changed = True
        return changed

    def coarsen(self, max_segments):
        """Double the bins until the table fits the segment cap; the newest block keeps each bin."""
        while max_segments > 0 and len(self.table) > max_segments:
            self.bins = [b * 2 for b in self.bins]
            merged = {}
            for row in self.table.values():
                key = self._key(row[2], row[3], row[4], row[5])
                old = merged.get(key)
                if old is None or row[0] >= old[0]:
                    merged[key] = row
            self.table = merged
            self.coarsened += 1
            self.dirty = True
            log.info("%s: %d bins over the cap of %d, bins doubled to %s", self.title, len(merged), max_segments, self.bins)

    def facets(self):
        """Per CSV column, in the CSV's order: (name, value -> rows holding it that pass the
        filter on every other column, or None past FACET_VALUES_CAP distinct values, the least
        and the greatest value among the rows that pass the whole filter)."""
        if self.header is None or self.counts is None:
            return []
        lo = self.lo or [None] * len(self.header)
        hi = self.hi or [None] * len(self.header)
        return [(name, self.counts[j], lo[j], hi[j]) for j, name in enumerate(self.header)]

    def arrays(self):
        import numpy as np
        if not self.table:
            return None
        rows = np.array(list(self.table.values()), dtype=float)
        return rows[:, 0], rows[:, 1], rows[:, 2], rows[:, 3], rows[:, 4], rows[:, 5]

    def status(self):
        parts = [f"{self.rows} rows", f"{len(self.table)} drawn"]
        if self.skipped:
            parts.append(f"{self.skipped} filtered")
        if self.bad:
            parts.append(f"{self.bad} unreadable")
        if self.coarsened:
            parts.append(f"bins x{2 ** self.coarsened}")
        if self.filter:
            parts.append(f"filter {format_filter(self.filter, self.format)}")
        parts.append("finished" if self.finished else "running")
        if self.error:
            parts.append(self.error)
        return ", ".join(parts)


# ----------------------------------------------------------------------------- the plot

class Plot:
    """The R script's vector field: an arrow per bin (viewer_shared.Arrows) from behind the
    block along the tab's angle column, its length set by the speed column (Mario's facing
    and forward speed, or his velocity over the ground, as the window's Arrows buttons
    choose) and the window's arrow length, its color the shot
    that found it (orange for the oldest, green for the newest; one shot alone is all newest,
    so green) and its alpha the frame (late frames fade). The plot shows the level from
    above (the maintainer, 2026-12-09): the run's y column, MarioX by default, across, -x on
    the left, and its x column, MarioZ by default, down, -z at the top (Arrows). That is the
    plot as it was until then, turned a quarter turn clockwise. It is a change of the viewer
    alone: a run's parameters, its fixed view among them, keep their x and y. The plot is
    square to its units under the equal scale, and always under a run's fixed view.

    The view is set at a plot's first draw, and after that only at a draw with autoscale (the
    maintainer, 2026-12-07): to the run's fixed view when it has one, else fitted to the
    arrows. A draw without autoscale leaves the view as a zoom or a pan left it."""

    def __init__(self, figure):
        self.figure = figure
        self.axes = figure.add_subplot()
        self.arrows = Arrows(self.axes)
        self.scaled = False  # the view has been set once: to the fixed view, or fitted to arrows
        from matplotlib.colors import LinearSegmentedColormap
        self.cmap = LinearSegmentedColormap.from_list("progress", ["darkorange", "darkgreen"])

    def draw(self, data, autoscale=True, equal=True, length=ARROW_LENGTH):
        arrays = data.arrays()
        self.axes.set_title(f"{data.title}\n{data.status()}", fontsize=9)
        self.axes.set_xlabel(data.columns[1])  # the run's y across and its x down (the class's text)
        self.axes.set_ylabel(data.columns[0])
        rescale = autoscale or not self.scaled
        if data.view is not None:
            if rescale:
                view = data.view
                self.axes.set_xlim(view["y"] - view["height"] / 2, view["y"] + view["height"] / 2)
                self.axes.set_ylim(bottom=view["x"] + view["width"] / 2, top=view["x"] - view["width"] / 2)  # the larger value at the bottom (Arrows)
                self.arrows.view_set()  # the zoom is counted from it
                self.scaled = True
            self.axes.set_aspect("equal", adjustable="box")
        else:
            set_equal_scale(self.axes, equal)
        if arrays is None:
            self.arrows.clear()  # the table emptied (a filter, a rewritten CSV): what was drawn goes
            return
        shot, frame, down, across, angle, speed = arrays  # the run's x column is drawn down, its y across
        shot_span = max(float(shot.max() - shot.min()), 1.0)
        frame_span = max(float(frame.max() - frame.min()), 1.0)
        colors = self.cmap(1.0 - (shot.max() - shot) / shot_span)  # measured from the newest shot: one shot alone is green
        colors[:, 3] = 1.0 - 0.8 * (frame - frame.min()) / frame_span
        fit = rescale and data.view is None  # a fixed view is never fitted to the arrows
        self.arrows.draw(across, down, angle, speed, colors, fit, length)
        self.scaled |= fit


def render_once(params_path, csv_path, out, rows, filter_text, settings, categorical=None):
    import matplotlib
    matplotlib.use("Agg")
    from matplotlib.figure import Figure
    if params_path:
        data = RunData(params_path)
    else:
        data = RunData(params={"csv": csv_path, "title": Path(csv_path).name, "finished": True, "categorical": categorical or []})
    if filter_text is not None:
        error = data.set_filter_text(filter_text)
        if error:
            raise SystemExit(error)
    data.poll(max_rows=rows)
    if data.error:
        raise SystemExit(data.error)
    data.coarsen(int(settings["maxSegments"]))
    figure = Figure(figsize=(10, 8), dpi=100)
    Plot(figure).draw(data)
    out = Path(out) if out else data.csv_path.with_suffix(".png")
    figure.savefig(str(out))
    print(f"{out}: {data.status()}")


def follow_headless(params_path):
    """Tail a run with no window: the window's polling, binning and redraw schedule on the Agg
    backend, fixed defaults rather than the settings file so runs compare, a PNG at the end
    and a summary of the cost beside the parameters file (ROADMAP 4.10)."""
    import matplotlib
    matplotlib.use("Agg")
    from matplotlib.backends.backend_agg import FigureCanvasAgg
    from matplotlib.figure import Figure
    refresh = float(DEFAULT_SETTINGS["refreshSeconds"])
    cap = int(DEFAULT_SETTINGS["maxSegments"])
    data = RunData(params_path)
    figure = Figure(figsize=(10, 8), dpi=100)
    canvas = FigureCanvasAgg(figure)
    plot = Plot(figure)
    started = time.time()
    last_growth = started
    ticks = redraws = 0
    redraw_total = redraw_max = 0.0
    interval = refresh
    while True:
        ticks += 1
        if data.poll():
            data.coarsen(cap)
            last_growth = time.time()
        if data.dirty:
            began = time.perf_counter()
            plot.draw(data)
            canvas.draw()  # the render the window's canvas does
            took = time.perf_counter() - began
            data.dirty = False
            redraws += 1
            redraw_total += took
            redraw_max = max(redraw_max, took)
            interval = next_interval(refresh, took)
        if data.drained or data.error:
            break
        if time.time() - last_growth > IDLE_LIMIT_SECONDS:
            log.warning("%s: no rows for %d s and no finished flag; stopping", data.title, IDLE_LIMIT_SECONDS)
            break
        time.sleep(interval)
    png = data.params_path.with_name(data.params_path.stem + ".png")
    figure.savefig(str(png))
    summary = {
        "cpuSeconds": round(time.process_time(), 3),
        "wallSeconds": round(time.time() - started, 3),
        "ticks": ticks,
        "redraws": redraws,
        "maxRedrawMs": round(redraw_max * 1000.0, 1),
        "meanRedrawMs": round(redraw_total / redraws * 1000.0, 1) if redraws else 0.0,
        "rows": data.rows,
        "drawn": len(data.table),
        "coarsened": data.coarsened,
        "finished": data.finished,
        "error": data.error,
        "png": str(png),
    }
    summary_path = data.params_path.with_name(data.params_path.stem + ".summary.json")
    with open(summary_path, "w", encoding="utf-8") as f:
        json.dump(summary, f, indent=1)
    log.info("headless %s: %s", data.title, summary)
    print(json.dumps(summary))


# ------------------------------------------------------------------------- the window

def claim_port(port):
    """The listening socket if this is the first viewer, else None."""
    sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        if os.name == "nt":
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_EXCLUSIVEADDRUSE, 1)
        else:
            sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)  # a closed viewer's TIME_WAIT must not block the next; a listening one still does
        sock.bind(("127.0.0.1", port))
        sock.listen(8)
        return sock
    except OSError:
        sock.close()
        return None


def forward(port, params_path):
    """Hand a run to the viewer that owns the port. True when it took it."""
    try:
        with socket.create_connection(("127.0.0.1", port), timeout=2) as sock:
            sock.sendall(str(Path(params_path).resolve()).encode("utf-8") + b"\n")
        return True
    except OSError as e:
        log.warning("no viewer on port %d took the run: %s", port, e)
        return False


class RunTab:
    def __init__(self, notebook, data, on_filter, show_filters):
        import tkinter as tk
        from tkinter import ttk
        from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg, NavigationToolbar2Tk
        from matplotlib.figure import Figure
        self.data = data
        self.frame = tk.Frame(notebook)
        self.paned = ttk.PanedWindow(self.frame, orient=tk.HORIZONTAL)  # the panel beside the plot, a sash between
        self.paned.pack(fill=tk.BOTH, expand=True)
        self.panel = FilterPanel(self.paned, data, lambda spec: on_filter(self, spec), FILTER_GROUPS)
        plot = tk.Frame(self.paned)
        self.paned.add(plot, weight=1)
        self.show_filters(show_filters)
        figure = Figure(figsize=(9, 7), dpi=100)
        self.canvas = FigureCanvasTkAgg(figure, master=plot)
        redraw_when_resized(self.canvas)
        NavigationToolbar2Tk(self.canvas, plot)
        self.canvas.get_tk_widget().pack(fill=tk.BOTH, expand=True)
        self.plot = Plot(figure)
        self.drawn = False
        self.last_redraw = 0.0

    def draw(self, autoscale, equal, length):
        began = time.perf_counter()
        self.plot.draw(self.data, autoscale, equal, length)
        self.canvas.draw()
        self.last_redraw = time.perf_counter() - began
        self.data.dirty = False
        self.drawn = True

    def show_filters(self, show):
        panes = self.paned.panes()
        if show and str(self.panel.frame) not in panes:
            self.paned.insert(0, self.panel.frame, weight=0)
        elif not show and str(self.panel.frame) in panes:
            self.paned.forget(self.panel.frame)


class Viewer:
    def __init__(self, settings, server):
        import tkinter as tk
        from tkinter import ttk
        self.settings = settings
        self.server = server
        self.root = tk.Tk()
        self.root.title("TASFW scattershot viewer")
        self.root.geometry("1000x820")
        self.notebook = ttk.Notebook(self.root)
        self.notebook.pack(fill=tk.BOTH, expand=True)
        bar = tk.Frame(self.root)
        bar.pack(fill=tk.X)
        tk.Label(bar, text="Refresh (s)").pack(side=tk.LEFT, padx=(8, 2))
        self.refresh = tk.DoubleVar(value=float(settings["refreshSeconds"]))
        tk.Spinbox(bar, from_=0.5, to=600, increment=0.5, width=6, textvariable=self.refresh, command=self.save).pack(side=tk.LEFT)
        self.cost = tk.Label(bar, text="viewer CPU: measuring", anchor="w")  # what the viewer costs, measured
        self.cost.pack(side=tk.LEFT, padx=(6, 8))
        self.autoscale = tk.BooleanVar(value=True)
        tk.Checkbutton(bar, text="Autoscale", variable=self.autoscale, command=self.autoscale_changed).pack(side=tk.LEFT, padx=8)
        self.equal = tk.BooleanVar(value=True)  # ticked at every start, as Autoscale is
        tk.Checkbutton(bar, text="Equal scale", variable=self.equal, command=self.equal_changed).pack(side=tk.LEFT, padx=(0, 8))
        self.arrow_length = ArrowLength(bar, self.length_changed, lambda text: self.status.config(text=text))  # 0.5 at every start
        self.arrow_length.frame.pack(side=tk.LEFT, padx=(0, 8))
        self.arrow_source = ArrowSource(bar, self.arrows_changed)  # Facing at every start
        self.arrow_source.frame.pack(side=tk.LEFT, padx=(0, 8))
        self.show_filters = tk.BooleanVar(value=bool(settings["showFilters"]))
        tk.Checkbutton(bar, text="Filters", variable=self.show_filters, command=self.toggle_filters).pack(side=tk.LEFT, padx=(0, 8))
        tk.Button(bar, text="Close tab", command=self.close_tab).pack(side=tk.LEFT, padx=(0, 8))
        self.status = tk.Label(bar, text="", anchor="w")
        self.status.pack(side=tk.LEFT, fill=tk.X, expand=True)
        self.root.bind("<Control-w>", lambda event: self.close_tab())
        self.notebook.bind("<Button-2>", self.close_tab_under_pointer)  # the middle button on a tab's header
        for wheel in ("<MouseWheel>", "<Button-4>", "<Button-5>"):  # Windows and macOS, then X11
            self.root.bind_all(wheel, self.wheel)
        self.tabs = []
        self.cpu_samples = collections.deque()  # (wall, process CPU) per tick: the measured share over the last COST_WINDOW_SECONDS
        self.incoming = queue.Queue()
        if server:
            threading.Thread(target=self.accept_loop, daemon=True).start()
        self.notebook.bind("<<NotebookTabChanged>>", lambda event: self.redraw_current())
        self.root.protocol("WM_DELETE_WINDOW", self.quit)
        self.root.after(200, self.drain_incoming)
        self.root.after(200, self.tick)

    def run(self, params_path):
        self.open_tab(params_path)
        self.root.mainloop()

    def open_tab(self, params_path):
        try:
            data = RunData(params_path)
        except (OSError, ValueError, KeyError) as e:
            log.error("cannot open %s: %s", params_path, e)
            self.status.config(text=f"cannot open {params_path}: {e}")
            return
        data.set_arrows(self.arrow_source.velocity)  # nothing read yet: this only names the columns
        tab = RunTab(self.notebook, data, self.apply_filter, self.show_filters.get())
        self.tabs.append(tab)
        self.notebook.add(tab.frame, text=data.title)
        self.notebook.select(tab.frame)
        log.info("tab: %s (%s)", data.title, data.csv_path)

    def current(self):
        selected = self.notebook.select()
        for tab in self.tabs:
            if str(tab.frame) == selected:
                return tab
        return None

    def close_tab(self, tab=None):
        """Drop a tab (the selected one by default): the window stays for the next run."""
        tab = tab or self.current()
        if tab is None:
            return
        self.notebook.forget(tab.frame)
        self.tabs.remove(tab)
        tab.frame.destroy()
        log.info("closed tab: %s", tab.data.title)
        if self.tabs:
            self.redraw_current()
        else:
            self.status.config(text="no runs open; the next run's launch adds a tab")

    def close_tab_under_pointer(self, event):
        try:
            index = self.notebook.index("@%d,%d" % (event.x, event.y))
        except Exception:  # not on a tab header
            return
        frame = self.notebook.tabs()[index]
        for tab in self.tabs:
            if str(tab.frame) == frame:
                self.close_tab(tab)
                return

    def redraw_current(self):
        tab = self.current()
        if tab and (tab.data.dirty or not tab.drawn):
            tab.draw(self.autoscale.get(), self.equal.get(), self.arrow_length.value)
        if tab:
            self.status.config(text=tab.data.status())
            if tab.data.stats_changed:
                tab.data.stats_changed = False
                tab.panel.refresh()

    def apply_filter(self, tab, spec):
        """A tab's panel changed its filter: re-read the CSV under it now. The message when the
        filter is refused, else None."""
        error = tab.data.set_filter(spec)
        if error:
            log.warning("%s: %s", tab.data.title, error)
            return error
        self.read_again(tab, "under the filter")
        log.info("%s: filter '%s'", tab.data.title, format_filter(tab.data.filter, tab.data.format))
        return None

    def arrows_changed(self, velocity):
        """The Arrows buttons changed: every tab reads its CSV again, binned by the new
        direction and speed. The selected tab reads it now, the others at the next tick."""
        for tab in self.tabs:
            tab.data.set_arrows(velocity)
        tab = self.current()
        if tab:
            self.read_again(tab, "for its arrows by " + ("velocity" if velocity else "facing"))
        log.info("arrows by %s", "velocity" if velocity else "facing")

    def read_again(self, tab, why):
        """Read a tab's CSV from its start now, after a change that reset it, and redraw it."""
        self.status.config(text=f"reading {tab.data.csv_path.name} from its start {why}")
        self.root.update_idletasks()
        if tab.data.poll():
            tab.data.coarsen(int(self.settings["maxSegments"]))
        self.redraw_current()

    def equal_changed(self):
        """The Equal scale box changed: every tab is drawn again, the selected one now and each
        other one when it is selected."""
        for tab in self.tabs:
            tab.drawn = False
        self.redraw_current()

    def length_changed(self, length):
        """The arrow length changed: every tab is drawn again at it, as for a change of Equal
        scale. With Autoscale ticked the redraw sets the view, as every redraw does."""
        for tab in self.tabs:
            tab.drawn = False
        self.redraw_current()

    def autoscale_changed(self):
        """The Autoscale box changed. Ticked, every tab is drawn again and so gets its view
        back, the selected one now and each other one when it is selected: a finished run has
        no later redraw that would do it. Unticked, nothing is drawn: the view stays."""
        if self.autoscale.get():
            for tab in self.tabs:
                tab.drawn = False
            self.redraw_current()

    def toggle_filters(self):
        for tab in self.tabs:
            tab.show_filters(self.show_filters.get())
        self.save()

    def wheel(self, event):
        tab = self.current()
        if tab and tab.panel.contains(event.x_root, event.y_root):
            tab.panel.scroll(event)

    def tick(self):
        cap = int(self.settings["maxSegments"])
        for tab in self.tabs:
            if tab.data.poll():
                tab.data.coarsen(cap)
        self.redraw_current()
        now = time.time()
        self.cpu_samples.append((now, time.process_time()))
        while len(self.cpu_samples) > 2 and self.cpu_samples[0][0] < now - COST_WINDOW_SECONDS:
            self.cpu_samples.popleft()
        self.update_cost()
        self.root.after(int(self.interval() * 1000), self.tick)

    def interval(self):
        """The wait before the next tick: the refresh setting, stretched by the selected tab's
        last redraw so that a big tab redraws less often, not more expensively."""
        try:
            seconds = max(0.5, float(self.refresh.get()))
        except Exception:  # the spinbox mid-edit
            seconds = float(DEFAULT_SETTINGS["refreshSeconds"])
        tab = self.current()
        if tab:
            seconds = next_interval(seconds, tab.last_redraw)
        return seconds

    def update_cost(self):
        """Next to the refresh rate: what the viewer costs, this process's CPU over the last
        COST_WINDOW_SECONDS as a share of one core and of the machine. The CPU clock ticks in
        15.6 ms steps on Windows, a resolution of about 0.05% of one core over the window."""
        if len(self.cpu_samples) < 2:
            return
        (wall0, cpu0), (wall1, cpu1) = self.cpu_samples[0], self.cpu_samples[-1]
        if wall1 <= wall0:
            return
        cpus = os.cpu_count() or 1
        measured = (cpu1 - cpu0) / (wall1 - wall0) * 100.0
        self.cost.config(text="viewer CPU: %.1f%% of one core, %.2f%% of %d (last %.0f s)"
                         % (measured, measured / cpus, cpus, wall1 - wall0))

    def accept_loop(self):
        while True:
            try:
                connection, _ = self.server.accept()
            except OSError:
                return
            with connection:
                data = b""
                while not data.endswith(b"\n") and len(data) < 65536:
                    more = connection.recv(4096)
                    if not more:
                        break
                    data += more
            path = data.decode("utf-8", "replace").strip()
            if path:
                self.incoming.put(path)

    def drain_incoming(self):
        while True:
            try:
                path = self.incoming.get_nowait()
            except queue.Empty:
                break
            self.open_tab(path)
        self.root.after(200, self.drain_incoming)

    def save(self):
        try:
            self.settings["refreshSeconds"] = float(self.refresh.get())
        except (ValueError, TypeError):
            return
        self.settings["showFilters"] = bool(self.show_filters.get())
        save_settings(self.settings)

    def quit(self):
        self.save()
        if self.server:
            try:
                self.server.close()
            except OSError:
                pass
        self.root.destroy()


# ---------------------------------------------------------------------------------- main

def main():
    parser = argparse.ArgumentParser(description="The scattershot viewer: a live plot of a run's CSV, one tab per run.")
    parser.add_argument("params", nargs="?", help="the run's parameters file, written by the search beside its CSV")
    parser.add_argument("--once", action="store_true", help="render one PNG headless and exit")
    parser.add_argument("--csv", help="with --once: the CSV to render when there is no parameters file")
    parser.add_argument("--out", help="with --once: the PNG to write (default: the CSV's name with .png)")
    parser.add_argument("--rows", type=int, help="with --once: read at most this many rows")
    parser.add_argument("--filter", metavar="TERMS",
                        help="with --once: the filter box's text in place of the parameters file's filters, "
                             "such as 'MarioFSpd <= 8, Phase == SWING'; " + FILTER_GRAMMAR)
    parser.add_argument("--categorical", metavar="COLUMNS",
                        help="with --once --csv: the columns filtered by value, comma-separated, as a parameters "
                             "file's categorical list; a column holding text must be one of them")
    args = parser.parse_args()

    LOG_FILE.parent.mkdir(exist_ok=True)
    logging.basicConfig(filename=str(LOG_FILE), level=logging.INFO, format="%(asctime)s %(levelname)s %(message)s")
    settings = load_settings()
    if args.once:
        if not args.params and not args.csv:
            parser.error("--once needs a parameters file or --csv")
        bootstrap(windowed=False)
        render_once(args.params, args.csv, args.out, args.rows, args.filter, settings,
                    [c.strip() for c in args.categorical.split(",") if c.strip()] if args.categorical else None)
        return
    if not args.params:
        parser.error("a parameters file is needed (or --once --csv <file>)")
    if os.environ.get("TASFW_VISUALIZER_HEADLESS"):
        bootstrap(windowed=False)
        lower_priority()
        follow_headless(args.params)
        return

    bootstrap(windowed=True)
    lower_priority()
    port = int(settings["port"])
    server = claim_port(port)
    if server is None:
        if forward(port, args.params):
            log.info("handed %s to the viewer on port %d", args.params, port)
            return
        server = claim_port(port)  # the viewer went away meanwhile
        if server is None:
            log.warning("port %d is taken by something else; this viewer takes no later runs", port)
    Viewer(settings, server).run(args.params)


if __name__ == "__main__":
    try:
        main()
    except SystemExit:
        raise
    except Exception:
        log.exception("the viewer failed")
        raise
