#!/usr/bin/env python3
"""The solutions database (ROADMAP 4.7; docs/solutions-database.md).

Publishes an ending run's squish cancels into the store, opens the store in DuckDB, and
makes a squish cancel's movie from its row. The store is a folder of Parquet files that
DuckDB reads where they are. It moves to Cloudflare R2 later (the design's build order);
for now it is a folder on a disk.

    python scripts/sc_db.py publish <output directory or run manifest> [--store <folder>] [--inputs stored|none] [--by <name>] [--yes]
    python scripts/sc_db.py sql [--store <folder>] [<query>]
    python scripts/sc_db.py m64 <run> <ordinal> -o <out.m64> [--store <folder>] [--exe <bitfs-turn>] [--config <file>]

publish reads the run manifest bitfs-turn writes beside a stage's solutions
(solutions/<stage>.run.json), checks the run, the binary that made it among the checks: it
has to be the official build of its commit, CI's, from the commit's release. It builds the
run's input tree, writes the run's rows, tree and run row as Parquet, shows what it is
about to add and asks, then adds the files to the store's manifest. sql prints the
statements that open the store in DuckDB, or runs a query after them. m64 makes a row's
movie: from a run that stores its inputs it joins the row's inputs from the run's tree and
has bitfs-turn play them on the game, compare the state with the row's and write the movie
(--export-row). From a run that does not, it makes the run again with the run's official
build (--export-solution), checks the row's squish cancel against the row, and keeps the
rerun's solutions in analysis/reruns/<run>/ for the run's other movies.

The store is --store, else the environment variable SC_DB_STORE. The tool runs in its own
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

ROOT = Path(__file__).resolve().parent.parent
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
ROW_GROUP_ROWS = 122880
R2_DOLLARS_PER_GB_MONTH = 0.015  # R2's Standard class, past its free 10 GB (docs/solutions-database.md, "Growth")
R2_FREE_GB = 10

# The squish cancels' table (docs/solutions-database.md, "A row"): each column's name,
# type, unit and meaning, and whether its values are categories (the database viewer's
# checkboxes). The ending's metrics keep their names, and each number has the game's own
# type. A column is never renamed and never changes type or meaning; a new one goes at the
# end.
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
    ("leaveCUp", "bool", "", "whether C-up was held on the input that made the departure frame", True),
    ("quickturn", "bool", "", "whether the leave walked from a stop and went to idle on the next frame", True),
    ("leaveEdgeDistance", "float32", "units", "Mario's distance from the top's nearest edge when he left", False),
    ("strainBackFrames", "int8", "frames", "frames after the departure with the pyramid his platform again while he is in the air", True),
    ("nutLandings", "int8", "", "landings on the platform after the departure", True),
    ("deterministic", "bool", "", "whether the run was made in the search's deterministic mode, so it can be made again from its seed", True),
    ("inputsStored", "bool", "", "whether the row's inputs are in the store", True),
    ("inputsParent", "uint32", "", "the row's parent node in its run's input tree", False),
    ("inputsTail", "binary", "", "the row's own last frames of input, after its parent node's, 4 bytes a frame as in an .m64 file", False),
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
    ("seconds", "float64", "s", "the stage's wall time", False),
    ("frameAdvances", "int64", "", "the frames the stage advanced, over every thread", False),
    ("sweep", "string", "", "the sweep the run belongs to; empty until sweeps exist", False),
    ("mode", "string", "", "pipeline or targeted; empty until the targeted mode exists", False),
    ("publishedBy", "string", "", "who published it", False),
    ("publishedAt", "string", "", "when, UTC", False),
    ("retracted", "bool", "", "whether it was withdrawn", True),
]

# The input trees (docs/solutions-database.md, "The input tree's table").
INPUTS = [
    ("run", "string", "", "whose tree", False),
    ("node", "uint32", "", "the node's number in its run's tree, from 1; node 0 is the root, the run's start frame", False),
    ("parent", "uint32", "", "the parent node's number, 0 for the root", False),
    ("start", "uint16", "frames", "how many frames after the run's start frame this node's frames begin", False),
    ("frames", "binary", "", "the frames the node adds to its parent, 4 bytes a frame as in an .m64 file", False),
]

TABLES = {"squish_cancels": SQUISH_CANCELS, "runs": RUNS, "inputs": INPUTS}

# The columns the squish_cancels view adds to the table's own. The setup's come from the
# names of the folders its files are in, and the database viewer lists them as categories.
# Each numbered kind gets a column with its names beside it, <column>Name, from schema.json.
SETUP_COLUMNS = {"pyramid": "SMALLINT", "corner": "TINYINT", "edge": "VARCHAR"}
NAMED_COLUMNS = ["approach", "leaveAction"]

# The columns' types as DuckDB names them.
DUCKDB_TYPES = {"string": "VARCHAR", "binary": "BLOB", "bool": "BOOLEAN", "int8": "TINYINT", "int16": "SMALLINT", "int32": "INTEGER",
                "int64": "BIGINT", "uint16": "USMALLINT", "uint32": "UINTEGER", "float32": "FLOAT", "float64": "DOUBLE",
                "list<uint32>": "UINTEGER[]"}

# The row's state that bitfs-turn --export-row compares with the game's, bit for bit.
EXPORT_STATE = ["squishFrame", "marioX", "marioY", "marioZ", "fSpd", "ySpeed", "faceYaw", "pyraNormX", "pyraNormY", "pyraNormZ"]


# --- the tool's own environment ---------------------------------------------------------

def bootstrap(script=None, modules=()):
    """Return if the packages import, DuckDB 2 among them, and the modules the calling script
    needs besides; else make scripts/.sc_db-venv, or install what its requirements gained,
    and run the script (this one unless another is named) again from it. The database viewer
    (analysis/db_viewer.py) runs in this environment too."""
    script = Path(script or __file__).resolve()
    try:
        import importlib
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
        raise SystemExit(f"{script.name} needs duckdb 2, pyarrow and numpy{''.join(', ' + m for m in modules)} "
                         "(SC_DB_NO_BOOTSTRAP is set, so nothing is installed)")
    python = VENV / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
    requirements = REQUIREMENTS.read_text(encoding="utf-8")
    installed = VENV / "requirements.installed"  # what pip last installed; a start with the same file skips pip
    current = python.exists() and installed.exists() and installed.read_text(encoding="utf-8") == requirements
    if current and Path(sys.prefix).resolve() == VENV.resolve():
        raise SystemExit(f"{VENV} lacks its packages; delete it and start {script.name} again")
    if not current:
        if not python.exists():
            if sys.version_info < (3, 11):
                raise SystemExit(f"{script.name} makes its environment with the Python it is started with, and DuckDB 2 needs 3.11 or later; "
                                 f"start it once with a newer one (on Windows: py -3.12 {script.relative_to(ROOT).as_posix()} ...)")
            print(f"{script.name}: making its environment, {VENV} (first start only)", file=sys.stderr)
            subprocess.run([sys.executable, "-m", "venv", str(VENV)], check=True)
        subprocess.run([str(python), "-m", "pip", "install", "--quiet", "--disable-pip-version-check", "-r", str(REQUIREMENTS)], check=True)
        installed.write_text(requirements, encoding="utf-8")
    raise SystemExit(subprocess.call([str(python), str(script)] + sys.argv[1:]))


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


def official_build(commit):
    """The official build of a commit: bitfs-turn.exe from the commit's release, downloaded
    once into build/releases/<commit>/. None when the commit has no release."""
    exe = BUILDS / commit / OFFICIAL_EXE
    if not exe.exists():
        import urllib.error
        import urllib.request
        url = f"{OFFICIAL_RELEASES}/bitfs-turn-{commit}/{OFFICIAL_EXE}"
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "sc_db"}), timeout=120) as response:
                data = response.read()
        except urllib.error.HTTPError as error:
            if error.code == 404:
                return None
            raise SystemExit(f"cannot download the official build, {url}: {error}")
        except urllib.error.URLError as error:
            raise SystemExit(f"cannot download the official build, {url}: {error.reason}")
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


# --- the store ------------------------------------------------------------------------------

class Store:
    """The store's folder: its manifest, which lists the files that are live in each table,
    and its schema (docs/solutions-database.md, "The store")."""

    def __init__(self, location):
        if not location:
            raise SystemExit("no store: give --store <folder> or set SC_DB_STORE")
        if "://" in location:
            raise SystemExit(f"{location}: only a folder can be the store for now; the store on R2 comes later (the design's build order)")
        self.root = Path(location).resolve()

    def manifest(self):
        path = self.root / "manifest.json"
        if not path.exists():
            return {"store": 1, "tables": {name: [] for name in TABLES}}
        return json.loads(path.read_text(encoding="utf-8"))

    def schema(self):
        path = self.root / "schema.json"
        return json.loads(path.read_text(encoding="utf-8")) if path.exists() else {"tables": {}, "names": {}}

    def write_json(self, name, value):
        """A small file of the store, replaced whole: a reader sees it before or after, never
        half written."""
        path = self.root / name
        temporary = path.with_name(path.name + ".tmp")
        temporary.write_text(json.dumps(value, indent=1) + "\n", encoding="utf-8")
        os.replace(temporary, path)

    def size(self):
        """The store's bytes: every file in its folder but a publish's staging."""
        if not self.root.exists():
            return 0
        return sum(path.stat().st_size for path in self.root.rglob("*")
                   if path.is_file() and not path.relative_to(self.root).parts[0].startswith(".staging-"))

    def published_runs(self):
        return {run for entry in self.manifest()["tables"].get("runs", []) for run in entry["runs"]}

    def open_statements(self):
        """What opens the store in DuckDB: a view over each table's live files."""
        manifest = self.manifest()
        names = self.schema().get("names", {})

        def source(table, options=""):
            # The table's live files; with none, as when no run stores its inputs, no rows
            # but the table's columns.
            paths = [(self.root / entry["path"]).as_posix() for entry in manifest["tables"].get(table, [])]
            if not paths:
                columns = ", ".join(f"NULL::{DUCKDB_TYPES[kind]} AS {name}" for name, kind, _, _, _ in TABLES[table])
                return f"(SELECT {columns} WHERE false)"
            files = ", ".join("'" + path.replace("'", "''") + "'" for path in paths)
            return f"read_parquet([{files}], union_by_name = true{options})"

        def case(column, table):
            if not table:
                return f"NULL::VARCHAR AS {column}Name"
            whens = " ".join(f"WHEN {int(value)} THEN '{name}'" for value, name in sorted(table.items(), key=lambda item: int(item[0])))
            return f"CASE {column} {whens} END AS {column}Name"

        if not manifest["tables"].get("runs"):
            return None
        hive_types = ", ".join(f"'{column}': {kind}" for column, kind in SETUP_COLUMNS.items())
        statements = [
            f"-- The solutions database at {self.root.as_posix()} (docs/solutions-database.md, \"Filtering\").",
            "SET parquet_metadata_cache = true;",
            f"CREATE OR REPLACE VIEW runs AS SELECT * FROM {source('runs')};",
            "CREATE OR REPLACE VIEW squish_cancels AS SELECT *, "
            + ", ".join(case(column, names.get(column)) for column in NAMED_COLUMNS)
            + " FROM " + source("squish_cancels", f", hive_partitioning = true, hive_types = {{{hive_types}}}")
            + ";",
            f"CREATE OR REPLACE VIEW inputs AS SELECT * FROM {source('inputs')};",
        ]
        return "\n".join(statements)

    def connect(self):
        import duckdb
        statements = self.open_statements()
        if statements is None:
            raise SystemExit(f"the store at {self.root} has no runs yet")
        connection = duckdb.connect()
        connection.execute(statements)
        return connection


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
    if not solutions.exists() or sha256_file(solutions) != manifest["solutions"]["sha256"]:
        refuse(f"{solutions} is not the solutions file the run wrote: it is gone or has changed since")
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

    if manifest.get("resource") != "game" and not manifest.get("replayedOnGame"):
        refuse("the stage ran on the corner and its solutions were not replayed on the game")
    if inputs_mode == "none" and not manifest.get("deterministic"):
        refuse("--inputs none leaves no way back to the movies of a run that is not deterministic")
    return relative


