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
| `analysis/viewer_shared.py` | What both use: the arrows, the box that sets their length and the buttons that choose what they show, the scale of the plot, the redraw after a resize, the filter panel, and the filter's text. |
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

An arrow stands for one of Mario's states. It points the way he faces, or the way he moves
over the ground, as the window's Arrows buttons choose (below). It goes from behind his
position to his position, where it ends in an arrowhead: a triangle whose tip is exactly
on his position (the maintainer, 2026-12-08). So a fast state has a long arrow, its head
shows which way it points, and the tip marks where Mario is. A state with no speed has no
shaft, only its head, which still points along the direction. A state with a negative
speed has its shaft ahead of his position, coming out of the head's tip (below). The
shafts are 0.4 points wide at every zoom.

A head never hides how long its arrow is (the maintainer, 2026-12-08): it is a third as
long as its arrow on the screen. At the most it is 6 points long and 4.5 points across its
base, and a shorter head has the same shape. So a long arrow ends in a head of the usual
size, and a short arrow in a small one.

No head is too small to see (the maintainer, 2026-12-15): the shortest a head can be is 3
points long, at every zoom. An arrow shorter than that on the screen has no shaft, so its
head is all that is drawn of the state. That is a state with no speed, and a slow one. A
3-point head shows where the state is and which way it points. It has about as much ink
as the dot that marked every state until 2026-12-08. So a slower state is never drawn
smaller than a faster one, and no state is missing from the plot. An arrow under 9 points
long has a 3-point head, which is then more than a third of it.

Zoomed in more than 3 times, the shortest head is 1 point times the zoom: 4 points zoomed
in 4 times. So it grows with the plot as the plot is zoomed in, as an arrow does (the
maintainer, 2026-12-08). A short arrow's head grows as well, since its arrow does, until
it is 6 points long. Zoomed in far, every head is 6 points long, and the arrows move
apart. A change of the window's size is not a zoom: the shortest length stays what it was.
At the arrow length 0 there are no arrows to measure against, and every head is 6 points
long at every zoom.

Until 2026-12-15 the shortest head was 1 point times the zoom at every zoom: 1 point at
the view the window sets, and half a point zoomed out 2 times. A head 1 point long is
less than one pixel of ink. The maintainer reported that states with no speed did not
show on the plot unless the arrow length was 0. Slow states did not show either, and
they are many: in the setup the database viewer starts on, 24 in 100 of the store's
2,742,972 squish cancels have a forward speed over 0 and under 1, and 0.8 in 100 have
none (2026-12-15). At that view such an arrow is under 2 pixels long.

The third, the 6 points, the 3 points and the 1 point times the zoom are the agent's
choices, not yet reviewed (ROADMAP 4.4).

Until 2026-12-08 an arrow went on one unit past his position and ended in a dot there.
That day the maintainer moved the dot to his position, and then asked for a head in its
place, since a dot shows no direction. The dot was 3 square points, about 2 pixels across.
At first every head was 6 points long at every zoom. Then he asked for the heads to grow
and shrink with the plot, and for a few hours a head was 6 points long at the view the
window sets, times the zoom: 24 points zoomed in 4 times. He found them much too big. At
the view the window sets they hid the arrows' lengths, since most arrows of a dense plot
are a few pixels long there, and zoomed in it was worse. So the same day a head became a
third of its arrow, as above.

The direction is in the game's angle units, 65,536 to a turn. A direction of 0 points
toward +z, down the plot, and 16,384 toward +x, to the right (the plot's axes, below).
Under Velocity a Mario who does not move has no direction of his own: the game gives him
0, which would point his head down the plot. So his head points the way
he faces instead, as under Facing (the maintainer, 2026-12-08). Each viewer makes that
change where it reads the direction, before it bins: such a state is binned by his facing
too, so two of them at one place that face two ways are two arrows.

A negative speed begins the arrow ahead of him. That is a negative forward speed under
Facing: Mario moving backward. Its head still points the way he faces, with its tip on
his position, and the shaft comes out of the head's tip and runs forward (the
maintainer, 2026-12-12). So an arrow whose shaft is ahead of its head is a Mario moving
backward. Until then the head pointed back to him, the
way he moves, and a negative speed looked the same as a positive one the other way.

How far behind his position an arrow begins is the **arrow length** times his speed, the
speed the Arrows buttons choose (the maintainer, 2026-12-08). On a dense plot long shafts cover one another,
and short ones hide how fast a state moved, so each window sets the length in an **Arrow
length** box beside Equal scale:

- 0.5, the length at every start, begins an arrow half his speed behind him, where the
  arrows began before the box.
- At 1 an arrow is as long as the speed: his forward speed under Facing, and under
  Velocity the distance he moves in a frame.
- At 0 no shaft is drawn, only the heads.

The box's up and down buttons step it by 0.1 from 0 to 1. Any number of 0 or more can be
typed in, and Enter applies it. Anything else is refused with a message, and the box goes
back to the length the arrows are drawn at. The plot is redrawn once the box has not
changed for 200 ms
(`SETTLE_MS`), so a button held down redraws it once, not at every step: a redraw of
200,000 arrows takes about a second ("What a redraw costs"). A change redraws the plot as a
change of Equal scale does. With Autoscale ticked, the view is set again: fitted to the
arrows, or a run's fixed view. With Autoscale unticked, the view stays. In the viewer the
length applies to every tab. Like the Autoscale and Equal scale boxes, the length is not
saved: it is 0.5 at every start.

What the arrows show is chosen with two **Arrows** buttons beside the Arrow length box
(the maintainer, 2026-12-08):

- **Facing**, the choice at every start: the way Mario faces, and his forward speed
  along it.
- **Velocity**: his velocity over the ground, the x and z parts of his velocity. That is
  the way he goes and how fast.

On the ground the two are nearly the same. In the air they are not: a stick held across
his facing moves him 10 units a frame sideways, and his forward speed leaves that out. So
only Velocity shows where a falling Mario is going. Before the buttons, the arrows showed
the velocity alone from 2026-12-07, and the facing alone until then. Like the Arrow length
box, the choice is not saved. In the viewer it applies to every tab.

The CSVs have the facing and the forward speed as `MarioFYaw` and `MarioFSpd`, and the
velocity as `MarioXVel`, `MarioZVel`, `MarioXzSpd` (its size) and `MarioXzYaw` (its
direction). The database has them as `faceYaw`, `fSpd`, `xSpeed`, `zSpeed`, `xzSpeed` and
`xzYaw`. The velocity's direction is the game's own `atan2s` of its two parts: 0 toward
+z, 16384 toward +x, and 0 for a Mario who does not move. `MarioXzVelocity.hpp` works out
its size and its direction, for the CSVs and the solutions alike.

A change of the choice is not a plain redraw. Both viewers group states into bins by their
direction and speed, among other things, so new columns need new bins. The viewer reads
every tab's CSV again from its start, as a filter change reads its tab's. The database
viewer runs the last Run's query again. Each viewer's section below has the details.

The shared module draws whichever direction and speed it is given. `ArrowSource` is the
buttons. It tells the window when the choice changes, and a click on the choice already in
force tells it nothing. A window greys the buttons while it cannot act on a change.

`Arrows` draws a set of them in one call, at a given length. A colour is given for all of
them or one for each. A later call replaces the arrows in place. The shafts and the heads
are two matplotlib collections, `ArrowPart`. Each has one shape, a line for the shafts and
a triangle for the heads. At every draw, each arrow gets a transform of its own, worked out
from the plot's scale at that moment: it turns the shape the way the arrow points on the
screen and moves it to the arrow's place there. So a head points along the arrow's
direction and its tip is on the position at any zoom, with Equal scale unticked and with
an axis inverted too. A shaft ends at its head's base. A negative speed's shaft is ahead
of the head instead, and runs from the head's tip to where the arrow begins. The viewer fades the
arrows of old frames, and a shaft that went on to the tip would show as a darker line
inside a faded head. A shaft along an axis is not moved to the nearest pixel, as
matplotlib would move it, so it stays on its head's middle line.

Each head's length on the screen is worked out at every draw too: a third of its arrow's
length on the screen (`HEAD_SHARE`), and at most `HEAD_LENGTH`, 6 points
(`ArrowPart.place`). At the least it is `HEAD_SEEN`, 3 points, or `HEAD_LEAST`, 1 point,
times the **zoom**, whichever is more. The head's transform scales the
triangle to that length, and the shaft's begins the shaft at that head's base. The two
parts work the length out alike from the same arrows, so a shaft always ends at its own
head's base. At the arrow length 0 the heads are given no arrows' lengths, and every head
is 6 points long.

The zoom is how many times the plot is zoomed in since the view the window set last.
`view_set()` marks such a view. `fit()` calls it, and the viewer calls it when it sets a
run's fixed view. At the plot's first draw after that call, the plot's scale, in pixels per
unit, is taken as a zoom of 1. A later draw's zoom is its own scale divided by that one.
With Equal scale unticked one axis can be zoomed alone. The zoom is then the mean of the
two axes' zooms (the square root of their product): a head is scaled as much along as
across, so it keeps its shape. A change of the room the plot has in the window is not a
zoom: a resize of the window or of the plot's pane, the toolbar's Configure subplots, or a
move to a screen with another number of dots per inch. Through such a change the zoom
stays what it was. A zoom and a resize between the same two draws would count as the
resize alone; in a window each is drawn as it happens.

In one colour, as in the database viewer, the heads are filled as one shape. matplotlib
fills the shapes of a collection one at a time unless they are all the same, as the dots
were, and the heads are each turned their own way. Filled as one, 200,000 heads 6 points
long take 0.3 s where one at a time they take 0.5 s on matplotlib 3.11.2 (on 3.9.4 both
take 0.3 s; measured when every head was 6 points long, "The arrows"). In an
opaque colour the picture is the same, but for a few pixels where the edges of two heads
overlap: with 300 arrows in a figure of 600 by 600 pixels, 418 pixels differed, by 66 of
255 at the most. A colour for each arrow draws them one at a time.

At a length of 0 the shafts are hidden, and a redraw spends no time on them. `fit()` sets
the view to the arrows, their positions alone at a length of 0, with a margin of 3% of
their extent on each side, one unit at the least. `ArrowLength` is the box. It gives the
window the new length once the box has not changed for 200 ms.

The database viewer makes its arrows clickable; the viewer does not. A click counts for an
arrow when it is within 5 pixels of the arrow's shaft or head (matplotlib's default for a
collection). `nearest()` finds, among the arrows a click counts for, the one whose line on
the screen is nearest the click: the line from where the arrow begins to its tip, or from
its head's base for an arrow shorter than its head. The line goes on through the head,
where the shaft stops at the head's base, so a click inside a head is measured to the
head's middle, not to the end of its shaft. Since 2026-12-08 the dots, and then the heads, can be clicked too. Around a
shaft, matplotlib counts a click only in a band beside it that stops at the shaft's ends.
So a shaft a few pixels long could be clicked only on those few pixels, and at a length
of 0 there is no shaft to click. A click near both a shaft and a head is reported twice by
matplotlib, once for each, and the window acts on the first.

### The plot's axes

Both plots show the level from above (the maintainer, 2026-12-09). The game's x runs
across the plot: -x is on the left and +x on the right. The game's z runs down it: -z is
at the top and +z at the bottom. Until that day z ran across the plot and x up it.

An arrow's direction is a game angle, drawn as the game moves Mario: along x by the sine
of the angle and along z by its cosine. So an angle of 0 points down the plot, 16,384 to
the right, 32,768 up and -16,384 to the left. On a run's plot the arrows then point along
the path the positions take.

To put +z at the bottom, the plot's y axis is turned upside down when the arrows are made
(`Arrows` in `viewer_shared.py`). matplotlib leaves the axis upside down when it moves the
view itself: under the equal scale, at a zoom box or a pan, and when it fits the view to
the first arrows of a window whose Autoscale box is unticked. When the code sets a view,
it passes the larger z as the plot's bottom: the fit to the arrows (`Arrows.fit`) and the
viewer's fixed view both do. Passed the smaller z as the bottom, matplotlib would turn the
axis right side up again.

