# The viewers: a spec

The repository has two small windowed apps that draw Mario's states as arrows. This file
says what each must do and why, how their code is split, and what is shared. It is the
place to read before changing either one. README.md has the how-to of each ("The
viewer" and "The database viewer"). The design of the solutions database, and the
decisions behind the database viewer, are in docs/solutions-database.md. ROADMAP 4.4 and
4.10 hold the viewer's history, and ROADMAP 4.7 the database viewer's.

## What each is for

- **The viewer**, `analysis/visualizer.py`, shows a scattershot run while it runs. The
  search starts it, and it draws where the search has been: an arrow for each group of
  similar states, colored by when the search found it. Its first rule is that it takes no
  compute from the brute forcer (the maintainer, 2026-09-19).
- **The database viewer**, `analysis/db_viewer.py`, shows the squish cancels already
  published to the solutions database. A reader starts it by hand. It filters them, runs
  SQL over them, draws them, and makes movies of the ones the reader picks.

Both are for a person looking at many states at once: where Mario was, which way he
faced, how fast he went. Both draw the same arrows beside the same filter panel, so that
what a person learns in one carries over to the other.

## How the code is split

| File | What it holds |
|---|---|
| `analysis/viewer_shared.py` | What both use: the arrows, the scale of the plot, the redraw after a resize, the filter panel, and the filter's text. |
| `analysis/visualizer.py` | The viewer: reading a run's CSV as it grows, its bins, its tabs, the port through which the search hands it a run, its settings, its first start, and its headless modes. |
| `analysis/db_viewer.py` | The database viewer: the store's columns as the panel shows them, the queries it writes, DuckDB, the binning of a large result, the table and the movies. |

`viewer_shared.py` imports nothing outside the standard library at its top: numpy,
matplotlib and tkinter are imported inside the functions that use them. The viewer
imports the module before it knows those packages are installed, since its first start
installs them.

The two run in different environments. The viewer runs in `analysis/.venv`, made from
`analysis/requirements.txt` (numpy and matplotlib; on the maintainer's machine Python 3.9
and matplotlib 3.9.4). The database viewer runs in `scripts/.sc_db-venv`, made from
`scripts/sc_db_requirements.txt` (DuckDB 2 and matplotlib among them; there Python 3.12
and matplotlib 3.11.2). So the shared module has to work on both versions of matplotlib.

## The shared parts

### The arrows

An arrow stands for one of Mario's states. It points the way he moves over the ground,
from behind his position to his position, where it ends in a dot. So a fast state has a
long arrow, and the dot marks where Mario is. A state with no speed has no shaft, only its
dot. Until 2026-12-08 an arrow went on one unit past his position, and its dot was there
(the maintainer moved the dot to his position, 2026-12-08). The direction is in the game's
angle units, 65,536 to a turn, and a direction of 0 points across the plot. The shafts are
0.4 points wide and the dots 3 square points.

How far behind his position an arrow begins is the **arrow length** times his speed over
the ground (the maintainer, 2026-12-08). On a dense plot long shafts cover one another,
and short ones hide how fast a state moved, so each window sets the length in an **Arrow
length** box beside Equal scale:

- 0.5, the length at every start, begins an arrow half his speed behind him, where the
  arrows began before the box.
- At 1 an arrow is as long as his velocity, the distance he moves in a frame.
- At 0 no shaft is drawn, only the dots.

The box's up and down buttons step it by 0.1 from 0 to 1. Any number of 0 or more can be
typed in, and Enter applies it. Anything else is refused with a message, and the box goes
back to the length the arrows are drawn at. The plot is redrawn once the box has not
changed for 200 ms
(`SETTLE_MS`), so a button held down redraws it once, not at every step: a redraw of
200,000 arrows takes up to 1.2 seconds ("What a redraw costs"). A change redraws the plot as a
change of Equal scale does. With Autoscale ticked, the view is set again: fitted to the
arrows, or a run's fixed view. With Autoscale unticked, the view stays. In the viewer the
length applies to every tab. Like the Autoscale and Equal scale boxes, the length is not
saved: it is 0.5 at every start.

The direction and the speed are those of Mario's velocity over the ground, the x and z
parts of his velocity (the maintainer, 2026-12-07). Until then the arrows showed his
facing and his forward speed. On the ground the two are nearly the same. In the air they
are not: a stick held across his facing moves him 10 units a frame sideways, and his
forward speed leaves that out. So an arrow by facing did not show where a falling Mario
was going. The CSVs have the velocity as `MarioXVel`, `MarioZVel`, `MarioXzSpd` (its
size) and `MarioXzYaw` (its direction), and the database as `xSpeed`, `zSpeed`, `xzSpeed`
and `xzYaw`. The direction is the game's own `atan2s` of the two parts: 0 toward +z,
16384 toward +x, and 0 for a Mario who does not move. `MarioXzVelocity.hpp` works out the
size and the direction, for the CSVs and the solutions alike. The shared module draws
whichever direction and speed it is given. The viewer takes them from the two columns
the run names (below), and the database viewer from `xzYaw` and `xzSpeed`.

`Arrows` draws a set of them in one call, at a given length, as one `LineCollection` for
the shafts and one scatter for the dots. A colour is given for all of them or one for each.
A later call replaces the arrows in place. At a length of 0 the shafts are hidden, and a
redraw spends no time on them. `fit()` sets the view to the arrows, the dots alone at a
length of 0, with a margin of 3% of their extent on each side, one unit at the least.
`ArrowLength` is the box. It gives the window the new length once the box has not changed
for 200 ms.

The database viewer makes its arrows clickable; the viewer does not. A click counts for an
arrow when it is within 5 pixels of the arrow's shaft or dot (matplotlib's default for a
collection), and `nearest()` finds, among the arrows a click counts for, the one nearest
the click on screen. Since 2026-12-08 the dots can be clicked too. Around a shaft,
matplotlib counts a click only in a band beside it that stops at the shaft's ends. So a
shaft a few pixels long could be clicked only on those few pixels, and at a length of 0
there is no shaft to click. A click near both a shaft and a dot is reported twice by
matplotlib, once for each, and the window acts on the first.

