#!/usr/bin/env python3
"""The solutions database's corrected flag, leaveFirstPerson, on every way a row is read or
written (docs/solutions-database.md, "A corrected flag").

    python scripts/sc_db_corrected_test.py

leaveFirstPerson says whether Mario left the platform by the C-up NUT spot trick (the glossary
in AGENTS.md). A build from before 2026-12-16 set it for every departure in first person. The
store keeps the column, and sc_db.py corrects its values by one rule (CORRECTED_FLAGS): a true
value stays only where the row's leave is the trick's. This test checks the rule and each place
sc_db.py applies it. It needs no game and no build.

- The rule, on rows made up here, each with the value it has to give. A walk or a slowdown at
  1 of speed or under keeps its true value, at exactly 1 and at -1 as well. So does a leave
  from the air, and a leave from the landing a fall ends in, which is a NUT spot chained from
  the trick. Anything else that was true is false: a walk or a slowdown over 1, a brake, an
  idle Mario, the game's first-person action, a landing stop and a dive's slide. A false or
  an empty value stays as it is, so the rule marks no row. A true value on a row with no
  leave action or no leave speed is empty: nothing says which it was. The rule applied to
  its own result changes nothing.
- The numbers the rule names are the game's: the three actions and the air flag, read from
  the copied game header.
- A publish (correct_flags) gives the made-up rows the same values, and counts the ones it
  changed.
- The test store (tasfw-tests/data/sc_db_store: one run of 199, published by a build from
  before 2026-12-16). Its file holds one marked row, a slowdown at over 6 of speed. The store's
  view has no marked row, and every other value of every row is the file's.
- A mirror of the test store: its own file holds the corrected values, since a mirror copies
  its rows from the store's view.
- A merge of a copy of the test store writes the file again with the corrected values and says
  so, changes no other value, puts this script's meaning of the column into the copy's
  schema.json, and finds nothing more to do when it is run again.

The mirror and the merge are made in a temporary folder, and the list of mirrors they write is
a file there too (SC_DB_SETTINGS), so the user's own settings are not touched.

CI runs it with sc_db.py's packages installed; elsewhere it runs in sc_db.py's environment,
which it makes as sc_db.py does. Exits 0 when every check passes.
"""
import contextlib
import io
import json
import os
import re
import shutil
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STORE = ROOT / "tasfw-tests" / "data" / "sc_db_store"
HEADER = ROOT / "tasfw-core" / "inc" / "sm64" / "Sm64.hpp"
TABLE, FLAG = "squish_cancels", "leaveFirstPerson"
MARKED_IN_THE_FILE = 1  # the test store's rows that its build marked: a slowdown at 6.2325 of speed
sys.path.insert(0, str(ROOT / "scripts"))
import sc_db  # noqa: E402  (its top imports the standard library only)


def made_up_rows(actions):
    """(the flag as a build wrote it, the leave's action, the leave's speed, the corrected
    flag): the rows the rule is checked on."""
    import numpy as np
    walking, slowing, braking = actions["ACT_WALKING"], actions["ACT_DECELERATING"], actions["ACT_BRAKING"]
    just_over = float(np.nextafter(np.float32(1), np.float32(2)))  # the 32-bit float after 1
    just_under = float(np.nextafter(np.float32(1), np.float32(0)))
    return [
        # The trick: he began the departure's frame walking or slowing down at 1 or under.
        (True, walking, 0.8480000495910645, True),   # the hover fixture's walk (movies/bitfs-cup-nut-spot-trick-hover-jp.m64)
        (True, slowing, 0.9406000375747681, True),   # the direct fixture's slowdown (movies/bitfs-cup-nut-spot-trick-jp.m64)
        (True, walking, 1.0, True),
        (True, slowing, 1.0, True),
        (True, walking, just_under, True),
        (True, walking, -1.0, True),
        (True, slowing, -0.25, True),
        (True, walking, 0.0, True),
        # The trick with a hover first: he departed later, from the air.
        (True, actions["ACT_FREEFALL"], 1.4366999864578247, True),
        (True, actions["ACT_DIVE"], 16.5, True),
        # The trick chained into a NUT spot: the fall's first frame landed him back on the top,
        # and he departed from that landing, at whatever speed the fall had given him.
        (True, actions["ACT_FREEFALL_LAND"], 0.0, True),
        (True, actions["ACT_FREEFALL_LAND"], 1.4366999864578247, True),
        (True, actions["ACT_FREEFALL_LAND"], -2.5, True),
        # A step off the edge in first person, which the builds before 2026-12-16 marked.
        (True, walking, just_over, False),
        (True, walking, -just_over, False),
        (True, walking, 1.6100000143051147, False),   # the slowest marked walk in the store on R2 that day
        (True, slowing, 2.240000009536743, False),    # the slowest marked slowdown there
        (True, slowing, 6.232500076293945, False),    # the test store's marked row
        (True, walking, 17.700000762939453, False),
        (True, braking, 0.5, False),
        (True, braking, 7.019999980926514, False),
        (True, actions["ACT_IDLE"], 0.0, False),
        (True, actions["ACT_FIRST_PERSON"], 0.0, False),
        # Other actions on the ground after a fall: a landing stop, as a dive recover's, and
        # the slide a dive lands in. Neither is the landing a fall ends in.
        (True, actions["ACT_FREEFALL_LAND_STOP"], 0.0, False),
        (True, actions["ACT_DIVE_SLIDE"], 0.5, False),
        # Nothing says which it was.
        (True, None, None, None),
        (True, walking, None, None),
        (True, None, 0.5, None),
        # A value that is not true stays as it is.
        (False, walking, 0.5, False),
        (False, slowing, 6.0, False),
        (False, actions["ACT_FREEFALL"], 3.0, False),
        (False, actions["ACT_FREEFALL_LAND"], 0.5, False),
        (False, None, None, False),
        (None, walking, 0.5, None),
        (None, slowing, 6.0, None),
        (None, actions["ACT_FREEFALL"], 3.0, None),
        (None, actions["ACT_FREEFALL_LAND"], 0.5, None),
        (None, None, None, None),
    ]