def collect_rows(manifest, solutions_file):
    """The run's squish cancels as typed columns and their inputs as bytes, read from its
    solutions file, every refusal checked on the way."""
    import numpy as np

    start_frame = manifest["startFrame"]
    metric_columns = [c for c in SQUISH_CANCELS if c[0] not in
                      ("run", "ordinal", "pushes", "pushCount", "pushShortest", "pushLongest", "placementsPlayed", "deterministic", "inputsStored", "inputsParent", "inputsTail")]
    known = {c[0] for c in metric_columns}
    values = {c[0]: [] for c in metric_columns}
    inputs = []

    def take(solution):
        ordinal = len(inputs)
        frames = solution.get("frames", [])
        metrics = solution.get("metrics", {})
        unknown = set(metrics) - known
        if unknown:
            refuse(f"solution {ordinal} has metrics with no column in sc_db.py: {', '.join(sorted(unknown))}")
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
    return columns, inputs


def typed_column(name, kind, values):
    """A metric's values in the column's type, refusing any the type does not hold exactly."""
    import numpy as np
    present = [v for v in values if v is not None]
    if kind in ("float32", "float64"):
        doubles = np.asarray(present, dtype=np.float64)
        if kind == "float32" and not np.array_equal(doubles.astype(np.float32).astype(np.float64), doubles, equal_nan=True):
            refuse(f"metric {name} has values that are not 32-bit floats, which the game's numbers are")
        return values
    limits = {"int8": (-2 ** 7, 2 ** 7 - 1), "int16": (-2 ** 15, 2 ** 15 - 1), "int32": (-2 ** 31, 2 ** 31 - 1), "uint32": (0, 2 ** 32 - 1), "bool": (0, 1)}[kind]
    out = []
    for v in values:
        if v is None:
            out.append(None)
            continue
        if v != int(v) or not limits[0] <= int(v) <= limits[1]:
            refuse(f"metric {name} has the value {v}, which a {kind} does not hold")
        out.append(bool(v) if kind == "bool" else int(v))
    return out