### The scale of the plot

Both plots are square to their units by default (the maintainer, 2026-12-04): a unit is
as long across the plot as up it. Positions are in the game's units, and a plot stretched
to fill its box draws the shape of what it shows wrongly. The database's squish cancels
lie over about 30 by 140 units, and stretched they filled a wide plot, with one unit
across eight to ten times as long as one unit up. Their arrows, which point every way,
then lay nearly flat.

An **Equal scale** box beside Autoscale, in each window, turns this off. Unticked, each
axis stretches to fill the plot, as before. The box is ticked at every start and is not
saved. In the viewer it applies to every tab without a fixed view (below); a tab with a
fixed view is always square. The headless renders of the viewer use the equal scale.

`set_equal_scale(axes, equal)` is the one place this is set. It uses matplotlib's
`adjustable="datalim"`: at every draw matplotlib widens the view along one axis until the
scale is equal. So a fit, a zoom box, a pan and a resize all keep the equal scale, and
the data is never cut off. matplotlib 3.11 (not 3.9) logs a warning at every such draw
when the view's limits were set by code; the module filters that one message out, since
the widening is what is wanted.

### The redraw after a resize

A resize redraws a plot once, when the resize has ended (the maintainer, 2026-12-04).
While a window's edge or a sash between panes is dragged, the plot keeps its last
picture. Once the size has not changed for 200 ms (`SETTLE_MS`), the figure takes the new
size and is drawn once.

Without this, matplotlib's Tk canvas redraws the whole figure at every step of the drag.
With 100,000 arrows or more a redraw takes 0.25 to 0.5 s, so the window stopped following
the mouse for that long at every step, and the last picture came 1.9 to 2.7 s after the
drag ended. Measured on a drag of 0.6 s, with the window's size set every 16 ms to where
the drag had got to:

| | Before: a redraw at each step, stretched | After: one redraw, equal scale |
|---|---|---|
| Database viewer, 100,000 arrows | 5 redraws, the last picture 1.9 to 2.1 s after the drag | 1 redraw of 0.24 to 0.25 s, the last picture 0.57 to 0.61 s after |
| Viewer, 142,216 arrows | 7 redraws, the last picture 2.5 to 2.7 s after the drag | 1 redraw of 0.37 to 0.39 s, the last picture 0.65 to 0.69 s after |

docs/performance-changelog.md ("2026-12-04: both viewers redraw once a resize has ended")
has the whole measurement.

`redraw_when_resized(canvas)` binds the canvas's `<Configure>` to a timer in place of
matplotlib's own binding, and hands the last event to matplotlib's `resize` when the timer
fires. A tab closed before then is left alone.

### The filter panel

The panel sits on the left of the plot and works like a shop's filters (the maintainer,
2026-10-03). It has a section for each column, in the data's order:

- A **categorical** column has a checkbox for each value, with the number of rows that
  hold it. Checked values pass; with none checked, every row passes. Which columns are
  categorical is declared, never guessed from their values (the maintainer, 2026-10-03):
  in the viewer by the run's `categorical` list, in the database viewer by `schema.json`.
  A column added to `sc_db.py` since the store's last publish is not in the store's
  `schema.json` yet, so for it the database viewer goes by `sc_db.py`'s own list.
  A categorical column with more than 256 values (`FACET_VALUES_CAP`) becomes a range,
  and its section says so.
- Every other column has a **min** and a **max** box, applied with Enter. Under them it
  shows the least and greatest value seen. Either box may be left empty.
- A value's count is over the rows that pass the filter on **every other** column (the
  maintainer, 2026-10-13). So checking a value in one column leaves that column's own
  counts alone: each of its values still shows how many rows the rest of the filter
  passes. A value that the rest of the filter passes no row of stays listed at 0.
- A column's least and greatest, its "seen", are over the rows that pass the **whole**
  filter, the column's own bounds included (the maintainer, 2026-12-07). The "seen" says
  what is left after the filter. So a bound set on a column narrows that column's "seen"
  as it narrows every other column's. From 2026-10-17 until then the ranges followed the
  counts' rule. A column with the only filter then kept the range of all its values, which
  looked as if the "seen" had not been updated. When the filter passes no row, every
  "seen" is empty.
- The filters in force are listed at the top, each with a button that drops it, and
  Clear all drops them all. A min above its max, or a bound that is not a number, is
  refused with a message in the panel, and nothing changes.