def staged(rows):
    """The made-up rows as a table DuckDB reads, in the columns' own types."""
    import pyarrow as pa
    kinds = {name: kind for name, kind, _, _, _ in sc_db.TABLES[TABLE]}
    return pa.table({"_row": pa.array(range(len(rows)), type=pa.int64()),
                     FLAG: pa.array([row[0] for row in rows], type=sc_db.arrow_type(kinds[FLAG])),
                     "leaveAction": pa.array([row[1] for row in rows], type=sc_db.arrow_type(kinds["leaveAction"])),
                     "leaveSpeed": pa.array([row[2] for row in rows], type=sc_db.arrow_type(kinds["leaveSpeed"]))})


def check_numbers(actions):
    """The numbers the rule names against the copied game header."""
    failures = []
    for name, value in (("ACT_WALKING", sc_db.ACT_WALKING), ("ACT_DECELERATING", sc_db.ACT_DECELERATING),
                        ("ACT_FREEFALL_LAND", sc_db.ACT_FREEFALL_LAND)):
        if actions.get(name) != value:
            failures.append(f"sc_db.py has {name} as {value:#010x}, the game's header as {actions.get(name)}")
    flag = re.search(r"#define\s+ACT_FLAG_AIR\s*/\*\s*0x([0-9A-Fa-f]+)\s*\*/\s*\(1 << (\d+)\)", HEADER.read_text(encoding="utf-8"))
    if not flag or int(flag.group(1), 16) != sc_db.ACT_FLAG_AIR or 1 << int(flag.group(2)) != sc_db.ACT_FLAG_AIR:
        failures.append(f"sc_db.py has ACT_FLAG_AIR as {sc_db.ACT_FLAG_AIR:#010x}, the game's header as {flag.group(0) if flag else 'nothing'}")
    for name, in_air in (("ACT_FREEFALL", True), ("ACT_DIVE", True), ("ACT_WALKING", False), ("ACT_DECELERATING", False),
                         ("ACT_BRAKING", False), ("ACT_IDLE", False), ("ACT_FIRST_PERSON", False),
                         ("ACT_FREEFALL_LAND", False), ("ACT_FREEFALL_LAND_STOP", False), ("ACT_DIVE_SLIDE", False)):
        if (actions[name] & sc_db.ACT_FLAG_AIR != 0) != in_air:
            failures.append(f"{name} is {'not ' if in_air else ''}an action in the air by ACT_FLAG_AIR")
    return failures


def check_rule(rows):
    """The rule's value on each made-up row, and the rule applied to its own result."""
    name, condition = FLAG, sc_db.CORRECTED_FLAGS[TABLE][FLAG]
    connection = sc_db.duckdb_connect()
    connection.register("staged", staged(rows))
    once = sc_db.corrected_flag(name, condition)
    found = connection.execute(f'SELECT {once} FROM staged ORDER BY _row').fetchall()
    twice = connection.execute(f'SELECT {once} FROM (SELECT * REPLACE ({once} AS "{name}") FROM staged) ORDER BY _row').fetchall()
    connection.close()
    failures = []
    for (flag, action, speed, expected), (value,), (again,) in zip(rows, found, twice):
        row = f"{flag} with the leave action {'none' if action is None else f'{action:#010x}'} at the speed {speed}"
        if value is not expected:
            failures.append(f"the rule gives {value} for {row}, which has to be {expected}")
        if again is not value:
            failures.append(f"the rule applied twice gives {again} for {row}, and applied once {value}")
    return failures