The change is the viewers' alone (the maintainer, 2026-12-10). What a run writes for its
viewer is as it was: a run names its plot's two columns as `x` and `y`, `MarioZ` and
`MarioX` by default (`Visualization.hpp`), and the viewer draws `y` across and `x` down.
That is the plot from before 2026-12-09 turned a quarter turn clockwise, so the viewer
draws a run of any build the same way. A run's fixed view is in the same two columns: its
`x` and `width` are along the `x` column, which is drawn down, and its `y` and `height`
along the `y` column, drawn across. The committed config's view is centred on the
pyramid's home, x -1945 and z -715, so its `x` is -715 and its `y` is -1945. The database
viewer draws `marioX` across and `marioZ` down. Its queries list `marioZ` first, as they
did before.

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
the data is never cut off. matplotlib chooses which axis to widen from the plot's data
limits, which are the extent of the arrows. So `Arrows.draw` sets them to its arrows at
every draw. Limits left over from earlier arrows would make matplotlib narrow the view of
a larger result instead, and cut off some of its arrows. matplotlib 3.11 (not 3.9) logs
a warning at every such draw when the view's limits were set by code; the module filters
that one message out, since the widening is what is wanted.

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
2026-10-03). It has a section for each column, headed by the column's name, on two lines
when the name is wider than the panel. The sections are in groups of related
columns, each under a header that opens and closes the group on a click (the maintainer,
2026-12-08). The database viewer's panel had 57 columns, and in one long list a column
was hard to find. It has 62 now: its partition section took four ("The partition
section"), and its Pyramid on a frame offset group brought nine ("The filter panel and
the query it writes"). Every group starts closed, so the panel opens on the list of
groups. The exception is a group the viewer names to start open: the database viewer's
Pyramid on a frame offset group (the maintainer, 2026-12-13). A header counts the group's
columns, and says how many of them are filtered, so a filter in a closed group is not
hidden.

Each viewer names its groups and their columns in order, `FILTER_GROUPS` in its own
file. The panel shows the groups that have a column in the data, in that order. A column
that no group names goes into a last group, "Other columns", in the data's order. So a
column added to a stage's CSV, or to `sc_db.py`, is still shown before anyone gives it a
group. The database viewer's Run config group names no columns. Its columns are the
settings of the runs' configs, which the panel gets at the first Run. The viewer adds each
of them to the panel's `group_of` before the panel shows it.

| Viewer | Groups |
|---|---|
| The viewer | Search (`Shot`, `Frame`, `Sampled`, `Phase`, `Move`); Mario (his position, facing, speeds and action); Pyramid (the normal, `XzSum`, `StepsX`, `StepsZ`); Oscillation (`Oscillation`, `Crossing`); Approach, leave and fall (`Approach`, `Boosted`, `LeaveAction`, `Departed`, `SquishEdgeDist`, `CeilingStop`); Squish probe (`SquishCancel`, `Catch` and the probe's action, speed and height) |
| The database viewer | Mario at the squish (his position, facing, speeds, `squishAction`, `squishFrame`); Place at the squish edge (`edgeAlong`, `edgeOutside`, `heightAboveLava`, `edgeFacing`); Pyramid (the normal before and on the squish's frame, `xzSum`, `framesToSpare`); Pyramid on a frame offset (`frameOffset`, the normal on that frame, `normX` to `normZ`, the point `pointX` and `pointZ`, and at the point `floorHeight`, the height of the top, and `ceilHeight` and `ceilNormY`, the height of the side over it and the y of that side's normal); Approach, leave and fall (`approach` to `leaveEdgeDistance`, then `strainBackFrames`, `nutLandings`, `ceilingStop`); Bully pushes (the push counts and lengths, the two push columns, `placementsPlayed`, and `probeIndex` to `probeHeight`: where the probe put the bully for the first push that cancels the squish, and Mario after it); Track platform (`trackPlatformIndex`); Run (`run`, `ordinal`, how it was checked and made, and where its inputs are); Run config (the settings of the runs' configs that differ between the runs, from the first Run on) |

The database viewer's `pyramid`, `corner`, `edge` and `trackPlatformContact` are in none
of its groups, and not in "Other columns" either: the partition section above its panel filters
them, and the viewer does not give them to the panel ("The partition section").

What the sections show, and the list above them:

- A **categorical** column has a checkbox for each value, with the number of rows that
  hold it. Checked values pass; with none checked, every row passes. Which columns are
  categorical is declared, never guessed from their values (the maintainer, 2026-10-03):
  in the viewer by the run's `categorical` list, in the database viewer by `schema.json`.
  A column added to `sc_db.py` since the store's last publish is not in the store's
  `schema.json` yet, so for it the database viewer goes by `sc_db.py`'s own list.
  A categorical column with more than 256 values (`FACET_VALUES_CAP`) becomes a range,
  and its section says so.
- Every other column has a **min** and a **max** box. Under them it shows the least and
  greatest value seen. Either box may be left empty.
- A column the data names as **searched** has a box for text instead: a row passes when
  the column's text contains what is typed there, case ignored, and an
  empty box passes every row. Only the database viewer has such columns: the stages'
  titles and the sweep's run names in its Run config group (the maintainer, 2026-12-12),
  which hold a value for each run, so that a checkbox for each would make a list of a
  hundred and more.
- A column the data names as a **parameter** is not a filter. It is a value that the
  filters on other columns are worked out with. It has one box, and a line under it that
  says what the box takes, where the viewer gives one. Only the database viewer has such
  columns: the frame offset and the point of its Pyramid on a frame offset group (the
  maintainer, 2026-12-13; "The filter panel and the query it writes"). The frame offset
  has a line under its box, and the point has none. A value the data refuses is named in
  the panel's message,
  and the box shows the value in force again. A parameter is not in the list of filters in
  force, a group's header does not count it as filtered, and Clear all leaves it as it is.
- **Enter**, in any box, applies every box of the panel as it is typed, whether it was
  applied before or not (the maintainer, 2026-12-13). So a frame offset, a point and the
  filters that use them go in with one Enter. The parameters given a value go first, since a
  filter may need one. Then the filter of every min, max and text box goes in, with the
  checkboxes as they are. The emptied parameters go last, so that a filter that needs
  one can be dropped in the same Enter. What is refused is named in the panel's message,
  and the rest still goes in. A bound that is not a number leaves the bound in force. A
  refused parameter keeps its value. A filter the data refuses as a whole, such as one
  with a min above its max, leaves the filter as it was. With nothing typed since the
  last change, Enter does nothing. A checkbox applies itself when it is clicked. Both
  viewers' panels work this way, since they are the same panel.
- Columns that a viewer names as **paired** share a row, side by side, each with its name
  over its box: the database viewer's `pointX` and `pointZ` (the maintainer, 2026-12-13).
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

The panel does not read data itself. It is given its groups, and an object with the filter in force and
these: `facets()`, each column's counts or range; `facet_order(name)`, the order of a
column's values; `format(name, value)`, a value as the column shows it;
`parse_bound(name, text)`, a typed bound as a value; `describe(name, part)`, a column's
filter as the list at the top writes it; `overflowed`, the categorical columns shown
as ranges; and, if it has them, `searched`, the columns with a box for text, and
`parameters`, the columns that are values, each with its value in force, with
`parameter_hint(name)`, the line under its box. A column's filter has the keys `min`,
`max`, `values` and `contains`, those in force. Every change is handed to a callback as the
whole new filter, and a parameter's text to a second callback, `on_parameter(name, text)`.
Each returns the message when it refuses the change. A viewer that gives a third
callback, `on_apply`, gets an Apply button beside Clear all that calls it, and turns the
button on and off with `offer_apply`. Only the database viewer gives one ("The filter
panel and the query it writes"). The viewer's `RunData` and the
database viewer's `StoreData` are the two such objects.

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
`MarioZ`, `MarioX`, `MarioFYaw`, `MarioFSpd`, which the pipeline's committed config keeps;
the viewer draws `y` across and `x` down, as "The plot's axes" says; the last two are what
Facing draws, and Velocity draws `MarioXzYaw` and `MarioXzSpd` in
their place), the bin sizes (`binX`, `binY`, `binAngle`,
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
within a shot the later row. Under Velocity the plotted direction of a row with no
velocity, `MarioXzSpd` 0, is the run's facing column, `MarioFYaw` unless the run names
another (the arrows, above). So memory is bounded by the bins, not the rows. A table of
more than 200,000 bins (`maxSegments`) has its bin sizes doubled until it fits, and the
status says so (`bins x4`). Since the rows are gone, a changed filter reads the CSV again
from its start, at the configured sizes, as an opening tab does.

A change of the Arrows buttons also reads every tab's CSV again from its start, since the
bins are by the plotted direction and speed. The selected tab reads its CSV at once, and
the others at the next refresh. A tab opened later takes the choice in force. Under
Velocity a CSV without `MarioXzYaw` and `MarioXzSpd`, from a run made before 2026-12-07,
is missing columns: the tab says which and stays empty until Facing is chosen again. So
is one without the facing column, which Velocity reads too; every stage writes it.
Reading costs what it cost when the tab opened, and the window does not answer meanwhile.
Measured on 2026-12-08: 0.13 s for a CSV of 4 MB and 21,159 rows, and 3.9 s for one of
100 MB and 351,541 rows. The largest CSVs in `analysis/runs` that day were 350 MB, about
13 s. Keeping a second set of bins
for the other choice would make a change instant, at the price of more work on every row
the viewer reads while the run goes on. The viewer's first rule is to take no compute from
the brute forcer, so it reads again instead.

A run's parameters file names the arrows' columns for Facing. A run started from a config
that names the velocity columns as `angle` and `speed`, as the committed config did from
2026-12-07 to 2026-12-08, draws its velocity under both choices.

### The plot

Each bin is an arrow (above). Its colour is the shot that found it, from orange for the
oldest to green for the newest, and it fades from opaque to a fifth with the frame, so
late frames are faint. The CSV's `Shot` is each thread's own count, so a run's first
minute is one shot and all green. The title is the run's title over its status: rows
read, bins drawn, rows filtered and unreadable, how far the bins were doubled, the filter,
and whether the run has finished.

A tab's first draw sets its view. A tab whose run has a fixed `view` shows that window,
square to its units (the maintainer, 2026-09-19: a 900 by 900 square on the pyramid for
the BitFS stages, centred on its home at x -1945, z -715). Any other tab is fitted to its arrows, and follows the Equal scale box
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
R2 needs a key in the user's key file (README.md, "The solutions database"): the
publisher's for now, a reader's once the readers' keys are made (the maintainer,
2026-12-04). Key… in the store window saves it there ("The key window"). The window's
title names the store, and no message shows the key.

The app runs in `sc_db.py`'s environment and makes it on its first start, which needs
Python 3.11 or later. A start with no console that finds the environment in need of an
install starts again in a console, which shows the install. An error that ends the app is
shown in a message box, and on the console when there is one. An error of the app's own
code while it runs is shown on the status line. `--exe` and `--config` are for the movies
(below), which `sc_db.py m64` makes from the same store.

The app's release (ROADMAP 4.52; README.md, "The database viewer as a download") is the
same app packed by PyInstaller in its one-folder mode, with its own Python and packages,
for a reader without a clone: `db_viewer.exe` on Windows and `db_viewer` on Linux, with no
launcher and no environment to make. It has no Python to start, so it runs `sc_db.py`'s
commands itself, as `db_viewer sc-db <command>`, and reads their output as it reads
`sc_db.py`'s. Every file it writes goes into the `data` folder beside its program (the
maintainer, 2026-12-12): the settings file and the key file of the store window, the
mirrors New mirror… makes unless told another folder, DuckDB's home and the files it
spills to disk, matplotlib's settings and font cache, and the temporary files. Its first
code, a run-time hook (`analysis/release/runtime_hook.py`), sends the temporary folder
there before any package is imported, and on Linux the cache folder too, where fontconfig
keeps its cache. The app then gives matplotlib its folder there (`release_start`).
DuckDB loads its extension for `r2://`, httpfs, from the release's own folder, which the
release is packed with, and downloads none (`duckdb_connect` in `sc_db.py`). When the
release cannot write its `data` folder, as in Program Files, it says so in a message box
and stops. Until the box is closed, the system's temporary folder holds one folder of
the release's. The code PyInstaller runs at the start makes it for matplotlib, before
the app's code runs, and removes it when the app ends. The release looks for a newer
release at each start and updates itself from its store window (below).

### The store window

It lists the stores this machine knows: the store open, or asked for at the start, the one
chosen last, the mirrors on this machine's list that are there, the one `SC_DB_STORE`
names, and the store on R2. Its box also takes a store typed in, and Folder… picks a
folder. Open, or Enter, opens the chosen store on a thread of its own, so that the window
answers while it opens; Open is greyed meanwhile. A store that cannot be opened is refused
in the window with the reason: no store in the folder, no key for R2, R2 refusing the key,
a store still in the first layout of the squish cancels' folders, with the command that
moves it, `sc_db.py migrate` (docs/solutions-database.md, "The store"), or a store in a
layout newer than the viewer reads, which a newer viewer reads (`git pull`, or in the
release a newer release; ROADMAP 4.52).
The store on R2 was moved on 2026-12-12 (ROADMAP 4.7). When the chosen store opens, the window closes and
the store is kept in the settings file for the next start. Only a store chosen there is
kept, so one that `--store` opened is not. Typing goes to the box as soon as the window
opens, and Enter works from anywhere in the window. Cancel, Escape or the window's close
button closes it and changes nothing.
It opens in the middle of the main window, or of the screen when it is the first window.

Under the box a grey line says what the folder in the box holds, read from its manifest as
the box changes: a mirror, with the store it copies, its filter and when it was last
brought up to date, or a store of its own. For a store on R2 it says whether the key file
has a key for the store's bucket, has one without a value for each field, or has none,
or that there is no key file yet or that it cannot be read. It never shows a value of a
key, and it reads nothing from R2. A mirror made before 2026-12-09 is named as one that
Sync cannot bring up to date, to be deleted and made again. A later mirror made before
2026-12-12 is in the first layout of the store's folders: the line names it as one the
viewer does not read, which Move to the new layout moves (below). Open refuses it, and
names the command that moves it, `sc_db.py migrate` (docs/solutions-database.md, "The
store"), or in the release that button.
A mirror in a layout newer than the viewer reads is named as one that a newer viewer
reads (`git pull`), and Open refuses it. Delete mirror still deletes it.
Delete mirror, at the left of the buttons, is
greyed unless the box names a mirror (the maintainer, 2026-12-09). It asks first, with
the mirror's files and their bytes, and then deletes it as `sc_db.py mirror --delete`
does: its files, its folder
unless that holds files of the reader's, and its place on the list, which the box's list
loses too. The store it copies is not touched. It refuses the mirror the viewer has open,
whose files the viewer reads, and a delete that cannot remove a file, as when another
program has it open, says so and leaves a mirror that can be deleted again.

Move to the new layout, beside Delete mirror, is greyed unless the box names a mirror in
an older layout of the store's folders than the viewer reads (ROADMAP 4.52). It asks
first, then moves the mirror as `sc_db.py migrate` does, in a process of its own, and
shows on the message line what that prints: every file of the mirror's squish cancels is
written again in the new layout. It refuses the mirror the viewer has open. A move that
is stopped, as by closing the window, leaves the mirror in one layout, the old or the
new: the manifest that names the layout is written after the new files. A mirror made
before 2026-12-09 is not offered it, since it is deleted and made again (above). In a
clone the button serves the mirrors in the first layout. In the release it serves the
mirrors an older release made, once an update brings a release that reads a newer
layout.

Key…, beside Folder…, is greyed unless the box names a store on R2 (the maintainer,
2026-12-12). It opens the key window for that store's bucket (below). Once a key is
saved, the grey line says the key file has one, and the message says where it was saved.
When the viewer has a store of that bucket open, the message adds that the open store
keeps the key it was opened with until it is opened again: the viewer's connections to
the store were made with that key, and keep it.

In the release, a line at the bottom of the window says which release this is: its commit
and the day it was made, from the `version.json` beside its program (the maintainer,
2026-12-14; ROADMAP 4.52). A release from the release workflow then looks for a newer
release once each time it starts, on a thread of its own: it reads the latest release's
version file on GitHub. The line then says one of three things. This is the latest
release; or a newer one is out, with its commit and its day, and an Update button appears
beside the line; or the look failed, and why. A pack made outside the workflow says that
it does not look. Update asks
first, with the size of the download. It downloads the pack into `data/update/` and checks
it, with its progress on the message line. Then the store window and the viewer close, and
the new release's program puts the new release in this one's place and starts the viewer
again (`analysis/viewer_update.py`). A download that fails says why, and this release stays
as it was. Closing the window stops a download. After an update, the line in the first
store window says which release this one was updated from. While Update or Move to the
new layout runs, Open does nothing.

### The key window

It saves the key for one bucket on R2 in the user's key file (README.md, "The solutions
database"): the bucket of the store in the store window's box (the maintainer,
2026-12-12). Its text names the bucket and the file's path, and says that whoever made
the key has its three values, and where Cloudflare's dashboard shows them: a reader is
given a key, and does not see the dashboard. It has a box for each: Account ID, Access Key ID and
Secret Access Key. The secret's box shows a dot for each letter. The boxes start empty,
and a key saved before is never shown. Typing goes to the first box when the window opens.

Save, or Enter, takes the three values with spaces at their ends left off, and asks for
all three. It then checks the key on a thread of its own, so that the window answers
meanwhile: Save is greyed, and the message says that R2 is being asked. The check
(`R2Store.check` in `sc_db.py`) reads one byte of the store's manifest with the key, and
tries once. It takes about a second. A command tries five times, which takes several
seconds after a wrong Account ID. A manifest that is not there is no refusal, so the key
of a new bucket can be saved. When R2 takes the key, the key is saved (`save_r2_key`), and
the window closes. The file's keys for other buckets stay. The file is written whole and
at once, and on Linux and macOS it is the user's alone (0600) before the key is in it.
When R2 does not take the key, the window stays, nothing is saved, and the message says
why, in red:

- An Account ID with a character that cannot be in an address, such as a space, is
  refused before R2 is asked.
- R2 makes no secure connection to the address of the Account ID. It makes none for an
  account that it does not have, so the Account ID is most likely wrong.
- R2 answers 401: it knows no token with the Access Key ID in the account of the Account
  ID. One of the two is wrong, or the token was deleted.
- R2 answers 403 SignatureDoesNotMatch: the Secret Access Key is not that token's.
- R2 answers 403 AccessDenied: the token may not read the bucket. A token made for one
  bucket gets the same answer for a bucket that the account does not have.
- R2 answers 404 NoSuchBucket: the account has no such bucket.
- R2 cannot be reached at all: the message asks whether the machine is online.
- Any other answer is given as R2's code and message, with the key's values replaced by
  the names of their boxes.

A key file that is not JSON, or not a JSON object, is not written over, since it may hold
keys the user wants to keep. The message says so, and the grey line under the store
window's box has said so already. Cancel, Escape or the window's close button closes the
window and saves nothing, even while a check is under way. The window opens in the middle
of the store window. Until it closes, the app's other windows take no clicks or keys;
then the store window takes them again.

### The window

Along the top runs the store line: "Store", Change…, New mirror…, Sync, and the store's
location; for a mirror also the store it copies, its filter and when it was last brought
up to date, or that it has not been yet. The text wraps at the window's width. Under it,
from left to right: the partition section over the filter panel ("The partition section");
then, from top to bottom, the three sizes, the plot
and its toolbar, the query bar (Run, Reset, Autoscale, Equal scale, Arrow length,
Arrows), the query box, the table with its label and "Back to the result", and the
movies' bar. The status line runs along the bottom and wraps at
the window's width. The panes are separated by sashes. A query runs on a thread of its
own, one at a time, so the window answers while DuckDB works. Run and the Arrows buttons
are greyed while a Run's query runs, and the Arrows buttons also while a click's rows are
listed.

Change… opens the store window. A store it opens gets a new main window in this one's
place, and this window's query thread and timers end with it. Change… is refused, with a
message on the status line, while a query runs, movies are made, or a mirror is made or
brought up to date, which would go on unseen.

Each Run reads the store as it is when the Run starts (the maintainer, 2026-12-09). Its
query thread reads the store's manifest first, and when the store has changed since the
views were made (a publish, a merge or a retraction, or for a mirror a sync), it makes the
views again before the query. What it had found from the old views goes with them: the
categorical columns' values, which a Run of the panel's query lists again, and the files'
statistics. The status line then begins "The store had changed since the last query", and
the store line is written again. When nothing has changed, that is one small request to
R2, about a tenth of a second, or a read of a file on the disk. A switch of the Arrows
buttons, which runs the result's query again, does the same; a click on an arrow does not,
and reads the views as they are. Until that day the views were made when the store was
opened, and a store open in a window showed the rows it had then.

### The mirror operations

The maintainer's workflow (2026-12-09; docs/solutions-database.md, "Mirrors"): a reader
works on mirrors, each with the squish cancels that pass a filter, made and brought up to date
from the app, never by themselves. A mirror is a store in a folder, opened as any other.

New mirror… opens the new mirror window, one at a time; pressed again, it brings that
window to the front. The window does not hold up the main one: its queries go on while a
mirror is made. It offers:

- the store to copy: the store open, or for a mirror the store that mirror copies, with
  the other in the box's list;
- the folder: a new one under `analysis/mirrors/`, named by the time, or any new or empty
  folder typed in or picked with Folder…;
- the filter: the panel's conditions, as the query box has them after its `WHERE`, joined
  by `AND`, to be edited. Empty, the mirror has every squish cancel of the store. A filter
  on the Run config's settings is one of those conditions, and `mirror` takes it: it asks
  the runs table about a row's run (since 2026-12-12; docs/solutions-database.md,
  "Mirrors").

Make runs `sc_db.py mirror <folder> --store <store> --where <filter>` in a process of its
own, with no window and no input, and shows what it prints in the window's box as it
comes. The filter is given even when empty, so that a folder holding a mirror of another
filter is refused, not brought up to date. Stop ends the process; the folder then holds the
mirror with what it held before that sync, nothing for a new one, and Make with the same
store, filter and folder brings it up to date. When Make ends well, Open it opens the
mirror in place of the store open, through the store window, and keeps it for the next
start. When it fails, the end of what it printed says why. Closing the window while a
mirror is made asks first, and stops the making.

Sync, greyed unless a mirror is open, brings it up to date by its own filter: `sc_db.py
mirror <folder>` in a process of its own. Each line it prints goes on the status line as
it comes, and its last, the mirror's count and what the sync added, stays there when it
ends well. The button reads Stop meanwhile, and ends it. Until it ends, Run, the movies
and Change… are refused with a message, the Run and Arrows buttons are greyed, and a click
on an arrow lists nothing; Sync itself is refused while a query runs or movies are made. A
sync may remove files of the runs table that the open views name. When it ends, well or not, the
views are made again if the mirror changed, without the note a Run's status line gives.
A stopped sync leaves the mirror as it was. Closing the main window stops a sync or a
mirror being made.

### The partition section

The squish cancels divide first by four things: the pyramid, the oscillation corner, the
axis the squish edge runs along, and whether Mario touched the track platform (the
maintainer, 2026-12-12, and the pyramid 2026-12-14; docs/solutions-database.md, "A folder
for each answer on the track platform"). A reader usually works on one combination of the
four, or a few. So above the filter panel the database viewer has a section for them
alone, always shown and never closed, with a checkbox for each value (the maintainer's
sketch, 2026-12-12, with the Platform line added above it):

```text
Partitions
Platform         [ ] X-   [x] X+
                 X-   X+
Corner           [ ]  [ ]  Z-
                 [x]  [ ]  Z+
Axis             [x] along x   [ ] along z
Track platform   [x] unassisted   [ ] assisted
```

- **Platform**: the pyramid the squish cancels are on, the store's `pyramid`, which is the
  pyramid's object slot (the maintainer, 2026-12-14). Of the level's two tilting pyramids,
  X- is the one further toward -x, slot 83 with its home at x -2866, and X+ the other,
  slot 84 at x -1945, the pyramid of the committed setup (`BitFsObjects.hpp`). The
  line is a little apart from the corner boxes under it, whose X- and X+ are the corners
  of a pyramid, not the pyramids.
- **Corner**: the corner of the pyramid the squish cancels are at (the maintainer,
  2026-12-13), with the four corners laid out as the plot shows the level, -x on the left
  and -z at the top. So the box a reader checks is where the plot shows the squish
  cancels. The box under X- and beside Z- is corner 3; the others are 2 (X+, Z-), 4 (X-,
  Z+) and 1 (X+, Z+), the corners of the glossary (AGENTS.md). The store's `corner` is
  another corner: the one the oscillations ran in. The final run goes from there to the
  neighbouring corner that is on the squish edge, and the squish is at that corner. For an
  edge along x the two corners differ in z, for an edge along z in x. So the store's
  corner 3 has its squish cancels at corner 4 (X-, Z+) along x, and at corner 2 (X+, Z-)
  along z. The section works out the store's corner from the box and the axis
  (`SQUISH_CORNER` in `db_viewer.py`, as the ending's stage works out its `targetQuadrant`
  in `Stages.cpp`). Until 2026-12-13 the boxes were the store's corner, so the box checked
  at start was the top left one, while the plot showed its squish cancels at the bottom
  left.
- **Axis**: the axis the squish edge runs along, the store's `edge`. Along x is `x`, the
  squish of uscx; along z is `z`, uscz.
- **Track platform**: unassisted is a squish cancel whose Mario did not touch the track
  platform, `trackPlatformContact` false; assisted is one whose Mario did, true.

Any of the boxes may be checked together. A row passes a line when its value is checked
there. A line with all its boxes checked, or none, passes every row, as a categorical
column of the panel with none checked does. So a row of a run that kept no record of the
track platform, `trackPlatformContact` NULL, passes only while both of that line's boxes
are checked, or neither is.

At every start the section has X+, the box X-, Z+, along x and unassisted checked: the
pyramid at slot 84, the store's corner 3 along x, the work in hand (the maintainer,
2026-12-12). It starts so for
every store, a mirror of other corners among them, and nothing keeps a change for the next
start, as with the Arrows buttons.

The section's conditions come first in the panel's query, one for each line that has some
of its boxes checked but not all. As it starts:

```sql
SELECT *
FROM squish_cancels
WHERE pyramid = 84
  AND corner = 3
  AND edge = 'x'
  AND trackPlatformContact = false
```

The corners in the query are the store's. The boxes X-, Z+ and X+, Z+ under along x give
`corner IN (2, 3)`. Under both axes, or neither, a box stands for a different corner of
the store on each axis, so the query names the store's corner for each axis: the box X-,
Z+ alone gives `((edge = 'x' AND corner = 3) OR (edge = 'z' AND corner = 1))`. Two
opposite boxes stand for the same two corners of the store on both axes, so X-, Z+ and
X+, Z- give `corner IN (1, 3)` alone. Both Platform boxes give no condition on the
pyramid, as any line with all its boxes checked does. Each of the four is a level of the
store's folders, so DuckDB reads only the folders the section passes. The panel's counts and
ranges are made under these conditions, and New mirror… takes them: a mirror made with the
section as it starts holds that corner, axis and answer alone. A click in the section
writes the panel's query into the box, as a change in the panel does, and leaves a query
of the reader's own in place. The list of filters in force does not show the section's
filters, since the section shows them itself, and Clear all leaves them as they are.

### The filter panel and the query it writes

The panel lists the columns of `squish_cancels` but nine. Four are the partition
section's, `pyramid`, `corner`, `edge` and `trackPlatformContact` (above). The others are the `pushes` list and
`inputsTail`'s bytes, which neither a range nor a checkbox can filter, and `approachName`,
`leaveActionName` and `squishActionName`. Those three names stand beside the numbers
instead: `1 (DIVE_RECOVER)`, and Mario's action in hex as the stages' CSVs write it,
`0x04000440 (ACT_WALKING)`. The table of rows shows the actions in hex as well, by their
columns' names, `leaveAction` and `squishAction` (`ACTION_COLUMNS` in `sc_db.py`). The
columns `schema.json` marks categorical have checkboxes; every other column
has a min and a max, which take text in a text column such as `run`.

In its Bully pushes group, after `pushLongest`, the panel lists two columns that are not in `squish_cancels`: the
push columns, `push_distance` and `push_angle` (the maintainer, 2026-12-08). They are a
push's values in the table of pushes, which has a row for every bully push the probe can
make (docs/solutions-database.md, "The bully's angle: a table of every distance and
angle"). The panel names them as its query does: by the two macros of the store that give
those values from a push's number (below). Until 2026-12-09 the query joined the pushes to
the table, and the panel named them as the table's columns, `bully_pushes.distance` and
`bully_pushes.angle`. The distance is how far the push moves Mario, 52.1 to 114.9 units. The angle
is the angle of collision, the direction from the bully to Mario, in the game's angle units
as `faceYaw` counts them. Each has a min and a max. A squish cancel passes them when one of
the pushes that cancel its squish is within both ranges: the distance and the angle are
the same push's. Its row is in the result once, however many of its pushes pass. A row
that lists no pushes, from a run that did not work them out, passes no filter on them. A
range of angles cannot go round from 32767 to -32768, which is the direction of -z: the
panel refuses a min above its max. `faceYaw` and `xzYaw` have the same limit.

In its Pyramid on a frame offset group, after the Pyramid group, the panel lists nine
columns that are not in `squish_cancels` either (the maintainer, 2026-12-13). The group is
open when the window opens. Six columns are the pyramid as it is on a frame near the
squish: its normal on that frame, `normX`, `normY` and `normZ`, and three values at a
point: `floorHeight`, the height of its top there, and `ceilHeight` and `ceilNormY`, the
height of the side over the point and the y of that side's normal. The store's macros work
them out from each row's columns, bit for bit as the game does (docs/solutions-database.md,
"The pyramid on a frame", which has the macros, the rules they follow, what the ceiling at
a point is and how they were checked against the game). The other three are the frame
offset and the point, `frameOffset`, `pointX` and `pointZ`. They are parameters, the
values the six are worked out with, not filters ("The filter panel").

- The frame offset says which frame: the one that many frames after the row's
  `squishFrame`. A frame's values are the ones at its start (the maintainer, 2026-12-13),
  so at offset 0 they are the row's own, and the normal is the row's `pyraNormX` to
  `pyraNormZ`. In every frame the game moves the pyramid first, before Mario and the
  bully. So at offset 0 the pyramid does not yet have the collision data the squish
  cancel uses. That data is at the start of the next frame, offset 1, whose normal is the
  row's `probeNormX` and `probeNormZ`. The frame offset is 1 when the window opens, and
  one frame offset serves all six columns.
- The box takes only an offset at which some row has a normal. The offsets run from the
  earliest departure among the rows the rest of the filter passes, `departureFrame -
  squishFrame`, to the first frame that starts with every such row's pyramid flat. The
  panel's counts find them at each Run, so until the first Run the frame offset stays 1.
  The line under the box gives them, and an offset outside them is refused with a message
  that names them: on the test store, `frameOffset 99: only offsets -7 to 33 have a
  normal, in the rows the rest of the filter passes`. After a change of the filter the
  offset in force can be outside the offsets the next Run finds. It stays in force, and
  the line under the box says it is not among them. A row with no normal at the offset
  passes no filter on the six columns.
- The point is in the level's units, as `marioX` and `marioZ` are. Its two boxes share a
  row, with no line under them (the maintainer, 2026-12-13). An empty box means no point.
  Without a point the three columns taken at it have no "seen", and a filter on one of
  them is refused: `floorHeight: the point comes first, in pointX and pointZ`. While one
  of them is filtered, the point cannot be emptied, unless the same Enter drops those
  filters.
- With the point given, the result has the six columns after the store's, at the frame
  offset and the point in force, whether or not a filter names them (the maintainer,
  2026-12-13). The panel's query selects each as its macro (below). Without a point the
  result has none of them.
- The list of filters in force names a column of the group with its frame offset, and a
  column taken at the point with the point as well: `floorHeight >= -2950, on frame offset
  -3 at x -1900, z -700`.

In its last group, Run config, the panel lists the settings of the runs' configs (the
maintainer, 2026-12-12). They are in the `config` column of `runs`, each run's config as
JSON (docs/solutions-database.md, "A run"). A config has about 180 settings, and most are
the same in every run, so a filter on them would pass every row. The panel lists a setting
only when its value differs between the runs that have squish cancels in the store, or
some of those runs lack it: 26 of the 178 on the store on R2 on 2026-12-12. A run whose
`config` is empty plays no part in that choice. Such a run was published before the column
existed (2026-12-08), and no `merge` has rewritten its row since. Nothing is queried
before Run, so the panel finds the settings at the first Run of its own query, and again
after the store changes. A setting it lists stays listed.