The panel does not read data itself. It is given an object with the filter in force and
these: `facets()`, each column's counts or range; `facet_order(name)`, the order of a
column's values; `format(name, value)`, a value as the column shows it;
`parse_bound(name, text)`, a typed bound as a value; `describe(name, part)`, a column's
filter as the list at the top writes it; and `overflowed`, the categorical columns shown
as ranges. Every change is handed to a callback as the whole new filter. The viewer's
`RunData` and the database viewer's `StoreData` are the two such objects.

### The filter's text

A filter can be written as text: terms such as `MarioFSpd <= 8`, `3300 <= Frame <= 3400`,
`Phase == SWING`, `Phase in SWING AIR` or `MarioAction == 0x04000440`, separated by commas
or `and`. Ranges are inclusive; a value is a number, hex included, or a text a
categorical column holds. `parse_filter` reads it and `format_filter` writes a filter back
in the same form (`FILTER_GRAMMAR` states the grammar). A hex cell may carry a name in
parentheses, `0x04000440 (ACT_WALKING)`: the name is shown and left out of comparisons
(`HEX_CELL`). The viewer uses the text for `--filter`, its plot's title and the panel's
list. The database viewer's list shows each filter as its SQL condition instead.

## The viewer

### Starting it, and its tabs

A stage with a `visualize` block in the pipeline's config starts the viewer when the run's
CSV opens. The search writes `<csv>.visualizer.json` beside the CSV and launches the
viewer, detached, with that file as its one argument (`Visualization.hpp`). The file has
the CSV's path, a `title`, the plot's four columns (`x`, `y`, `angle`, `speed`; by default
`MarioZ`, `MarioX`, `MarioFYaw`, `MarioFSpd`; the pipeline's committed config names
`MarioXzYaw` and `MarioXzSpd` for the last two, so its arrows show the velocity over the
ground), the bin sizes (`binX`, `binY`, `binAngle`,
`binSpeed`; by default 0.1, 0.1, 16, 0.1), the starting `filters`, the `categorical`
columns, an optional fixed `view` (`x`, `y`, `width`, `height`), and, rewritten at the
run's end, `finished` and `rows`.

One window holds a tab for each run. The first viewer owns a port on localhost (47323 by
default). A later launch hands its file to that viewer over the port and exits, so all of
a pipeline's runs are tabs of one window, and a window left open collects the next
pipeline's runs too. A tab closes with Close tab, Ctrl+W or a middle click on its header;
the window stays.

### Reading a run's CSV

The viewer reads only what the CSV gained since its last look: it keeps a byte offset for
each tab and holds back a last line that is not finished yet. A CSV that got shorter was
rewritten, and is read again from its start. The parameters file is read again when it
changes, for `finished` and `rows`. A finished run that has been read to its end is not
polled again.

The header must have `Shot`, `Frame` and `Sampled`, the four plotted columns, and every
column the filters and the categorical list name. When one is missing, the tab says which
and stays empty. A cell is a number, or a hex number, with a name in parentheses after it
allowed (the column is then shown in hex), or, in a categorical column only, a text. A row
with a cell that is none of these is counted as unreadable. `Sampled` is a categorical
column in every tab, named or not: 1 for a row the sample period chose, 0 for a row the
search forced (the maintainer, 2026-10-13).

### Bins and the cap

Rows are not kept. Each row that passes the filter goes into a bin by its four plotted
values, `floor(value / size)` on each, and a bin keeps one row: the newest shot's, and
within a shot the later row. So memory is bounded by the bins, not the rows. A table of
more than 200,000 bins (`maxSegments`) has its bin sizes doubled until it fits, and the
status says so (`bins x4`). Since the rows are gone, a changed filter reads the CSV again
from its start, at the configured sizes, as an opening tab does.

### The plot

Each bin is an arrow (above). Its colour is the shot that found it, from orange for the
oldest to green for the newest, and it fades from opaque to a fifth with the frame, so
late frames are faint. The CSV's `Shot` is each thread's own count, so a run's first
minute is one shot and all green. The title is the run's title over its status: rows
read, bins drawn, rows filtered and unreadable, how far the bins were doubled, the filter,
and whether the run has finished.

A tab's first draw sets its view. A tab whose run has a fixed `view` shows that window,
square to its units (the maintainer, 2026-09-19: a 900 by 900 square on the pyramid for
the BitFS stages). Any other tab is fitted to its arrows, and follows the Equal scale box
(above).

After that, a redraw sets the view again only while the **Autoscale** box is ticked (the
maintainer, 2026-12-07): to the fixed view, or fitted to the arrows. With the box
unticked, no redraw changes the view. A zoom or a pan then stays through new rows, a
changed filter and a resize. Until that day a tab with a fixed view went back to it at
every redraw, whatever the box said. On the committed config, whose tabs all have the
fixed view, a zoom lasted until the next rows came in. Ticking the box sets the view
again at once. Every tab is marked to be drawn: the selected one is drawn now and each
other one when it is selected, since a finished run has no later redraw that would do it.
`Plot.scaled` records that a plot's view has been set once.

### When it redraws, and what it may cost