def check_publish(rows):
    """correct_flags, which a publish applies to a run's rows, on the made-up rows."""
    data = {FLAG: [row[0] for row in rows], "leaveAction": [row[1] for row in rows], "leaveSpeed": [row[2] for row in rows]}
    before = {name: list(values) for name, values in data.items()}
    changed = sc_db.correct_flags(TABLE, data)
    expected = [row[3] for row in rows]
    failures = []
    if data[FLAG] != expected or any(type(value) is not type(wanted) for value, wanted in zip(data[FLAG], expected)):
        failures.append(f"a publish gives the made-up rows {data[FLAG]}, which has to be {expected}")
    differing = sum(1 for row in rows if row[0] is not row[3])
    if changed != {FLAG: differing}:
        failures.append(f"a publish says it changed {changed}, and {differing} of the made-up rows change")
    for name in ("leaveAction", "leaveSpeed"):
        if data[name] != before[name]:
            failures.append(f"a publish changed {name}, which the rule only reads")
    return failures


def file_rows(connection, paths, columns):
    """Rows straight from Parquet files, with none of sc_db.py's views between: the columns
    asked for, in the order of run and ordinal."""
    files = ", ".join(sc_db.sql_text(str(path)) for path in paths)
    listed = ", ".join(f'"{column}"' for column in columns)
    return connection.execute(f"SELECT {listed} FROM read_parquet([{files}], union_by_name = true, hive_partitioning = false) "
                              "ORDER BY run, ordinal").fetchall()


def squish_files(store):
    return [Path(store.path(entry["path"])) for entry in store.manifest()["tables"][TABLE]]


def marked(rows, columns):
    return sum(1 for row in rows if row[columns.index(FLAG)] is True)


def other_values(rows, columns):
    """The rows without the flag: what a correction must leave alone."""
    at = columns.index(FLAG)
    return [row[:at] + row[at + 1:] for row in rows]


def check_store():
    """The test store: its file as it was published, and its rows through the store's view.
    Returns the failures and the file's rows, which the other checks compare with."""
    store = sc_db.open_store(str(STORE))
    connection = store.connect()
    columns = [name for name, *_ in sc_db.file_columns(TABLE)]
    in_file = file_rows(connection, squish_files(store), columns)
    listed = ", ".join(f'"{column}"' for column in columns)
    in_view = connection.execute(f"SELECT {listed} FROM {TABLE} ORDER BY run, ordinal").fetchall()
    failures = []
    if marked(in_file, columns) != MARKED_IN_THE_FILE:
        failures.append(f"the test store's file has {marked(in_file, columns)} marked rows, not the {MARKED_IN_THE_FILE} this test is "
                        "written for: a store published before the correction")
    if marked(in_view, columns):
        failures.append(f"the test store's view has {marked(in_view, columns)} marked rows, where the rule leaves none")
    if other_values(in_view, columns) != other_values(in_file, columns):
        failures.append("the test store's view differs from its file in another column than the flag")
    counted = connection.execute(f'SELECT count(*) FILTER (WHERE "{FLAG}"), count(*) FILTER (WHERE NOT "{FLAG}"), count(*) FROM {TABLE}').fetchone()
    if counted != (0, len(in_file), len(in_file)):
        failures.append(f"a count over the test store's view gives {counted[0]} marked and {counted[1]} unmarked of {counted[2]} rows, "
                        f"which has to be 0 and {len(in_file)} of {len(in_file)}")
    connection.close()
    return failures, in_file, columns


def check_mirror(folder, in_file, columns):
    """A mirror of the test store, made as sc_db.py mirror makes one: the rows in its own file."""
    mirror = folder / "mirror"
    with contextlib.redirect_stdout(io.StringIO()):
        sc_db.main(["mirror", str(mirror), "--store", str(STORE)])
    store = sc_db.open_store(str(mirror))
    connection = sc_db.duckdb_connect()
    copied = file_rows(connection, squish_files(store), columns)
    connection.close()
    failures = []
    if len(copied) != len(in_file):
        failures.append(f"the mirror's file has {len(copied)} rows, the test store's {len(in_file)}")
    if marked(copied, columns):
        failures.append(f"the mirror's file has {marked(copied, columns)} marked rows: a mirror copies the store's view, which has none")
    if other_values(copied, columns) != other_values(in_file, columns):
        failures.append("the mirror's file differs from the test store's in another column than the flag")
    return failures