A setting outside the stages is named by its keys: `targetNz`, `sweepRun.tilt`. The stages
are a list, and a config may change their order, so a stage's setting is named by the
stage's name, then its keys: `dr-final: args.normalSpecs.startXzSum`. The panel breaks a
long name after the colon. A run that lacks the setting has NULL. Numbers are compared as
`DOUBLE`, `true` and `false` as `BOOLEAN`, and anything else, a list among them, as its
JSON text.

How a setting is filtered depends on its values (the maintainer, 2026-12-12):

- A setting whose values are numbers has a min and a max, as a number column has, with
  the least and greatest of its runs that the whole filter passes: the tilts, the axis
  differences, the target normal, the CSV periods. 19 of the 26 on R2 that day.
- The stages' titles and the sweep's run names have a box for text they contain, case
  ignored: `-d0.3` passes the runs whose name says they were made at an axis difference
  of 0.3. Each run has a name of its own, so a checkbox for each would make a list of 114
  on R2 that day. The viewer names these settings by their last key, `title` and `run`
  (`CONFIG_SEARCHED`), so a new text setting has checkboxes until it is named there.
- Any other setting has a checkbox for each value, with the number of squish cancels
  whose run's config has that value: the sweep's name, and true and false. A setting with
  more than 256 values becomes a range, as a column does.

A squish cancel passes the filter on the settings when its run's config passes it. With a
setting filtered, the query joins each squish cancel to its run's config, and the
settings' conditions are in its `WHERE` with the others (the maintainer, 2026-12-12: a
join reads more easily). Each filtered setting is a column of the result as well (the
maintainer, 2026-12-15):

```sql
SELECT squish_cancels.*,
       (config->>'$.sweepRun.tilt')::DOUBLE AS "sweepRun.tilt",
       list_filter(CAST(config->'$.stages' AS JSON[]), lambda s: s->>'$.name' = 'dr-final')[1]->>'$.visualize.title' AS "dr-final: visualize.title"
FROM squish_cancels
JOIN (SELECT run, config FROM runs) USING (run)
WHERE fSpd BETWEEN 2 AND 4
  AND (config->>'$.sweepRun.tilt')::DOUBLE BETWEEN 0.66 AND 0.68
  AND contains(lower(list_filter(CAST(config->'$.stages' AS JSON[]), lambda s: s->>'$.name' = 'dr-final')[1]->>'$.visualize.title'), '-d0.2')
```

Only the runs' `run` and `config` are joined. Besides `run`, the runs table has six
columns with the same names as columns of `squish_cancels`, such as `deterministic`.
Joined whole, it would make a filter on those names ambiguous ("What it costs").
`squish_cancels.*` keeps the whole config out of the result. The result has the squish
cancels' own 60 columns, then a column for each setting filtered. The runs table has one
row for each run, so the join keeps one row for each squish cancel. With no setting
filtered, the query is `SELECT * FROM squish_cancels` and its `WHERE`, as before.

A filtered setting's column holds the value the squish cancel's run was made with (the
maintainer, 2026-12-15). A filter can pass several values of a setting, as a min does.
Without the column the result would not say which of them a row came from.

- The columns come after the store's, and after the six of the pyramid on a frame offset
  when the point is given. They are in the order their conditions have in the `WHERE`.