The viewer must not slow the search. It runs at below-normal priority, so the search's
threads win any contested core. Every refresh interval (5 s by default, set in the window)
it polls every tab and redraws only the selected one, and only when its bins changed, or
when it has not been drawn since a setting changed. The interval stretches so that a
redraw takes at most 5% of the wait before it: a big tab redraws less often, not more
expensively. Next to the refresh rate the window shows the viewer's own CPU over the last
30 s, as a share of one core and of the machine.

The perf suite holds it to this. Tier D runs two workloads with the viewer following them
headless and gates the viewer's CPU at 10% of one core, its longest redraw at 1,000 ms,
and the run's wall time at 10% over the same run without it (docs/performance.md,
"Tier D").

### Settings, log and first start

`analysis/visualizer/visualizer_settings.json` keeps the refresh rate, the port, the cap
(`maxSegments`) and whether the panels show. The Autoscale and Equal scale boxes and the
arrow length are not saved: at every start both boxes are ticked and the length is 0.5. The
log is `analysis/visualizer/visualizer.log`.
The viewer makes the folder when it starts.

On its first start the viewer makes `analysis/.venv`, installs `requirements.txt` into it,
and starts itself again from there; a small window says so meanwhile. It installs again
only when the requirements file changes. `TASFW_VISUALIZER_NO_BOOTSTRAP=1` turns that off,
as CI does. On Windows it runs under `pythonw`, with no console.

### Headless

- `--once` renders one PNG of a CSV and exits: `--csv` (with `--categorical` for the
  columns filtered by value) or a parameters file, `--out`, `--rows` to read at most so
  many rows, and `--filter` in the filter's text. It prints the status line.