def check_merge(folder, in_file, columns):
    """A merge of a copy of the test store, and a second merge after it."""
    copy = folder / "store"
    shutil.copytree(STORE, copy)
    before = sc_db.open_store(str(copy))
    old_files = squish_files(before)
    old_meaning = meaning(before)
    said = io.StringIO()
    with contextlib.redirect_stdout(said):
        sc_db.main(["merge", "--store", str(copy), "--yes"])
    after = sc_db.open_store(str(copy))
    new_files = squish_files(after)
    connection = sc_db.duckdb_connect()
    merged = file_rows(connection, new_files, columns)
    connection.close()
    failures = []
    if set(new_files) & set(old_files):
        failures.append("the merge left the file with the marked row in the copy's manifest")
    if marked(merged, columns):
        failures.append(f"the file the merge wrote has {marked(merged, columns)} marked rows")
    if len(merged) != len(in_file) or other_values(merged, columns) != other_values(in_file, columns):
        failures.append("the file the merge wrote differs from the test store's in its rows, or in another column than the flag")
    wanted = f"corrected {FLAG} in {MARKED_IN_THE_FILE:,} row(s) of the files"
    if wanted not in said.getvalue():
        failures.append(f"the merge does not say \"{wanted}\":\n{said.getvalue()}")
    ours = next(text for name, _, _, text, _ in sc_db.TABLES[TABLE] if name == FLAG)
    if old_meaning == ours:
        failures.append("the test store's schema.json has this script's meaning of the flag already, so the merge's change of it is not checked")
    if meaning(after) != ours:
        failures.append(f"the copy's schema.json has the flag's meaning as \"{meaning(after)}\" after the merge")
    again = io.StringIO()
    with contextlib.redirect_stdout(again):
        sc_db.main(["merge", "--store", str(copy), "--yes"])
    if "nothing to merge" not in again.getvalue() or squish_files(sc_db.open_store(str(copy))) != new_files:
        failures.append(f"a second merge did not leave the copy as the first made it:\n{again.getvalue()}")
    view = sc_db.open_store(str(copy)).connect()
    listed = ", ".join(f'"{column}"' for column in columns)
    if view.execute(f"SELECT {listed} FROM {TABLE} ORDER BY run, ordinal").fetchall() != merged:
        failures.append("the copy's view after the merge is not the rows of the file the merge wrote")
    view.close()
    return failures


def meaning(store):
    return next(column["meaning"] for column in store.schema()["tables"][TABLE] if column["name"] == FLAG)


def main():
    sc_db.bootstrap(script=__file__)
    actions = {name: value for value, name in sc_db.action_names().items()}
    rows = made_up_rows(actions)
    failures = check_numbers(actions) + check_rule(rows) + check_publish(rows)
    kept = sum(1 for row in rows if row[0] is True and row[3] is True)
    cleared = sum(1 for row in rows if row[0] is True and row[3] is False)
    emptied = sum(1 for row in rows if row[0] is True and row[3] is None)
    print(f"the rule on {len(rows)} made-up rows: of the {kept + cleared + emptied} that a build marked, {kept} stay marked, "
          f"{cleared} are unmarked and {emptied} are left empty; the {len(rows) - kept - cleared - emptied} others stay as they were")

    found, in_file, columns = check_store()
    failures += found
    print(f"the test store: {len(in_file)} rows, {marked(in_file, columns)} marked in its file and none in its view")

    folder = Path(tempfile.mkdtemp(prefix="sc_db_corrected_test_"))
    settings = os.environ.get("SC_DB_SETTINGS")
    os.environ["SC_DB_SETTINGS"] = str(folder / "sc_db.json")  # the list of mirrors a mirror is put on: not the user's own
    try:
        failures += check_mirror(folder, in_file, columns)
        print("a mirror of it: no marked row in the mirror's own file")
        failures += check_merge(folder, in_file, columns)
        print("a merge of a copy of it: the file written again with no marked row, nothing else changed, and nothing left for a second merge")
    finally:
        if settings is None:
            del os.environ["SC_DB_SETTINGS"]
        else:
            os.environ["SC_DB_SETTINGS"] = settings
        shutil.rmtree(folder, ignore_errors=True)
    for failure in failures[:40]:
        print("FAIL:", failure)
    if failures:
        raise SystemExit(f"{len(failures)} checks of the corrected flag failed")
    print("the corrected flag has its corrected values everywhere a row is read or written")


if __name__ == "__main__":
    main()