- A column's name is the setting's name in the panel. The name has dots, and a stage's
  has a colon and a space, so SQL writes it in double quotes:
  `"dr-final: args.normalSpecs.minXzSum"`. A query of the reader's own names the column
  the same way, quotes included.
- Its value is the one the filter compares: a number, `true` or `false`, or text.
- A setting with no filter is not a column. The panel lists dozens of settings, and the
  table would be hard to read with all of them.
- In a binned result each row is a bin. A bin has five columns: the four the plot draws
  by, and `n`, how many rows are in it. So the settings' columns are not there. A click on
  an arrow lists its bin's rows, and those have them.
- The store has no column with a setting's name. If it ever has one, the store's column
  keeps the name: the plot and the table read the query as a subquery, and there DuckDB
  names the second column of a name `<name>_1`.

The columns' names and place, and the rule that only a filtered setting is a column, are
the agent's choices, not yet reviewed.

`->>` reads a setting as text, and the cast makes it a number. A stage's setting first
finds the stage by its name in the list (`list_filter`), then reads its keys. The text in
a box is lowered with the setting's value (`lower`), so that case is ignored. This is
plain DuckDB SQL over the views, with no macro, so the query runs in `sc_db.py sql` as
written. The list of filters in force names a setting by its name instead:
`sweepRun.tilt BETWEEN 0.66 AND 0.68`, `dr-final: visualize.title contains '-D0.2'`.

A mirror's filter has to be a condition (docs/solutions-database.md, "Mirrors"), so New
mirror… gets the same filter written as one: the squish cancel's run is one of the runs
whose config passes every setting's condition.

```sql
fSpd BETWEEN 2 AND 4
AND run IN (SELECT run FROM runs
              WHERE (config->>'$.sweepRun.tilt')::DOUBLE BETWEEN 0.66 AND 0.68
                AND contains(lower(...), '-d0.2'))
```

The panel's counts take the filter in that form too, in queries of their own that the box
does not show.

Each change writes the panel's query into the box: `SELECT * FROM squish_cancels` with a
`WHERE` that has a condition for each column filtered (`BETWEEN`, `>=`, `<=`, `=`, `IN`,
and `IS NULL` for a checked NULL), or with a setting of the Run config filtered the join
above. A filter on the push columns adds one condition for
both of them. It keeps the pushes of the squish cancel's list, `pushes`, that meet every
push condition (`list_filter`), and passes the squish cancel when it keeps one:

```sql
SELECT *
FROM squish_cancels
WHERE pyramid = 84
  AND corner = 3
  AND edge = 'x'
  AND trackPlatformContact = false
  AND len(list_filter(pushes, lambda push:
              push_distance(push) >= 100
              AND push_angle(push) BETWEEN -16500 AND -16000)) > 0
```

`push_distance` and `push_angle` are macros, DuckDB's functions written as an SQL
expression. `sc_db.py` makes them with the views (`push_macros`), as it makes the
pyramid's macros (`pyramid_macros`, below), and `sc_db.py sql` prints them all. They give a push's distance and angle from its number, the values of its row
in the table of pushes: the distance from a list of the 26 distances, the angle from the
number's HAU. Until 2026-12-09 the condition joined the list
to the table: `EXISTS (SELECT 1 FROM unnest(squish_cancels.pushes) AS listed(push) JOIN
bully_pushes USING (push) WHERE ...)`. That found the same rows, and DuckDB runs it as a
join on the lists themselves, whose time grows faster than the rows ("What it costs").

A filter on the Pyramid on a frame offset group names the pyramid's macros, at the frame
offset and the point in force. With the point given, the query also selects the group's
six values, each as its macro, so that the result has them as columns. So the box shows
how each value is worked out, and its query runs as written in `sc_db.py sql`:

```sql
SELECT *,
       pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, -3).x AS normX,
       pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, -3).y AS normY,
       pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, -3).z AS normZ,
       pyramid_floor_height(pyramid, pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, -3), -1900, -700) AS floorHeight,
       pyramid_ceil_height(pyramid, pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, -3), -1900, -700) AS ceilHeight,
       pyramid_ceil_normal_y(pyramid, pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, -3), -1900, -700) AS ceilNormY
FROM squish_cancels
WHERE pyramid = 84
  AND corner = 3
  AND edge = 'x'
  AND trackPlatformContact = false
  AND pyramid_floor_height(pyramid, pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, -3), -1900, -700) >= -2950
```

A filter on `normX` names `pyramid_normal(...).x` in the same way, and one on `ceilHeight`
or `ceilNormY` names `pyramid_ceil_height` or `pyramid_ceil_normal_y`.

Nothing is queried until Run, since over R2 a query takes a second or more.

The box can be edited, or a query written from scratch over the views `sc_db.py sql`
opens, with its macros. While it holds a query the panel did not write, the panel says so,
and a change in the panel no longer replaces it. A binning of the panel's query (below)
counts as the panel's, whatever its sizes.

Two buttons put a query back in the box (the maintainer, 2026-12-14):

- **Apply**, at the top of the panel beside Clear all, puts the panel's query back in
  place of a query of the reader's own. The filters stay as they are. It is on only while
  the box holds such a query. That is also when the panel's note is shown.
- **Reset**, beside Run, puts everything back as it is at every start: no filter in the
  panel, the partition section's boxes checked as at start, frame offset 1 and no point,
  and the query those write. It is on whenever any of those differs from the start. A
  binning of the start query in the box counts as different.

A Run of the panel's own query, or of a binning of it, also counts the panel's values and
ranges, as the viewer does: a column's values over the rows that pass every filter but
its own, and its range over the rows that pass the whole filter. Every one of those queries filters with a `WHERE`, so that DuckDB skips the row
groups the filter cannot pass. Over R2 most of a query's cost is what it fetches, so the
skipping matters most there (below, "What it costs").

- A categorical column's values are listed once, with their counts over every row, and
  the list is kept until the store changes. A Run that finds the store changed makes the
  views again (since 2026-12-09), and lists the values again.
  When a filter names other columns, a second query counts the values under that filter,
  and a value it finds no row of stays listed at 0. The columns counted under the same
  filter share that query, with a grouping set for each (`GROUP BY GROUPING SETS`): every
  column the filter does not name is counted under the whole filter, so one query counts
  them all, and each filtered column has a query of its own. Until 2026-12-09 every
  column had its query, and each query read the filter's columns again. Under a filter
  that skips no row group, such as one on the pushes, that was most of a Run's time
  ("What it costs").
- Every column's range comes from one query over the rows the whole filter passes. Until
  2026-12-07 a filtered column's range came from a query of its own, over the rows the
  other columns' filters pass. A Run now makes one query fewer for each filtered column.
  That has not been timed over R2.
- The push columns' range comes from a query of its own. It is over the pushes that pass
  the push columns' filter, in the squish cancels that pass the rest of the filter. It
  keeps those squish cancels first, then unnests their lists, a row for each push, and
  filters the pushes with the macros. So it reads the list of pushes of every row the
  rest of the filter passes, and of every row when there is no filter ("What it costs").
  Until 2026-12-09 it unnested every list and filtered after, with a join to the table
  of pushes, which DuckDB also runs as a join on the lists themselves.
- The settings of the runs' configs are counted from two queries. One counts each run's
  squish cancels under the rest of the filter: the squish cancels' own columns and the
  pushes. With no such filter it is not made: the counts made with the list of settings
  serve. The other reads, from the small runs table, each run's value of every setting
  and whether its config passes each setting's filter. A checkbox's count is the sum over
  the runs that have the value and pass every other setting's filter. A range, for a
  setting of numbers or one with too many values, is over the runs that pass the whole
  filter. A box for text has neither. The other columns' counts and ranges are made under
  the settings' condition as under any other.
- A range under no filter but the partition section's, which is what every column has at
  the first Run, is read from the statistics in the footers of the files in the folders
  the section passes, for the number and flag columns. DuckDB has those footers already,
  so nothing more is fetched. A text column such as `run` is read by a query under the
  section's conditions, since a file's statistics may hold text cut short. While rows of a
  retracted run, or rows that a copy with values in more columns replaced, are still in
  the files, the statistics would count them, so the query reads every column instead,
  until a `merge` drops those rows. Until the section (2026-12-12) the statistics served
  only with no filter at all, over every file; the section has a filter in force from the
  start, and its first Run takes as long as one with no filter did ("What it costs").
- The filters on the Pyramid on a frame offset group are worked out once for each set of a
  pyramid, a normal and a departure, not once for each row. A row's values on a frame
  depend only on its `pyramid`, its `pyraNormX` to `pyraNormZ`, and how many frames
  before the squish it departed, and many rows share those: the test store's 199 rows
  have 76 such sets. So before the counts, a statement makes a table of the sets that the
  partition section passes, `frame_sets`, with whether each set passes those filters.
  Every count and range query then takes those filters from the table: a row passes when
  its set does. The query in the box keeps the macros on every row, which read more
  plainly and run as written anywhere else. The group's own ranges come from two queries
  over the sets: the six columns' least and greatest under the whole filter, and the
  frame offsets that have a normal under the rest of the filter ("What it costs").

Two other ways were slower. One query with a `FILTER (WHERE ...)` clause on each of its
aggregates was 25 times slower in DuckDB on a disk, even with every clause
`FILTER (WHERE true)`. And a count with such a clause in place of a `WHERE` reads the
filter's columns for every row, since nothing can be skipped.

### The plot, the cap and the binning