- `TASFW_VISUALIZER_HEADLESS=1` follows a run with no window, on the window's schedule
  with the default settings, writes a PNG at the end, and writes what it cost beside the
  parameters file (`<params>.summary.json`: CPU and wall seconds, ticks, redraws, the
  longest and mean redraw, rows read, bins drawn, doublings, whether the run finished, any
  error, and the PNG's path). It gives up on a run that has not grown for 600 s without
  being marked finished. The perf suite's Tier D and CI use it.

## The database viewer

### Starting it

A double click starts it, with no argument (the maintainer, 2026-12-05): on
`analysis/db_viewer.cmd` on Windows, and on `analysis/db_viewer.sh` on Linux where the file
manager runs scripts; the `.sh` also runs from a terminal. The `.cmd` starts the app with
the environment's `pythonw`, so that no console window opens. Before the environment is
made, it starts the app with the newest Python (`py -3`, else `python`) in its own console,
which shows the environment being made and stays open when the start fails. Each
launcher keeps the line endings it needs in every checkout (`.gitattributes`): LF for the
`.sh`, which Linux needs, and CR LF for the `.cmd`. From a console:

```
python analysis/db_viewer.py [--store <store>] [--exe <bitfs-turn>] [--config <file>]
```

The first window is the store window (below), and it waits for the reader, even when the
store in its box would open (the maintainer, 2026-12-05). Its box starts with the store
last chosen there, which this machine's settings file keeps (README.md, "The solutions
database"); until one has been chosen, with the one `SC_DB_STORE` names, else the store on
R2. Open, or Enter, opens it, or another store chosen first. When the store opens, the
store window closes and the main window opens. When it cannot be opened, the store window
stays, with the reason in red, and another store can be chosen; Cancel ends the app.
`--store` opens a store at once, for one start, and is not kept: the store window then
shows only when that store cannot be opened.

A store is a folder, a mirror among them, or `r2://<bucket>[/<folder>]`, and is opened as
`sc_db.py sql` opens it (the maintainer, 2026-12-04: there is no `--mirror`). The store on
R2 needs a key in the environment: the publisher's for now, a reader's once the readers'
keys are made (the maintainer, 2026-12-04). The window's title names the store, and no
message shows the key.

The app runs in `sc_db.py`'s environment and makes it on its first start, which needs
Python 3.11 or later. A start with no console that finds the environment in need of an
install starts again in a console, which shows the install. An error that ends the app is
shown in a message box, and on the console when there is one. An error of the app's own
code while it runs is shown on the status line. `--exe` and `--config` are for the movies
(below), which `sc_db.py m64` makes from the same store.

### The store window

It lists the stores this machine knows: the store open, or asked for at the start, the one
chosen last, the mirrors on this machine's list that are there, the one `SC_DB_STORE`
names, and the store on R2. Its box also takes a store typed in, and Folder… picks a
folder. Open, or Enter, opens the chosen store on a thread of its own, so that the window
answers while it opens; Open is greyed meanwhile. A store that cannot be opened is refused
in the window with the reason: no store in the folder, no key for R2, or R2 refusing the
key. When the chosen store opens, the window closes and the store is kept in the settings
file for the next start. Only a store chosen there is kept, so one that `--store` opened
is not. Typing goes to the box as soon as the window opens, and Enter works from anywhere
in the window. Cancel, Escape or the window's close button closes it and changes nothing.
It opens in the middle of the main window, or of the screen when it is the first window.

### The window

Along the top runs the store line: "Store", Change…, and the store's location; for a
mirror also the store it copies, the setups or tables it holds when not all, and when it
was last brought up to date. Under it, from left to right: the filter panel; then, from
top to bottom, the three sizes, the plot and its toolbar, the query bar (Run, Reset,
Autoscale, Equal scale, Arrow length), the query box, the table with its label and "Back
to the result", and the movies' bar. The status line runs along the bottom and wraps at
the window's width. The panes are separated by sashes. A query runs on a thread of its
own, one at a time, so the window answers while DuckDB works; Run is greyed while one
runs.

Change… opens the store window. A store it opens gets a new main window in this one's
place, and this window's query thread and timers end with it. Change… is refused, with a
message on the status line, while a query runs or movies are made, which would go on
unseen. A store open in a window shows the rows it had when it was opened; Change… and
Open on the same store open it again with what was published since.

### The filter panel and the query it writes

The panel lists the columns of `squish_cancels` but four: the `pushes` list and
`inputsTail`'s bytes, which neither a range nor a checkbox can filter, and `approachName`
and `leaveActionName`. Those two names stand beside the numbers instead: `1
(DIVE_RECOVER)`, and Mario's action in hex as the stages' CSVs write it, `0x04000440
(ACT_WALKING)`. The columns `schema.json` marks categorical, and the setup's `pyramid`,
`corner` and `edge`, have checkboxes; every other column has a min and a max, which take
text in a text column such as `run`.

Each change writes the panel's query into the box: `SELECT * FROM squish_cancels` with a
`WHERE` that has a condition for each column filtered (`BETWEEN`, `>=`, `<=`, `=`, `IN`,
and `IS NULL` for a checked NULL). Nothing is queried until Run, since over R2 a query
takes a second or more.

The box can be edited, or a query written from scratch over the views `sc_db.py sql`
opens. While it holds a query the panel did not write, the panel says so, a change in the
panel no longer replaces it, and Reset puts the panel's query back. A binning of the
panel's query (below) counts as the panel's, whatever its sizes.

A Run of the panel's own query, or of a binning of it, also counts the panel's values and
ranges, as the viewer does: a column's values over the rows that pass every filter but
its own, and its range over the rows that pass the whole filter. Every one of those queries filters with a `WHERE`, so that DuckDB skips the row
groups the filter cannot pass. Over R2 most of a query's cost is what it fetches, so the
skipping matters most there (below, "What it costs").

- A categorical column's values are listed once a session, with their counts over every
  row. The store does not change while it is open, so the list holds for the session.
  When a filter names other columns, a second query counts the values under that filter,
  and a value it finds no row of stays listed at 0.
- Every column's range comes from one query over the rows the whole filter passes. Until
  2026-12-07 a filtered column's range came from a query of its own, over the rows the
  other columns' filters pass. A Run now makes one query fewer for each filtered column.
  That has not been timed over R2.
- A range over every row, which is what every column has while there is no filter, is
  read from the statistics in the files' footers for the number and flag
  columns. DuckDB has those footers already, so nothing more is fetched. A text column
  such as `run` is read by a query, since a file's statistics may hold text cut short.
  So are the setup's three columns, which come from the folders' names, not from the
  files. While rows of a retracted run, or rows that a copy with values in more columns replaced,
  are still in the files, the statistics would count them, so the query reads every column
  instead, until a `merge` drops those rows.

Two other ways were slower. One query with a `FILTER (WHERE ...)` clause on each of its
aggregates was 25 times slower in DuckDB on a disk, even with every clause
`FILTER (WHERE true)`. And a count with such a clause in place of a `WHERE` reads the
filter's columns for every row, since nothing can be skipped.

### The plot, the cap and the binning

The plot draws an arrow for each row of the result, with `marioZ` across, `marioX` up,
`xzYaw` the direction and `xzSpeed` the speed: Mario's velocity over the ground on the
frame before the squish (the maintainer, 2026-12-07; his facing and forward speed,
`faceYaw` and `fSpd`, from 2026-12-03 until then). Every arrow has the same colour. The
columns are found in the result whatever the case of their letters, as DuckDB matches
them. A row with one of them NULL is not drawn. A result without all four draws nothing
and the plot's title names those it lacks.

The rows published before 2026-12-07 have no `xzYaw` and no `xzSpeed`, so they are not
drawn. The app does not draw them by their facing instead. An arrow would then show the
velocity for some rows and the facing for the others, with nothing on the plot to tell
them apart. The status line says how many rows of a result are not drawn, and gives the
query that draws such rows by facing and forward speed:
`SELECT * REPLACE (faceYaw AS xzYaw, fSpd AS xzSpeed) FROM squish_cancels`. A run that
finds one of those squish cancels again replaces its row with one that has the two
columns (docs/solutions-database.md, "Duplicates"). Whether to fill the columns in for
the rows already stored is open in ROADMAP 4.7.

Autoscale fits the plot to
a Run's arrows; unticked, a Run keeps the view. A zoom or a pan only magnifies or moves
the plot and queries nothing (the maintainer, 2026-12-04).

The plot draws 200,000 arrows at the most (`MAX_ARROWS`), the viewer's cap. A result with
more rows is binned by a query, not in the app (the maintainer, 2026-12-04), so the reader
can read and change how. The app writes the binning into the box and runs it. It groups
the result's rows by place, direction and speed, as the viewer bins a run's states, and each
of its rows is a bin: the bin's centre on each of the four columns, and `n`, how many rows
are in it, the fullest first. It has this form, under a few comment lines that say what it
does:

```sql
WITH result AS (
<the query that was run>
),
size AS (SELECT 0.8 AS marioZ, 0.8 AS marioX, 128 AS xzYaw, 0.8 AS xzSpeed)
SELECT (floor(result.marioZ::DOUBLE / size.marioZ) + 0.5) * size.marioZ AS marioZ,
       ... the same for marioX, xzYaw and xzSpeed ...,
       count(*) AS n
FROM result, size
WHERE result.marioZ IS NOT NULL AND ... AND result.xzSpeed IS NOT NULL
GROUP BY ALL
ORDER BY n DESC, marioZ, marioX, xzYaw, xzSpeed
```

- The sizes start from the viewer's smallest bins, 0.1 units of place, 16 of direction and
  0.1 of speed (`BIN_SIZES`), and are doubled until there are 200,000 bins or fewer. One
  pass over the rows counts them and estimates the bins of 21 doublings with DuckDB's
  `approx_count_distinct`. The estimates were 5% low to 8% high, so the app fetches the
  least doubling whose estimate is at most a quarter over the cap, and doubles again while
  the bins fetched are more than 200,000. The doubling it ends on is the least that fits.
- The centre is worked out in 64-bit arithmetic (`::DOUBLE`), as the viewer's bins are in
  Python. In the columns' own 32-bit arithmetic a centre of 1.2 came out as 1.20000005.
- A query in exactly this form, with any positive numbers as sizes and any comment lines
  above it, is read as a binning of the query inside it (`read_binning`). The reader can
  change the sizes on the line that begins with `size` and Run. Sizes that make more than
  200,000 bins are doubled until they fit, and the app says so. An edit anywhere else
  makes it a query of the reader's own.
- A binning of a result with fewer rows than the cap runs as written.
- The table lists the bins, and a click on a bin's arrow lists its rows (below). A bin has
  no movie; the rows in it do.

### The sizes above the plot

Three lines above the plot say what it shows (the maintainer, 2026-12-04: the base
query's size, the binned result's size and the bin size, shown explicitly). Each is a line
of its own, so that none is cut off in a narrow window. Before the first Run each reads
`-`.

| Line | What it says |
|---|---|
| **Base query** | The rows of the query that was run; for a binning in the box, of the query inside it. When some rows lack one of the four columns it adds how many, which are not drawn: `100,000 rows, 33,334 of them without marioZ, marioX, xzYaw or xzSpeed, which are not drawn`. |
| **Binned result** | The bins drawn, `98,037 bins`; or `not binned: an arrow for each row`; or `-` when nothing is drawn. |
| **Bin size** | The bins' size along each column, by the result's names for them, and where the sizes came from: `marioZ 0.8, marioX 0.8, xzYaw 128, xzSpeed 0.8 (the smallest, doubled 3 times)`. The cases are `(the smallest)`, `(the smallest, doubled n times)`, `(as asked)`, for sizes in the box that fit, and `(as asked, doubled n times)`. It is `-` when the result is not binned. |

The base query's rows are counted in the pass that estimates the bins, which every Run
of a result with the four columns makes. Before, that pass left out the rows that lack a
plotted column before it estimated anything. To count those rows too, each estimate now
leaves them out on its own. That made a Run 6 to 13% longer: 71 ms against 63 for the
panel's 100,000 rows, and 0.41 s against 0.37 for a million. The status line at the bottom says the rest: how long
the query took, why the rows were binned, and that the box now holds the binning.

### A click on an arrow, and the table

A click on an arrow, within 5 pixels of its shaft or its dot, lists its rows in the table:
the rows of the result with exactly its four values, or the rows of its bin, found with
the binning's own expression for the centre, so they are the rows counted for it. "Back
to the result" shows the result again. While the toolbar's zoom or pan is on, or a query
runs, a click picks nothing. Nor does a turn of the mouse wheel over an arrow, which
matplotlib reports as a pick too. Until 2026-12-08 such a turn put the arrow's rows in the
table in place of the result.

The table shows the result's first 1,000 rows (`TABLE_ROWS`); of a binned result, its
1,000 fullest bins. A bin's rows are shown 1,000 at the most too. A float is shown with
the 9 digits that tell a 32-bit float from its neighbours, as `sc_db.py sql` prints it.

### Movies

"Of the selected rows" makes a movie for each row selected in the table. Make makes one
for each of the result's first rows, as many as the box beside it says (100 to start
with); for a binned result, the first rows of the query it bins. The rows need the columns
`run` and `ordinal`. The app asks for a folder and names each movie `<run>_<ordinal>.m64`.