def balanced_order(columns):
    """The rows' order in a file: a Morton order over the normal's x and z on the squish's
    frame, the place along the squish edge, the speed and the facing. Each column is ranked
    and cut into 64 equal parts, so each has an equal share of the order and a filter on any
    of them skips row groups (docs/solutions-database.md, "Filtering 102 million rows")."""
    import numpy as np
    count = len(columns[0])
    key = np.zeros(count, dtype=np.uint64)
    for k, values in enumerate(columns):
        numbers = np.asarray([np.nan if v is None else v for v in values], dtype=np.float64)
        ranks = np.empty(count, dtype=np.int64)
        ranks[np.argsort(numbers, kind="stable")] = np.arange(count)
        part = (ranks * 64 // max(count, 1)).astype(np.uint64)
        for bit in range(6):
            key |= ((part >> np.uint64(bit)) & np.uint64(1)) << np.uint64(5 * bit + k)
    return np.argsort(key, kind="stable")


def arrow_type(kind):
    import pyarrow as pa
    return {"string": pa.string(), "binary": pa.binary(), "bool": pa.bool_(), "int8": pa.int8(), "int16": pa.int16(), "int32": pa.int32(),
            "int64": pa.int64(), "uint16": pa.uint16(), "uint32": pa.uint32(), "float32": pa.float32(), "float64": pa.float64(),
            "list<uint32>": pa.list_(pa.uint32())}[kind]


def write_table(path, table_columns, data, runs, order=None):
    """One of the store's Parquet files: zstd at level 9, the floats byte-stream-split, row
    groups of 122,880 rows, and in its notes the runs it holds and the files it replaced, so
    the manifest can be made again from the files (docs/solutions-database.md, "The store")."""
    import pyarrow as pa
    import pyarrow.parquet as pq
    arrays = {}
    for name, kind, _, _, _ in table_columns:
        values = data[name]
        if order is not None:
            values = [values[i] for i in order]
        arrays[name] = pa.array(values, type=arrow_type(kind))
    table = pa.table(arrays).replace_schema_metadata({"sc_db.runs": json.dumps(runs), "sc_db.replaces": "[]"})
    floats = [name for name, kind, _, _, _ in table_columns if kind in ("float32", "float64")]
    others = [name for name, kind, _, _, _ in table_columns if kind not in ("float32", "float64")]
    path.parent.mkdir(parents=True, exist_ok=True)
    pq.write_table(table, path, compression="zstd", compression_level=9, use_dictionary=others, use_byte_stream_split=floats,
                   row_group_size=ROW_GROUP_ROWS)
    return path.stat().st_size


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


def publish(args):
    store = Store(args.store)
    manifest_path = find_run_manifest(args.run)
    manifest_bytes = manifest_path.read_bytes()
    manifest = json.loads(manifest_bytes)
    run = run_id(manifest["startedAt"], manifest_bytes)
    if run in store.published_runs():
        refuse(f"run {run} is already in the store")
    solutions_file, handovers_file = run_files(manifest_path, manifest)
    movie = check_run(manifest, args.inputs, solutions_file, handovers_file)
    print(f"run {run}: stage {manifest['stage']} of {manifest['startedAt']}, {manifest['solutions']['count']:,} squish cancels, "
          f"by the official build of commit {manifest['commit'][:12]} on {manifest['branch']}. Its files, its build and its settings "
          "pass the checks; reading its solutions")

    columns, inputs = collect_rows(manifest, solutions_file)
    count = len(inputs)
    stored = args.inputs == "stored"
    data = dict(columns)
    data["run"] = [run] * count
    data["ordinal"] = list(range(count))
    for name in ("pushes", "pushCount", "pushShortest", "pushLongest", "placementsPlayed"):
        data[name] = [None] * count
    data["deterministic"] = [bool(manifest["deterministic"])] * count
    data["inputsStored"] = [stored] * count
    tree = None
    if stored:
        nodes, parents, tails = build_tree(inputs)
        by_number = {i + 1: node for i, node in enumerate(nodes)}
        for i in range(count):
            if rebuild_inputs(by_number, parents[i], tails[i]) != inputs[i]:
                refuse(f"the input tree does not give back solution {i}'s inputs")
        data["inputsParent"] = parents
        data["inputsTail"] = tails
        tree = {"run": [run] * len(nodes), "node": list(range(1, len(nodes) + 1)), "parent": [n[0] for n in nodes],
                "start": [n[1] for n in nodes], "frames": [n[2] for n in nodes]}
        print(f"input tree: {len(nodes):,} nodes; every row's inputs rebuilt from it and the same")
    else:
        data["inputsParent"] = [None] * count
        data["inputsTail"] = [None] * count

    setup = manifest["setup"]
    config_text = stored_config(manifest["config"]["text"])
    config_sha = hashlib.sha256(config_text.encode("utf-8")).hexdigest()
    record = manifest.get("input")
    run_row = {
        "run": run, "commit": manifest.get("commit"), "branch": manifest.get("branch"), "exeSha256": manifest["exe"]["sha256"],
        "compiler": manifest["compiler"], "platform": manifest["platform"], "game": manifest["game"], "dllSha256": manifest["dll"]["sha256"],
        "movie": movie, "movieSha256": manifest["movie"]["sha256"], "stage": manifest["stage"], "stageType": manifest["stageType"],
        "startFrame": manifest["startFrame"], "seed": manifest["seed"], "threads": manifest["threads"], "deterministic": manifest["deterministic"],
        "shots": manifest["maxShots"], "maxSolutions": manifest["maxSolutions"], "inputsStored": stored, "pushesStored": False,
        "pyramid": setup["pyramid"], "corner": setup["corner"], "edge": setup["edge"], "targetNx": manifest.get("targetNx"),
        "targetNz": manifest.get("targetNz"), "configSha256": config_sha, "inputSha256": record["sha256"] if record else None,
        "inputRun": None, "handOvers": record["count"] if record else None, "solutions": count, "replayedOnGame": manifest["replayedOnGame"],
        "seconds": manifest["seconds"], "frameAdvances": manifest["frameAdvances"], "sweep": None, "mode": None,
        "publishedBy": args.by or git("config", "user.name") or "", "publishedAt": utc_now(), "retracted": False,
    }

    # Everything is written to a staging folder in the store first, then shown, then moved in.
    staging = store.root / f".staging-{run}"
    if staging.exists():
        shutil.rmtree(staging)
    folder = f"squish_cancels/pyramid={setup['pyramid']}/corner={setup['corner']}/edge={setup['edge']}"
    order = balanced_order([data["probeNormX"], data["probeNormZ"], data["edgeAlong"], data["fSpd"], data["faceYaw"]])
    written = {"squish_cancels": (f"{folder}/part-{run}.parquet", count),
               "runs": (f"runs/part-{run}.parquet", 1)}
    write_table(staging / written["squish_cancels"][0], SQUISH_CANCELS, data, [run], order)
    write_table(staging / written["runs"][0], RUNS, {k: [v] for k, v in run_row.items()}, [run])
    if tree is not None:
        written["inputs"] = (f"inputs/part-{run}.parquet", len(tree["node"]))
        write_table(staging / written["inputs"][0], INPUTS, tree, [run])
    extras = {f"configs/{config_sha}.json": config_text.encode("utf-8")}
    if record:
        extras[f"handovers/{record['sha256']}.json"] = handovers_file.read_bytes()
    extras = {name: content for name, content in extras.items() if not (store.root / name).exists()}
    for name, content in extras.items():
        (staging / name).parent.mkdir(parents=True, exist_ok=True)
        (staging / name).write_bytes(content)

    sizes = {table: (staging / path).stat().st_size for table, (path, _) in written.items()}
    new_bytes = sum(sizes.values()) + sum(len(c) for c in extras.values())
    input_bytes = column_bytes(staging / written["squish_cancels"][0], {"inputsParent", "inputsTail"}) + sizes.get("inputs", 0)
    after = store.size() + new_bytes
    price = max(0.0, after / 1e9 - R2_FREE_GB) * R2_DOLLARS_PER_GB_MONTH
    print(f"to add to {store.root}:")
    print(f"  {count:,} rows in {written['squish_cancels'][0]}: {sizes['squish_cancels']:,} bytes, {sizes['squish_cancels'] / count:.1f} a row")
    if tree is not None:
        print(f"  the input tree, {len(tree['node']):,} nodes: {sizes['inputs']:,} bytes; the run's inputs take {input_bytes / count:.1f} bytes a row")
    print(f"  the run's row, and {len(extras)} file(s) under configs/ and handovers/: {new_bytes:,} bytes in all")
    print(f"  the store after: {after / 1e9:.3f} GB, ${price:.2f} a month on R2's Standard class")
    if not args.yes:
        answer = input("add them? [y/N] ").strip().lower()
        if answer not in ("y", "yes"):
            shutil.rmtree(staging)
            print("nothing added")
            return

    for path in list(p for p, _ in written.values()) + list(extras):
        target = store.root / path
        target.parent.mkdir(parents=True, exist_ok=True)
        os.replace(staging / path, target)
    shutil.rmtree(staging)
    update_schema(store, data)
    store_manifest = store.manifest()
    for table, (path, rows) in written.items():
        store_manifest["tables"].setdefault(table, []).append({"path": path, "rows": rows, "bytes": sizes[table], "runs": [run]})
    store.write_json("manifest.json", store_manifest)
    print(f"published run {run}")


def update_schema(store, data):
    """schema.json: every column, with the commit it came with, and the names of the numbered
    kinds the store's rows hold."""
    schema = store.schema()
    head = git("rev-parse", "HEAD")
    for table, table_columns in TABLES.items():
        have = {c["name"] for c in schema["tables"].setdefault(table, [])}
        for name, kind, unit, meaning, categorical in table_columns:
            if name not in have:
                schema["tables"][table].append({"name": name, "type": kind, "unit": unit, "meaning": meaning, "categorical": categorical, "commit": head})
    names = schema.setdefault("names", {})
    approaches = approach_names()
    for value in {v for v in data["approach"] if v is not None}:
        names.setdefault("approach", {})[str(value)] = approaches.get(value, "?")
    actions = action_names()
    for value in {v for v in data["leaveAction"] if v is not None}:
        names.setdefault("leaveAction", {})[str(value)] = actions.get(value, "?")
    store.write_json("schema.json", schema)


# --- sql ------------------------------------------------------------------------------------

def sql(args):
    store = Store(args.store)
    if not args.query:
        statements = store.open_statements()
        if statements is None:
            raise SystemExit(f"the store at {store.root} has no runs yet")
        print(statements)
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


def print_table(names, rows):
    """A query's result as plain text, which any console prints. A 32-bit float is shown
    with the 9 digits that tell it from its neighbours."""
    def text(value):
        if value is None:
            return "NULL"
        if isinstance(value, float):
            return f"{value:.9g}"
        if isinstance(value, (bytes, bytearray)):
            return f"<{len(value)} bytes>"
        return str(value)

    cells = [[text(v) for v in row] for row in rows]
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
    store = Store(args.store)
    connection = store.connect()
    found = connection.execute("SELECT * FROM squish_cancels WHERE run = ? AND ordinal = ?", [args.run, args.ordinal])
    names = [d[0] for d in found.description]
    row = found.fetchone()
    if row is None:
        raise SystemExit(f"no squish cancel {args.ordinal} in run {args.run}")
    row = dict(zip(names, row))
    found = connection.execute("SELECT * FROM runs WHERE run = ?", [args.run])
    run = dict(zip([d[0] for d in found.description], found.fetchone()))
    movie = ROOT / run["movie"]
    if not movie.exists() or sha256_file(movie) != run["movieSha256"]:
        raise SystemExit(f"{movie} is not the run's movie: it is missing or another file than the one the run played")
    out = Path(args.out).resolve()
    if not run["inputsStored"]:
        m64_by_rerun(store, run, row, movie, args, out)
        return

    nodes = {node: (parent, start, bytes(frames)) for node, parent, start, frames in
             connection.execute("SELECT node, parent, start, frames FROM inputs WHERE run = ?", [args.run]).fetchall()}
    data = rebuild_inputs(nodes, row["inputsParent"], bytes(row["inputsTail"]))
    if run["startFrame"] + len(data) // 4 != row["squishFrame"]:
        raise SystemExit(f"the row's inputs are {len(data) // 4} frames from frame {run['startFrame']}; they should end on the frame before its squish, {row['squishFrame']}")
    exe = Path(args.exe).resolve() if args.exe else default_exe()  # Windows starts a program by a relative path with / in it only sometimes
    if not exe.exists():
        raise SystemExit(f"{exe} does not exist; build it (scripts/build.ps1 -Config Release) or name one with --exe")
    frames = [[run["startFrame"] + k, buttons, x, y] for k, (buttons, x, y) in enumerate(FRAME.iter_unpack(data))]
    export_row(exe, Path(args.config).resolve() if args.config else None, movie, run, row, frames, out)


def export_row(exe, config, movie, run, row, frames, out):
    """bitfs-turn --export-row: the row's inputs played on the game from the run's start frame,
    the state at their end compared with the row's bit for bit, and the movie written."""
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
        result = subprocess.run(command)
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    if result.returncode != 0:
        raise SystemExit(f"bitfs-turn --export-row failed (exit {result.returncode}); no movie")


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
        export_row(exe, config, movie, run, row, solution["frames"], out)
        return

    stored = json.loads(strip_comments((store.root / "configs" / f"{run['configSha256']}.json").read_text(encoding="utf-8")))
    stage = next(stage for stage in stored["stages"] if stage["name"] == run["stage"])
    if folder.exists():
        shutil.rmtree(folder)
    (folder / "solutions").mkdir(parents=True)
    if run["inputSha256"]:
        shutil.copyfile(store.root / "handovers" / f"{run['inputSha256']}.json", folder / "solutions" / f"{stage['input']}.json")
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
    compare_with_row(run, row, read_solution(solutions, row["ordinal"]))
    shutil.move(made, out)
    print(f"wrote {out}")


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
    export of every solution's movie. Nothing the search reads changes."""
    config["baseDirectory"] = str(ROOT / "tasfw-bruteforcers" / "bitfs-turnaround")  # the committed config's relative paths, as the build stamps them
    config["m64"] = str(movie)
    config["outputDirectory"] = str(folder)
    config["resources"]["dllDirectory"], config["resources"]["dllPattern"] = str(dlls[0]), dlls[1]
    for key in ("visualizer", "visualize", "start"):
        config.pop(key, None)
    for stage in config["stages"]:
        stage.pop("visualize", None)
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


def main():
    parser = argparse.ArgumentParser(description="The solutions database (docs/solutions-database.md).")
    common = argparse.ArgumentParser(add_help=False)
    common.add_argument("--store", default=os.environ.get("SC_DB_STORE"), help="the store's folder (default: SC_DB_STORE)")
    commands = parser.add_subparsers(dest="command", required=True)

    p = commands.add_parser("publish", parents=[common], help="publish an ending run's squish cancels")
    p.add_argument("run", help="the pipeline's output directory, or a run manifest (solutions/<stage>.run.json)")
    p.add_argument("--inputs", choices=("stored", "none"), default="stored", help="store the rows' inputs (default), or not, for a deterministic run")
    p.add_argument("--by", help="who publishes (default: git's user.name)")
    p.add_argument("--yes", action="store_true", help="add the files without asking")
    p.set_defaults(handler=publish)

    p = commands.add_parser("sql", parents=[common], help="print what opens the store in DuckDB, or run a query after it")
    p.add_argument("query", nargs="?", help="a query over squish_cancels, runs and inputs")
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
    p.set_defaults(handler=m64)

    args = parser.parse_args()
    args.handler(args)


if __name__ == "__main__":
    bootstrap()
    main()