The plot draws an arrow for each row of the result, with `marioX` across and `marioZ` down
(the plot's axes, above), on the frame before the squish. The direction and the speed are those the Arrows buttons
choose: under Facing, the choice at start, `faceYaw` and `fSpd`, his facing and forward
speed; under Velocity, `xzYaw` and `xzSpeed`, his velocity over the ground (the
maintainer, 2026-12-08). Under Velocity a row with `xzSpeed` 0 takes its direction from
`faceYaw`, so that his head points the way he faces (the arrows, above). The SQL that
reads the direction does that for every query the plot makes: the plain result, the
binning, its estimate, and the rows of a clicked arrow or bin (`plotted` in
`db_viewer.py`). Every arrow has the same colour. The
columns are found in the result whatever the case of their letters, as DuckDB matches
them. A row with one of them NULL is not drawn. A result without all four draws nothing
and the plot's title names those it lacks. Under Velocity a result also needs `faceYaw`,
and without it the title says so.

A change of the buttons draws the last Run's result again, and that takes a query: the
arrows come from the result's rows, and a binned result's bins are by direction and
speed. The query whose result is on the plot runs again, with the new columns, without
the panel's counts and ranges, which it does not change. A binning is made again by the new columns,
from its own sizes (below). Before the first Run a change draws nothing, and the first
Run draws by the choice in force.

The rows published before 2026-12-07 have no `xzYaw` and no `xzSpeed`, so under Velocity
they are not drawn. The app does not draw them by their facing and forward speed instead.
Their arrows would look like any other, each with a shaft, and nothing on the plot would
tell the velocity's arrows from the facing's. A row with no velocity is not that case: its
speed is known to be 0, only its direction is missing, and in a plain result its arrow is
a head with no shaft. Under Velocity the status line says how many rows of a result are
not drawn, and that Facing draws them. A run that finds one of those squish cancels again
replaces its row with one that has the two columns (docs/solutions-database.md,
"Duplicates"). Whether to fill the columns in for the rows already stored is open in
ROADMAP 4.7.

Autoscale fits the plot to
a Run's arrows; unticked, a Run keeps the view. A zoom or a pan only magnifies or moves
the plot and queries nothing (the maintainer, 2026-12-04).

The plot draws 200,000 arrows at the most (`MAX_ARROWS`), the viewer's cap. A result with
more rows is binned by a query, not in the app (the maintainer, 2026-12-04), so the reader
can read and change how. The app writes the binning into the box and runs it. It groups
the result's rows by place, direction and speed, as the viewer bins a run's states, and each
of its rows is a bin: the bin's centre on each of the four columns, and `n`, how many rows
are in it, the fullest first. Under Facing it has this form, under a few comment lines that
say what it does. Under Velocity `xzYaw` and `xzSpeed` stand in place of `faceYaw` and
`fSpd`, and the direction's line bins a row with no velocity by his facing:
`(floor((CASE WHEN result.xzSpeed = 0 THEN result.faceYaw ELSE result.xzYaw END)::DOUBLE /
size.xzYaw) + 0.5) * size.xzYaw AS xzYaw`. So in the table of bins, the column named `xzYaw`
holds the direction the bin's arrow is drawn by.

```sql
WITH result AS (
<the query that was run>
),
size AS (SELECT 0.8 AS marioZ, 0.8 AS marioX, 128 AS faceYaw, 0.8 AS fSpd)
SELECT (floor(result.marioZ::DOUBLE / size.marioZ) + 0.5) * size.marioZ AS marioZ,
       ... the same for marioX, faceYaw and fSpd ...,
       count(*) AS n
FROM result, size
WHERE result.marioZ IS NOT NULL AND ... AND result.fSpd IS NOT NULL
GROUP BY ALL
ORDER BY n DESC, marioZ, marioX, faceYaw, fSpd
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
- A binning by the other choice's columns is read as a binning too. A Run makes it again
  by the columns in force, from its sizes, doubled if the new bins are more than 200,000.
  The new binning goes into the box if the box still holds the old one, and the status
  line says it was made again. That is how a change of the Arrows buttons bins anew.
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

A click on an arrow, within 5 pixels of its shaft or its head, lists its rows in the table:
the rows of the result with exactly its four values, or the rows of its bin, found with
the binning's own expression for the centre, so they are the rows counted for it. "Back
to the result" shows the result again. While the toolbar's zoom or pan is on, or a query
runs, a click picks nothing. Nor does a turn of the mouse wheel over an arrow, which
matplotlib reports as a pick too. Until 2026-12-08 such a turn put the arrow's rows in the
table in place of the result.

The table shows the result's first 1,000 rows (`TABLE_ROWS`); of a binned result, its
1,000 fullest bins. A bin's rows are shown 1,000 at the most too. A float is shown with
the 9 digits that tell a 32-bit float from its neighbours, as `sc_db.py sql` prints it.

The table's values can be copied, to paste elsewhere (the maintainer, 2026-12-13). A right
click on a cell opens a menu with three entries. The first copies that cell alone, and is
named after its column: `Copy marioX` on a cell of `marioX`. The second copies the rows
selected, and the third the rows selected with the column names on the first line. Ctrl+C
copies the rows selected, without the names, unless a cell is highlighted (below). A right
click on a row that is not selected makes it the only row selected, so the menu acts on
the row clicked; on a selected row it keeps the selection. A copy has each value as the
table shows it, with one difference: a text that the table cuts short is copied whole,
such as a long list of pushes. The values of a row are separated by tabs, with a line for
each row, in the table's order, so a spreadsheet puts each value in a cell of its own. No
column of the store holds a tab or a line break, so each value stays in its own cell. The
status line says what was copied.

A double click on a cell highlights it in amber, and Ctrl+C then copies that cell, not the
rows (the maintainer, 2026-12-14). Its row keeps the colour of the rows selected, so "Of the
selected rows" still makes its movie. The table colours only whole rows, so the highlight is
a label laid over the cell. It follows the cell when the table is scrolled or a column is
made wider or narrower. A click or a turn of the wheel on it goes to the table under it. The
highlight ends at a click on a cell, left or right, at a new table, and when its row is no
longer selected; Ctrl+C then copies the rows selected again. Tk takes the second click of a
double click with Ctrl held for another Ctrl click, which takes a row in or out of the
selection. So a Ctrl+double click on a row that was not selected leaves the row out of the
selection, and highlights nothing.

On Windows a copy stays on the clipboard after the viewer is closed. Tk on Windows writes
its copy to the clipboard only when a program asks for it, and a copy that no program asked
for was gone once the program that copied had closed (Tk 8.6.15). The viewer asks for each
copy at once itself, which makes Tk write it.

### Movies

"Of the selected rows" makes a movie for each row selected in the table. Make makes one
for each of the result's first rows, as many as the box beside it says (100 to start
with); for a binned result, the first rows of the query it bins. The rows need the columns
`run` and `ordinal`. The app asks for a folder and names each movie `<run>_<ordinal>.m64`.

Each movie is made by `sc_db.py m64`, in a process of its own: it is played in the game
and written only if the game reaches the row's state bit for bit. So it needs
`bitfs-turn` (`--exe`, else `build/Release/out`'s) and the game's DLL that its config
names (`--config`, else the `config.json` beside the executable), and the app says so
when either is missing. A movie ends with five seconds of no input after the row's
inputs, so that an emulator that closes when a movie ends does not close on the frame
before the squish (the maintainer, 2026-12-12). Making movies is a common workflow, and
it has to be fast (the maintainer, 2026-12-09). A movie took 0.50 s from a mirror and
2.9 s from R2 that day,
the same movie byte for byte. About 0.4 s of the half second is starting `sc_db.py` and
opening the store, which each movie does again; the game takes about 0.1 s (ROADMAP
4.7). The movie of a row whose run stores no inputs is made by making
the run again, with the run's official build (README.md, "The solutions database"). The app
passes `--exe` on to `m64` only when the reader named one, so that `m64` can download
that build; a named one has to be it. The first such movie of a run takes as long as the
run took, and the status line says so while it is made. The run's other movies then take
seconds. The first movie that fails stops the rest, with the reason. Stop ends the movies
once the one being made is done.

The release writes each movie without the game, which it does not have (the maintainer,
2026-12-12; docs/solutions-database.md, "Getting a row's movie"): `sc_db.py m64` reads the
run's source movie from the store or the mirror, checks it by the run's `movieSha256`,
and writes the movie as `bitfs-turn --export-row` writes it (`m64_without_game`). So it
needs neither `bitfs-turn` nor the game's DLL, and does not look for them. It refuses a
row of a run that stores no inputs, whose movie needs a rerun, and plays no push; the
message says that a clone makes them. When the movies are made, the status line says that
no game has checked them.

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

The push columns were measured over R2 on 2026-12-08, on the store as it was that day:
440,980 squish cancels, with 12.1 million pushes in their lists. With no filter, the push
columns' range took 0.39 s when a Run was the first to read the pushes, and 0.06 s after
that. The other columns' ranges took 0.16 s. The panel's query with a push of 100 units
or more at an angle from -16500 to -16000 found its 39,867 squish cancels in 0.30 s. On a
local disk, on a made-up table of 2 million squish cancels with about 25 pushes each, the
join took 0.49 s. The same filter worked out from the push numbers, with no join, took
0.09 s and found the same rows: a push's number is its distance's step times 4096 plus
the angle's HAU (docs/solutions-database.md, "The bully's angle: a table of every
distance and angle"). The panel wrote the join all the same, so that its query showed a
push's distance and angle as they are, not as arithmetic on push numbers. On 50 copies of
the store's rows, 22 million squish cancels on a local disk, a count under that push
filter took 33 s, and the push columns' range under a filter on the speed 29 s: the time
of these joins grows faster than the rows (2026-12-09).

Since 2026-12-09 the panel writes the push filter with the two macros and `list_filter`,
which still show the distance and the angle as they are, and counts its categorical
columns with grouping sets. Measured that day with scripts outside the repository, on 50
copies of the store's rows on a local disk, with the files in memory: 22,049,000 squish
cancels and 607.3 million pushes. The push filter is the one above, a push of 100 units or
more at an angle from -16500 to -16000, which 1,993,350 of them pass; with it, a filter on
the speed from 2 to 4 leaves 20,000. The new forms are the best of three, the old ones
were run once, and every answer was the same in both:

| what was timed | until 2026-12-09 | since |
|---|---|---|
| a count under the push filter | 40.7 s | 0.94 s |
| a Run's first pass over the rows (the count and the bins' estimate) under the push filter | 31.4 s | 2.3 s |
| a count under the push filter and the speed filter | 19.6 s | 0.61 s |
| the push columns' range under the speed filter | 40.2 s | 0.63 s |
| the push columns' range under both filters | 36.1 s | 0.62 s |
| the push columns' range under the push filter alone | 1.31 s | 1.55 s |
| the push columns' range with no filter | 2.22 s | 2.14 s |
| the 17 categorical columns' counts under the push filter | 34.0 s | 2.2 s |
| the same counts under the speed filter | 1.2 s | 0.22 s |

The push columns' range under the push filter alone is the one query the old form did as
fast: with no other filter, DuckDB matched the unnested pushes against the few rows of the
table of pushes that pass. A Run's counts and ranges together took 4.7 to 6.7 s under the
push filter alone and 2.9 to 3.2 s with the speed filter, where they took 50 s and 16 s
with the new push forms and a count query for each column. Under the speed filter alone
they took 2.4 to 2.7 s, and with no filter 2.0 to 3.3 s. Two other forms were slower: the
filter as `list_bool_or(list_transform(...))` took 2.7 s for the count, and the distance's
list written as numbers rather than as text took twice as long as the macro's.

Over R2 the same day, read only, on the store as it was (the 440,980 squish cancels
above), each form in a connection of its own, twice: the push filter's count took 0.2 s
where the join took 1.0 to 1.9 s on its first read, and a Run's counts and ranges under
the push filter took 1.7 to 1.8 s, and 0.9 to 1.1 s on a second Run, where they took 7.6
to 8.8 s. With no filter, nothing changed: the same queries run.

The settings of the runs' configs (2026-12-12) were measured over R2, read only, on the
store of that day: 2.16 million squish cancels of 124 runs. A first Run's counts and
ranges, each in a new connection, four of each in turn, took 2.45 to 2.54 s with the
settings and 2.42 to 2.75 s by the viewer before them; under a filter on `fSpd`, 2.59 to
2.89 s and 2.51 to 2.93 s. The difference is within what one Run varies by. Measured
apart, finding the settings took 0.10 to 0.11 s, and counting them under a filter on
`fSpd` and on one setting 0.21 to 0.22 s, once the `run` column had been fetched. A count
of the squish cancels under a setting's condition took 0.04 s, where one without it took
0.01 to 0.02 s. The first such count in a session fetches the `run` column, and took
1.9 s.

Would a join of the runs table be faster than the condition? No: DuckDB runs
`run IN (SELECT run FROM runs WHERE ...)` as a join already, a semi join, which keeps
each squish cancel once. Three forms were timed the same day over R2, each in new
connections, three times in turn: the condition, a `JOIN runs`, and the runs found first
and written into the condition as a list of their names. Under a range on `dr-final`'s
axis difference (385,262 squish cancels) and one on the sweep's tilt (949,496), the first
count took 0.14 to 0.30 s in every form, a count by `approach` 0.08 to 0.13 s, and four
columns of the rows 0.43 to 0.71 s, with no form ahead of the others in both filters. The
list was faster only at a count made again in the same connection: 0.017 to 0.018 s
against 0.026 to 0.031 s. But the query would then name runs, not the setting. A mirror
made by it would keep the runs of the day it was made, and a sync would pass no new run.

The query box has a join all the same: the maintainer finds it easier to read (the same
day). A join of the whole runs table costs two things the condition does not, and the
box's join is written to avoid the first. First, the runs table shares seven column names
with `squish_cancels`: `run`, `pyramid`, `corner`, `edge`, `deterministic`,
`checkedOnGame` and `inputsStored`. With the whole runs table joined, the query's `WHERE`
sees both tables, and DuckDB refuses a bare `deterministic` there as ambiguous. Every
condition on those columns, the panel's and the reader's own, would need `squish_cancels.`
before the name. `SELECT *` would give 101 columns, joined by `run`, with the other six
names twice and each run's whole config on every row of the table. The box joins only the
runs' `run` and `config`, so no name is ambiguous, and selects `squish_cancels.*`. Second,
a mirror's filter is a condition: a sync puts it after the `WHERE` of its own query on the
squish cancels (docs/solutions-database.md, "Mirrors"). A `JOIN` belongs in the query's
`FROM`, which `mirror` writes itself. So New mirror… gets the panel's filter as the
condition, and the box and the mirror's filter write one filter two ways.

The box's join was timed against the condition over R2 the same day, each in new
connections, three times in turn, with `fSpd >= 2` beside a range on `dr-final`'s axis
difference (310,837 squish cancels) and beside one on the sweep's tilt (542,121). A count
took 0.32 s against 0.34 s and 0.46 s against 0.48 s, a count by `approach` 0.12 to
0.13 s in both, and four columns of the rows 0.29 s against 0.33 s and 0.35 s against
0.37 s. Both forms found the same rows. The runs table had 124 rows for 124 runs.

The partition section (2026-12-12) puts a filter in force from the start, where a first
Run had none before. That costs a query more at a Run: the categorical columns counted
under the section's conditions. The ranges still come from the files' statistics, those
of the folders the section passes ("The filter panel and the query it writes"). On the
store on R2 that day, 2.16 million squish cancels of 124 runs, all in the folder the
section starts with, a first Run of the panel's query in a new session took 2.97 to
3.25 s, and a second Run 1.08 to 1.22 s. The viewer before the section, with no filter,
took 2.99 to 3.24 s and 0.96 to 1.16 s. Each was run three times, the two in turn, each
in a process of its own, through the viewer's own `Queries`. Both found the same ranges.
The Platform line (2026-12-14) adds one more condition of the same kind, on the first
level of the folders. Its cost over R2 was not measured. Every file of the store on R2 is
in the folder of the pyramid the line starts with, so a first Run reads the same files as
before.

The Pyramid on a frame offset group (2026-12-13) was measured by scripts outside the
repository,
on 32 threads, with the rows in memory: 2.16 million rows made from the test store's in
two ways. One copies its rows, which keeps the 76 sets of a pyramid, a normal and a
departure; the other makes every row's normal different, 825,000 sets. DuckDB takes about
0.1 s to plan a query with the height's macro, 0.16 s with each of the ceiling's, and 0.02 s
with the normal's (docs/solutions-database.md, "The pyramid on a frame"). On the copies, a
whole Run of the panel's query, with its counts and ranges, took 0.37 s with no filter and
0.31 s with a filter on `marioY`. With a filter on `floorHeight` it took 1.8 s at frame
offset 1 and 3.1 s at frame offset -5. The query of the plot works the macros out on
every row, and a step back costs more than a step on.

The ceiling's two filters were timed the same way on the copies the same day, at frame
offset -2 and the point (-1900, -700), each Run three times. A Run took 0.44 s with no point and no
filter, and 0.73 s with the point and no filter: with a point the group's ranges work out
the three values at it, which takes planning more than anything. With a filter on
`floorHeight` a Run took 2.86 s, on `ceilHeight` 4.07 s, on `ceilNormY` 3.7 s, and on all
three 8.4 s. The query of the plot takes its filters in the order they are written, each
on the rows the ones before it passed. Those three passed every row, every row and none,
so all three were worked out on every row: the plot's query alone took 3.4 s, and 1.8 s
with the filter that passed none written first. On the test store's 199 rows, where
planning is most of the time, a Run took 0.10 s with no point, 0.31 s with the point,
0.77 s with `floorHeight`, 1.08 s with `ceilHeight` and 1.8 s with all three. Before the
ceiling's filters, the group's ranges at a point worked out the height alone, and a Run
with `floorHeight` took 0.68 s there.

The six columns in the result (2026-12-13) add planning, and almost nothing else. A Run
sends the query in the box three or four times: for its columns' names, its count, its
arrows and its table. DuckDB plans the query each time, and with the point given the
query has the six macros in its SELECT. Timed the same way, at frame offset -2 and the
point (-1900, -700), each Run three times: on the test store a Run took 1.39 s with the
point and no filter, against 0.31 s before the columns, and 1.9 s with a filter on
`floorHeight`, against 0.74 s. On the 2.16 million rows it took 1.51 s against 0.61 s,
and 3.45 s against 2.6 s. That result is binned, and the plot's queries read none of the
six, so DuckDB does not work them out there. A Run with no point took what it took
before: 0.10 s and 0.38 s.

The counts and ranges work the macros out once for each set, from the table `frame_sets`
("The filter panel and the query it writes"). With a filter on `floorHeight` they took
0.57 s, where the macros on every row took 2.37 s, at frame offset 1, and 0.68 s against
7.65 s at frame offset -5. On the 825,000 sets they took 1.17 s against 2.72 s, and
1.93 s against 8.39 s. A filter on the normal alone costs a little more from the table:
0.50 s against 0.44 s at frame offset 1, and 1.07 s against 0.83 s on the 825,000 sets.
The table takes 0.1 to 0.5 s to make, and a count from it then 0.02 to 0.05 s, where a
count with the macros on every row took 0.54 s at frame offset 1 and 1.2 s at frame
offset -5. With no filter on the group, its two range queries took 0.05 s on the 76 sets
and 0.4 s on the 825,000. The query that finds the frame offsets runs at every Run, and
reads five columns of the rows the filter passes. Over R2 a first Run with no filter but
the partition section's fetches no columns for its ranges, so there this query fetches
columns that a first Run did not fetch before. None of this was timed over R2 (ROADMAP
4.7).

Why a table: in one query, DuckDB moves a filter on a set's values below the `DISTINCT`
that makes the sets, and so onto every row. That happened in every form tried: the sets
matched to the rows by `IN`, by `EXISTS`, and from a `MATERIALIZED` common table
expression. DuckDB's profile of such a query showed the filter worked out on all
2,160,145 rows, and the query took as long as the macros on every row. In a table, the
filter's result is a column, which DuckDB cannot move.

## What a redraw costs

Both viewers spend most of a redraw drawing the arrows' shafts, and that cost grows with
how long the shafts are on screen. The heads add a cost of their own that does not depend
on the view. Measured on matplotlib 3.11.2 with 200,000 arrows like squish cancels (spread
over 30 by 140 units, every facing, speeds 0 to 30) in a figure of 1,060 by 600 pixels,
the Agg render alone, the median of seven renders. Every row was measured twice in one
session (2026-12-08): with the heads, and with the dots they replaced, the two in turn.
First the same arrows under different views, one colour for all, at the arrow length 0.5:

| The view | Dots | Heads |
|---|---|---|
| Stretched to fill the plot, fitted to the arrows: 13.1 pixels a unit across and 2.6 up | 987 ms | 1,175 ms |
| The same, widened 2 times, 6.5 across and 1.3 up | 744 ms | 930 ms |
| Widened 4 times, 3.3 across and 0.6 up | 594 ms | 786 ms |
| Widened 8 times, 1.6 across and 0.3 up | 527 ms | 723 ms |
| Square to their units, 2.6 pixels a unit both ways | 622 ms | 809 ms |

Then the parts of a redraw, in the stretched view:

| What is drawn | Dots | Heads |
|---|---|---|
| Everything, one colour | 1,012 ms | 1,220 ms |
| The shafts alone | 981 ms | 914 ms |
| The dots or the heads alone, one colour | 45 ms | 319 ms |
| The dots or the heads alone, a colour each, as the viewer colours them | 549 ms | 552 ms |
| Everything, a colour each | 1,513 ms | 1,415 ms |

Two other ways to draw the shafts were measured on 2026-12-04, with the dots, against
1,075 ms for the whole: without antialiasing it took 994 ms, and with the shafts as one
path with gaps in place of a collection, 1,324 ms.

The arrow length changes what the shafts cost. Measured the same way, square to the
arrows' units and fitted to them at each length (3.1 pixels a unit at 0, 2.6 at 0.5 and 2.2
at 1), on both versions of matplotlib the viewers run on:

| Arrow length | 3.11.2, one colour: dots, heads | 3.11.2, a colour each: dots, heads | 3.9.4, one colour: dots, heads | 3.9.4, a colour each: dots, heads |
|---|---|---|---|---|
| 0, the dots or the heads alone | 45 ms, 314 ms | 543 ms, 543 ms | 44 ms, 284 ms | 289 ms, 279 ms |
| 0.5, the length at start | 615 ms, 792 ms | 1,076 ms, 988 ms | 381 ms, 553 ms | 622 ms, 548 ms |
| 1 | 709 ms, 901 ms | 1,184 ms, 1,106 ms | 487 ms, 668 ms | 703 ms, 635 ms |

The database viewer draws every arrow in one colour, and on the maintainer's machine it
runs on matplotlib 3.11.2. There the heads make a redraw of 200,000 arrows 0.18 to 0.21 s
longer at the lengths 0.5 and 1, in every view, and 0.27 s longer at 0: 792 ms in place of
615 at the length at start. matplotlib drew a dot once and copied that picture to every
position, so the dots cost next to nothing. The heads are each turned their own way, and
are filled as one shape ("The arrows" above). The viewer gives each arrow a colour of its
own, and runs on matplotlib 3.9.4. There the heads cost what the dots cost, and the
shafts alone take 8% less time than before. So its redraw is 8 to 12% shorter at the
lengths 0.5 and 1, and 3% shorter at 0.

A redraw with new arrows, or at a new length, first sets them up. That takes about 25 ms
for 200,000 arrows. Before the heads it took 0.3 s on matplotlib 3.11.2 and 0.35 to 0.4 s
on 3.9.4, since each shaft was made as a path of its own. So in the database viewer a Run
or a change of the length is about 0.1 s shorter than before. A zoom, a pan, a resize and
a change of Equal scale render the same arrows again with no set-up, and take the 0.2 s
more.

The tables above were measured with every head 6 points long, as every head was at first
("The arrows"). A head is now a third of its arrow, 6 points long at the most, so most
heads are smaller, and how small depends on the zoom. Measured as above, square to the
arrows' units, fitted to them and then zoomed about the plot's middle, with every head 6
points long and with the heads as they are now, the two in turn in one session
(2026-12-09):

| The zoom, at the arrow length 0.5 unless named | The database viewer (3.11.2, one colour): 6 points, now | The viewer (3.9.4, a colour each): 6 points, now |
|---|---|---|
| No zoom: the view the window sets | 782 ms, 740 ms | 585 ms, 549 ms |
| 4 times in | 656 ms, 650 ms | 492 ms, 503 ms |
| 50 times in | 413 ms, 422 ms | 251 ms, 260 ms |
| 4 times out | 651 ms, 518 ms | 396 ms, 356 ms |
| 50 times out | 685 ms, 444 ms | 388 ms, 283 ms |
| No zoom, the arrow length 0 | 315 ms, 314 ms | 286 ms, 282 ms |
| No zoom, the arrow length 1 | 918 ms, 890 ms | 656 ms, 648 ms |

At the view the window sets a redraw is about 5% shorter than with 6-point heads. Zoomed
in it takes what it took, within 4%: there most heads are 6 points long again. Zoomed out
the heads are smaller, and a redraw is 9 to 35% shorter. At the arrow length 0 every head
is 6 points long, as before. Working out each head's length takes about 3 ms more at
every draw of 200,000 arrows than placing heads of one size: 19 to 21 ms in all for the
two collections, the shafts and the heads. The times above include it.

Since 2026-12-15 no head is shorter than 3 points ("The arrows"), so the "now" times above
are those of the rule before it, whose shortest head was 1 point times the zoom. Zoomed in
3 times or more the two rules draw the same picture. At the view the window sets and
zoomed out, the heads of short arrows are larger now, and a redraw takes longer. Measured
on 200,000 of the store's squish cancels, with the code before and the code now launched
in turn, twice (the fastest of 5 redraws each):

| The zoom, at the arrow length 0.5 | The database viewer (3.11.2, one colour): before, now | The viewer (3.9.4, a colour each): before, now |
|---|---|---|
| No zoom: the view the window sets | 624 ms, 660 ms; 1,260 ms, 1,350 ms | 765 ms, 828 ms; 858 ms, 852 ms |
| 4 times out | 489 ms, 564 ms; 489 ms, 566 ms | 340 ms, 333 ms; 377 ms, 518 ms |

So at the view the window sets a redraw takes 6 to 8% longer in three pairs of the four,
and zoomed out 4 times about 15% longer on 3.11.2. The pairs differ from each other by
more than that: other programs were running. Placing the arrows takes what it took: 19.0
to 20.2 ms now and 19.9 to 20.5 ms before.

For a few hours of 2026-12-08 a head was 6 points long at the view the window sets, times
the zoom. Measured the same way that day and again in the session above, a redraw then
took what it took with 6-point heads at the view the window sets, 0.14 to 0.3 s more
zoomed in, and on 3.9.4 more than twice as long zoomed in 50 times (549 ms in place of
251): the heads grew with no limit and filled more pixels.

The scripts that took these times ran as processes with no window of their own. Under the
Balanced power plan Windows slowed such a process to half its speed a second or two after
it began, and every render took about 1.7 times as long, both versions alike. The times of
2026-12-09 were taken with the process exempt from that (docs/performance.md, "Noise
control").

The equal scale takes about a third off the render of a set as narrow as the database's.
About half a second is a fixed cost of 200,000 shafts, however short they are. On an
ending run's 142,216 arrows in the viewer, spread over about 560 units across and 810 up,
the equal scale made the redraw 2 to 4% shorter (measured with the dots). A length of 1
makes a redraw a tenth to a fifth longer than 0.5, and at a length of 0 a redraw spends no
time on shafts. The viewer stretches its interval so that a redraw takes at most 5% of the
wait before it (above). So at a longer length the viewer redraws less often, and its
redraws take no larger share of its time. A change meant to make redraws faster should be
measured against these tables.

## How the viewers are checked

- **CI** renders CSVs with the viewer headless and pins its status line: CI's 600-row
  sample plain and under a filter (`146 drawn, 453 filtered`), the text sample under two
  filters (`3 drawn, 5 filtered`, `1 drawn, 7 filtered`), the panel's counts on the text
  sample, the panel's ranges on the 600-row sample (under `MarioFSpd >= 10` the speed's
  "seen" begins at 10.019637, and at 0 with no filter), the Arrows choice on the 600-row
  sample (under Velocity the tab names the two columns the sample lacks and draws nothing,
  and Facing again gives the bins it gave before), a CSV of three rows that the step
  writes, with the velocity's columns (under Velocity the two states with no velocity,
  at one place and facing two ways, are two arrows with the facings' directions), three
  arrows drawn with the shared code (the head of a state with no speed, and of one at a
  speed of 0.01, is 3 points long at the arrow lengths 0.5 and 1), and
  the headless follow with its summary. The images are checked to
  exist, not compared.
- **The Autoscale box** has no test in CI: nothing there opens a window. It was checked by
  a script outside the repository that draws a `Plot` off screen, on matplotlib 3.9.4 and
  3.11.2: with and without a fixed view, and with the equal scale on and off, a zoom stays
  through redraws, new rows and a filter change while Autoscale is off, and the view is
  set again while it is on.
- **The Arrow length box** has no test in CI either. It was checked by scripts outside
  the repository on matplotlib 3.9.4 and 3.11.2 (2026-12-08), with the dots that the
  heads replaced later that day (the next point). At every length an arrow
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
- **The arrowheads** (2026-12-08) have no test in CI beyond its renders. They were checked
  by scripts outside the repository, on matplotlib 3.9.4 and 3.11.2, in one colour and in
  a colour each. A blunt head 83 pixels long was drawn in seven directions: with Equal
  scale ticked and unticked, with an axis inverted, one arrow and two on one spot (which
  matplotlib draws in different ways), with no shaft, and with no speed. In every case the
  furthest pixel with ink along the arrow was within about half a pixel of Mario's
  position (-0.53 to +0.45 pixels), and the tip was at most 0.23 pixels off the arrow's
  line. With
  Equal scale and Autoscale each ticked and unticked, the view and the plot's data limits
  were the same as with the dots: after the first arrows, after new arrows with Autoscale
  unticked, and after a clear. In a grid of 60 arrows 10 units apart, a click 3 points
  inside a head picked that arrow 59 times at the length 0.5 and 60 times at 0, and a
  click on a shaft's middle 59 times. The other click, put on a whole pixel as a mouse's
  is, was nearer a neighbour's shaft than its own arrow's line. Among 400 arrows at
  random, which overlap, a click inside a head picked its own arrow 374 times, and a click
  in the figure's corner picked none. The heads filled as one shape were compared with
  the same heads filled one at a time ("The arrows"). CI's headless renders of the viewer
  passed on both versions. Neither window was opened with the heads.
- **The heads' size** (2026-12-09) has no test in CI: nothing there zooms a plot or
  measures a head. It was checked by scripts outside the repository, on matplotlib 3.9.4
  and 3.11.2, with Equal scale ticked and unticked, on 400 arrows at random, some with no
  speed and some with a negative one. Every head's length was compared with the rule
  worked out apart from the viewers' code, from the plot's transform: a third of its
  arrow's length on the screen, from 1 point times the zoom to 6 points, and 6 points at
  the arrow length 0. That was the rule of that day; since 2026-12-15 no head is shorter
  than 3 points, and "The shortest head" below has that rule's check. Over all the steps below, 2,670 heads were at the shortest length,
  2,378 a third of their arrow and 7,029 at the longest. The rule held at a fit, zoomed in
  4 and 12 times, after a pan, zoomed out to half the fit's scale, after a resize, at the
  arrow lengths 1, 0 and 0.5, after a new fit, with x alone zoomed in 4 times, in a
  picture saved at 200 dots per inch, after a change of the subplot's settings, and under
  a run's fixed view. There the
  plot keeps a unit as long across as up by changing the size of its frame, so a zoom to
  a rectangle of other proportions changes the frame. The zoom was what each step makes
  it: 4 zoomed in 4 times, the same after a pan or a resize, 2 with x alone zoomed in 4
  times, 1 after a new fit. At every step each tip was on its position, each head kept
  its shape, each shaft began where its arrow begins and ended at its head's base, and no
  head was longer than a third of its arrow unless the least made it so. The viewer's
  `Plot`, at a fixed view and fitted: every head followed the rule at the start, zoomed
  in 5 times, after a redraw or a change of the length with Autoscale unticked, at the
  length 0, and after a redraw with it ticked. Drawn zoomed in 2 times, a blunt head's
  furthest ink was within about half a pixel of the position, as before. In a grid of 60
  arrows 40 units apart, some with no speed, a click inside a head picked its arrow every
  time at the zooms 0.5, 1, 3 and 12, at the lengths 0.5 and 0, and so did a click on the
  middle of every shaft longer than its head. CI's headless renders of the viewer passed
  on both versions. Neither window was opened.
- **The plot's data limits** (2026-12-09) have no test in CI: nothing there draws twice
  in one plot. Until that day `Arrows.draw` set them at a plot's first draw only, and a
  later, larger result could be cut off. In a test, a plot drew three rows within a unit
  of each other, and then a result that spans 158 units of marioX, as the whole store
  does. It showed only 27 of those units. A script outside the repository checked the
  fix on matplotlib 3.9.4 and 3.11.2, in a wide plot with Equal scale ticked. It made
  three results: three rows within a unit, one as large as the store's squish cancels,
  and one wide and flat. It drew five pairs of them, each pair in one plot, one result
  after the other. With Autoscale ticked, the second result's view was the view a fresh
  plot gives it, in every pair. The code before gave another view in three of the five pairs, and cut the
  arrows off in two of them. With Autoscale unticked a redraw kept the view. A plot's
  first arrows with Autoscale unticked were fitted at its first draw, and with Equal scale
  unticked a fit covered the arrows. The viewer's headless renders of a run's tab, at its
  fixed view and fitted to its squish cancels, were byte for byte those of the code
  before. Setting the limits takes 1.45 ms for 200,000 arrows.
- **The plot's axes** (2026-12-09) have no test in CI beyond its renders, whose counts
  did not change. A script outside the repository checked them on matplotlib 3.9.4 and
  3.11.2, with Equal scale and Autoscale each ticked and unticked. After the first arrows
  and after a fit, the y axis was upside down and the x axis was not. A zoom box in and
  out and a pan, made through matplotlib's own handlers for them, left it so. Four arrows at the
  four sides of a point, at the angles 0, 16,384, 32,768 and -16,384, pointed down, right,
  up and left on the screen, and a click on each head picked its arrow. A negative speed
  pointed back. Given a run's parameters as the search writes them, the viewer labelled
  its plot `MarioX` across and `MarioZ` down and put each arrow's tip at its row's x and
  z. The committed fixed view ran from x -2395 to -1495 across and from z -1165 at the top
  to -265 at the bottom, a view 600 units in z and 900 in x came out that shape, and a
  redraw without Autoscale kept the view. The database viewer was driven on a made-up
  table in DuckDB with its window hidden: its arrows pointed the same way, with their tips
  at each row's marioX and marioZ, its binning was read back as its own, and a click on
  each of four arrows listed that arrow's row. Two of the pipeline's runs were drawn from
  their own parameters files under the fixed view: the ending's final run goes down the
  left of the plot toward its bottom, along the -x edge into corner 4, with its arrows
  pointing along the run.
- **A Mario with no velocity under Velocity** (2026-12-08). CI checks the viewer, above.
  The database viewer was checked by a script outside the repository, with no window, on
  a made-up table of 3,000 rows in DuckDB: a fifth of them with no velocity, and one in
  twenty with no velocity columns. Under Velocity the plain result drew each row with no
  velocity by its `faceYaw` and every other row by its `xzYaw`, and a click on such an
  arrow listed its row. With the cap lowered to 300, the binning in the box had the
  facing's `CASE` and was read back as a binning. A click on each bin listed its `n` rows.
  The bins held every row with the velocity's columns, and they were the bins worked out
  by hand. A result without `faceYaw` drew nothing, and the title named it. Under Facing
  the binning and its estimate were the same text as before. On the store on R2 the
  binning of all 440,980 rows ran, and its 158,153 bins held them all. Its 6,626 rows with
  no velocity were in 3,310 cells of place and facing; before, all of them were in the one
  direction bin that holds 0. The window was not opened.
- **The Arrows buttons** were checked the same way (2026-12-08), beyond CI's check. The
  viewer on a sweep's CSV of 21,159 rows: Facing bins by `MarioFYaw` and `MarioFSpd`,
  Velocity by `MarioXzYaw` and `MarioXzSpd`, each bin's speed one of its own column's
  values; a click on the choice in force reads nothing again; a tab opened under Velocity
  takes it; and Facing again draws the same arrows as at first. The database viewer's
  window on a made-up table of 1,000 rows, a third of them without velocity, with the cap
  lowered to 300: a Run bins by `faceYaw` and `fSpd`; Velocity makes the binning again by
  `xzYaw` and `xzSpeed` from its sizes, puts it into the box, counts the 334 rows without
  velocity and draws the other 666; Facing makes it back; the buttons are greyed while the
  query runs; and a binning of a query without the velocity columns, run under Velocity,
  draws nothing and counts the rows of the query inside it.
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
  one query under the whole filter, the counts still list every value, a
  `SELECT * REPLACE (faceYaw AS xzYaw, fSpd AS xzSpeed)` query, which the status line
  offered until the Arrows buttons, draws the older rows, and a binning with the new
  columns is still read as one. Bringing those checks into the repository is open in ROADMAP 4.7.
- **The push columns** (2026-12-08) were checked by scripts outside the repository. On a
  made-up table of 300,000 squish cancels in DuckDB, some with no pushes, the panel's
  query, its counts and its ranges matched plain Python under seven filters: none, the
  distance alone, the angle alone, both, both with a checkbox and a range of the squish
  cancels' own columns, those two alone, and a distance that no push has. No squish
  cancel came back twice. A binning of the panel's query with a push filter was read back
  as the panel's. On the store on R2 the join found the same squish cancels as the same
  filter worked out from the push numbers, under a filter on the distance alone and on
  both. The window was driven with both filters set: the box held the join, the two
  sections their "seen" ranges, and a screenshot showed them after `pushLongest`.
- **The push queries and the grouped counts of 2026-12-09** were checked by scripts outside
  the repository, through `sc_db.py`'s own views and the viewer's own `StoreData` and
  `Queries`, against the forms they replaced. On a copy of the store of that day in a
  folder, 440,980 squish cancels, both found the same rows, the same counts and the same
  ranges under ten filters: none, the distance alone, the angle as a range and as a max
  alone, both, both with a range of the speed and a checkbox, those two alone, the speed
  alone, a distance that no push has, and a narrow filter with a distance. No squish
  cancel came back twice, and a binning of the panel's query was read back as the
  panel's. On a made-up table, a row with no list of pushes or an empty one passed no
  filter on them in either form, and the grouped counts kept a NULL value apart from
  the grouping's own. The macros gave the table's distance and angle for all 106,496
  pushes. On 50 copies of the store's rows and over R2 the two forms gave the same
  answers ("What it costs"). The window was driven on the folder copy: with the push
  filter typed into its two sections, the box held the `list_filter` condition, the
  filters in force read `push_distance(push) >= 100` and `push_angle(push) BETWEEN -16500
  AND -16000`, the sections showed their "seen" ranges, and a screenshot showed them
  after `pushLongest` with the 39,867 arrows drawn.
- **The groups** (2026-12-08) were checked by scripts outside the repository. Every
  column of each stage's CSV header, and every column the database viewer's panel lists,
  is in exactly one group, so none falls into "Other columns". The viewer was driven on
  20,000 rows of an ending run: the groups came in their order, closed, with their
  counts; opened, a filter in two of them counted 1 each in their headers; closing one
  left the others in place. The database viewer's panel was built on its real columns
  with no store open, and showed its eight groups and the push columns in Bully pushes.
- **The settings of the runs' configs** (2026-12-12) were checked by scripts outside the
  repository, read only on the store on R2: 2.16 million squish cancels of 124 runs.
  Through the viewer's own `StoreData` and `Queries`, every value's count of the 26
  settings was compared with a count made directly in SQL. That was done with no filter,
  and with a filter on `fSpd` and on two settings, `targetNx` and `targetNz`. Every count
  matched. Each setting's counts added up to the rows of the panel's query, and a filtered
  setting's checked values to those rows. Each value's checkbox alone, up to 12 values of
  each setting, gave a query with as many rows as its count. The panel's query gave the
  same count in a new connection of the store, as `sc_db.py sql` opens it. The window was
  driven on the store. After a Run, the Run config group listed the 26 settings. Ticking
  `dr-final: args.normalSpecs.minCrossingAxisDiff` at 0.3 wrote the condition into the box.
  A second Run drew the 1,142,428 squish cancels of those runs, and counted the other
  settings under that filter. A mirror by such a filter was made and synced with the text
  New mirror… gives `sc_db.py mirror`, on stores in a scratch folder made from R2's runs
  (docs/solutions-database.md, "Built", the runs' settings): it held the rows the store's
  view passes, before and after six runs were added. The window was not driven for it.
  The settings' three forms were checked the same day, on R2. 19 settings had a range, 4 a
  box for text (the three titles and `sweepRun.run`) and 3 checkboxes. A range on
  `sweepRun.tilt` with `-D0.2` in `dr-final`'s title passed 183,342 squish cancels of 16
  runs under `fSpd >= 2`, as a count made apart did. The sweep's checkbox counts and the
  tilt's "seen" were the same as worked out apart. In the window, the group showed the
  three forms, and the two filters, typed in and applied with Enter, were in the list of
  filters in force.
  The mirror was made again by a range and a box, with the same result. The scattershot
  viewer's panel, which is the same code, was built on CI's sample CSV in a hidden window:
  it had only ranges and checkboxes, a range and a checkbox both applied, and the ✕ of one
  filter dropped it and kept the other. The box's join was checked on R2 the same day
  against the condition, under five filters. They included filters on all six names the
  runs table shares with `squish_cancels` and on a push's distance. Both forms found the
  same rows, 310,837 to 1,142,428 of them, and the joined query's result had its 60
  columns, none twice. With no setting filtered, the query was the one written before. The
  window ran the joined query: 267,436 rows, binned, with the counts of the drive before
  the change.
  The filtered settings' columns (2026-12-15) were checked by two scripts outside the
  repository, on a copy of the test store with a second run added. The second run had the
  first run's 199 rows moved 1,000 units in x, and a config that differs in six settings.
  One script went through the viewer's own `StoreData` and `Queries`. With no setting
  filtered, the query and its 60 columns were the ones written before. With a min on
  `dr-final`'s `minXzSum`, the result had the 60 columns and then the setting's. Each row
  had its own run's value, 0.63 or 0.71, and a min of 0.7 passed the second run's 199 rows
  alone. Four settings were then filtered at once, a range, a box for text, checkboxes and
  a setting outside the stages, with `fSpd >= 0` and the point given. The result had the
  60 columns, the six of the pyramid on a frame offset, and the four settings in the
  order of their conditions, with the second run's values on each of its 186 rows. The
  conditions a mirror gets named no column and passed the same 186 rows. With the plot's
  cap lowered to 50, the result was binned, the binning was read as a binning of the
  panel's query, and a bin's rows had the settings' columns. So did an arrow's rows,
  unbinned. The movies' rows were read from the query. A setting's column renamed to
  `marioX` was `marioX_1` in a subquery, and `marioX` still read the store's column. The
  other script drove the window, hidden. A filter set as the panel sets it wrote the
  column into the box, and the box's query counted as the panel's own. After a Run, the
  table's last heading was the setting's name, each run's rows showed their own value,
  and the panel's "seen" for the setting was 0.63 to 0.71. Reset put the start query
  back. All 43 checks passed. Not checked: the store on R2.
- **The partition section** (2026-12-12) has no test in CI. It was checked by scripts
  outside the repository on a copy of the store on R2, with runs added in four other
  setups and with all three answers on the track platform: 2,157,123 squish cancels in 11
  files, one in each of 11 folders. Through the viewer's own `StoreData` and `Queries`,
  under ten choices of the section's boxes, two of them with a filter in the panel as
  well, the panel's query found as many rows as a condition written apart. Every count of
  every categorical column, and every range, matched plain SQL. Under five of the choices,
  so did the counts and ranges of the runs' settings: 22 of the 26, since the other four
  have a box for text. The ranges came from the statistics of the chosen folders' files
  wherever the section's conditions were the only filter, and matched a query on those
  rows. The window was driven on that store, off the screen, with a picture taken from the
  window itself. It started with corner 3, along x and unassisted checked and their three
  conditions in the box, and the panel listed none of the three columns. A Run drew the
  2,157,108 rows of that folder. Three clicks wrote `corner IN (1, 3)`, and a Run drew its
  2,157,117 rows. A filter in the panel joined the section's condition, and Clear all
  dropped it and left the section alone. A click left a query of the reader's own in the
  box, and Reset put the panel's back. New mirror… offered the section's condition as the
  mirror's filter. The corner boxes as the corner the squish cancels are at (2026-12-13)
  were checked by scripts outside the repository. There are 64 ways to check the corner
  and axis boxes: 16 sets of corners times 4 sets of axes. For each of them, the query
  and the test on the files' folders passed the same pairs of the store's corner and
  axis. Those were the right pairs: the ones whose squish cancels are at a corner checked,
  on an axis checked. The test store (`tasfw-tests/data/sc_db_store`) holds one run, of
  the store's corner 3 along x. There the query the section starts with found all 199
  rows, and so did the query of the box X-, Z+ under both axes. The folder test kept the
  store's one file of squish cancels under both. The section was built on its own in Tk:
  it had the box X-, Z+ ticked at start, and a click on X+, Z- gave the condition
  `corner IN (1, 3)`. The whole window was not started for that check. It was started the
  same day for the Pyramid on a frame offset group (below): the box X-, Z+ was ticked at start,
  and the plot drew the test store's 199 squish cancels at the pyramid's -x, +z corner, as
  the box says.
  The Platform line (2026-12-14) was checked by a script outside the repository, on a copy
  of the test store whose one file of squish cancels was copied into a folder of the
  pyramid at slot 83 as well, so that each pyramid had the same 199 rows. The panel did
  not list `pyramid`. The section started with X+ checked, and its query with
  `pyramid = 84`, and found 199 rows; X- alone gave `pyramid = 83` and 199 rows; both
  boxes, or neither, gave no condition on the pyramid and 398 rows. The ranges were read
  from the statistics of the right files: the one file of the pyramid checked, or both
  files with both boxes checked. In
  the window, started on that store, X+ was ticked at start and Reset was grey. A click on
  X- took `pyramid` out of the query in the box and turned Reset on, and Reset put X+
  alone back. A Run with X+ alone and one with X- alone each drew 199 rows.
- **The Pyramid on a frame offset group** (2026-12-13) has no test of the viewer in CI. The
  macros under it are tested on the game in CI (docs/solutions-database.md, "The pyramid
  on a frame"). Scripts outside the repository checked the viewer through its own
  `StoreData` and `Queries`. On the test store the frames ran from -8 to 32, and under a
  filter on `approach` from -8 to 24. At frame 0 the range of `normX` was the range of
  `probeNormX`, as the frame's normal is the probe's. A filter on `floorHeight` at Mario's
  place found 13 rows, and each refusal above gave its message. The counts and ranges
  from `frame_sets` were the same as from the macros on every row in 15 cases: on the test
  store, and on 2.16 million rows with 76 sets and with 825,000 sets. The panel was built
  in a hidden window: the group had its sections, with their boxes and lines, a refused
  frame left the box at the frame in force, the group's header counted one filtered, the
  list of filters in force named the frame and the point, and Clear all kept the
  parameters. Then the viewer's own window was driven on the test store by a script: a
  Run took 0.16 s, the frame -3, the point (-1900, -700) and `floorHeight` at -2950 or more
  were typed in, the next Run took 0.68 s, and the frame 99 was refused. A picture of the
  window showed the group's sections as described above.
  After the maintainer's second request that day, the panel was checked again in a hidden
  window on the test store. The group was open at the start and no other was, `pointX`
  and `pointZ` were on one row with no line under them, and the frame kept its line. One
  Enter applied the frame -3, the point and filters on `normX`, `floorHeight`,
  `ceilHeight` and `ceilNormY`, and the query named the three macros at the point. Enter
  with nothing new typed did nothing. One Enter with a bound that was not a number, the
  frame 99 and a filter on `normY` named the first two and applied the third. The point
  emptied while filters used it was refused, and emptied in the same Enter as those
  filters went. A filter on `ceilNormY` with no point was refused. The scattershot
  viewer's panel was checked on a small CSV: one Enter applied two range boxes and named a
  third that was not a number, and a checkbox applied itself. Then the database viewer's
  own window was driven by a script: a picture at the start showed the group open and the
  point's boxes side by side, and Enter pressed in the `ceilNormY` box applied the frame,
  the point and three filters together.
  Until the maintainer's third request that day the box was `frame`, counted with the
  squish cancel's pyramid at 0. Each frame in the checks above is one less than the frame
  offset of the same frame now: the frames -8 to 32 are the offsets -7 to 33, and the
  frame -3 is the offset -2. After that request the panel was checked again in a hidden
  window on the test store. The group was named Pyramid on a frame offset and was open,
  `frameOffset` was 1 at the start, and after a Run the offsets ran from -7 to 33. At
  offset 1 the ranges of `normX` and `normZ` were those of `probeNormX` and `probeNormZ`,
  and at offset 0 the ranges of `normX` to `normZ` were those of `pyraNormX` to
  `pyraNormZ`. The query named `pyramid_floor_height`, the list of filters in force said
  `floorHeight >= -2950, on frame offset -2 at x -1900, z -700`, and the offsets 99 and
  1.5 were refused. With the point given and no filter on the group, a Run's table had the
  six columns last; the query's form that joins the runs, for a filter on a run's setting,
  had them too, and no `config` column. Without a point the result had none of them.
- **A resize** was measured on both windows by a script that sets the window's size every
  16 ms (docs/performance-changelog.md, "2026-12-04: both viewers redraw once a resize has
  ended").
- **The mirror operations and the store read at each Run** (2026-12-09) were checked by a
  script outside the repository that drove the database viewer's windows, on a store in a
  folder made from R2's runs. A mirror made in the new mirror window from the panel's
  filter `fSpd >= 25`, then opened with Open it and kept for the next start, held as many
  rows as the store under that filter. After a publish, Sync brought it up to date: its
  status line gave the mirror's new count, the store line its new time, and a Run the
  store's count with no note. After a sync from the command line, the next Run made the
  views again and said so, and the Run after it did not. A Sync stopped at once left the
  mirror's manifest as it was, and the next Sync brought it up to date. Run during a Sync
  was refused. The new mirror window offered the mirror's store, not the mirror. A filter
  on no column made nothing, not even the folder, and closing the window while it made a
  mirror stopped it. The store window described a mirror and a store of its own, greyed
  Delete mirror for the store, deleted a mirror and took it off its list, and refused the
  mirror open.
- **A negative speed's arrow** (2026-12-12) has no test in CI: CI's samples have no
  negative speed. A script outside the repository checked it on matplotlib 3.9.4 and
  3.11.2, with Equal scale ticked and unticked, at the arrow lengths 0.5, 1 and 0. It drew
  six facings, each with a speed of 30 and of -30. Every head pointed the way its arrow
  faces on the screen, with its tip on the position. A positive speed's shaft left from
  the head's base, and a negative speed's from the tip, ahead of the head. Every shaft
  began where its arrow begins. A click inside each head and on the middle of each shaft
  picked its own arrow. On the code before, 66 of the script's checks failed.
- **The shortest head** (2026-12-15) has a check in CI: the viewer's step draws a state
  with no speed and one at a speed of 0.01, at the arrow lengths 0.5 and 1, and each head
  must be 3 points long. The fault was found by measuring how much ink a state leaves in a
  picture drawn headless, at 100 dots per inch and 4.2 pixels a unit, the scale the
  database viewer starts at. Before, a state at a speed of 0 to 0.5 left 0.7 pixels of
  ink, at 1 it left 1.0, at 2 it left 2.0 and at 4 it left 5.4. Now a state at a speed of
  0 to 2 leaves 6.5 pixels, at 3 it leaves 7.4 and at 4 it leaves 8.5. From a speed of 8
  up a state leaves what it left, 16.0 pixels at 8. Zoomed out 2 times a state at 0 to 0.5
  left 0.2 pixels before and leaves 6.5 now. A script outside the repository then checked
  every head against the rule, worked out apart from the viewers' code, on matplotlib
  3.9.4 and 3.11.2: 400 arrows at random, 60 of them with no speed, 30 with a negative one
  and 30 far shorter than a head. It drew them with Equal scale ticked and unticked, in
  one colour and in a colour each, at 100 and 200 dots per inch, at the lengths 0.5, 1 and
  0, fitted, zoomed in 4 and 12 times, zoomed out to half the fit's scale, and redrawn
  there with Autoscale unticked; then 400 states that all have no speed. Every head had
  the rule's length, and none was under 3 points long. Every tip was on its position. A
  longer arrow never had a shorter head than a shorter arrow, and was never drawn shorter.
  The shaft of an arrow shorter than its head had no length. In a grid of 60 arrows 40
  units apart, every other one with no speed, a click in the middle of each such head
  picked its own arrow at the zooms 0.5, 1 and 3 and the lengths 0.5, 1 and 0. All 1,680
  checks passed; on the code before, 366 failed. Pictures of 3,000 of the store's squish
  cancels zoomed in 3, 4 and 12 times were the same before and after, byte for byte.
  Neither window was opened.
- **The release** (2026-12-13) is checked in CI before it is published
  (`analysis/release/smoke_test.py`, run by `.github/workflows/db-viewer-release.yml` on
  each pack). The pack, unpacked, opens the small store `tasfw-tests/data/sc_db_store`,
  loads httpfs from its own folder, makes a mirror of three rows, writes their movies from
  the mirror, refuses a push, asks R2 with a key of made-up values and opens its window on
  the mirror. Its movies must be the files `bitfs-turn --export-row` wrote for those rows
  and checked on the game. The temporary folder, the home folder, the user's settings
  folders and the folder it starts in are empty folders of the check's, and must still be
  empty at the end; the release's own folder must be unchanged but for `data`. On Windows
  the window is closed as its close button closes it, and the app must end by itself with
  exit 0. Checked by hand on Windows the same day, not in CI: the store on R2 with the
  maintainer's key, its window opened on R2, and a movie made from R2, the same file as
  the clone's, which the game checked; and the message when the release cannot make its
  `data` folder, after which nothing was left in the user's folders. The Linux pack is
  checked only in CI. It passed in the workflow's first run, on 2026-12-13, and nobody
  has started it on a Linux desktop yet (ROADMAP 4.52).
- **The key window** (2026-12-12) has no test in CI. Scripts outside the repository
  checked it with made-up keys in scratch key files: the save, the line under the store
  window's box, and the check's answer to each kind of refusal from a stand-in for R2.
  On R2 itself they checked the maintainer's key, and that key with one value at a time
  made up (docs/solutions-database.md, "Built", "The key saved from the database
  viewer"). A script drove the two windows. A box left empty was asked for, and a made-up
  key was refused with nothing saved. A key that the stand-in took was saved; the line
  under the box then said so, and the message said where. Opened from a window standing in
  for the viewer, the store window took the clicks and keys again once the key window had
  closed, after Cancel and after a save.
- **Copying from the table** (2026-12-13) has no test in CI: nothing there opens a window.
  A script outside the repository drove the database viewer's window on the test store,
  `tasfw-tests/data/sc_db_store`, with a query of its 199 rows. Each copied value was read
  back and compared with DuckDB's: every float32 to the bit, Mario's actions from their
  hex, and NULL, the booleans and the texts as they are. A list of pushes that the table
  cut at 80 characters was copied whole, all 316 characters. Three rows selected out of
  order were copied in the table's order. A right click on each of the 60 columns, scrolled
  into view, named that column in the menu and copied its value. A right click on a row
  that was not selected made it the only row selected; one on a selected row kept the
  selection; one on a heading opened nothing. Ctrl+C with no row selected copied nothing
  and said so. Another program read the copy from Windows' clipboard, with Windows' line
  breaks. The real menu was opened by a right click, and two of its entries were chosen
  with keys that the script sent. Linux was not checked. There the program that copied
  keeps the copy itself, so a copy can be lost when the viewer closes, unless the desktop
  keeps copies.
- **The highlighted cell, and a copy after the viewer closes** (2026-12-14), have no test
  in CI either. Another script outside the repository checked them on the same store,
  with the clicks sent through Tk at the times a mouse gives them, not made with the
  mouse. A double click highlighted the cell: the label lay exactly over the cell's box
  and showed its text in amber, and the row was selected. Ctrl+C then copied the cell.
  The highlight followed the cell when the table was scrolled down and back, across and
  back, and when a column before it was made 60 pixels wider, by the program and by a
  drag on its heading's separator. It ended at a new table, at a click on another cell of its row, at a click
  on itself, which selected its row, and at a change of the selection that left its row
  out. It stayed when rows were added to the selection. A double click on it highlighted
  it again, a right click on it opened the menu for its column, and the wheel on it
  scrolled the table, down and, with Shift, across. A Shift+double click extended the
  selection and highlighted the cell. A Ctrl+double click on a selected row kept it
  selected and highlighted, and one on a row not selected left it out and highlighted
  nothing. A double click on a heading highlighted nothing. A picture of the table showed
  the amber cell in its blue row. Then each kind of copy was read by another program after
  the viewer had closed: three rows, a cell highlighted by a double click, and a cell
  copied from the menu. Before the viewer asked for its copies at once, a small Tk program
  that copied and closed left nothing to read: at once, after Tk's update, and after 1.5 s
  of its event loop. The same reader did read text that Windows' own `clip` command had
  copied, so the reader was not at fault.
- **Reset and Apply** (2026-12-14) have no test in CI either. A script outside the
  repository drove the window on a copy of the test store and read the two buttons and
  the panel's note after each step: at start and after a Run of the start query, both
  grey; a partition box checked, Reset on; a query typed by hand, both on and the note
  shown, and still so after a filter was set in the panel; Apply, the panel's query back
  with the filter kept, and Apply grey; an undo of Apply, Apply on again; Reset, the box
  and the partition boxes as at start and Clear all grey; a binning of the start query,
  Reset on and Apply grey; the point given and a filter on `floorHeight`, then Reset, the
  frame offset's box at 1 and the point's two empty; Clear all with the partition section
  at start, Reset grey; Reset over a query typed by hand, both grey. The window was not
  shown to anyone, and Linux was not checked.
- **The update** (2026-12-14) is checked in CI. `analysis/release/update_test.py` works
  on small folders, with made-up releases served from the machine: the look for a newer
  release, the download and its check, the swap that keeps the reader's files and the
  `data` folder, a swap that fails and is put back, and the cleanup at the next start.
  PR CI runs it on Windows and Linux, and the release workflow runs it before it packs.
  The smoke test updates each pack from the pack itself, served as a newer release, and
  opens the updated viewer's window. Checked by hand on Windows the same day, not in CI,
  by a script that drove the store window in a clone made to act as the release: the
  line for each answer of the look (a newer release, the latest, GitHub out of reach, a
  pack made outside the workflow), Update up to the closed window with the new release
  ready, and Move to the new layout on a mirror in the first layout. The release
  workflow, started by hand four times on 2026-12-14, ran the update test and the smoke
  test on both systems. All passed but the first run's Linux smoke test, which failed
  after the update had worked (ROADMAP 4.52, "The update"). On Linux the update has run
  only in those runs. None has run from one real release to the next.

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
| 2026-12-05 | The database viewer starts with a double click and no argument, on Windows and Linux alike. The store is chosen in the app and kept for the next start. The store window waits for the reader at the start, with the store chosen last in its box: a first window that opened that store by itself closed before he could choose another. Updating a mirror from the app is not built: the maintainer is thinking about how partial updates will work. Built on 2026-12-09. |
| 2026-12-07 | The arrows show Mario's velocity over the ground, not his facing and forward speed. The CSVs and the database have its x and z parts, its size and its direction. Replaced on 2026-12-08 by a choice between the two. |
| 2026-12-07 | A range column's "seen" follows the column's own filter too: it is over the rows the whole filter passes. A value's count keeps the rule of 2026-10-13. |
| 2026-12-07 | With Autoscale unticked, no redraw or update of the viewer changes the plot's scale, on a tab with a fixed view as on any other. |
| 2026-12-07 | The pipeline writes no movies. A squish cancel's movie is made in the database viewer. |
| 2026-12-08 | Each window sets the arrows' length: at 1 an arrow is as long as Mario's velocity, at 0 only the dots are left, and at the length at start an arrow begins where it began before. Every arrow ends at Mario's position, with its dot there; until then it went on one unit past it. The dot was replaced by an arrowhead the same day. |
| 2026-12-08 | Each window has Arrows buttons that switch the arrows between Mario's facing and forward speed and his velocity over the ground. Facing is the choice at every start. The pipeline's config no longer names the velocity's columns. In the database viewer a switch runs the query of the result on the plot again by itself, without waiting for Run. |
| 2026-12-08 | The database viewer's table shows Mario's actions in hex, as its panel does. The rows have his action on the frame before the squish, `squishAction`, with its name beside it in the panel. |
| 2026-12-08 | The database viewer's panel filters on a push's distance and angle. When a filter names them, the panel's query joins the squish cancels' pushes to the table of pushes. |
| 2026-12-08 | An arrow ends in an arrowhead in place of the dot: its direction is clear, and the very tip is exactly at Mario's position. |
| 2026-12-08 | Under Velocity a Mario with no velocity, whom the game gives the direction 0, has his head point the way he faces. Each viewer bins such a state by his facing as well. |
| 2026-12-08 | The filter panel's columns are in groups that open and close, in both viewers. |
| 2026-12-08 | The arrowheads grow and shrink with the plot as it is zoomed, and never hide the arrows' lengths, at the view the window sets or zoomed in: heads 6 points long at that view, times the zoom, were much too big. A head is now a third of its arrow on the screen, 1 point times the zoom at the shortest and 6 points at the longest, and 6 points at the arrow length 0. Those numbers are the agent's, not yet reviewed (ROADMAP 4.4). The shortest head was changed on 2026-12-15, below. |
| 2026-12-09 | A query on R2 reads the store as it is: the database viewer makes its views again at a Run when the store has changed. A reader works on mirrors of filters, made and brought up to date from the app, never by themselves; a machine can have several, and one can be deleted. A publish goes to R2 alone. |
| 2026-12-09 | Both plots show the level from above: -x on the left, +x on the right, -z at the top and +z at the bottom. Until then z ran across the plot and x up it. It is a change of the viewers alone (2026-12-10): a run's parameters keep `MarioZ` as `x` and `MarioX` as `y`, and the viewer draws `y` across and `x` down. |
| 2026-12-12 | An arrowhead always points along its arrow's direction: under Facing, the way Mario faces. A negative speed's shaft comes out of the head's tip, forward, so it is not mistaken for a positive speed the other way. Until then its head pointed back to him. |
| 2026-12-12 | The database viewer's panel filters on the settings of the runs' configs, in the database viewer only. Which settings it lists (those that differ between the runs) and their names are the agent's choices, not yet reviewed. |
| 2026-12-12 | Most of the settings are not checkboxes: a setting whose values are numbers has a min and a max, and the stages' titles and the sweep's run names have a box for text they contain. The rest, such as the sweep's name, keep a checkbox for each value. |
| 2026-12-12 | New mirror… takes a filter on the runs' settings: `sc_db.py mirror` reads the runs table where it checks and applies its filter. Until then it refused a filter that named `runs`. |
| 2026-12-12 | With a setting filtered, the query box joins each squish cancel to its run's `run` and `config`, with the settings' conditions in its `WHERE`: a join reads more easily. New mirror… gets the same filter as `run IN (SELECT run FROM runs WHERE ...)`, since a mirror's filter has to be a condition. |
| 2026-12-12 | Above its panel the database viewer has a section, always shown, for the main ways the squish cancels divide: the corner, as boxes laid out as the level lies, X- and X+ over them and Z- and Z+ beside them; the axis, along x or along z; and the track platform, unassisted or assisted. Every value is a checkbox, and any may be checked together. It starts at the work in hand: corner 3, along x, unassisted. Its name, and what it does with all or none of a line's boxes checked, are the agent's choices. |
| 2026-12-12 | Key… in the store window saves the key for the bucket of the store in its box, in the user's key file. It first reads the bucket with the key, and saves the key only if R2 takes it: a wrong value is said in the window, and nothing is saved. The boxes start empty, and a key saved before is never shown. |
| 2026-12-12 | The database viewer has a release for a reader without a clone (ROADMAP 4.52): packed by PyInstaller, with every file it writes in the `data` folder beside it and nothing anywhere else. It has no `bitfs-turn` and no game, so it writes every row's movie itself, unchecked, and plays no push. Each reader types their own read-only key into Key…. |
| 2026-12-13 | The release is made for Windows and Linux, and not signed: README.md says what to click past Windows' warning. There is no pack for macOS. |
| 2026-12-13 | The partition section's corner boxes are the corner the squish cancels are at, so the box checked is where the plot shows them. Until then they were the store's `corner`, the corner the oscillations ran in: the box checked at start was the top left one, and its squish cancels were drawn at the bottom left. The section works out the store's corner from the box and the axis. It starts with the box X-, Z+ checked, the same query as before. |
| 2026-12-13 | The database viewer's panel filters on the pyramid as it is on a frame near the squish: its normal on the frame, and the height of its top at a point, worked out to the bit as the game works them out, with no interaction with Mario on any frame. A frame goes back to a row's departure at the earliest, and later frames follow the same rule: a squish cancel succeeds only if Mario slides off the platform during the bully's push. The calculations are DuckDB macros beside the push macros, so that other software can filter the same way, and they need nothing more installed. The agent's choices, not yet reviewed: frame 0 is the squish's own frame, one frame and one point serve the whole group, each in a box of its own, and the frame's box takes only the frames from the earliest departure to the first frame on which every pyramid is flat. |
| 2026-12-13 | After the maintainer had seen the Pyramid on a frame group: it is open at every start; Enter in any box of the panel applies every box, so that a frame, a point and the filters that use them go in together; its columns are `normX` to `normZ` and `floorHeight`, which were `frameNormX` to `frameNormZ` and `topHeight`; it filters on the ceiling at the point too, its height and its normal's y; and the point's two boxes share a row, with no line under them. The agent's choices, not yet reviewed: the names `ceilHeight` and `ceilNormY`; the ceiling at a point is the side over it, and like the floor's height it ignores the height the game's search starts from and any other ceiling there; and Enter applies every box in the scattershot viewer too, since its panel is the same. |
| 2026-12-13 | The maintainer's third request about the group: it is named Pyramid on a frame offset, and its box `frameOffset`. A frame offset counts frames from the row's `squishFrame`, and a frame's values are the ones at its start: the game moves the pyramid first in every frame, so the collision data the squish cancel uses is at offset 1, and at offset 0 the normal is the row's `pyraNormX` to `pyraNormZ`. Until then a frame was counted with that pyramid at 0. The macros are named after the columns: `pyramid_floor_height` and `pyramid_floor_triangles`, which were `pyramid_top_height` and `pyramid_top_triangles`. With the point given, the result has the group's six values as columns, whether or not a filter names them. The agent's choices, not yet reviewed: the name `frameOffset`; the box starts at 1; `pyramid_flat_frame_offset`, which was `pyramid_flat_frame`, and `frameOffset` for the last argument of `pyramid_normal`; `pyramid_normal` and `pyramid_ceil_normal_y` keep the word normal; and the six columns come only with the point, though the normal needs none. |
| 2026-12-13 | The database viewer's table can be copied, to paste elsewhere. The agent's choices, not yet reviewed: a right click on a cell offers the cell, the rows selected, and the rows selected with the column names; Ctrl+C copies the rows selected, without the names; a copy has the values as the table shows them, separated by tabs, a line for each row, except that a text the table cuts short is copied whole. |
| 2026-12-14 | A double click on a cell of the database viewer's table highlights it, in another colour than the rows selected, and Ctrl+C then copies it. Its row stays selected, for the movies. The agent's choices, not yet reviewed: amber; the highlight ends at a click on a cell, left or right, at a new table, and when its row is no longer selected, so that Ctrl+C copies the rows again; and a copy is written to the clipboard at once on Windows, so that it stays after the viewer has closed. |
| 2026-12-14 | The database viewer's Reset puts back everything as it is at start: no filter, the partition boxes checked as at start, frame offset 1 and no point, and the query those write. It is on whenever any of those differs from the start. A second button in the filter panel, Apply, puts the panel's query back over a query of the reader's own, and is grey until the reader edits the query by hand. Until then Reset did what Apply does, and was grey after any change in the panel. |
| 2026-12-14 | The partition section has a Platform line above the corners, for the pyramid the squish cancels are on: X- for the pyramid at slot 83, X+ for the one at slot 84. It starts with X+ checked, the work in hand. The panel no longer lists `pyramid`, so its Setup group is gone. The agent's choices, not yet reviewed: the line's place, first, as the store's folders have the pyramid first; X+ checked at start; and the gap between it and the corners' X- and X+. |
| 2026-12-14 | Updating the release is as easy as it can be, and keeps what the reader has: its store window says which release it is and whether a newer one is out, and Update puts the newer one in its place, keeping the `data` folder. Move to the new layout, in the store window, moves a mirror made in an older layout. A release is published only when its packs changed, so no reader is offered an update that changes nothing. |
| 2026-12-15 | No state is too small to see. The maintainer reported that a state with no speed showed only at the arrow length 0, and called a fix for a speed of exactly 0 alone silly: a slow state was as hard to see. The shortest head was 1 point long at the view the window sets, less than one pixel of ink. Now no head is shorter than 3 points, at any zoom; zoomed in more than 3 times the shortest head is 1 point times the zoom, as before. The 3 points are the agent's choice, not yet reviewed (ROADMAP 4.4). |
| 2026-12-15 | The maintainer asked whether a filtered setting of the Run config can be a column of the result. It is one now: with a setting filtered, the database viewer's query selects the setting after the store's columns, so the table shows the value each squish cancel's run was made with. The agent's choices, not yet reviewed: the column has the setting's name in the panel, in double quotes; it comes last; and a setting with no filter is not a column. |