Each movie is made by `sc_db.py m64`, in a process of its own: it is played in the game
and written only if the game reaches the row's state bit for bit. So it needs
`bitfs-turn` (`--exe`, else `build/Release/out`'s) and the game's DLL that its config
names (`--config`, else the `config.json` beside the executable), and the app says so
when either is missing. The movie of a row whose run stores no inputs is made by making
the run again, with the run's official build (README.md, "The solutions database"). The app
passes `--exe` on to `m64` only when the reader named one, so that `m64` can download
that build; a named one has to be it. The first such movie of a run takes as long as the
run took, and the status line says so while it is made. The run's other movies then take
seconds. The first movie that fails stops the rest, with the reason. Stop ends the movies
once the one being made is done.

### What it costs

The database viewer is not part of a run and has no benchmark. On the store of the first
pull request's full run, 100,000 squish cancels on a local disk, a Run of the panel's
query took 0.15 s with the panel's counts and 0.07 s without; a query of 300,000 rows
over the cap 0.21 s, and of a million rows 0.41 s, the medians of five Runs in one
process (docs/solutions-database.md, "Built").

Over R2 the cost is what has to be fetched. It was measured on the week's test files: one
setup's folder of 68 million squish cancels in four files of 1 GB, in the balanced order
(docs/solutions-database.md, "Before the first real upload"). Each Run went through the
window's own code, first in a new session (cold) and then again in the same session
(warm). The panel's counts and ranges were measured before and after they were made to
filter with `WHERE` (2026-12-04):

| Run of the panel's query | plot and table, cold | panel before, cold | panel now, cold | panel before, warm | panel now, warm |
|---|---|---|---|---|---|
| no filter, 68.3 million rows, binned | 17 to 18 s, 630 to 649 MB | 57.7 s, 1,939 MB | 6.3 to 11.0 s, 25 MB | 2.8 s | 0.0 s |
| the narrow filter, 2,887 rows | 2.5 s, 76 MB | 22.1 s, 561 MB | 8.2 s, 62 MB | 2.2 s | 0.5 s |
| one wide filter, `fSpd` 2 to 4, 13.8 million rows | 6.6 s, 238 MB | 26.9 s, 840 MB | 26.7 s, 720 MB | 1.8 s | 1.3 s |

- The counts and the ranges were the same before and after, value for value, in every
  case.
- The narrow filter is the one of docs/solutions-database.md, "Filtering 102 million
  rows": a range on each of the five columns the rows are sorted by.
- With no filter, the 11.0 s run had one request fail and be sent again; the same queries
  took 6.3 s in a run without that.
- The value lists are 6.3 s and 25 MB of every first Run in a session.
- Under the wide filter, 18.9 s and 693 MB of the 26.7 s are the ranges of the 43 columns
  no filter names. A fifth of the rows pass that filter, so few row groups are skipped,
  and each of those columns is read wherever rows pass. The counts under it took 0.5 s,
  from what the value lists had fetched.

At the planning size one setup has about nine times these rows (docs/solutions-database.md,
"Filtering"). The reads that nothing skips grow with the rows. Whether the ranges under a
wide filter are worth what they cost over R2 is open in ROADMAP 4.7.

## What a redraw costs

Both viewers spend most of a redraw drawing the arrows' shafts, and that cost grows with
how long the shafts are on screen. Measured on matplotlib 3.11.2 with 200,000 arrows like
squish cancels (spread over 30 by 140 units, every facing, speeds 0 to 30) in a figure of
1,060 by 600 pixels, the Agg render alone, one colour for all. First the same arrows
under different views:

| The view | Render |
|---|---|
| Stretched to fill the plot, 25.7 pixels a unit across and 3.2 up | 1,475 ms |
| The same, widened 2 times, 12.8 across and 1.6 up | 1,035 ms |
| Widened 4 times, 6.4 across and 0.8 up | 767 ms |
| Widened 8 times, 3.2 across and 0.4 up | 600 ms |
| Square to their units, 3.2 pixels a unit both ways | 664 ms |

Then the parts of a redraw, in a stretched view fitted to the arrows, where the whole
takes 1,075 ms:

| What is drawn | Render |
|---|---|
| The shafts alone | 1,057 ms |
| The dots alone | 47 ms |
| The dots alone, a colour each, as the viewer colours them | 538 ms |
| Everything, a colour each | 1,577 ms |
| Everything, without antialiasing | 994 ms |
| Everything, the shafts as one path with gaps in place of a collection | 1,324 ms |

So the equal scale takes more than half off the render of a set as narrow as the
database's. About 600 ms is a fixed cost of 200,000 shafts, however short they are. A
colour for each arrow costs half a second, all of it in the dots. On an ending run's
142,216 arrows in the viewer, spread over about 560 units across and 810 up, the equal
scale made the redraw 2 to 4% shorter.

The arrow length changes what the shafts cost. Measured the same way on 200,000 arrows
square to their units, at 3.1 pixels a unit, the median of seven renders each, with the
lengths taken in turn (2026-12-08, the arrows ending at Mario's position):

| Arrow length | One colour for all | A colour each |
|---|---|---|
| 0, the dots alone | 45 ms | 551 ms |
| 0.5, the length at start | 615 ms | 1,120 ms |
| 1 | 727 ms | 1,229 ms |

So a length of 1 makes a redraw a tenth to a fifth longer than 0.5, and at a length of 0 a
redraw spends no time on shafts. The viewer stretches its interval so that a redraw takes
at most 5% of the wait before it (above). So at a longer length the viewer redraws less
often, and its redraws take no larger share of its time. A change meant to make redraws
faster should be measured against these tables.

## How the viewers are checked

- **CI** renders CSVs with the viewer headless and pins its status line: CI's 600-row
  sample plain and under a filter (`146 drawn, 453 filtered`), the text sample under two
  filters (`3 drawn, 5 filtered`, `1 drawn, 7 filtered`), the panel's counts on the text
  sample, the panel's ranges on the 600-row sample (under `MarioFSpd >= 10` the speed's
  "seen" begins at 10.019637, and at 0 with no filter), and the headless follow with its
  summary. The images are checked to exist, not compared.
- **The Autoscale box** has no test in CI: nothing there opens a window. It was checked by
  a script outside the repository that draws a `Plot` off screen, on matplotlib 3.9.4 and
  3.11.2: with and without a fixed view, and with the equal scale on and off, a zoom stays
  through redraws, new rows and a filter change while Autoscale is off, and the view is
  set again while it is on.
- **The Arrow length box** has no test in CI either. It was checked by scripts outside
  the repository on matplotlib 3.9.4 and 3.11.2 (2026-12-08). At every length an arrow
  ends at Mario's position, with its dot there. At 0.5 it begins where it began before
  the box, bit for bit, at 1 it is as long as his velocity, and at 0 only the dots are
  drawn. A change of the length sets the view again only while Autoscale is ticked. At
  every length a click picks the nearest arrow by its shaft or its dot, with one query
  for one click, in a plain and in a binned result, and a turn of the wheel over a dot
  picks nothing; without the window's check of the event, it listed the dot's row. The
  box applies a step of its buttons, or a number typed in, once it has not changed for
  200 ms, and refuses an entry that is not a number of 0 or more. Each window was driven
  step by step: the viewer on CI's samples with three tabs, one with a fixed view, and
  the database viewer on a made-up table in DuckDB.
- **Tier D** gates the viewer's cost while it follows two runs (above).
- **The database viewer** has no test in CI. It was checked by scripts outside the
  repository: its arrows and bins against plain SQL on the 100,000-row store and on
  results of 300,000 and a million rows made from it, its three sizes in every case, and
  its window driven step by step with a screenshot of each (docs/solutions-database.md,
  "Built"). The panel's queries of 2026-12-04 were checked the same way against the ones
  they replaced, over R2, with no filter, the narrow filter and one wide filter: the same
  counts and ranges, value for value ("What it costs"). The changes of 2026-12-07 were
  checked by a script on a made-up table in DuckDB, with no window: the arrows come from
  `xzYaw` and `xzSpeed`, rows without them are counted and not drawn, the ranges come from
  one query under the whole filter, the counts still list every value, the
  `SELECT * REPLACE` query draws the older rows, and a binning with the new columns is
  still read as one. Bringing those checks into the repository is open in ROADMAP 4.7.
- **A resize** was measured on both windows by a script that sets the window's size every
  16 ms (docs/performance-changelog.md, "2026-12-04: both viewers redraw once a resize has
  ended").

## The maintainer's decisions

| Date | Decision |
|---|---|
| 2026-09-19 | The viewer is live, very light, starts itself when a run is set up for it, has a tab per run, and takes no compute from the brute forcer. The BitFS stages show a fixed 900 by 900 square on the pyramid. |
| 2026-10-03 | The filter panel, in the manner of a shop's filters: every column a min and a max, the categorical ones as checkboxes with counts. Categorical columns are declared, never guessed. |
| 2026-10-06 | A categorical column is written as text where text makes sense: names, `true` and `false`, Mario's action in hex with its name. |
| 2026-10-13 | A value's count follows the filter on every other column. `Sampled` is a checkbox column in every tab. |
| 2026-10-17 | A range column's least and greatest follow the same rule. Replaced on 2026-12-07. |
| 2026-12-03 | The database viewer is an app of its own that shares the viewer's code where that makes sense, draws the viewer's arrows, and has one colour for now. |
| 2026-12-04 | The database viewer draws 200,000 arrows at the most, an arrow a row. A larger result is binned by a query the app writes into the box, where the sizes can be changed; the table lists the bins; a zoom only magnifies. Grouping on the screen by cells that follow the zoom was built first and rejected. |
| 2026-12-04 | The database viewer shows the base query's size, the binned result's size and the bin size explicitly. Both plots are square to their units by default; an Equal scale box, unticked, stretches each axis to fill the plot. A resize redraws the plot once, when it has ended. |
| 2026-12-04 | The database viewer opens a mirror with `--store <folder>`, as it opens any store; there is no `--mirror`. |
| 2026-12-05 | The database viewer starts with a double click and no argument, on Windows and Linux alike. The store is chosen in the app and kept for the next start. The store window waits for the reader at the start, with the store chosen last in its box: a first window that opened that store by itself closed before he could choose another. Updating a mirror from the app is not built: the maintainer is thinking about how partial updates will work. |
| 2026-12-07 | The arrows show Mario's velocity over the ground, not his facing and forward speed. The CSVs and the database have its x and z parts, its size and its direction. |
| 2026-12-07 | A range column's "seen" follows the column's own filter too: it is over the rows the whole filter passes. A value's count keeps the rule of 2026-10-13. |
| 2026-12-07 | With Autoscale unticked, no redraw or update of the viewer changes the plot's scale, on a tab with a fixed view as on any other. |
| 2026-12-07 | The pipeline writes no movies. A squish cancel's movie is made in the database viewer. |
| 2026-12-08 | Each window sets the arrows' length: at 1 an arrow is as long as Mario's velocity, at 0 only the dots are left, and at the length at start an arrow begins where it began before. Every arrow ends at Mario's position, with its dot there; until then it went on one unit past it. |
