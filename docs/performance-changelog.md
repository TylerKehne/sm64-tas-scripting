# Performance change log

Every hot-path change records its delta table here, newest first; the policy, the suite and
how to run it are in [performance.md](performance.md). The first measurements (2026-09-07),
which everything since is compared against, are at the bottom.

## 2026-12-17: the committed config searches the landings on a NUT spot (ROADMAP 4.56)

A change of the committed config alone, by the maintainer's decision: the ending stage's
`moves` has `"airNutSpot": 1`. No code changed. An ending run on the committed config
now makes the search of the entry below with the setting at 1, which costs about 3% of a
run by the search's own counters. That entry has every number. A config without the line
has the weight at 0 and runs as before. The determinism check's config is such a config
(ROADMAP 4.61).

Run again that day on the builds as committed, MSVC and clang-cl: the determinism
check's ending with the weight at 0 and at 1. Both builds write the same solutions file
at 0, 34 squish cancels, which is `master`'s. Both write the same file at 1, 26 squish
cancels, which is the file of the eight runs below.

## 2026-12-16: the fall's search keeps landings on a NUT spot and aims at them (ROADMAP 4.56)

Not a framework change: the ending stage's scripts (`tasfw-scripts`), behind a setting,
`moves.airNutSpot`, that is 0 unless a config names it. The committed config did not
name it that day, and has it at 1 since 2026-12-17 (the entry above).

With the setting at 0 the fall's search is the search of the build before. Three things
differ then:

- A catch no longer holds its own sticks. A fall's catches and their sticks are two lists
  (`Fall::catches`, `Fall::paths`), and a catch is 24 bytes.
- `NUT_STOP` keeps two drops from a NUT spot that it threw away, so a call that has one
  ends sooner.
- The validation, the metric script's count of landings and the moves' test tell a drop
  from a NUT spot by Mario's vertical speed, where they tested his action.

With the setting above 0 the search does more. It keeps a landing on a NUT spot as a
state and goes on from it. And for every state on the platform it lists the NUT spots a
stick can reach, solves for the sticks and plays the best of them in the model.

The setting at 0 against `master`: the run of the official build's determinism check
(`determinism-check.json`: 5,000 shots, 4 threads, the deterministic mode, the cost model
off), the two builds taken in turn on an idle machine, four rounds with `master` run
first and four with the change run first. Both builds write the same solutions file, 34
squish cancels, from 93,219 blocks and 980,373 scripts.

| | master | the change, setting at 0 |
|---|---|---|
| Frame advances | 10,029,686 | 10,025,397 |
| Saves | 5,062 | 5,062 |
| Loads | 1,414,240 | 1,413,733 |
| Process cycles, `master` run first, mean of four | 183.63 G | 184.02 G; by pair +0.11% to +0.28%, +0.21% |
| Process cycles, the change run first, mean of four | 181.39 G | 181.58 G; by pair -0.11% to +0.55%, +0.11% |
| CPU time, mean of eight | 61.1 s | 61.0 s |

So with the setting off the change takes 0.1 to 0.2% more process cycles. The two sets
of four rounds differ from each other by 1.2%, six times as much. It makes 4,289 fewer
frame advances and 507 fewer loads.

The setting at 1 on the same run is another search: 26 squish cancels, 92,791 blocks,
964,892 scripts, 9,674,665 frame advances, 5,044 saves, 1,382,326 loads, and 178.40 G
process cycles over eight runs, 2.3% under `master`'s.

The ending alone on the committed config's stage, 100,000 shots from 40 hand-overs of a
`dr-final` run, 16 threads, the corner resource, the cost model on. Six runs of the
change with the setting at 0 and six with it at 1, in turn. Three pairs ran beside other
work, three on an idle machine. Two runs of `master` were made earlier that day, beside
other work. The lowest, the highest and the mean:

| Build | Search | CPU time | Outside the resource | Frame advances | Saves | Loads | Scripts | Blocks | Squish cancels |
|---|---|---|---|---|---|---|---|---|---|
| master, two runs | 93 to 96 s, 94 | 1,494 to 1,534 s, 1,514 | 58.4 to 59.7% | 166.0 to 173.7 M, 169.9 | 19.2 to 19.4 M, 19.3 | 26.7 to 32.1 M, 29.4 | 9.08 to 9.13 M, 9.10 | 826,179 to 846,142, 836,160 | 15,983 to 20,810, 18,396 |
| the change, setting at 0 | 87 to 110 s, 98 | 1,392 to 1,738 s, 1,562 | 55.8 to 61.8% | 165.5 to 168.4 M, 166.8 | 17.8 to 19.8 M, 18.7 | 26.3 to 28.8 M, 27.4 | 8.88 to 9.33 M, 9.06 | 791,379 to 915,641, 837,268 | 12,853 to 19,275, 16,019 |
| the change, setting at 1 | 87 to 129 s, 106 | 1,390 to 1,783 s, 1,617 | 58.2 to 63.8% | 163.2 to 169.1 M, 165.9 | 18.1 to 19.6 M, 18.9 | 25.7 to 28.5 M, 27.3 | 8.88 to 9.09 M, 9.01 | 815,486 to 872,187, 839,908 | 14,804 to 20,508, 16,913 |

These runs are not deterministic, and the ranges overlap in every column. By pair the
setting at 1 took 9.0%, -6.4% and 7.3% more CPU time beside other work, and 28.1%, -5.7%
and -7.6% on the idle machine: 3.5% more on average, with pairs 36 points apart. So the
six pairs show no difference in time, and do not rule out a few percent. The run that
took 28% more found the most squish cancels, 20,508.

What the search itself does more with the setting at 1, from scratch builds with
counters, one run of 100,000 shots each: 1,730 states played a search against 1,663 with
it at 0, 4% more, and 20.2 s of the search's 690 s of CPU time in the aim, 3%. Together
that is up to 7% of the fall's search. The search took 45% of that run's 1,550 s of CPU
time, so the setting costs about 3% of a run.

The search's two tables fill in its largest searches, with the setting and without: the
state table in 103 to 180 searches of a run and the pyramid table in 35 to 82 (ROADMAP
4.58). Both limits are `master`'s.

The perf suite was not run: none of its tiers runs the ending.

## 2026-12-16: the ending's C-up move searches the C-up NUT spot trick (ROADMAP 4.11, 4.55)

Not a framework change. Two things in the ending's search do more work, and one does less:

- The C-up move (`CUP_DECEL`) finds its presses in the pyramid's model before it plays
  any: up to 2,209 sticks after each of none to three frames of standing, each stick's
  walk and slowdown worked out in the game's arithmetic. The sticks are tried only where
  a frame ahead has a NUT spot near Mario, and most calls find no such frame. The presses
  found are played in the game, 16 at the most, each for up to seven frames.
- The metric script works out, on every frame on which Mario walks or slows down on the
  pyramid at 1 of speed or under with the C-up mode on, whether the next tilt leaves him
  off his floor (`CUpNutNext`). Where it does, it searches the fall from that frame.
- The move is offered less: from a stop or from idle within 8 units of the squish edge,
  and from a walk within the distance the walk still covers. Before, it was offered
  from every stop and slow brake near the edge, and each draw played a frame or more.

The ending alone on the committed config: nine runs of each build, the two builds in turn,
100,000 shots from the 40 hand-overs of a `dr-final` run of 2026-12-06, 16 threads, the
corner resource, the cost model on (ROADMAP 4.11, "The C-up NUT spot trick"). The first
six pairs ran while other work used the machine. The last three ran with nothing else
running, one run at a time. The lowest, the highest and the mean of the nine:

| Build | Search | CPU time | Outside the resource | Frame advances | Saves | Loads | Scripts | Blocks | Squish cancels |
|---|---|---|---|---|---|---|---|---|---|
| master | 84 to 108 s, 94.2 | 1,338 to 1,700 s, 1,481 | 55.4 to 63.7% | 162.0 to 170.2 M, 166.4 | 18.5 to 19.9 M, 19.2 | 25.0 to 28.1 M, 26.7 | 8.76 to 9.20 M, 9.09 | 767,699 to 911,720, 847,215 | 11,573 to 22,234, 17,365 |
| the change | 84 to 104 s, 94.4 | 1,320 to 1,625 s, 1,467 | 54.1 to 62.1% | 162.2 to 170.0 M, 166.4 | 18.4 to 19.9 M, 19.2 | 24.8 to 29.5 M, 26.8 | 8.74 to 9.19 M, 8.97 | 747,486 to 853,009, 801,306 | 12,765 to 23,118, 18,032 |

These runs are not deterministic, so their counts differ from run to run, and the two
builds' ranges overlap in every column. Over the nine pairs the change's mean is 0.2%
more search time and 1.0% less CPU time. Its frame advances and saves are the same to
within 0.05%. It has 0.5% more loads, 1.3% fewer scripts and 5.4% fewer blocks. So the
runs show no difference in time between the two builds.

The two sets of pairs disagree, which shows how little one set says. In the first six
the change's mean was 6.6% more search time and 2.2% more CPU time. In the last three it
was 11.1% less search time and 6.9% less CPU time: 93, 84 and 95 s against master's 108,
108 and 90 s. A build's slowest run took 27% more CPU time than its fastest on master,
and 23% more with the change. One run of the change made more loads than any of
master's, 29.5 M against 28.1 M, and one made fewer than any, 24.8 M against 25.0 M.

The blocks are the one count that is lower in both sets, by 4.2% and by 7.7%. The likely
reason is the move itself. Master's move played a frame or more at every draw, and each
state it made could become a block. The new move ends most draws with no frame played.
That was not measured.

The run of the official build's determinism check (`determinism-check.json`: 5,000 shots,
4 threads, the deterministic mode, the cost model off) was made twice with the change's
build on one machine. `scripts/determinism_check.py` found the two runs the same: the
solutions file byte for byte, 34 squish cancels, 10,029,686 frame advances, 5,062 saves,
1,414,240 loads, and the first squish cancel's movie. The perf suite was not run: none of
its tiers runs the ending.

Later that day the value `leaveFirstPerson` went by Mario's vertical speed at the end of
the trick's frame, -4, and no longer by whether that frame ended in the air (the
maintainer; ROADMAP 4.11, "The C-up NUT spot trick"). In the metric script that is one
more number kept in a frame's status, the vertical speed, and comparisons of numbers
where it tested Mario's action. The nine pairs above were not made again. The
determinism check's run was: the same solutions file byte for byte, the same 34 squish
cancels, frame advances, saves and loads, and the same movie.

## 2026-12-15: no arrowhead is too small to see (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only, in `ArrowPart.place`
(`analysis/viewer_shared.py`). No head is shorter than 3 points, where the shortest was 1
point times the zoom (docs/viewers.md, "The arrows"). Zoomed in 3 times or more the two
rules draw the same picture. At the view the window sets and zoomed out, the heads of
short arrows are larger, and larger heads take longer to fill. Measured on 200,000 of the
store's squish cancels, the plot's cap, 64 in 100 of them at a forward speed of 4 or
less. The code before and the code now were launched in turn, twice, on matplotlib 3.11.2
in one colour, as the database viewer draws, and on 3.9.4 with a colour for each arrow,
as the viewer does (the fastest of 5 redraws each):

- At the view the window sets: 660 against 624 ms and 1,350 against 1,260 ms on 3.11.2;
  828 against 765 ms and 852 against 858 ms on 3.9.4. That is 6 to 8% longer in three
  pairs of the four.
- Zoomed out 4 times: 564 against 489 ms and 566 against 489 ms on 3.11.2, about 15%
  longer; 333 against 340 ms and 518 against 377 ms on 3.9.4.

The pairs differ from each other by more than the change: other programs were running.
Placing the shafts and the heads takes what it took: 19.0 to 20.2 ms against 19.9 to
20.5 ms before, for 200,000 arrows (the fastest of 40, four pairs). Tier D, which times
the viewer as it follows two runs, was not run.

## 2026-12-14: the ending's snake move, at a weight of 1 in the committed config (ROADMAP 4.53)

Not a framework change. The ending has a new move, `SNAKE` (`moves.snake`): on the final
run Mario climbs the slope for one to six frames and turns back onto the downhill run, as
one move. Its weight is 0 when absent. The committed config has it at 1 (the maintainer,
2026-12-14, after the runs below), so a run of the committed config plays the move.

At 0 the stage does exactly the work it did. A deterministic pair of ending runs shows
it: 3,000 shots, 16 threads, the corner resource, the cost model off so that every count
is exact (`resources.costModel` false), from the 20 hand-overs of a published run at the
tilt 0.6982, with no `snake` key in the config. One run is the build before the move, the
other the build with it.

| build | squish cancels | blocks | scripts | frame advances | saves | loads |
|---|---|---|---|---|---|---|
| before the move | 35 | 112,952 | 953,217 | 21,094,628 | 3,391 | 1,221,719 |
| with the move, weight 0 | 35 | 112,952 | 953,217 | 21,094,628 | 3,391 | 1,221,719 |

The two solutions files are the same byte for byte. With the cost model on, as the
pipeline runs, another such pair (3,000 shots from 100 hand-overs at the tilt 0.7132) had
the same blocks, scripts and loads, 98,664, 993,275 and 1,309,896, and differed by 0.01%
in frame advances and 0.1% in saves: there the resource decides its saves by measured
time.

With the weight at 1 and at 4: the ending alone, 500,000 shots, 16 threads, the corner
resource, the cost model on, from the hand-overs of three published runs (20 at the tilt
0.6982, 100 at 0.7132 and 100 at 0.6682). Three runs at each weight from the first two
and one from the third, made three at a time, one of each weight together, so the times
compare the weights and are not the time of a run alone. The mean of the three, and for
0.6682 the one run:

| hand-overs | snake | search | CPU time | frame advances | saves | loads | scripts | blocks | squish cancels of the runs |
|---|---|---|---|---|---|---|---|---|---|
| 0.6982 | off | 540 s | 5,381 s | 660,090,152 | 70,911,786 | 97,188,539 | 27,833,115 | 1,918,270 | 13,002, 10,492, 10,237 |
| 0.6982 | 1 | 533 s | 5,299 s | 656,545,860 | 71,411,947 | 95,567,718 | 26,735,698 | 1,940,543 | 9,031, 11,874, 14,815 |
| 0.6982 | 4 | 530 s | 5,225 s | 647,496,138 | 71,407,230 | 92,323,164 | 24,247,728 | 1,879,698 | 10,878, 8,244, 11,310 |
| 0.7132 | off | 427 s | 4,086 s | 579,536,540 | 63,352,101 | 82,885,904 | 26,556,226 | 1,365,646 | 388, 354, 172 |
| 0.7132 | 1 | 427 s | 4,086 s | 574,706,707 | 64,002,694 | 80,701,194 | 25,049,076 | 1,374,211 | 354, 174, 586 |
| 0.7132 | 4 | 418 s | 3,947 s | 567,071,909 | 64,403,020 | 76,637,205 | 22,366,775 | 1,259,956 | 34, 164, 205 |
| 0.6682 | off | 667 s | 7,125 s | 810,500,080 | 68,510,497 | 155,214,022 | 31,141,693 | 3,288,793 | 72,476 |
| 0.6682 | 1 | 652 s | 6,965 s | 789,705,640 | 69,969,997 | 150,802,081 | 29,301,228 | 3,090,265 | 60,257 |
| 0.6682 | 4 | 636 s | 6,604 s | 768,457,370 | 66,129,055 | 142,797,315 | 26,860,748 | 2,848,038 | 73,941 |

The move costs nothing in time: a run with it takes as long for the same shots, or up to
5% less. That is the ground for the committed weight of 1. It plays fewer moves, 4 to 6% fewer scripts at a weight of 1 and 13 to 16% fewer
at 4, since a snake is one move of up to sixteen frames and one that fails ends its
pellet. Saves change by 4% at the most, either way, and loads are down 2 to 8%. What the
runs found is in ROADMAP 4.53. The perf suite was not run: none of its tiers runs the
ending.

## 2026-12-13: the database viewer's result has the pyramid on a frame offset (ROADMAP 4.7)

Not a framework change. With the point given, the query the panel writes selects the six
values of its Pyramid on a frame offset group as columns of the result, each as its
macro, whether or not a filter names them (`Queries.query` in `analysis/db_viewer.py`).
A Run sends the query in the box three or four times, for its columns' names, its count,
its arrows and its table, and DuckDB plans the six macros each time. It works them out
only where a query reads them: a binned result's queries do not. Measured by a script
outside the repository on the test store and on 2.16 million rows made from it, in
memory, on 32 threads, at frame offset -2 and the point (-1900, -700), the mean of three
Runs:

| A whole Run | 199 rows, before | after | 2.16 million rows, before | after |
|---|---|---|---|---|
| no point, no filter | 0.10 s | 0.10 s | 0.39 s | 0.38 s |
| the point, no filter | 0.31 s | 1.39 s | 0.61 s | 1.51 s |
| the point, a filter on `floorHeight` | 0.74 s | 1.90 s | 2.60 s | 3.45 s |

On the 2.16 million rows the result is binned. Its table shows bins, which have no such
columns, so no query of that Run works the six out, and the time added is planning
alone. On the 199 rows the table works them out for each row, which adds next to nothing
to the planning. ROADMAP 4.7 has the cost among the group's open items.

## 2026-12-13: the database viewer filters on the pyramid on a frame (ROADMAP 4.7)

Not a framework change. `scripts/sc_db.py` makes ten more macros with the views in every
session (`pyramid_macros`), and the database viewer filters on them in its Pyramid on a
frame offset group: `StoreData` and `Queries` in `analysis/db_viewer.py`, and a box for a value
in `FilterPanel` (`analysis/viewer_shared.py`; docs/viewers.md, "The filter panel and the
query it writes"). Making the macros is part of opening a session, and was not timed
apart. DuckDB takes about 0.1 s to plan a query that names the top's height, 0.16 s for
one that names the ceiling's height or its normal's y, and about 0.02 s for one that
names the normal. A query that names none of them costs what it did.

Every Run now also finds the frames that have a normal, with one query over the distinct
sets of a pyramid, a normal and a departure among the rows the rest of the filter passes.
It was measured by scripts outside the repository on 2.16 million rows made from the test
store's, in memory, on 32 threads: 0.05 s with the test store's rows copied, which keeps
their 76 sets, and 0.4 s with every row's normal made different, 825,000 sets. The query
reads five columns of those rows: `pyraNormX`, `pyraNormY`, `pyraNormZ`, `squishFrame`
and `departureFrame`. Over R2, a first Run with no filter but the partition section's
takes its ranges from the files' footers and does not fetch those columns for them. This
query fetches them. That was not timed (ROADMAP 4.7).

With a filter on the group, the panel's counts and ranges take that filter from a table of
the sets, made once at the Run, and not from the macros on every row. On the same rows:

| Counts and ranges with a filter on `floorHeight` | The macros on every row | From the table |
|---|---|---|
| frame offset 1, 76 sets | 2.37 s | 0.57 s |
| frame offset -5, 76 sets | 7.65 s | 0.68 s |
| frame offset 1, 825,000 sets | 2.72 s | 1.17 s |
| frame offset -5, 825,000 sets | 8.39 s | 1.93 s |

A filter on the normal alone costs a little more from the table: 0.50 s against 0.44 s at
frame offset 1, and 1.07 s against 0.83 s with the 825,000 sets. Both forms gave the same
counts and ranges in all 15 cases compared. A whole Run with the 76 sets took 0.37 s with
no filter, 1.8 s with a filter on `floorHeight` at frame offset 1 and 3.1 s at frame
offset -5, since the query of the plot works the macros out on every row. (These were
measured as frames counted with the squish cancel's pyramid at 0, the numbering used
earlier that day, and are written here as the offsets they are now.)

The ceiling's two filters came later the same day, with the group's columns renamed. With a
point given, the group's ranges now work out the ceiling's height and its normal's y as
well as the top's height, so every Run with a point plans two more macros. Measured the
same way at frame offset -2 and the point (-1900, -700), each Run three times:

| A whole Run | 199 rows | 2.16 million rows, 76 sets |
|---|---|---|
| no point, no filter | 0.10 s | 0.44 s |
| the point, no filter | 0.31 s | 0.73 s |
| the point, a filter on `floorHeight` | 0.77 s | 2.86 s |
| the point, a filter on `ceilHeight` | 1.08 s | 4.07 s |
| the point, a filter on `ceilNormY` | 0.87 s | 3.7 s |
| the point, all three | 1.8 s | 8.4 s |

Before the ceiling's filters, a Run with a filter on the top's height took 0.68 s on the
199 rows. The three filters of the last row passed every row, every row and none, so the
plot's query worked all three out on every row: alone it took 3.4 s, and 1.8 s with the
filter that passed none written first, since DuckDB works a filter out only on the rows
the ones before it passed.

## 2026-12-12: a movie written over an existing file gets its own count of inputs and length (ROADMAP 4.7)

A bug fix in `tasfw-core`, in `M64::save` alone (`tasfw-core/src/core/M64.cpp`). Written
over an existing file, it now writes the count of inputs into the header and shortens the
file to end at its last input. It did neither before (ROADMAP 4.7's file describes the
bug). A new file gets the same writes in the same order as before, and one more check of
whether the file is new. No stage of the pipeline writes a movie (since 2026-12-07), so
the pipeline's work is unchanged.

The `BM_M64` family, run twice with `scripts\perf.ps1 -NoBuild -NoTierD -Filter 'BM_M64'
-Reference <the previous commit's build>`. That runs the previous commit's
`tasfw-perf.exe` interleaved with the current one, built in a scratch worktree that was
removed afterwards:

| Row | Run 1, against the previous commit | Run 2 |
|---|---|---|
| `BM_M64_Save_10k` | +1.1% (cycles +0.9%) | +0.6% (cycles +0.6%) |
| `BM_M64_Load_10k` | -4.0% (cycles -3.7%) | -1.5% (cycles -1.6%) |

`M64::load` did not change, so its row shows how much two launches differ, and the save
row is within that. Allocations stayed at 0 a save and 27 a load.

## 2026-12-12: the database viewer's partition section (ROADMAP 4.7)

Not a framework change. The database viewer only, in `StoreData`, `Queries` and
`DbViewer` (`analysis/db_viewer.py`). The partition section puts a filter in force from
the start: corner 3, the squish edge along x, and no contact with the track platform
(docs/viewers.md, "The partition section"). So a Run with nothing set in the panel makes
one query more than before: the categorical columns counted under the section's
conditions. With no filter at all, the list of their values over every row served as
their counts. The ranges still come from the
files' statistics, now those of the files in the folders the section passes, and the
columns the statistics do not cover are read by a query under the section's conditions.
Measured over R2, read only, on the store of that day: 2.16 million squish cancels of
124 runs, all in the folder the section starts with. The panel's query through the
viewer's own `Queries`, each in a process of its own, three of each launched in turn
with the code before:

| Run | Before, with no filter | With the section as it starts |
|---|---|---|
| The first of a session | 2.99 to 3.24 s | 2.97 to 3.25 s |
| The second | 0.96 to 1.16 s | 1.08 to 1.22 s |

Both found the same ranges. The two ranges overlap in both rows. The second Run may take
a little longer for the one more query, which was not timed apart. On a store with
several setups the section reads only the folders it passes; R2 has one setup, so that
was not timed there.

## 2026-12-12: the database viewer filters on the settings of the runs' configs (ROADMAP 4.7)

Not a framework change. The database viewer, in `StoreData` and `Queries`
(`analysis/db_viewer.py`); a wrap on the titles of the filter panel's sections
(`analysis/viewer_shared.py`), set once when a section is made; and `sc_db.py mirror`
(below). A Run now also lists the
settings that differ between the runs, counts their values, and filters on them through
the runs table (docs/viewers.md, "The filter panel and the query it writes"). Measured over
R2, read only, on the store of that day: 2.16 million squish cancels of 124 runs. A first
Run's counts and ranges, each in a new connection, four of each launched in turn with the
code before:

| Filter | Before | With the settings |
|---|---|---|
| none | 2.42 to 2.75 s | 2.45 to 2.54 s |
| `fSpd` from 2 to 4 | 2.51 to 2.93 s | 2.59 to 2.89 s |

The difference is within what one Run varies by. Measured apart, finding the settings took
0.10 to 0.11 s, and counting them under a filter on `fSpd` and on one setting 0.21 to
0.22 s, once the `run` column had been fetched. A count of the squish cancels under a
setting's condition took 0.04 s, where one without it took 0.01 to 0.02 s. The first such
count in a session fetches the `run` column, and took 1.9 s.

`sc_db.py mirror` takes such a filter too. A sync now makes one more view, over its copy of
the runs table. It made that copy before this change too, so it reads no more of the
store. Its time was not measured.

The same day a setting of numbers became a range, and the titles and run names a box for
text (docs/viewers.md, "The filter panel and the query it writes"). That counts less than
before: a setting with a range or a box has no count of each value, only, for a range, its
least and greatest over the runs the filter passes, both from the same two queries. Not
timed apart. A `JOIN` of the runs table in place of the condition was timed against it,
over R2: no faster, since DuckDB already runs the condition as a join (docs/viewers.md,
"What it costs"). The query box has a join all the same, of the runs' `run` and `config`
alone, which the maintainer finds easier to read. Timed against the condition over R2,
each in new connections, three times in turn: a count took 0.32 s against 0.34 s and
0.46 s against 0.48 s, a count by `approach` 0.12 to 0.13 s in both, and four columns
of the rows 0.29 s against 0.33 s and 0.35 s against 0.37 s. The panel's counts keep the
condition, so they cost what they did.

## 2026-12-12: a negative speed's arrowhead points the way Mario faces (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only, in `ArrowPart.place` and `Arrows.draw`
(`analysis/viewer_shared.py`). A head always points along the arrow's direction, and a
negative speed's shaft runs forward from the head's tip (docs/viewers.md, "The arrows").
Placing the shafts takes two more passes over the arrows, to choose where each shaft
leaves its head and where it ends: 9.8 ms for 200,000 arrows, the plot's cap, against
9.0 ms before (best of 50, three launches of each, matplotlib 3.9.4). A whole redraw of
those arrows, a fifth of them with a negative speed, took 418 to 458 ms (the medians of
six launches) against 408 to 451 ms before, launched in turn with the code before. The
two ranges overlap, and the difference between them is within the spread of each.
Tier D, which times the viewer as it follows two runs, was not run.

## 2026-12-09: the ending's C-up move gives Mario first person (ROADMAP 4.11)

Not a framework change. A script can read one more symbol by name on the corner, and the
ending's search does two things more:

- `BitfsCorner::addr`, which finds a symbol's address from its name, knows
  `gCameraMovementFlags`. A lookup of a name after it in the corner's list,
  `trackPlatformContactIndex` or a behavior's name, compares one more name first.
- The ending's state bin reads that symbol for every state before the departure
  (`GetStateBin`), and keeps the camera's C-up mode in a bit of its own.
- The ending's C-up move (`CUP_DECEL`), one of the leaves drawn from a stop or a slow
  brake, rewrites the two frames before its own where the camera is zoomed out. That
  plays those two frames again (`Apply`).

The suite ran on MSVC, every tier, with the machine idle (`scripts\perf.ps1 -Reference
C:\tw-head\build\Release\out`, 2026-12-09). The reference is master (`b0517cf`), built in
a scratch worktree with the same flags. Every row ran on both builds in turn, except the
three Tier D rows that run on the current build alone. Every exact count is the same as
the reference's and the baseline's. The compare's line: 1 regression over 10%, 1 improvement, 0
allocation regressions, 1 count regression, 0 efficiency regressions, 0 viewer
regressions. Every row that ran on both builds is within 3.4% of the reference, except two
that are faster: `TierD_Throughput` by 4.6%, and the 16-thread row of
`BM_LibSm64Scaling_SaveErase` by 19.7%. The regression and the count regression are one
row, the corner's Tier D row, run on the current build alone. The rows that matter, with
the share of CPU time outside the resource for Tier D:

| Row | Baseline | Reference (master) | Current | Gate |
|---|---|---|---|---|
| `BM_BitfsCorner_Addr` | 7.7 ns | 7.8 ns | 7.8 ns | ok |
| `BM_BitfsCorner_FrameAdvance` | 1.8 us | 1.8 us | 1.8 us | ok |
| `TierD_Deterministic` | 94.9 s, 20.8% | 97.3 s, 22.6% | 96.9 s, 22.4% | ok |
| `TierD_Throughput` | 71.1 s, 9.4% | 65.9 s, 9.5% | 62.9 s, 9.5% | ok |
| `TierD_DeterministicViewer` | 94.9 s, 21.0% | not run | 96.4 s, 21.7% | ok |
| `TierD_ThroughputViewer` | 69.5 s, 9.7% | not run | 64.7 s, 9.5% | ok |
| `TierD_DeterministicCorner` | 19.6 s, 69.9% | not run | 21.9 s, 73.9% | +11.7%, and 4.0 points over the baseline |

Master's build can run the corner row's config too, so the row was run by hand on the two
builds in turn, three times each, the way `perf.ps1` runs it (High performance plan, High
priority, pinned to `0x5555`):

| Build | Wall time | Outside the resource |
|---|---|---|
| master | 20.9, 19.7, 20.0 s | 72.8, 70.4, 70.6% |
| the change | 20.5, 19.6, 21.7 s | 71.3, 70.4, 72.9% |

All six runs had the counts of the baseline: 17,748,591 frame advances, 611 saves,
1,045,145 loads, 524,380 scripts, 111,860 blocks and 52 solutions. The two builds vary
as much as each other, and the suite's one run of the row is just above that range. So
the flag is the noise AGENTS.md warns of for this row (ROADMAP 4.49). The Tier D
workloads run the `tilt-target` stage, which has no C-up move: on them the change is the
one name more in the corner's list.

The ending itself was run on the committed config: three runs of each build in turn,
100,000 shots from the 40 hand-overs of a `dr-final` run of 2026-12-06, 16 threads
(ROADMAP 4.11):

| Build | Wall time | CPU time | Outside the resource | Frame advances | Saves | Loads | Blocks | Squish cancels |
|---|---|---|---|---|---|---|---|---|
| master | 110.3, 121.1, 127.1 s | 1,622, 1,799, 1,889 s | 61.6, 63.8, 65.6% | 167.1, 171.3, 170.1 M | 19.2, 18.9, 19.4 M | 29.1, 30.0, 29.0 M | 949,235, 1,005,073, 992,035 | 14,249, 17,898, 18,622 |
| the change | 99.0, 111.8, 100.4 s | 1,461, 1,648, 1,479 s | 56.3, 61.4, 56.5% | 167.8, 168.9, 167.0 M | 18.4, 18.5, 19.0 M | 27.0, 27.5, 26.9 M | 863,024, 959,830, 860,032 | 16,872, 18,495, 13,934 |

These runs are not deterministic, so their counts differ from run to run. None of the
change's counts is above the highest of master's. Each of the change's runs took 8 to 22%
less CPU time than the master run before it. Where that comes from was not measured. The
clang-cl suite was not run.

## 2026-12-09: every draw sets the plot's data limits to its arrows (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only, in `Arrows.draw` (`analysis/viewer_shared.py`).
The plot's data limits, the extent of its arrows, were set at a plot's first draw only. The
equal scale reads them to choose the axis it widens, so a later, larger result could have
its view narrowed and its arrows cut off (docs/viewers.md, "The scale of the plot"). Every
draw now sets them to its arrows.

That is one pass over the arrows' points at every draw: 1.45 ms for 200,000 arrows, the
plot's cap (best of 20, matplotlib 3.9.4). The viewer redraws every 5 s by default, and a
fit already makes the same pass. A plot's first draw, and every draw at a fixed view, is
what it was: the viewer's headless renders of a run's tab, at its fixed view and fitted to
its squish cancels, were byte for byte those of the code before. Tier D was not run: a
sweep was running on the machine, and the suite refuses to start next to a busy CPU.

## 2026-12-09: with no CSV open, the search is not asked to force a row into it (ROADMAP 4.37)

A fix behind an unchanged interface, in `ScattershotThread::AddCsvRow`. For every novel
block the export asked the search's script whether to force the block into the CSV
(`ForceAddToCsv`, run in an ad-hoc script), whether or not a CSV was open. With
`csvSamplePeriod` at 0 none was. A row the script forced then failed five times against
a file that was never opened, and printed nine lines (ROADMAP 4.37). The export now
returns at once when no CSV is open. With a CSV open it does the same work as before.

The same day the maintainer decided what each value of the period means: below 0 no CSV,
0 a CSV of the forced rows alone, and a period n every nth new block and the forced rows.
The framework's `CsvSamplePeriod` became a signed number, and the plain Tier D configs,
whose CSV was off at 0, have -1. Their stage, `tilt-target`, forces no row, so the current
build does the same work at -1 as it did at 0. The reference binaries of 2026-09-15 read
-1 as a period of about four billion: they open a CSV, write its labels and the first
block's row, and nothing more. The suite below was run before this, with the configs at
0, which then meant no CSV. With the configs at -1, the current build (MSVC) ran the two
deterministic workloads again, `tierd-deterministic.json` and
`tierd-deterministic-corner.json`, and both had the baseline's counts: 17,800,136 and
17,748,591 frame advances, 608 and 611 saves, 1,045,094 and 1,045,145 loads, and 524,380
scripts, 111,860 blocks and 52 solutions each. Neither opened a CSV.

What a run with the CSV off saves is the check: one ad-hoc script for each novel block,
which reads state and loads nothing, so no count changes. Empty, such a script takes
about 25 ns (`BM_Script_ExecuteAdhoc_Empty`). The ending's check reads a few of its
metrics, and with the CSV off its forced rows each printed nine lines under the print
lock. Even so, the ending of a sweep's run on 2026-12-09, made again with the period at
1000, kept the pace it had with the error lines: about 900 shots a second.

The suite on MSVC, every tier, the machine idle (`scripts\perf.ps1`, 2026-12-09). Every
exact count is the baseline's. The compare's line: 2 regressions over 10%, 3
improvements, 0 allocation regressions, 2 count regressions, 0 efficiency regressions,
0 viewer regressions. The two regressions are the rows flagged on unchanged code
(performance.md, "Running the suite"). The three improvements, about 15% on two of the
slot manager's `CreateAtCap` rows and on `BM_Resource_SaveLoadState`, run none of the
changed code. The two count regressions are the overhead gate of the two Tier D rows that run
on the current build alone. The rows that matter, wall time and the share of CPU time
outside the resource:

| Row | Baseline | Reference (2026-09-15) | Current | Gate |
|---|---|---|---|---|
| `TierD_Deterministic` | 94.9 s, 20.8% | 96.0 s, 23.0% | 95.1 s, 23.2% | ok |
| `TierD_Throughput` | 71.1 s, 9.4% | 59.2 s, 10.2% | 61.0 s, 9.9% | ok |
| `TierD_DeterministicViewer` | 94.9 s, 21.0% | not run | 96.1 s, 23.2% | overhead, +2.2 points |
| `TierD_ThroughputViewer` | 69.5 s, 9.7% | not run | 59.4 s, 9.8% | ok |
| `TierD_DeterministicCorner` | 19.6 s, 69.9% | not run | 20.3 s, 72.4% | overhead, +2.5 points |
| `BM_Framework_PyramidOscillation` | 2.87 s | 679.4 ms | 2.90 s | +326.6%, flagged on unchanged code |
| `BM_Scattershot_UpsertBlock_Redundant` | 31.9 ns | 27.3 ns | 31.0 ns | +13.5%, flagged on unchanged code |

Neither overhead flag comes from the change. On the viewer row the CSV is on, and there
the change does the same work as before. The plain deterministic row, the same workload
with the CSV off, measured 23.2%, and the reference 23.0%, in the same session. The corner
row has its CSV off and can run on no reference, since the reference binaries of
2026-09-15 cannot read its config. So master (`b7c2171`) was built in a scratch worktree
with the same flags (`/arch:AVX2`), and the row was run on the two builds in turn, four
times each, as `perf.ps1` runs it (High performance plan, High priority, pinned to
`0x5555`):

| Build | Wall time | Outside the resource |
|---|---|---|
| master | 19.6, 20.7, 19.4, 18.5 s | 70.4, 72.0, 70.2, 68.9% |
| the change | 18.6, 19.3, 22.4, 18.6 s | 69.3, 70.7, 75.5, 69.7% |

All eight runs had the counts of the baseline: 17,748,591 frame advances, 611 saves,
1,045,145 loads, 524,380 scripts, 111,860 blocks and 52 solutions. One build's runs
differ by more than the gate's 2 points, so a single run of this row can be flagged
with no change at all (performance.md, "Tier D"; ROADMAP 4.49). The clang-cl suite was
not run.

## 2026-12-08: an arrowhead is a third of its arrow (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only, through the code they share
(`analysis/viewer_shared.py`). A head is a third as long as its arrow on the screen, 6
points long at the most at every zoom, and 1 point times the zoom at the least. At the
arrow length 0 every head is 6 points long (docs/viewers.md, "The arrows"). For a few
hours before that, a head was 6 points long at the view the window sets, times the zoom,
and the maintainer found the heads much too big. The table has that form too.

The Agg render of 200,000 arrows like squish cancels, spread over 30 by 140 units, in a
figure of 1,060 by 600 pixels, square to their units, fitted to them and then zoomed about
the plot's middle. Each time is the median of seven renders. Three forms took turns in one
session (2026-12-09): heads 6 points long at every zoom, as they were at first; 6 points
times the zoom; and a third of the arrow. The scripts were exempt from Windows' power
throttling (performance.md, "Noise control").

| The zoom, at the arrow length 0.5 unless named | One colour, matplotlib 3.11.2 (the database viewer's): 6 points, times the zoom, a third | A colour each, matplotlib 3.9.4 (the viewer's): 6 points, times the zoom, a third |
|---|---|---|
| No zoom: the view the window sets | 782, 778, 740 ms | 585, 570, 549 ms |
| 4 times in | 656, 830, 650 ms | 492, 634, 503 ms |
| 50 times in | 413, 558, 422 ms | 251, 549, 260 ms |
| 4 times out | 651, 517, 518 ms | 396, 342, 356 ms |
| 50 times out | 685, 436, 444 ms | 388, 273, 283 ms |
| No zoom, the arrow length 0 | 315, 314, 314 ms | 286, 286, 282 ms |
| No zoom, the arrow length 1 | 918, 923, 890 ms | 656, 661, 648 ms |

Against heads 6 points long at every zoom, a head a third of its arrow makes the render
about 5% shorter at the view the window sets. Zoomed in it takes what it took, within 4%,
and zoomed out it is 9 to 35% shorter. Heads 6 points times the zoom took 0.14 to 0.3 s
longer zoomed in, and more than twice as long zoomed in 50 times on 3.9.4. Working out
each head's length takes about 3 ms more at every draw of 200,000 arrows than placing
heads of one size: 19 to 21 ms for both parts, which the times above include. Tier D was
not run: its viewer rows follow two runs headless at the view the window sets, where the
render is shorter than before.

## 2026-12-08: under Velocity, a Mario with no velocity points the way he faces (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only. Under Velocity a state with no velocity
takes its direction from his facing, in place of the 0 the game gives it, and is binned
by it (docs/viewers.md, "The arrows").

The viewer makes one more comparison for each row it reads. A whole read of a CSV of
400,000 rows (116 MB, the first rows of an ending run of the sweep of 2026-12-08), before
and after taking turns, five times each, median: under Facing 1.786 s before and 1.776 s
after, under Velocity 1.839 s and 1.809 s. So no change shows.

The database viewer's queries under Velocity take the direction from a `CASE` for every
row. A Run of 2 million made-up rows in DuckDB's memory, binned, before and after taking
turns, eleven times each: under Velocity a median of 0.164 s before and 0.188 s after,
under Facing, whose SQL is the same text as before, 0.161 s and 0.169 s. Over R2 a query
takes a second or more, and the store's 440,980 rows are about a fifth of those. Tier D was not
run: its viewer rows read CSVs, and the read did not change.

## 2026-12-08: the arrows end in a head in place of a dot (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only, through the code they share
(`analysis/viewer_shared.py`; docs/viewers.md is their spec). An arrow now ends in an
arrowhead whose tip is exactly on Mario's position, in place of the dot that was there.
The shafts and the heads are two matplotlib collections of one shape each. At every draw
each arrow's shape is turned and placed from the plot's scale (docs/viewers.md, "The
arrows"). In one colour the heads are filled as one shape.

The Agg render of 200,000 arrows like squish cancels, spread over 30 by 140 units, in a
figure of 1,060 by 600 pixels, square to their units and fitted to them. Each time is the
median of seven renders, the dots and the heads taking turns in one session:

| Arrow length | One colour, matplotlib 3.11.2 (the database viewer's): dots, heads | A colour each, matplotlib 3.9.4 (the viewer's): dots, heads |
|---|---|---|
| 0 | 45 ms, 314 ms | 289 ms, 279 ms |
| 0.5, the length at start | 615 ms, 792 ms | 622 ms, 548 ms |
| 1 | 709 ms, 901 ms | 703 ms, 635 ms |

So the database viewer's render takes 0.18 to 0.21 s longer at the lengths 0.5 and 1, in
each of the five views measured, and 0.27 s longer at 0. At the length at start that is
29%. matplotlib drew a dot once and copied that picture to every position, so the dots
cost next to nothing. The heads are each turned their own way. Filled one at a time they
took 0.5 s, and filled as one shape they take 0.3 s. The viewer's render is 3 to 12%
shorter. docs/viewers.md, "What a redraw costs", has the tables for the five views and
both versions.

A redraw with new arrows, or at a new length, first updates them (`Arrows.draw`). That
takes about 25 ms now on both versions, where it took 0.3 s on 3.11.2 and 0.35 to 0.4 s
on 3.9.4: each shaft was made as a path of its own. In the database viewer a Run or a
change of the length is about 0.1 s shorter than before. A zoom, a pan, a resize and a
change of Equal scale render the same arrows again with no update, and take the 0.2 s
more. The viewer updates the arrows at every redraw, so its redraw at the length at start
takes about 0.57 s where it took about 1 s. Tier D was not run. Its viewer rows gate the
viewer's cost, and the viewer's redraw is shorter in every case measured.

## 2026-12-08: a corner stage's replay check on the game plays the solutions as a tree (ROADMAP 4.23)

Not a framework change; the pipeline only (`ReplayProbe` and `VerifyOnGame` in
`Stages.cpp`, the replay line in `main.cpp`), nothing under `tasfw-core`,
`tasfw-scattershot` or `tasfw-resources`. The check played each solution from the start
frame, on the game and on a corner. It now plays the solutions' inputs as a tree: a frame
that several solutions play alike is played once, a save is made where they part, and
each child but the one most solutions take is played in a sandbox that comes back to
that save by a load (ROADMAP 4.23, "The check plays the solutions as a tree"). Two saves
that did nothing went with it: the bully pushes' replay (`ExportPushes`) and a test's
replay each made a save right after `LongLoad`, which ends with a save of its own.

Measured with a temporary test case that played both checks on the same squish cancels,
one after the other in one process, on one core, beside the official build's sweep on 16
threads. The squish cancels are every tenth (7,586) and every second (37,928) of the
75,855 that the ending of 2026-12-06 kept:

| What was measured | 7,586: old check | 7,586: the tree | 37,928: old check | 37,928: the tree |
|---|---|---|---|---|
| Frames played on the game | 2,624,074 | 53,338 | 13,105,778 | 160,952 |
| Saves, loads on the game | 1, 7,587 | 4,205, 7,585 | 1, 37,929 | 18,923, 37,927 |
| Time on the game | 46.99 s | 1.45 s | 253.50 s | 6.05 s |
| Frames played on the corner | 2,620,811 | 50,075 | 13,102,515 | 157,689 |
| Time on the corner | 6.36 s | 0.13 s | 36.57 s | 0.53 s |
| The whole check | 53.4 s | 1.60 s | 290.1 s | 6.56 s |
| Most saves held at once on the game | 1 | 27, 38 MB | 1 | 29, 41 MB |

The old check's whole time is its time on the game and on the corner together. The
tree's is `VerifyOnGame` as the build has it, timed on its own. No save was dropped for
the memory cap in any of the four.

Every reading of the tree was the old check's, on the game and on the corner, for every
squish cancel. A deterministic ending of 2,000 shots on four threads, from the
`dr-final` hand-overs of 2026-12-06, wrote the same solutions file with either build,
byte for byte. Its CSV differed in which blocks it sampled, as two runs of the old build
did between themselves.

Only one gated row plays the check: `TierD_DeterministicCorner`, whose stage is on the
corner. Its counts with each build, exact (the row's own config, run outside the suite):

| Build | Frame advances | Saves | Loads | Solutions |
|---|---|---|---|---|
| Before (the baseline's counts) | 17,748,596 | 609 | 1,045,147 | 52 |
| The tree | 17,748,591 | 611 | 1,045,145 | 52, the same file |

Its 52 solutions are short and share little, so the tree plays 5 fewer frames, and
makes 2 saves where the solutions part. The gate fails on a count that goes up, so this row fails on the
saves. The maintainer chose to re-baseline the row, and it was re-baselined the same
day, once the sweep had ended: `scripts\perf.ps1 -TierDOnly -SaveBaseline` on MSVC,
which saves the five Tier D rows of `perf/baselines/tyler-desktop/TierD.json` again. The
corner row now has the tree's counts and its time is 19.6 s, against 20.1 s before. The
other rows' counts did not change. That run's counts gate clean against the new file,
and against the old one only the corner row fails, on its saves. The two throughput rows
were saved at 71.1 s and 69.5 s, against 62.3 s and 63.5 s before: 16 threads on no
fixed cores, just after the sweep. While the reference binaries are there, no gate reads
those two times: the plain row's time is gated against the reference build in the same
session, and the viewer row's against the plain row. The clang-cl baseline has no corner
row. The rest of the suite was not run. No other row plays a corner stage's check.

The saves where the solutions part are the walk's own, not the framework's. With the
cost model on, as in normal use, the same walk with only the framework's saves took 35%
longer on the game for the 7,586 squish cancels and 19% longer for the 37,928. With the
cost model off, as in this row, it played the old check's frames again (ROADMAP 4.23,
"Why the walk saves by hand").

## 2026-12-08: both viewers set the length of their arrows, which end at Mario's position (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only, through the code they share
(`analysis/viewer_shared.py`; docs/viewers.md is their spec). An Arrow length box in each
window sets how far behind Mario's position an arrow begins, as a share of his speed: 0.5
at every start, where the arrows began before, 1 for his whole velocity, and 0 for the
dots alone. Every arrow now ends at his position, with its dot there. Until then it went
on one unit past it, so at every length each shaft is a unit shorter than before.

A redraw at 0.5, `master` and this one taking turns, one process each, three rounds. Each
time is the median of 20 after 3 to warm up: the update of the arrows that a redraw makes
(`Arrows.draw`) and the Agg render, timed apart. The arrows are 200,000 like squish
cancels, spread over 30 by 140 units, in a figure of 1,060 by 600 pixels, square to their
units:

| Setup | `master`: update, render | This one: update, render |
|---|---|---|
| A colour each, matplotlib 3.9.4 (the viewer's) | 371 to 375 ms, 652 to 757 ms | 372 to 377 ms, 643 to 708 ms |
| One colour, matplotlib 3.11.2 (the database viewer's) | 287 to 288 ms, 626 ms | 284 to 288 ms, 605 to 609 ms |

So a redraw at the length every window starts with takes as long as before, or a little
less. The render with one colour, which varies least between rounds, is 3% shorter,
since every shaft is a unit shorter. At the other lengths the render's time changes with
the shafts' length on screen: at 1 it is a tenth to a fifth longer than at 0.5, and at 0
no shaft is drawn (docs/viewers.md, "What a redraw costs"). Tier D was not run. Its
viewer rows draw at 0.5, where a redraw costs no more than before.

## 2026-12-07: the first oscillation draws the run up the axis and ends its way back on the planned crossing (ROADMAP 4.45)

Not a framework change: one search script changed (`tasfw-scripts`,
`Scattershot_BitfsDr`), nothing under `tasfw-core`, `tasfw-scattershot` or
`tasfw-resources`. No row of the perf suite plays that script: Tier C plays the frozen
script copies and Tier D a `tilt-target` stage. So the suite was not run for this change.
What is recorded here is the `dr` stage's own work on the committed config.

What changed. The first oscillation's pass found 0 to 10 crossings in its 20,000 shots from
the committed hand-over, and a pass that finds none stops the run. Two moves were added
for the first oscillation only. Its run out draws the run up the axis as often as the lead
run. And its way back ends on the planned crossing (`PlanCrossing`): the sticks of up to
four frames are tried in the game, nine a frame, and the first run of frames that ends on
a crossing the pass counts is kept. A call that finds none has played every stick that
passed the stage's rules, so the move costs frame advances where the one-frame moves cost
one.

**The first oscillation's pass**, its crossings in 20,000 shots, the corner at 16 threads,
each run stopped when the pass ended:

| Hand-over's tilt, `legExitSpeed` | Runs | Before | Now |
|---|---|---|---|
| 0.678, 22.5 (the committed config) | 57 before, 55 now | 0 to 10 | 21 to 66 |
| 0.678, 20 | 5 | 8 to 12 | 33 to 50 |
| 0.678, 17.5 | 5 | 16 to 22 | 35 to 64 |
| 0.658, 22.5 | 5 | 6 to 14 | 27 to 48 |

The same from the hand-overs of other floors of the fixer, at the config's `legExitSpeed`,
five runs each. The committed floor is 0.63.

| Fixer's floor | Hand-over's normal (x, z), its tilt | Before | Now |
|---|---|---|---|
| 0.59 | (-0.285, -0.333), 0.618 | 100 to 116 | 162 to 248 |
| 0.61 | (-0.285, -0.353), 0.638 | 44 to 72 | 132 to 187 |
| 0.65 | (-0.305, -0.373), 0.678 | none | 0 to 14 |
| 0.67 | (-0.315, -0.383), 0.698 | none | 1 to 4 |
| 0.69 | (-0.325, -0.393), 0.718 | none | none |

At the floor 0.65 one run of the five still found nothing. What is known about the
hand-overs above the committed one is in ROADMAP 4.47.

**The whole `dr` stage and `dr-final`**, the committed config from the fixer's hand-over,
CSV off, two seeds, each before and now in turn, with two test processes running beside
them:

| | Before | Now |
|---|---|---|
| Oscillation 1's crossings; time | 3, 5; 2 s | 61, 66; 6 to 7 s |
| Oscillation 2 | 180, 208; 11 s | 494, 553; 20 to 23 s |
| Oscillation 3 | 776, 824; 29 to 31 s | 749, 755; 29 to 32 s |
| Oscillation 4 | 731, 690; 32 s | 499, 467; 29 to 33 s |
| Oscillation 5 | 249, 236; 34 to 35 s | 177, 191; 30 to 34 s |
| The stage's time | 114.3 s, 114.7 s | 133.2 s, 118.8 s |
| Frame advances | 270.9M, 267.9M | 314.7M, 315.5M |
| Saves | 44.7M, 42.0M | 52.1M, 53.5M |
| Loads | 114.6M, 111.9M | 135.8M, 136.5M |
| `dr-final`'s hand-overs | 39, 37 | 32, 29 |
| Their fastest crossing | 35.05, 35.94 | 35.89, 35.98 |

In these two runs the stage plays about 17% more frames. That is the first two passes
doing a pass's work.
Before, the first oscillation's pass had next to nothing to search from after its
turnarounds, and the second started from 3 to 5 roots: it made 123,000 blocks where the
later passes make a million. Now the second pass starts from 61 to 66 roots and makes
720,000 to 740,000. The third to fifth passes take what they took.

**The `dr` stage alone on the machine**, the same config, three seeds, before and now in
turn. The first run before found nothing at its first oscillation and stopped, so its
seed was run three more times:

| | Before | Now |
|---|---|---|
| Oscillation 1's crossings | 0, 4, 3, and 3, 5, 3 on the first seed again | 21, 44, 55 |
| Oscillation 2 | 186, 150 | 495, 428, 541 |
| Oscillation 3 | 802, 778 | 701, 715, 705 |
| Oscillation 4 | 739, 733 | 518, 548, 534 |
| Oscillation 5 | 237, 257, 252, 245, 241 | 173, 186, 185 |
| The stage's time | 114.7, 114.9, 116.0, 117.6, 115.2 s | 127.3, 136.0, 135.6 s |
| Frame advances | 274.7M, 271.7M | 303.8M, 314.3M, 315.7M |
| Saves | 42.1M, 40.2M | 50.0M, 50.6M, 51.2M |
| Loads | 114.7M, 111.6M | 130.0M, 134.2M, 135.2M |

Alone, the stage takes 10% to 18% longer and plays 11% to 16% more frames. The third
to fifth oscillations find fewer crossings than before, about a quarter fewer at the
fifth, from roots that are faster (ROADMAP 4.46).

**The ending** from `dr-final`'s hand-overs of one stage run before and one now, 100,000
shots, two seeds: 24,355 and 19,985 squish cancels before, 21,227 and 19,979 now, in 356.7
and 377.3 s before and 297.6 and 288.9 s now, with other runs beside them. Their cells of
the coverage (`scripts/ending_coverage.py`): 1,538 and 1,322 before, 1,468 and 1,557 now.
No difference beyond what two runs of one build differ by.

**`bitfs-turn --test`** without the every-corner case: 35 of 35 pass, in 32.5 minutes
beside other runs, where they took 19.5. The five hand-overs case takes most of the
difference: its first oscillations find 603, 672, 548, 228 and 308 crossings where they
found 175, 151, 139, 166 and 88. The 35 cases make 289,662 assertions where they made
100,973.

## 2026-12-07: the ARE fixer's landing search asks for the nearest landing on the x curve and places the rest for the turn (ROADMAP 4.43)

Not a framework change, and not a search's hot path: the fixer is one script
(`tasfw-scripts`, `BitFsAreFixer`), and the pipeline runs it once, before its searches. No
row of the perf suite plays it: Tier C plays the frozen script copies and Tier D a
`tilt-target` stage. So the suite was not run for this change. What is recorded here is
the fixer's own work, in frame advances, on fixed cases.

What changed. The fixer sets the normal's x by where Mario rests, and any rest on a
certain line sets it (the x curve). The old search asked for one point of that line, the
one straight along z from the aimed rest. That point was up to 30 units away, further
than the last air frames' sticks move a landing, so each try hit or missed by chance. The
search now asks for the landing on the line nearest the one it has. Before that it moves
the rest along the line to a place from which the turn can set z (`AimForTurn`): the turn
reaches only the band of z nearest the one the plain turn leaves, and that band has to
have a step count of x's parity.

**The grid.** Every corner, the tilt floors 0.4, 0.5 and 0.6, exact and within 100 ULPs,
from seven start frames (three before the stage's to three after): 168 runs of the fixer
on each movie, on the game, three fine frames. A run that is not solved plays its whole
budget, so the old fixer's frame advances are mostly its failures.

| Movie | Fixer | Solved of 168 | Frame advances |
|---|---|---|---|
| track | committed (`533d08c`) | 116 | 39.9M |
| track | this change | 156 | 18.5M |
| pyramid | committed | 128 | 39.9M |
| pyramid | this change | 156 | 20.2M |

No case the committed fixer solves is lost on either movie. The 12 left on each movie are
the start three frames before the stage's, in corners 1 and 4: from that frame no way
rests within 300 units of those asks, with either fixer.

Mean frame advances of a run, on the track movie, by corner (all three floors, seven
starts each; solved of 21 in brackets):

| Corner | Exact, committed | Exact, this change | Within 100, committed | Within 100, this change |
|---|---|---|---|---|
| 1 | 281k (8) | 213k (18) | 157k (13) | 63k (18) |
| 2 | 348k (6) | 197k (21) | 239k (15) | 57k (21) |
| 3 | 396k (21) | 85k (21) | 74k (21) | 61k (21) |
| 4 | 298k (14) | 135k (18) | 107k (18) | 72k (18) |

**The regime case of `bitfs-turn --test`**, its 26 sub-cases of that day, seven test
processes running at once:

| Movie | Fixer | Not solved | Frame advances | Time |
|---|---|---|---|---|
| track | committed | 4 | 78.9M | 1,543 s |
| track | this change | 0 | 21.0M | 400 s |
| pyramid | committed | 0 | 69.9M | 1,312 s |
| pyramid | this change | 0 | 30.4M | 570 s |

The case has 29 sub-cases since this change: every corner at every floor, exact and
within 100.

**The committed config's fixer stage**, one run each (`bitfs-turn --stage are-fix`, the
corner resource, replayed on the game; the frame advances are the fixer's own count):

| Movie | Fixer | Frame advances | Hand-over frame | Normal at the hand-over (x, z) |
|---|---|---|---|---|
| track | committed | 79,264 | 3368 | (-0.305, -0.353) |
| track | this change | 71,211 | 3370 | (-0.285, -0.393) |
| pyramid | committed | 423,694 | 3338 | (-0.295, -0.343) |
| pyramid | this change | 66,847 | 3339 | (-0.295, -0.363) |

The hand-over is another one, since the rest is placed for the turn: on the track movie
two frames later and a step of tilt higher (0.678 against 0.658). The `dr` stage of the
committed config was run once from each (20,000 shots a pass): from the new hand-over it
handed on 263 crossings in 101.6 s and 273.3M frame advances, from the committed fixer's
148 in 106.4 s and 286.5M. One run each says only that the stage runs from the new
hand-over; a stage's counts differ two- to threefold between runs.

The higher tilt has a price in that stage's first oscillation, which finds few crossings
on the committed config with either hand-over: 2 to 4 in its 20,000 shots from the new
one, 1 to 7 from the committed fixer's (four runs each; ROADMAP 4.45).

**The whole of `bitfs-turn --test`** on the committed config, the every-corner case left
out, MSVC: 35 of 35 cases pass in 19.5 minutes. The committed code failed three of them
and took 34 minutes. The regime case's 29 sub-cases took 27.6M frame advances and 557 s
of that, with two other test processes running. The every-corner case, run beside it,
took 45 minutes and fails as before, on its counts (ROADMAP 4.20).

**One setting, measured.** `NearLanding` (0.005 units) is how near a played landing a
candidate has to be to be tried first. The prediction of a candidate's rest is good to
about 50 ULPs within 0.005 units of a landing already played, and to about 300 at 0.05.
Much nearer, every candidate ends on the same few rests. On the track grid's 84 exact
runs: 78 solved at 0.005, 76 at 0.05 in twice the frame advances, 72 at 0.001.

## 2026-12-07: four more values in the stages' CSV rows and the ending's solutions, the viewer's ranges over the whole filter, no movie export (ROADMAP 4.4, 4.7)

Not a framework change. The BitFS scripts and stages (`tasfw-scripts`,
`tasfw-bruteforcers`), the two viewers and `scripts/sc_db.py` changed; nothing under
`tasfw-core`, `tasfw-scattershot` or `tasfw-resources`. What a run does differently:

- Every CSV row of the three searches has four more values, Mario's velocity over the
  ground: its x and z parts, its size and its direction. A row costs one square root, one
  `atan2s` (a table lookup) and four more formatted numbers.
- An ending's solution has the same four values, read once a squish cancel.
- No stage writes movies. A stage with `"export": true` replayed each of its solutions
  once more and wrote a file for it.

**The search.** Tier D (`scripts\perf.ps1 -TierDOnly`), the reference binaries run in the
same session:

| Row | Reference | Current | Change |
|---|---|---|---|
| `TierD_Deterministic` | 94.90 s | 94.90 s | +0.0% |
| `TierD_Throughput` | 60.00 s | 59.40 s | -1.0% |
| `TierD_DeterministicViewer` | - | 95.30 s | +0.4% over the plain row of the same session (gate 10%) |
| `TierD_ThroughputViewer` | - | 59.70 s | +0.5% over the plain row of the same session (gate 10%) |
| `TierD_DeterministicCorner` | 20.10 s (the baseline) | 19.60 s | -2.5% |

No gate tripped, and no count went up. The plain rows write no CSV, so they show only
that nothing else changed. The two viewer rows write a CSV row every tenth novel block,
16,596 and 25,937 rows, each four values longer.

An ending run of 100,000 shots on the committed config, with its CSV and without the
viewer, found 13,306 squish cancels in 193.3 s, 1,581 s of CPU time over 16 threads. There
is no run of the build before from the same hand-overs to compare it with. A run of
100,000 shots counted on 2026-12-06 took 1,665 s of CPU time (ROADMAP 4.27).

**The CSV** is 15% larger: 279.5 bytes a row where it was 243.2, measured on an ending's
CSV of 175,744 rows, 49.1 MB with the four columns and 42.7 MB without.

**The viewer.** While it followed the two Tier D runs it used 1.87% and 5.29% of one core
(gate 10%), and its longest redraw took 125 and 257 ms (gate 1,000). The saved baseline
has 1.78% and 4.45%, and 122 and 230 ms. Those are another day's runs, and the throughput
run is not deterministic, so the difference is not all the four columns'.

The headless render (`--once`) of that ending CSV of 175,744 rows, wall seconds, three
rounds with the cases interleaved. The old viewer is the committed one (`a73e1ad`).
"Without" is the same file with the four columns taken out, 28 columns against 32:

| Filter | Old viewer, without | New viewer, without | Old viewer, with | New viewer, with |
|---|---|---|---|---|
| None | 2.77, 2.84, 2.71 | 2.83, 2.83, 2.79 | 2.96, 2.95, 2.86 | 2.95, 2.94, 2.85 |
| `MarioFSpd >= 10` | 2.61, 2.60, 2.66 | 2.66, 2.63, 2.71 | 2.74, 2.77, 2.82 | 2.76, 2.84, 2.83 |
| `MarioFSpd >= 10, -2100 <= MarioX <= -1900` | 1.57, 1.56, 1.55 | 1.56, 1.58, 1.58 | 1.67, 1.69, 1.68 | 1.67, 1.69, 1.68 |

- The range rule costs nothing that these times show. A range column's "seen" is now over
  the rows the whole filter passes. The parse loop lost a branch: the one that updated a
  column's range from a row that failed that column's filter alone.
- Four more columns cost the viewer 4 to 7%. It parses every cell of a row and keeps
  every column's range.
- A redraw with Autoscale unticked does less than before: it leaves the view alone.

**The solutions database.** The four columns add 11.8 bytes to a row: 89.7 bytes a row
against 77.9, in a file of 13,302 squish cancels with their inputs and their pushes. That
is the run of 100,000 shots above, a local build's, published into a scratch folder with
and without the four values. `xSpeed` takes 3.33 bytes a row, `zSpeed` 3.37, `xzSpeed`
3.15 and `xzYaw` 1.98. For comparison, `fSpd` takes 3.09 and `faceYaw` 0.64. The size and
the direction follow from the two parts and are 5.1 of the 11.8 bytes. They are stored
all the same, as the maintainer asked, so that a filter and the arrows need no
arithmetic. Not measured: a full run's file in the store's merged order, where a row
without pushes took 38.7 bytes.

**Not run:** Tiers A to C, which measure nothing this change touches, and the suite on
clang.

## 2026-12-07: the corner moves the track platform and records Mario's contacts with it (ROADMAP 4.28)

A change in `tasfw-resources` (the corner) and in the BitFS scripts; nothing under
`tasfw-core` or `tasfw-scattershot`. What the corner's frame gained:

- The track platform's script is run as the game runs it. Its update ran twice a frame
  and now runs once, and its collision model was never loaded and now is, so its ten
  triangles are in the corner's surface lists while Mario is within 1,000 units.
- The platform moves along its track, the decomp's own movement.
- The three searches of the surface lists note a contact where one of Mario's checks
  accepts a triangle of the platform (`NoteContact`), and a frame with a contact writes the
  platform's index into the state (`trackPlatformContactIndex`).
- Three `VERSION_JP` branches ask at run time which game the level was read from.

The stages lost the rule that kept Mario away from the platform, and an ending's solutions
carry two more values, read once a squish cancel.

**The state is no larger.** The record first went at the end of the state, which made it
41,912 bytes, and the suite's count gate flagged it. It is now in six bytes that were
padding, and the state is 41,904 bytes on both compilers, as it was. The committed
baseline still said 41,896: the pause's fields made it 41,904 on 2026-10-12, and the
family's baseline was never saved again for that. The corner's long runs against the game
were made again after the move, a million frames a case, with the same counts as before
it (ROADMAP 4.28).

**The corner's rows against a build of the commit before** (`a73e1ad`, built in a scratch
worktree and passed as `-Reference`, so the two binaries ran in turn; MSVC, pinned, three
processes each, the fastest repetition). The first run was made before the new benchmark
rows were added to the binary, the second after.

| Row | Before | After, first run | | Before | After, second run | |
|---|---|---|---|---|---|---|
| `BitfsCorner_FrameAdvance` | 1.726 us | 1.775 us | +2.8% | 1.801 us | 1.819 us | +1.0% |
| `BitfsCorner_SaveErase` | 0.660 us | 0.675 us | +2.3% | 0.682 us | 0.875 us | +28.3% (the heap's other state, below) |
| `BitfsCorner_SaveFresh` | 10.03 us | 9.87 us | -1.6% | 9.64 us | 9.86 us | +2.2% |
| `BitfsCorner_Load` | 0.666 us | 0.686 us | +3.0% | 0.665 us | 0.672 us | +1.1% |
| `BitfsCorner_ResidentPerSlot/1000` | 10.53 ms | 10.99 ms | +4.4% | 10.92 ms | 10.94 ms | +0.1% |
| `BitfsCorner_Addr` | 7.1 ns | 7.6 ns | below 1 ns | 7.5 ns | 7.7 ns | below 1 ns |

The frame's mean over the nine repetitions of the first run was 1.80 us on both binaries
(5,337 against 5,356 cycles). On the pyramid movie the platform waits 3,800 units from
Mario, so these rows never load its triangles: they show that a frame without the platform
near costs what it did.

**What the platform costs a frame**: two new rows, `BM_BitfsCorner_TrackFrameAdvance/0`
and `/1` (performance.md, Tier B). Two corners are imported at frame 3420 of the track
movie, as the platform is about to pass the pyramid Mario is on, one without the platform
among its objects and one with it. Both play the same 3,000 neutral frames. The triangles
are loaded on 1,070 of them.

| | Without the platform | With it | |
|---|---|---|---|
| MSVC, frame 3420 | 1.34 us (4,003 cycles) | 1.50 us (4,477 cycles) | +11% |
| clang-cl, frame 3420 | 1.30 us | 1.44 us | +11% |
| MSVC, frame 3300 (in range on 670 frames) | 1.31 us | 1.46 us | +11% |
| MSVC, frame 3360 (1,077) | 1.37 us | 1.49 us | +9% |
| MSVC, frame 3480 (1,010) | 1.40 us | 1.52 us | +9% |

So a corner with the platform among its objects pays about a tenth more for a frame on
the track movie. That is the price of the committed config since this change, which has
the platform among its objects so that a contact can be recorded at all.

**The same in a stage.** The committed `dr` stage in the deterministic mode: 20,000 shots
a pass, seed 6, 16 threads, the corner, from the fixer's solutions of 2026-12-06, the cost
model on. One run with the platform among the corner's objects and one without, the same
binary.

| | Stage time | Solutions | CPU time | Frame advances | A frame | Saves | Loads | Share of CPU time: advance / save / load |
|---|---|---|---|---|---|---|---|---|
| Without the platform | 1,150.4 s | 204 | 10,215 s | 288,912,593 | 2.8 us | 44,128,144 | 120,698,027 | 7.8% / 1.2% / 1.8% |
| With it | 1,163.4 s | 204 | 10,283 s | 280,910,807 | 3.0 us | 48,285,330 | 120,698,027 | 8.2% / 1.3% / 1.8% |

The stage takes 1.1% longer with the platform. The two runs made the same search, pass by
pass: the leg 1,000 solutions in 114 shots, 7,118 blocks and 37,635 scripts, then 8, 307,
754, 591 and 204 solutions from 12,282, 239,240, 1,095,182, 1,105,166 and 1,015,058
blocks, and the same script counts. The frame advances and the saves differ because the
cost model decides its saves from the costs it measures. The binary of the commit before,
without the platform, was run through the third oscillation: the same solutions, blocks
and scripts on every pass. So taking the rule out of the stage changed nothing there. In
that stage most of the CPU time is outside the resource (89%). In an ending the frame's
share is larger: 31.9% of the CPU time of a run of 100,000 shots with the platform among
the objects, at 2.8 us a frame, with saves at 6.4% and loads at 2.2%.

The corner's Tier D workload (`perf\tierd-deterministic-corner.json`, on the pyramid
movie), by hand at the runner's priority and affinity, three runs of each binary in turn:
52 solutions in 600 shots, 111,860 blocks, 524,380 scripts, 17,748,596 frame advances, 609
saves and 1,045,147 loads on all six runs; 18.2, 18.5 and 18.4 s before, 18.1, 18.2 and
18.2 s after. The determinism check's run has the same counts with the platform among its
objects as without it (ROADMAP 4.28).

**The suite**, MSVC, the whole run against the 2026-09-15 reference binaries
(2026-12-07, machine factor 1.03): 0 count, allocation, efficiency and viewer
regressions. Tier D: deterministic 95.1 s against the reference's 94.9, throughput 64.8 s
against 65.5, the viewer rows 96.3 and 63.8 s, the corner's row 18.3 s against its
baseline of 20.1. The game's gated rows within 5% of the reference (`Fixed_FrameAdvance`
15.0 us against 14.9). Of the corner's rows, the frame, the load and the fresh save are
within 3% of the baseline saved minutes before, and the two `ResidentPerSlot` rows, of one
iteration each, were at +9.0% and +5.4%. Three rows are over the time gate, and none is
slower code:

| Row | Baseline | Reference | Current | | Cause |
|---|---|---|---|---|---|
| `BM_Framework_PyramidOscillation` | 2.87 s | 702.9 ms | 2.97 s | +322% | The stand-in's removal of 2026-10-12, on record: the reference predates it. +3.6% against the baseline, counts equal. |
| `BM_Scattershot_UpsertBlock_Redundant` | 27.3 ns | 28.5 ns | 32.4 ns | +13.7% | The perf binary's own layout, since the new rows were added. |
| `BM_BitfsCorner_SaveErase` | 0.68 us | none | 0.89 us | +30.5% | The heap's other state for the two nodes a save allocates. |

`UpsertBlock_Redundant` allocates nothing and runs none of the changed code. Its cause
was found by the procedure in performance.md. Built without the new benchmark rows, the
same sources take 28.5 ns on the row; with them, 32.4 to 32.6 ns, in every process (85
against 97 cycles). A build of the commit before takes 28.5 ns. The time does not depend
on the launch: at sixteen sizes of a padding environment variable the binary with the
rows took 32.2 to 32.4 ns every time. In the suite's run before the rows were added, with
the rest of the change in, the row took 27.9 ns against the reference's 28.1. On clang-cl
the row did not change (23.7 ns against the reference's 23.5). The family's MSVC baseline
was saved again. The row stays flagged against the reference binaries until a whole save
(performance.md, "Running the suite"; ROADMAP 4.42).

`BitfsCorner_SaveErase` took 0.68 us when its baseline was saved and 0.89 us in the whole
run minutes later, on the same binary. It is not the corner. A save allocates two small
nodes, one in each of the slot manager's two index maps, and the erase frees them. A
scratch build timed the pieces after the row, in the same process:

| | The row | The state's copy alone | The two nodes, allocated and freed |
|---|---|---|---|
| The fast state | 2,020 to 2,109 cycles | 1,739 to 1,810 | 116 to 130 |
| The slow state | 2,574 to 2,708 cycles | 1,749 to 1,802 | 578 to 716 |

The copy is the same, and the save's two buffers were at the same addresses in a fast and
in a slow launch. The nodes differ. Holding 64 more blocks of their size turned the fast
state slow (2,610 to 2,678 cycles) and the slow state fast (1,976 to 2,088), and freeing
them turned each back. Which state a launch gets followed the size of its environment:
with a padding variable of 16, 32 or 40 characters the binary was in the slow state, with
none or with 8, 24 or 48 to 1,272 in the fast one (160 sizes). The build of the commit
before was in the fast state at all 160. Under the runner's own launch later that night it
was in the fast state and the new binary in the slow one. The new binary registers two
more benchmarks, which is enough to change the count of live blocks. Which difference
between the runner's two launches of the new binary put the first in the fast state and
the second in the slow one was not found. The baseline is left at the fast state, 0.68 us. performance.md's noise
control has the row's two states and how to check a flag on it; ROADMAP 4.41 has the fix.

clang-cl, Tiers A to C against its own reference binaries (2026-12-07): one row over the
gate, `PyramidOscillation` as above (+330%), and no count, allocation or efficiency
regression. The corner's rows are within 6% of the baseline saved that day (frame 1.61 us,
save 0.69, load 0.62), the scattershot rows within 2% of the reference but for
`UpsertBlock_Novel/50000` at +6.4%.

Baselines saved again, by family, the reference binaries left as they were:
`BitfsCorner.json` on both compilers (`stateBytes` 41,904, the two new rows);
`BitfsCornerScaling.json` on both, which was still that of 2026-10-11, before the slot
manager stopped copying states, so every run since showed its save rows 64 to 96% faster
than the baseline (now 0.67 to 0.76 us at 1 to 16 threads, the frame 1.78 us and 2.21 at
16; clang-cl 1.61 and 2.04); and `Scattershot.json` on MSVC.

Not run: Tier D on clang-cl; GCC and Linux; the every-corner case of `bitfs-turn --test`
(ROADMAP 4.28 has the run of its other 34 cases).

## 2026-12-06: the ending's fall searches the dive in the air, and the metric script holds a departure's falls (ROADMAP 4.27)

Not a framework change; the ending's scripts. The fall's search (`FallSearch`, behind the
`FALL_TO_CATCH` move) now plays every stick with B as well, the dive in the air, on every
frame of a fall. A leave that faces along the squish edge has the fall as its next move,
and `LEAVE_ALONG` is a slow leave drawn either way along the edge. Those are new work.
Two changes pay for part of it. The sticks' turn is taken from Mario's place, where it was
drawn for each fall, so every search of one departure's fall is the same search. And the
ending's metric script searches a departure's falls once, on the departure's frame, so the
pellets that begin there read one search (`fallNext`, `fall`). The stage's script keeps
nothing from one pellet to the next (hard rule 3; the maintainer, 2026-12-06).

The ending alone, 100,000 shots, 16 threads, the corner resource, the maintainer's 35
hand-overs of 2026-12-05 and that day's config, no replay on the game. Three clang-cl
builds taken in turn, each run alone with nothing else at work on the machine. Before is
the build of the commit before the change. The first form is the same change with the
search's last result kept in the stage's script. Hard rule 3 forbids that, and it is not
what is built; it is here to show what the built form costs beside it.

| | search | CPU time | frame advances | saves | loads | squish cancels | lineages | cells of the coverage |
|---|---|---|---|---|---|---|---|---|
| before | 83 s | 1,246 s | 178,203,351 | 15,995,044 | 35,087,607 | 24,639 | 1,296 | 1,059 |
| before | 77 s | 1,215 s | 169,802,095 | 17,086,471 | 33,342,202 | 19,041 | 1,472 | 1,117 |
| before | 83 s | 1,253 s | 175,524,507 | 16,968,111 | 34,345,211 | 22,050 | 1,397 | 1,219 |
| the first form | 82 s | 1,290 s | 168,723,602 | 17,068,701 | 29,673,680 | 20,465 | 1,754 | 1,351 |
| the first form | 74 s | 1,183 s | 166,601,067 | 17,368,402 | 27,990,047 | 18,122 | 1,908 | 1,325 |
| the first form | 76 s | 1,195 s | 166,751,372 | 18,042,457 | 28,910,744 | 18,716 | 1,571 | 1,188 |
| built | 118 s | 1,492 s | 171,385,827 | 15,452,211 | 32,146,728 | 17,708 | 1,895 | 1,351 |
| built | 97 s | 1,539 s | 172,526,831 | 14,901,724 | 31,174,509 | 25,968 | 1,750 | 1,181 |
| built | 97 s | 1,525 s | 173,708,619 | 15,472,448 | 31,204,013 | 26,436 | 1,785 | 1,335 |

On average the built code takes 23% more CPU time and 28% more search time than before for
the same shots. Frame advances are 1% fewer, saves 8% fewer and loads 8% fewer. What the
time buys: 30% more lineages, 14% more cells, and 47 to 101 lineages a run whose squish
cancel ends in a dive, where the old build has none. The first form took 1% less CPU time
than before. The built code takes 24% more than the first form, and finds the same squish
cancels shot for shot. On MSVC, the official build's compiler, two runs of each: before
1,208 and 1,265 s, built 1,522 and 1,387 s, 18% more.

At full size the cost is higher. 500,000 shots with the replay on the game and the pushes,
the same hand-overs and config, `maxSolutions` raised to 1,000,000 so that no run stops at
the committed cap of 100,000. One run of each build, by clang-cl, each alone.

| | search | the stage | CPU time | frame advances | saves | loads | squish cancels | lineages | cells of the coverage |
|---|---|---|---|---|---|---|---|---|---|
| before | 330 s | 690 s | 5,115 s | 819,418,057 | 55,112,016 | 157,943,047 | 52,320 | 3,490 | 1,946 |
| built | 454 s | 1,018 s | 6,980 s | 810,725,859 | 47,021,694 | 140,848,126 | 82,053 | 4,729 | 2,724 |

The built code's search takes 38% longer for the same shots, against 28% at 100,000 shots,
so its later shots cost more than its first. Where that time goes has not been measured
(ROADMAP 4.27, "Still open"). The game's work is no more: frame advances are 1% fewer,
saves 15% fewer and loads 11% fewer. The stage's time and its CPU time also rise with the
squish cancels: the replay on the game plays each one on one thread, 6.6 ms each, 543 s
against 346 s. Every squish cancel of the two runs reached the same state in the game. What
the time buys: 36% more lineages, 57% more squish cancels, 40% more cells, and 2,285 squish
cancels that end in a dive. A lineage takes 96 ms of search, against 95.

The first form at full size, two runs of each build, measured before these: its search took
397 and 373 s against the old build's 312 and 335 s, 19% longer (ROADMAP 4.27 has the
table).

How the cost came to that. With the dive in the search and the fall next after a leave
along the edge, and the turn still drawn for each fall, a run took 1,799 s of CPU time
against the old build's 1,264 s that day. Counted in a scratch build, 624 s of the search's
1,149 s went to 67,954 searches from the very state of the call before: a shot fires its
pellets from one block, so the fall of one departure is asked for by pellet after pellet.
Three runs with the turn drawn for each fall, which shares nothing, took 2,153, 2,716 and
2,628 s for the same 100,000 shots. The first form answered a repeated search from the
result it kept, and cost about what the old build costs.

With the result in the metric script, the framework's table shares a departure's search
among the pellets that begin on that departure. It shares nothing else: a departure that a
pellet makes itself is searched in that pellet. The framework also runs the metric script
on the frames of a move's trials. With the search made on every departure that the fall is
the next move from, three runs took 2,211, 2,320 and 2,376 s. Three changes brought that
down to the table's numbers, and none changes a result. The search is made only on a leave
the stage's validation keeps. The metric script tries the slow leave's 35 walks itself and
hands the move one stick. And a search asks for its memory only after its first bounds have
let the state through. What is left over the first form is mostly the search a thread made
on its call before. A scratch build counted that over one run: 248 s of the run's 1,665 s
(ROADMAP 4.27, "Where the rest goes").
An earlier `LEAVE_ALONG`, a search of ten leaves played in the game, took 81% more CPU
time on top and was taken out.

In the deterministic mode with the cost model off, the built code and the first form write
the same solutions file, byte for byte: on the official determinism check's run, and on
10,000 shots from the 35 hand-overs. There the built code advances 1.6% and 2.4% more frames
(9,483,764 against 9,338,164, and 56,693,887 against 55,343,342) and loads 0.9% and 1.7%
more often, with the same saves. Those are the slow leave's trial walks, which the metric
script plays on every idle frame at the edge that a script visits. In the runs of the first
table, with the cost model on, the built code's frame advances are 3% over the first form's
and 1% under the old build's.

The search with the dive plays more states than the search without it from the same
departure: 47,473 against 29,405 from the tests' slow leave down the edge.

The perf suite was not run: none of its tiers runs the ending.

## 2026-12-05: publish leaves out duplicates (ROADMAP 4.7)

Not a framework change; `scripts/sc_db.py` (`duplicates`, `publish`, the views and
`merge`). Before it adds a run, `publish` now looks for each of the run's squish cancels in
the store and in the run itself (docs/solutions-database.md, "Duplicates"). To do that it
opens the store's views, which a publish did not do before. It reads the setup's ten state
columns, about 10 bytes a row in the store's files, and the other columns only for the
states the run shares with the store. All of this is new work for a publish, so the
check's own time is what a publish gains. A store with no replaced rows gets the same view
statements as before, byte for byte.

| The check of a run against the store on R2 (two runs, 168,226 rows), three tries each | Time |
|---|---|
| A run of 6,602 squish cancels, none of them in the store | 1.50, 1.32 and 1.27 s |
| A run of 81,907 squish cancels, all in the store (the store's own first run, checked as if published again) | 3.09, 2.76 and 2.70 s |

About 1 s of each is opening the store, as in the entry below (0.95 and 1.01 s). The
second run takes longer because every column of the 81,907 matched rows is read, to see
which copy has values in more columns. At the planning size, 625 million rows for a setup, the ten
columns are about 6 GB: about 3 minutes from R2 at the 37 MB/s measured for the design,
seconds from a mirror on an SSD. Reading the check from a mirror is not built (ROADMAP
4.7).

Not measured: a query on a store with many replaced rows, whose numbers the view
`squish_cancels` lists in its filter until the next merge; and `merge` at scale. It now
groups the rows of the files it merges together by their ten state values to drop repeats, and rewrites every file
that holds a replaced row, whatever its size. Both are open in ROADMAP 4.7.

## 2026-12-05: a store's views get the columns that none of its files has (ROADMAP 4.7)

Not a framework change; `scripts/sc_db.py` (`Store.connect`) and the database viewer's
list of categorical columns. A query that named a column none of the store's files has
failed, as one naming `checkedOnGame` did on the store on R2 after the fifth pull request.
Opening a store now makes the views, asks DuckDB for their columns, and makes them again
with each missing column added, NULL in every row. For a store whose files have every
column the statements are the same as before, byte for byte, so only a store with a
column missing costs more to open.

| What was measured | Before | After |
|---|---|---|
| Opening the store on R2 (two runs, one column missing), all of `connect`, two tries each | 0.87 and 0.90 s | 0.95 and 1.01 s |
| Asking DuckDB for the views' columns, in that | - | 0.01 s, no request |
| Making the views again with the missing column, in that | - | 0.09 s, no request |
| Nine queries on a mirror of that store (168,226 rows), best of five each | 1 to 8 ms | 1 to 9 ms, the same answers |

The nine queries were a plain count, a narrow and a wide filter, two filters on the
setup's folders, one run's rows, a count by approach, a join on the table of pushes, and a
filter on the runs. In each, DuckDB's plan (`EXPLAIN`) read the same columns of the files,
with the same filters, as before the change, and the plain count is still answered from
the files' footers. The form first tried combined each view's files with an empty table
that has every column. It lost that: its plain count read the `run` column of every row
group.

## 2026-12-04: an ending stage works out its bully pushes on its own resources, and a corner stage's replay check on the game can be turned off (ROADMAP 4.31, 4.7, 4.23)

Not a framework change; the pipeline (`WorkOutPushes` in `Stages.cpp`, `main.cpp`,
`PipelineConfig`) and the ending's scripts. After an ending's search, and after a corner
stage's replay check on the game, a new step replays every squish cancel on the stage's
own resources, a thread for each. On the frame before its squish it plays every placement
of the bully, to list the pushes that cancel it. On a corner stage the resources are the
corners the search ran on, so an all-corner run still loads one copy of the game. The step
was first built on a copy of the game for each thread. The maintainer had it moved to the
stage's own resources, and made the replay check optional, `"replayOnGame": false`
(2026-12-04). The search does no more work, and no gated workload changes: Tier D runs no
ending. On a corner stage the frame advances, saves and loads the stage prints now count
the pushes, as they count the replay check's run on a corner.

| What was measured | Time |
|---|---|
| The pushes of a deterministic ending's 920 squish cancels (111,114 placements), on one copy of the game | 7.3 s |
| The same pushes on one corner; the solutions file the same, byte for byte | 0.4 s |
| The pushes of an ending that kept 100,000 squish cancels (5.54 million placements), on 16 copies of the game | 101.5 s, where the search took 377 s |
| The pushes of the same ending made again (5.84 million placements), on 16 corners | 11.3 s, where the search took 352 s |
| That run's replay check on the game, on one copy and one corner, which `"replayOnGame": false` skips | 668.4 s |

The deterministic ending is the determinism check's (`determinism-check.json`) on one
thread with 25,000 shots. With the pushes on the corner the frame advances the stage
printed rose by 137,810: the pushes' own frames, which the copies of the game had not
counted. With the replay check off they fell by 26,696 from there: the check's run on a
corner. The copies of the game the first version loaded took about 7 MB of memory each,
106 MB for 15, and no start-up time that showed (ROADMAP 4.23).

## 2026-12-04: both viewers redraw once a resize has ended, and draw square to their units (ROADMAP 4.4, 4.7)

Not a framework change; the two viewers only, through the code they share
(`analysis/viewer_shared.py`; docs/viewers.md is their spec). Three changes:

- A resize of a window or of a pane redraws a plot once, when its size has not changed
  for 200 ms. matplotlib redrew it at every step of the drag.
- A plot without a fixed view is square to its units: a unit is as long across it as up
  it, unless the Equal scale box is unticked. Its arrows are then shorter on screen, which
  makes a redraw cheaper (docs/viewers.md, "What a redraw costs").
- The database viewer counts its base query's rows, those that lack a plotted column
  included, in the pass that estimates its bins, to show them above the plot.

The resize was measured on a drag of 0.6 s, from 1,500 by 1,000 pixels to 1,100 by 750.
A script set the window's size every 16 ms to where the drag had got to by then, so that a
window busy drawing falls behind as under a real drag; no mouse was moved. Each setting
ran three times, the four settings in turns. "Stopped" is the longest time between two of
the script's steps: how long the window did not follow the drag.

| Viewer and setting | Redraws in the drag | Their time, s | Last picture after the drag, s | Stopped at most, s |
|---|---|---|---|---|
| Database viewer, 100,000 arrows: before, a redraw at each step, stretched | 5 | 2.19 to 2.35 | 1.91 to 2.08 | 0.50 to 0.54 |
| a redraw at each step, equal scale | 6 | 1.50 to 1.66 | 1.27 to 1.44 | 0.32 to 0.35 |
| one redraw, stretched | 1 | 0.39 to 0.41 | 0.72 to 0.77 | 0.06 |
| after, one redraw, equal scale | 1 | 0.24 to 0.25 | 0.57 to 0.61 | 0.06 to 0.07 |
| Viewer, 142,216 arrows: before | 7 | 2.87 to 3.02 | 2.54 to 2.68 | 0.45 to 0.48 |
| a redraw at each step, equal scale | 7 | 2.66 to 2.79 | 2.33 to 2.47 | 0.42 to 0.44 |
| one redraw, stretched | 1 | 0.39 to 0.41 | 0.68 to 0.72 | 0.04 |
| after | 1 | 0.37 to 0.39 | 0.65 to 0.69 | 0.04 |

The database viewer drew the panel's query on the first pull request's store. The viewer
drew the first 500,000 rows of the ending run of 2026-12-02, its fixed view taken out so
that the scale applies. Its arrows spread over about 560 units across and 810 up, so the
equal scale changes their length on screen only a little, and saves only a little time.
The last picture comes 0.2 s after the drag at the soonest: the wait for the size to
settle, plus one redraw.

A headless redraw of the viewer, Plot.draw and the Agg render, 20 in one process after 3
to warm up, three rounds with the viewer of `master` and this one taking turns:

| CSV | `master` | This one |
|---|---|---|
| Tier D's deterministic workload, 16,596 rows | 87.0, 87.3, 87.3 ms | 86.7, 87.4, 86.5 ms |
| The 142,216 arrows above, no fixed view | 742.7, 745.6, 730.6 ms | 722.3, 714.1, 718.5 ms |

The database viewer's Run, medians of five in one process, the estimate pass as it is and
in its form before this change taking turns. Before, the pass left out the rows that lack
a plotted column before it estimated anything. To count those rows too, it now leaves them
out of each estimate instead. That made a Run 6 to 13% longer, with the same estimates:

| Result | Before | After |
|---|---|---|
| The panel's query, 100,000 rows | 63.1 ms | 71.0 ms |
| 300,000 rows, binned | 201.8 ms | 214.5 ms |
| A million rows, binned | 371.4 ms | 405.6 ms |

Tier D on the final code (`perf.ps1 -TierDOnly`, nothing else running) passes every gate,
with no regression of any kind. Its viewer rows now draw square, since their tabs have no
fixed view. They use 1.91% and 5.16% of one core (gate 10), their longest redraws are
123.5 and 285.3 ms (gate 1,000), and their walls are 0.2% and 1.2% under the plain rows'
(gate 10%). The viewers' CPU, 1.83 and 3.06 s, is within the ranges of the earlier runs
of those rows in the entry below.

Not run: Tiers A to C. No code under `tasfw-core`, `tasfw-scattershot` or
`tasfw-resources` changed.

## 2026-12-04: the viewer's filter panel and arrows move into a module the database viewer shares (ROADMAP 4.7)

Not a framework change; the viewer only (`analysis/visualizer.py`, README.md "The viewer").
Its filter panel, its arrows and the filter's text moved into
`analysis/viewer_shared.py`, which the database viewer (`analysis/db_viewer.py`, README.md
"The database viewer") imports too; its bins stay in the viewer. The viewer does the same
work for each row and makes the same drawing calls as before.

Its seven test images are the same files byte for byte before the move and after: CI's
four, the headless follow's, and two of an ending run's CSV of 2026-12-02, 274,487 rows
(28 columns, 10 of them counted), whole and under a filter. A full read of that CSV through
`RunData.poll`, CPU seconds, best of three, two rounds with the viewer before the move and
after it taking turns:

| Filter | Before | After |
|---|---|---|
| None (256,809 rows drawn) | 2.344, 2.328 | 2.297, 2.250 |
| `Phase in AIR SWING, MarioFSpd >= 20` (32,746 drawn) | 1.922, 1.922 | 1.812, 1.922 |

The headless follow of CI's 600-row sample, twice each, the viewer before the move and
after it taking turns: 0.312 and 0.328 s of CPU before and 0.328 and 0.344 after, and its
one redraw 23.8 and 25.2 ms before and 23.4 and 23.8 after.

Tier D on the final code (`perf.ps1 -TierDOnly`) was run twice. The second run passes
every gate, with no regression of any kind. The viewer rows use 1.68% and 4.76% of one core
(gate 10), their longest redraws are 121.3 and 283.3 ms (gate 1,000), and their walls are
0.1% and 1.0% over the plain rows' (gate 10%). The baseline of 2026-10-12 has 1.78% and
4.45%, and 121.6 and 230.0 ms.

The first run failed one gate: the throughput viewer row's wall was 13.0% over its plain
row's. The agent was running other commands on the machine during that run. That run's
viewer row took 66.2 s, less than the second run's 69.2. Its plain row was the fast one:
58.6 s, against 68.5 in the second run. That workload runs 16 threads unpinned, and the
gate compares one run of each row. Over the day's four runs, two of them on earlier forms
of this change, the viewer row took 58.2 to 69.2 s and the plain row 58.6 to 68.5. The
first run's other numbers were 1.89% and 5.00% of one core, 131.4 and 288.2 ms, and a
deterministic viewer wall 0.9% under its plain row's.

Neither run shows the viewer doing more work than before the move. The throughput viewer's
CPU, 3.31 and 3.30 s, and its longest redraw, 288.2 and 283.3 ms, are within the range of
the 13 earlier runs of that row kept in `perf/results`: 2.42 to 3.69 s and 218.8 to 333.9
ms. That workload's rows differ from run to run. The deterministic viewer's CPU, 1.81 and
1.63 s, is within the range of its 13 earlier runs, 1.56 to 1.86 s.

So that the viewers are compared on the same rows, the viewer before the move and the final
one were run in turns on a finished CSV of the deterministic workload, 16,596 rows, six
rounds. Their CPU was 0.500 to 0.531 s before and
0.500 to 0.547 after, in the process clock's steps of 15.6 ms. Their one redraw, the first
of each process, took 100.6 to 106.0 ms before and 102.0 to 105.0 after, and their twelve
images are the same file. Repeated in one process, 20 redraws after 3 to warm up, three
rounds in turns, the redraw is not slower: a median of 87.7 to 89.2 ms before and 87.9 to
89.2 after.

The database viewer is no part of a run and has no benchmark. Its times are in the design
(solutions-database.md, "Built"). One finding there is worth knowing for any DuckDB query:
a query with a `FILTER (WHERE ...)` clause on each of its 94 aggregates, the least and the
greatest of 47 columns, took 1.1 s on 100,000 rows, even with every clause
`FILTER (WHERE true)`. The same query without the clauses took 0.04 s. So the panel puts
the aggregates with the same `WHERE` together in a query of their own instead.

Not run: Tiers A to C. No code under `tasfw-core`, `tasfw-scattershot` or
`tasfw-resources` changed, and `bitfs-turn`'s one change is in `--export-row`, which no
tier runs.

## 2026-12-02: the ending's metric script goes back to the run's phase after a dive recover turn (ROADMAP 4.39)

Not a framework change. The ending's metric script (`BitfsScEndingMetrics::CalculatePhase`)
runs on every frame of the ending's search. It has one more rule in its phase for the edge:
a walk on the platform at over 16 of speed that is still gaining is the run's phase again,
with no approach. Before it, a hand-over that had a dive recover turn in its oscillations was
read as standing at the squish edge, and the ending found next to nothing from it.

The rule changes nothing for hand-overs without such a turn. A deterministic pair of
`ending` runs shows it: 10,000 shots, 16 threads, the corner resource, the cost model off so
that every count is exact, from 100 turnaround hand-overs. One run is the build before the
rule, the other the build with it.

| build | solutions | blocks | scripts | frame advances | saves | loads |
|---|---|---|---|---|---|---|
| before the rule | 12 | 136,832 | 1,949,839 | 49,566,433 | 10,086 | 2,690,429 |
| with the rule | 12 | 136,832 | 1,949,839 | 49,566,433 | 10,086 | 2,690,429 |

The 12 solutions are the same byte for byte. From hand-overs with a dive recover turn the
work is not comparable, and is not meant to be: the ending searched only leaves from them
before, and found 0 squish cancels in 150,000 shots from each of three sets, where it finds
6,305 to 20,372 with the rule. The perf suite was not run: no code under `tasfw-core`,
`tasfw-scattershot` or `tasfw-resources` changed, and the Tier D workloads run the
`tilt-target` stage.

## 2026-12-02: the oscillation stage's dive recover turn, off in the committed config (ROADMAP 4.39)

Not a framework change. The oscillation stage has a second new move, `DiveRecoverTurn`
(`moves.diveRecover`): Mario reverses on the run out with a pause-buffered dive recover up
the slope and a quickturn. Its weight is 0 when absent and 0 in the committed config.

At 0 the stage does exactly the work it did. A deterministic pair of `dr-final` runs shows
it: 2,000 shots, 16 threads, the corner resource, the cost model off so that every count is
exact (`resources.costModel` false), from 46 saved `dr` roots. One run is the build before
the move, the other the build with it.

| build | solutions | blocks | scripts | frame advances | saves | loads |
|---|---|---|---|---|---|---|
| before the move | 25 | 161,686 | 1,210,964 | 139,401,855 | 2,017 | 3,923,702 |
| with the move, weight 0 | 25 | 161,686 | 1,210,964 | 139,401,855 | 2,017 | 3,923,702 |

The 25 solutions are the same byte for byte. With the cost model on, as the pipeline runs,
the same pair had the same solutions, blocks, scripts and loads, and differed by 0.02% in
frame advances and 0.05% in saves: there the resource decides its saves by measured time.

With the weight at 2, in a stage where the move can pass: the window floor (`startXzSum`)
at 0.5, the exit window at 0.62 to 0.66, every exit cell from a difference of 0.24 counted.
Two pairs, each run at the same time: `dr-final` alone, 50,000 shots, 16 threads, the
corner resource, the cost model on, from the saved roots (46 at the stage's tilt, 70 one
step below it).

| roots | dive recover | search | CPU time | frame advances | saves | loads | scripts | blocks | hand-overs |
|---|---|---|---|---|---|---|---|---|---|
| at its tilt | off | 107 s | 1,612 s | 244,424,248 | 35,754,841 | 66,403,660 | 18,279,864 | 755,641 | 1,530 |
| at its tilt | 2 | 109 s | 1,652 s | 247,706,934 | 36,016,082 | 67,648,255 | 18,773,266 | 899,390 | 2,797 |
| one step below | off | 123 s | 1,826 s | 274,306,476 | 39,147,052 | 77,013,790 | 21,918,159 | 1,048,024 | 1,518 |
| one step below | 2 | 118 s | 1,761 s | 264,455,081 | 38,565,103 | 73,196,450 | 20,306,235 | 1,025,192 | 1,728 |

The move costs next to nothing in time: 2% more for one pair, 4% less for the other. It
adds hand-overs, since its lineages cross in cells the turnaround's seldom reach. What
those hand-overs are worth to the ending is in ROADMAP 4.39, measured again after the
entry above.
Under the committed tilt rule nearly every dive recover turn is refused (a run from
roots at 0.677 under a window floor of 0.64 made 4 crossings, where a floor of 0.60 made
313), so there the weight would only cost. The perf suite was not run: no code under `tasfw-core`,
`tasfw-scattershot` or `tasfw-resources` changed, and the Tier D workloads run the
`tilt-target` stage.

## 2026-12-02: the oscillation stage's running loop, off in the committed config (ROADMAP 4.38)

Not a framework change. The oscillation stage has a new move, `RunningLoop`
(`moves.runningLoop`): Mario reverses at the end of the run out by running a loop. He may
climb a few frames up the slope, he slows on a turnaround's first one to three frames, and
then he walks, turning 2048 a frame. Its weight is 0 when absent and 0 in the committed
config. At 0 the move is never drawn, and the draw takes the same one random number as
before, so a stage without it searches as it did. That follows from how a draw works
(`ScattershotThread::DrawOption` skips a weight of 0); no deterministic pair of runs was
made to show it.

With the weight at 2, beside the turnaround's 2, the lead run's 6 and the run up the axis's
12. Four pairs, each run at the same time: `dr-final` alone, 50,000 shots, 16 threads, the
corner resource, from saved `dr` roots (70 one tilt step below its window, 46 at its tilt).
The first two pairs are the move as first built, without the climb. The last two are the
move as it is.

| roots | loop | search | CPU time | frame advances | saves | loads | scripts | blocks | hand-overs |
|---|---|---|---|---|---|---|---|---|---|
| one step below | off | 113 s | 1,640 s | 248,340,832 | 31,105,401 | 75,955,966 | 21,169,729 | 1,471,897 | 42 |
| one step below | 2, no climb | 102 s | 1,491 s | 228,814,914 | 27,048,223 | 68,439,595 | 18,089,106 | 1,320,103 | 50 |
| at its tilt | off | 93 s | 1,345 s | 208,391,617 | 25,979,788 | 57,120,210 | 17,531,659 | 626,351 | 60 |
| at its tilt | 2, no climb | 85 s | 1,235 s | 192,213,644 | 23,192,133 | 50,582,970 | 14,987,390 | 545,465 | 56 |
| one step below | off | 114 s | 1,655 s | 251,548,625 | 33,475,087 | 77,028,868 | 21,612,731 | 1,484,701 | 44 |
| one step below | 2, with the climb | 101 s | 1,467 s | 226,761,267 | 27,119,313 | 67,278,180 | 17,628,681 | 1,293,478 | 47 |
| at its tilt | off | 88 s | 1,324 s | 206,163,677 | 28,021,921 | 55,961,504 | 17,152,881 | 617,398 | 62 |
| at its tilt | 2, with the climb | 79 s | 1,197 s | 191,736,849 | 23,740,379 | 50,273,701 | 14,826,751 | 555,704 | 63 |

A run with the loop takes about 10% less time for the same shots and does less with them:
14 to 18% fewer moves played and 10 to 13% fewer blocks. Most loops are refused, and a
refused move ends its pellet. No hand-over came from a loop in any run, so on this setup
the weight only costs (ROADMAP 4.38). The perf suite was not run: no code under
`tasfw-core`, `tasfw-scattershot` or `tasfw-resources` changed, and the Tier D workloads
run the `tilt-target` stage.

## 2026-12-01: the ending's searched run off: 18% more time for the same shots (ROADMAP 4.34)

Not a framework change. The ending has a new move, `RUN_OFF` (`moves.runOff`): from a run
near the squish edge it plays 18 leaves in the game, and keeps one whose fall has a catch
ahead, by the fall's own search in the air model. The fall's move is then the only move
offered on that departure. The fall's search also marks the catches that end in a ceiling
stop, and can end at its first catch.

One pair, the build before the move and the built one, run at the same time: the ending
alone, 500,000 shots, 16 threads, the corner resource, the 60 hand-overs of 2026-12-01
02:37, the working tree's config (`boost` 2, `dive` 0.1, `fallToCatch` 0.22).

| | search | CPU time | frame advances | saves | loads | scripts | blocks | squish cancels |
|---|---|---|---|---|---|---|---|---|
| before | 462 s | 6,606 s | 897,290,759 | 58,599,377 | 136,061,875 | 36,192,225 | 4,528,917 | 38,059 |
| built | 544 s | 8,093 s | 938,108,245 | 58,569,323 | 148,088,746 | 37,400,976 | 5,094,456 | 61,392 |

The search takes 18% longer and 22% more CPU time. Frame advances are up 4.5% and loads
8.8%; saves are the same. The share of CPU time outside the resource went from 33% to
44%: the extra time is the air model's, not the game's. Counted in a scratch build over
60,000 shots, the move was called 88,695 times and kept a leave 1,098 times. It took 60 s
of 930 s of CPU time, 48 s of it the leaves played in the game. The fall's move took 247 s
where it had taken 112 s without the fall after every run off: a fast leave's fall is the
largest the model searches.

What the time buys: the run offs' squish cancels went from 1,398 to 19,549, their coverage
cells from 105 to 321, and the run's from 1,374 to 2,147 (ROADMAP 4.34 has three runs of
each build). A squish cancel costs less: 113 a second of search against 82.

A first version drew the move from the brake as well and twice as often. It took 99 s of
787 s of CPU time over 60,000 shots and failed 91 calls in 92.

The perf suite was not run: none of its tiers runs the ending.

## 2026-12-01: a second dive recover after a boost, never taken on the committed setup (ROADMAP 4.33)

Not a framework change. After a boost the ending can now dive again: a second dive recover,
to the landing zone at the squish edge and aimed further up the edge (`moves.secondDive`).
With the boost off nothing of it runs, and the stage is as it was: the deterministic
searches of `bitfs-turn --test` find the same solutions in the same blocks and scripts as
before the change. With the boost on, the
boost's recover also asks the air model, for each stick's landing, whether a dive recover
from it comes down before the squish edge.

Counted in one run of the ending alone, 60,000 shots, 16 threads, the corner resource, the
31 hand-overs of 2026-11-30 23:37, `boost` 1, in a build with counters that was not kept:
26,511 frames on which the boost's recover chose a stick, none with a landing that leaves
a second dive recover room. The landing with the most room was 40 to 80 units inside the squish edge on
19,016 of them and 80 to 120 on 7,493, and a dive recover covers 125 toward the edge at the
least. The second dive was not offered once. No time or count is given for it: it did no
work.

The perf suite was not run: none of its tiers runs the ending.

## 2026-11-30: the ending's boost and crouch slide, off in the committed config (ROADMAP 4.33)

Not a framework change. Two moves were added to the ending: the boost, a dive recover taken
early for its speed, whose landing a stick turns into a run, and the crouch slide after
it. On the committed setup neither finds a squish cancel, and the boost takes pellets from
the approaches that do. So the committed config has the boost off (`moves.boost` 0), and
then the crouch slide is never drawn either. It is recorded here for what turning it on
costs.

The ending alone, 250,000 shots, 16 threads, the corner resource, seed 6, the 30 hand-overs
of 2026-11-30 (normal (-0.087, -0.528)), the track movie from frame 3279, `maxSolutions`
raised so that no run ends early. The first two columns were taken in turn (off, on, off,
on, off, on), the third after them.

| The ending stage, 250,000 shots | Boost off (the committed setting) | Boost on (`boost` 1) | Boost off, the crouch slide offered from the plain run (tried, not kept) |
|---|---|---|---|
| Time, the replay on the game included | 141, 123, 146 s | 115, 136, 130 s | 211, 211, 213 s |
| Frame advances | 360, 354, 361 million | 344, 351, 350 million | 554, 549, 547 million |
| Saves | 31.3, 34.3, 33.3 million | 33.6, 32.0, 32.8 million | 40.0, 39.7, 38.3 million |
| Loads | 54.1, 53.2, 57.4 million | 47.7, 51.8, 50.0 million | 85.5, 85.9, 86.0 million |
| Blocks | 1.84, 1.75, 2.01 million | 1.42, 1.76, 1.60 million | 2.24, 2.35, 2.40 million |
| Scripts | 18.6, 17.9, 18.9 million | 17.1, 17.3, 17.8 million | 18.7, 19.1, 19.2 million |
| Squish cancels | 403, 689, 664 | 333, 147, 118 | 76, 67, 112 |
| Lineages | 91, 86, 151 | 31, 41, 46 | 22, 27, 65 |
| Lineages after a boost, or by a crouch slide | none | none | none |
| Replayed on the game | all | all | all |

With the boost on, a run takes about as long and has about a third as many lineages. With
the crouch slide offered from the plain run, a run takes half as long again and also has
far fewer lineages. Neither made a squish cancel of its own. ROADMAP 4.33 has why.

With both off, the stage finds about as many lineages as before the change: 86 to 151 in
250,000 shots, against 229 in the maintainer's run of 500,000 shots from the same
hand-overs that day. A build of the stage as it was before the change was not run beside
these.

The perf suite was not run: none of its tiers runs the ending.

## 2026-11-30: the fall searched in the air model (ROADMAP 4.27)

Not a framework change. The ending's `FALL_TO_CATCH` move played a fall in the game, a
stick chosen a frame at a time. It now searches the falls of the state it is called on in
the air model (`BitfsScEndingMetrics::FallSearch`), draws one that ends in a catch, and
plays only that one in the game. The air model gained the game's rule that a falling
Mario cannot move in under the pyramid's edge, and the game's squish test.

The ending alone, 500,000 shots, 16 threads, the corner resource, seed 6, the same three
hand-overs as the entry below, the track movie from frame 3279. Three runs of each, three
at a time. Before is the air model's fix alone, the entry below.

| | Before | After |
|---|---|---|
| Time, the replay on the game included | 1020, 999, 769 s | 741, 754, 636 s |
| Frame advances | 1.373, 1.350, 1.381 billion | 630, 636, 621 million |
| Saves | 95.2, 94.0, 96.4 million | 54.2, 53.2, 54.8 million |
| Loads | 637, 620, 649 million | 73.9, 76.6, 71.6 million |
| Blocks | 3.33, 3.43, 3.12 million | 3.21, 3.26, 3.06 million |
| Scripts | 29.0, 29.7, 27.5 million | 28.5, 28.5, 27.5 million |
| Squish cancels | 174, 125, 218 | 22,719, 22,206, 11,148 |
| Lineages | 86, 63, 93 | 1,851, 1,788, 956 |
| Cells of the coverage (`ending_coverage.py`) | 59, 53, 86 | 678, 523, 425 |
| Replayed on the game | all | all |

A run does less than half the frame advances and an eighth of the loads, because seven
calls of the move in ten are refused before any frame is played and the rest play one
fall where the old move played up to 17 sticks a frame. The search's own work is in the
time the stage prints as outside the resource: 32%, 38% and 24% of the three runs' CPU
time.

The search by itself, on 12,327 of its calls logged from a run and replayed on one thread
through the unit tests' executable: 3.76 million states played, 305 a call, in 5.5
seconds. Its first form played 47,000 states a call at the median from a sampled
departure and lost departures to its cap on states. What cut it is a test of whether a
catch can still come of a state, asked of every state before it is kept (ROADMAP 4.27,
"The searched fall, built", has the steps and their numbers). 55% of the states left are
in searches that find nothing; that is where more time could still be saved.

The perf suite was not run: none of its tiers runs the ending.

## 2026-11-30: the air model's carry (ROADMAP 4.27)

Not a framework change, and not a change to a hot path: one test in the air model's tilt.
The model carried Mario with the pyramid on his first frame back on the platform. The game
does not: it moves him only when he was the pyramid's platform on the frame before as
well. The ending steers the dive recover's rollout and landing by the model, so a flight
that left the band and came back into it was predicted a few units off. It is recorded
here because it changes what a run does and how much work that is.

The ending alone, 500,000 shots, 16 threads, the corner resource, seed 6, three hand-overs
of 2026-11-29 (tilt 0.635), the track movie from frame 3279. Three runs of each. The runs
before were taken three at a time. The runs after were taken beside other work, the third
with less of it, so the times are not to be compared.

| | Before | After |
|---|---|---|
| Time | 700, 722, 710 s | 1020, 999, 769 s |
| Frame advances | 1.215, 1.277, 1.302 billion | 1.373, 1.350, 1.381 billion |
| Saves | 81.7, 81.6, 80.5 million | 95.2, 94.0, 96.4 million |
| Loads | 512, 553, 567 million | 637, 620, 649 million |
| Blocks | 2.39, 2.50, 2.62 million | 3.33, 3.43, 3.12 million |
| Scripts | 25.8, 25.3, 26.0 million | 29.0, 29.7, 27.5 million |
| Squish cancels | 32, 48, 6 | 174, 125, 218 |
| Lineages | 9, 12, 6 | 86, 63, 93 |
| The dive recover's lineages | none | 75, 55, 86 |
| Replayed on the game | all | all |

A run now does about 8% more frame advances, 17% more saves and 30% more blocks. That is
the dive recover's work: its landings now come where the model says, so its leaves and
falls are played where before they ended early. The model itself costs the same.

## 2026-11-29: the squish probe's pushes (ROADMAP 4.30)

Not a framework change. The ending's probe tried three pushes of the bully on a catch
frame: 57.5, 69 and 80.5 units, one direction each. The game allows any push over 52 units
and up to 115, so the probe now tries 26 distances across that range, the shortest first,
each in five directions, and stops at the first that cancels the squish. Where no push
cancels it the probe plays up to 130 frames where it played 3; a run has a few hundred
such frames. `CatchPlacements` works the 130 placements out on catch frames only, and
returns before that loop on every other frame.

The ending alone, 500,000 shots, 16 threads, the corner resource, seed 6, the 38 hand-overs
saved on 2026-11-25, the track movie from frame 3279. Two runs of each build, taken in
turn (before, after, before, after), each run alone.

| | Before | After |
|---|---|---|
| Time | 504, 457 s | 516, 403 s |
| Frame advances | 1.218, 1.256 billion | 1.264, 1.211 billion |
| Saves | 82.6, 83.7 million | 82.1, 87.9 million |
| Loads | 505, 535 million | 532, 513 million |
| Blocks | 2.71, 2.79 million | 2.85, 2.58 million |
| Scripts | 29.9, 29.6 million | 30.7, 28.7 million |
| The game's cost of a frame advance | 3.1, 2.8 microseconds | 3.1, 2.6 microseconds |
| Squish cancels | 40, 73 | 51, 36 |
| Lineages | 16, 19 | 32, 26 |
| The dive recover's squish cancels, and their lineages | none | 3 from 3, 8 from 8 |
| Replayed on the game | all | all |

The time and the work are within what two runs of one build differ by. The machine
itself got faster over the four runs: the game's own cost of a frame advance fell from 3.1
to 2.6 microseconds, more than any difference between the builds. What changed is what the
runs find. The dive recover has squish cancels, which it had in none of four runs of the
build before, and a run has a few more lineages. ROADMAP 4.30 has the counts of all eleven
runs, and the sweep that showed which catch frames the three pushes missed.

One case of `bitfs-turn --test` changed with it. The band case ("with the band asked of
every dive, no dive recover's flight leaves it") runs 400 shots where it ran 100. At 100
shots its search with the band on landed 7 dive recovers before this change and none
after. With the setting off it now lands 11 dive recovers, 8 of them from a flight above
the band; with it on, 7, none of them.

## 2026-11-24: the ending's slide to the edge (ROADMAP 4.27)

Not a framework change. The ending has a new approach, the maintainer's idea: a dive with
no pause and no rollout, held on its slide until the slide carries Mario off the squish
edge. The slide runs up the slope there and slows by itself. Two moves: `DIVE_SLIDE` turns
toward the squish edge and dives on the first frame from which a slide, played in the
game with one stick held, leaves the edge in a fall no faster than `maxLeaveSpeed`;
`SLIDE` plays the slide to the departure. Each of nine sticks is played in the game on
every frame of the turned run within 240 units of the edge; that is the move's cost.

The ending alone, 500,000 shots, 16 threads, the corner resource, seed 6, two runs of each
build from the same hand-overs, each run alone, the two builds alternating. The committed edge
(uscx): the 100 hand-overs of 2026-11-21 in the cells (-0.18, -0.49) and (-0.17, -0.50),
the pyramid movie from frame 3250.

| | Before | With the slide |
|---|---|---|
| Squish cancels | 71, 136 | 853, 690 |
| Lineages | 44, 70 | 104, 101 |
| The slide's squish cancels, and their lineages | none | 743 from 40, 553 from 38 |
| The brake's | 41 from 27, 85 from 41 | 65 from 36, 115 from 51 |
| The dive recover's | 24 from 11, 51 from 29 | 32 from 24, 16 from 9 |
| A run-off's | 6 from 6, none | 13 from 4, 6 from 3 |
| Normals at the squish | 6, 7 | 10, 8 |
| Cells of the coverage (`scripts/ending_coverage.py`) | 46, 76 | 125, 113 |
| Frame advances | 1.042, 1.037 billion | 1.102, 1.118 billion |
| Saves | 80.2, 80.2 million | 82.0, 78.0 million |
| Loads | 397, 396 million | 433, 450 million |
| Blocks | 1.98, 2.02 million | 2.21, 2.31 million |
| Time | 373, 379 s | 410, 417 s |
| Replayed on the game | all | all |

The other edge (uscz, `"targetEdge": "z"`): the 84 hand-overs of the two stages taken out
the same day, in the cell (-0.49, -0.18), the track movie from frame 3279.

| | Before | With the slide |
|---|---|---|
| Squish cancels | 575, 594 | 730, 568 |
| Lineages | 206, 275 | 231, 199 |
| The slide's squish cancels | none | none |
| The brake's | 549 from 195, 582 from 267 | 715 from 225, 511 from 181 |
| The dive recover's | 24 from 9, 8 from 5 | 1 from 1, 47 from 14 |
| A run-off's | 2 from 2, 4 from 3 | 14 from 5, 10 from 4 |
| Cells of the coverage | 131, 124 | 131, 137 |
| Frame advances | 1.427, 1.433 billion | 1.398, 1.461 billion |
| Blocks | 3.73, 3.77 million | 3.55, 3.80 million |
| Time | 523, 501 s | 504, 512 s |
| Replayed on the game | all | all |

On the committed edge the slide brings most of a run's squish cancels and 38 to 40
lineages of its own, at two normals no other approach reached, for 6% to 8% more frame
advances and 10% more time. On the other edge it leaves the platform and is never caught,
and the run costs the same as before; ROADMAP 4.27 has why, and what is open. The other
approaches' counts on both edges are within what two runs of one build differ by.

## 2026-11-24: the config targets one edge again (ROADMAP 4.27)

Not a framework change, and no script changed. The stages `dr-final-uscz` and
`ending-uscz` are out of the committed config (the maintainer: the same scripts and the
same stages for either edge, and one target a config). A full run is four stages again.
The other edge is those four stages with four settings changed (README.md, "Targeting
the other edge").

The +x edge by the two removed stages and by the four stages aimed at it, 16 threads,
the corner resource, seed 6, the track movie:

| | The two stages, run after the uscx ending | The four stages aimed at the +x edge |
|---|---|---|
| The final oscillation toward corner 2 starts from | the 100 crossings `dr-final` hands on | the 1,000 crossings of `dr`'s sixth oscillation |
| Its crossings in the cell (-0.49, -0.18) | 87 in 200,000 shots, 197 s | 145 in 50,000 shots, 93 s |
| The ending's squish cancels | 469 in 500,000 shots, 684 s | 1,000, its cap, in 126,260 shots, 124 s |
| Of them the brake's, the dive recover's, a run-off's | 447, 11, 11 | 980, 11, 9 |
| Replayed on the game | all | all |

One run a side. The whole run aimed at the +x edge took four minutes.

The four settings that aimed the stages at the +x edge are one since the same day: the
config's top-level `targetEdge` (README.md, "Targeting the other edge"). No script's
search changed: the oscillation stage works out which end of the chord a `"far"`
crossing runs toward, once at its start, and the ending its corner. A run with that line
at `"z"` did what the four settings had done: `dr` to its sixth oscillation, 137
crossings in the cell from `dr-final`'s 50,000 shots, and the ending's cap of 1,000
squish cancels, in five minutes. With the line at `"x"`, the committed config: `dr` to
its fifth oscillation, 159 crossings in (-0.18, -0.49), and 56 squish cancels in its 500,000 shots.

## 2026-11-24: the dr stage's leg ends as soon as Mario can turn around (ROADMAP 4.28)

Not a framework change, and no change to a script's logic: the committed config's
`legExitSpeed` goes from 27.5 back to 17.5. The value is the least speed the first
oscillation may turn around at. The first oscillation has a deadline that the fixer's
hand-over sets, 25 to 30 frames, and at 27.5 the leg, the turnaround and the way back
took 27 to 30 (README.md, "The first oscillation's deadline"). Beside it, the
stage's log line for the leg now carries the frames the first oscillation has left
(`Scattershot_BitfsDr::FirstOscillationFramesLeft`, a count of float steps, no game
frame).

The `dr` stage alone on the corner resource, 16 threads, not deterministic, seed 6, from
the fixer's hand-over on each movie:

| The track movie's hand-over (27 frames) | 27.5 | 17.5 |
|---|---|---|
| The leg's solutions, shots | 1,000 in 21 | 1,000 in 129 |
| The first oscillation's solutions, shots | 0 in 20,000 | 1,000 in 3,276 |
| The stage's solutions | 0 | 1,000 |
| Wall time | 2.6 s | 24.1 s |
| Frame advances, millions | 8.2 | 39.4 |
| Saves, millions | 1.0 | 6.6 |
| Loads, millions | 1.7 | 16.8 |

| The pyramid movie's hand-over (28 frames) | 27.5 | 17.5 |
|---|---|---|
| The leg's solutions, shots | 1,000 in 30 | 2 in 20,000 |
| The first oscillation's solutions, shots | 50 in 20,000 | 943 in 20,000 |
| The stage's solutions | 1,000 | 1,000 |
| Wall time | 24.3 s | 38.0 s, beside another 16-thread run |
| Frame advances, millions | 46.1 | 59.4 |
| Saves, millions | 7.0 | 8.5 |
| Loads, millions | 17.7 | 24.3 |

The stage does more work at 17.5. On the track movie that is because it no longer ends
after the first oscillation's pass with nothing. On the pyramid movie it found its 1,000
solutions at both settings: over five seeds at 27.5 it took 44.3 to 62.0 million frame
advances, and over three at 17.5, 59.4 to 74.3 million. The difference is in the second
oscillation's pass, 2,368 to 3,784 shots against 1,056 to 1,544. The first oscillation
now also keeps the smaller oscillations, so the crossings it hands on are nearer the
middle of the chord there: a normal of (-0.41, -0.22) on average, against (-0.52, -0.10).
From the track movie's hand-over at 17.5 the second pass takes 717 to 1,302 shots and
the first oscillation's crossings average (-0.46, -0.15).

The pyramid movie's hand-over is taken 6 frames after the rest and already runs at
17.5, so its leg is over on the first frame: the leg's pass finds two solutions and
fires its 20,000 shots in a second, and the first oscillation starts from those two
(ROADMAP 4.29).

The first oscillation's solutions in 20,000 shots from eleven hand-overs, two or three
seeds each: at 27.5, 1 to 50 from three of them and none from eight; at 17.5, 180 to
1,000 from every one (ROADMAP 4.28 has the table). The last pass hands on the same
crossings as before: at 17.5 from the track movie's hand-over its 1,000 solutions have
15.9 to 36.2 of speed at a tilt of 0.63, the probed run up to 40.9; at 27.5 from the
pyramid movie's, 19.3 to 36.2 and up to 40.9.

A new case of `bitfs-turn --test` runs the leg and the first oscillation from five
hand-overs on the config's own settings (one thread, deterministic, the corner resource,
4,000 shots a hand-over): 1,000, 570, 356, 247 and 209 solutions, each replayed on the
game, in seven and a half minutes.

## 2026-11-24: the ending refuses falls that cannot be squished in time (ROADMAP 4.27)

Not a framework change; one more rule in the ending's `ValidateState`, for states in the
air after the departure. Free fall is the soonest Mario gets low enough for a squish
cancel, and the tilt across the squish edge on that frame is known. A state is refused
when the side under the edge cannot be steep by then, even with the three hover frames a
fall can have (`FallInTime`). The rule costs a loop of a few iterations and two
evaluations of the side's normal, with no game frame.

Measured as the ending alone on the corner resource, 16 threads, not deterministic, no
viewer, no exported movies, 500,000 shots a run, two runs before and two after from the
same hand-overs: the 100 of one run of `dr-final`, one cell, and the 85 of one run of
`dr-final-uscz`. The runs shared the machine three at a time, so no wall times are given.

| The +z edge (`ending`) | Before | After |
|---|---|---|
| Squish cancels, each replayed on the game | 110, 28 | 50, 86 |
| Of them the dive recover's (lineages) | 78 (40), 19 (15) | 31 (20), 69 (30) |
| Frame advances, billions | 1.051, 1.113 | 0.990, 1.011 |
| Saves, millions | 86.3, 87.8 | 84.4, 84.9 |
| Loads, millions | 414.4, 459.0 | 369.3, 382.8 |
| Blocks, millions | 2.00, 2.12 | 1.69, 1.83 |
| Scripts, millions | 26.3, 26.8 | 25.5, 25.9 |

| The +x edge (`ending-uscz`) | Before | After |
|---|---|---|
| Squish cancels, each replayed on the game | 600, 233 | 526, 564 |
| Of them the dive recover's (lineages) | 77 (32), 52 (21) | 42 (21), 61 (34) |
| Frame advances, billions | 1.526, 1.543 | 1.442, 1.445 |
| Saves, millions | 92.3, 86.7 | 92.0, 90.5 |
| Loads, millions | 696.0, 695.6 | 635.7, 632.7 |
| Blocks, millions | 4.14, 4.12 | 3.80, 3.83 |
| Scripts, millions | 36.5, 36.2 | 35.4, 35.6 |

The same shots make 15% fewer blocks on the +z edge and 8% fewer on the +x edge, with 7%
and 6% fewer frame advances. The squish cancels do not move by more than they differ
between two runs of one build, which on the +z edge is four times. That the rule costs no
squish cancel was checked apart from these counts: in a build that judged every state
without refusing it and carried the verdict along the lineage, none of 572 squish cancels
came through a state the rule refuses.

Not run: the perf suite, none of whose tiers runs this stage.

## 2026-11-24: the dive recover lands where it can be caught, and a final oscillation for the +x edge (ROADMAP 4.27)

Not a framework change; the ending's script and the pipeline's config. Three changes to
what a full run does.

The recover's aim. The run and the dive aim at the stretch of the squish edge that will
stand at the right height at the catch, and where that stretch lies depends on the tilt
along the edge then. The aim took that tilt to grow on every frame before the fall. A
rollout flies above the band for about five frames, and on those the tilt along the edge
falls. The aim now counts those frames as frames in the air (`RecoverFlightFrames`), and
a steered rollout picks its landing by the height the edge will have there at the catch.

The dive's frame. The dive was taken on the first frame within 230 of the squish edge. It
is now taken on the first frame of the turned run from which the model lands a rollout in
reach, tried from 300 of the edge in (`DrDiveFrom`). The model plays the dive and the
rollouts after it in the stage's own arithmetic, with no game frame.

The stages. `ending-uscz` now starts from a final oscillation of its own, the new stage
`dr-final-uscz`: one oscillation more from `dr-final`'s hand-overs, toward corner 2. It
no longer starts from the `dr` stage's crossings, and no stage does (the maintainer,
2026-11-24: not necessary in the context of the sweep, which varies the hand-over's tilt
and cell). A full run of the pipeline has one stage more than on 2026-11-23: about two and
a half minutes for `dr-final-uscz`, and `ending-uscz` takes about nine and a half where it
took about eight.

Measured as the ending alone on the corner resource, 16 threads, not deterministic, no
viewer, no exported movies, 500,000 shots a run, from one run's kept solutions of
2026-11-23. Most runs shared the machine with another, so no wall times are compared.

| The +z edge (`ending`), from the 100 hand-overs of `dr-final` | Before, four runs | The aim alone, one run | Both, two runs |
|---|---|---|---|
| Squish cancels, each replayed on the game | 192, 104, 89, 104 | 212 | 175, 121 |
| Of them the dive recover's (lineages) | 85 (34), 25 (14), 16 (8), 30 (13) | 80 (32) | 112 (33), 43 (27) |
| Frame advances, billions | 1.361, 1.349, 1.340, 1.363 | 1.063 | 1.088, 1.097 |
| Saves, millions | 91.4, 88.0, 91.4, 94.4 | 83.7 | 83.3, 80.8 |
| Loads, millions | 626.8, 613.5, 611.7, 632.9 | 414.2 | 433.2, 437.5 |
| Blocks, millions | 3.20, 3.09, 3.00, 3.01 | 1.90 | 2.26, 2.25 |
| Scripts, millions | 30.1, 30.0, 29.7, 29.2 | 26.2 | 27.0, 27.4 |

The same shots now take a fifth fewer frame advances and a third fewer loads, and make a
quarter fewer blocks. Fewer rollouts land where nothing can come of them, and their falls
are what filled the table. The dive recover's squish cancels come from 27 to 33 lineages a
run, where they came from 8 to 34. The whole count stays within what it differs by between
runs.

| The +x edge, from the 1,000 crossings of `dr` (the stage of 2026-11-23) | Before | Both, the dive drawn | Both, the dive not drawn |
|---|---|---|---|
| Squish cancels, each replayed on the game | 4,380 | 1,363 | 4,523 |
| Of them the dive recover's | 0 | 0 | 0 |
| Frame advances, billions | 1.188 | 1.661 | 1.152 |
| Saves, millions | 79.9 | 89.6 | 81.6 |
| Loads, millions | 538.2 | 869.9 | 517.8 |
| Blocks, millions | 2.90 | 4.84 | 2.60 |
| Scripts, millions | 32.7 | 38.2 | 32.4 |

From these hand-overs the dive recover now lands: 16,060 landing stops in the run with the
dive drawn, where its rollouts used to fly past the edge. It is still not caught. The tilt
along the +x edge is too small for it there, and its falls take the brake's place in the
table. No stage starts from these hand-overs any more; the table is what the two fixes
did from them.

| The +x edge (`ending-uscz`), from the 85 crossings of one run of `dr-final-uscz` | Two runs |
|---|---|
| Squish cancels, each replayed on the game | 600, 233 |
| Of them the dive recover's (lineages) | 77 (32), 52 (21) |
| Frame advances, billions | 1.526, 1.543 |
| Saves, millions | 92.3, 86.7 |
| Loads, millions | 696.0, 695.6 |
| Blocks, millions | 4.14, 4.12 |
| Scripts, millions | 36.5, 36.2 |

`dr-final-uscz` itself, two runs of 200,000 shots from the same 100 hand-overs: 85 and 78
crossings, all in its one cell; 0.412 billion frame advances each, 57.1 and 55.7 million
saves, 96.3 and 96.6 million loads, 155 and 152 seconds.

Not run: the perf suite, none of whose tiers runs these stages (Tier D's workloads are
`tilt-target` stages), and the full pipeline from its first stage.

## 2026-11-23: the ending's run aims at the catch it can reach, and a second ending off the +x edge (ROADMAP 4.27)

Not a framework change; the ending's script and the pipeline's config. Two changes to
what a full run does.

The run's aim. `RUN_TO_EDGE`, the brake's way to the squish edge, aimed every draw at the
middle of the catch's window on the latest face the squish cancel allows. Half its draws
now aim at the window on the face the catch is expected on if Mario goes to the edge at
once, at a spot drawn across it. While he is on the platform the edge sinks at its corner
end, so that window lies nearer the corner.

A second ending. The committed config has a new last stage, `ending-uscz`: the same search
from the `dr` stage's own crossings, toward corner 2, with the z-aligned +x edge as the
squish edge. The stage `ending` is as it was (the +z edge, from the final oscillation
stage's crossings). A full run of the pipeline is one stage longer, about eight minutes.

Measured as the ending alone on the corner resource, 16 threads, not deterministic, no
viewer, no exported movies, from one run's kept solutions of 2026-11-23: the 100 hand-overs
of its `dr-final` for the +z edge, the 1,000 of its `dr` for the +x edge. The runs shared
the machine in pairs, so the wall times are comparable only within a row's pair.

| The +z edge (`ending`), 500,000 shots | Latest face only, before | Half the draws earlier, after |
|---|---|---|
| Squish cancels, each replayed on the game | 87, 192, 104 | 89, 104 |
| Frame advances, billions | 1.387, 1.361, 1.349 | 1.340, 1.363 |
| Saves, millions | 83.6, 91.4, 88.0 | 91.4, 94.4 |
| Loads, millions | 628.7, 626.8, 613.5 | 611.7, 632.9 |
| Blocks, millions | 3.15, 3.20, 3.09 | 3.00, 3.01 |
| Scripts, millions | 30.2, 30.1, 30.0 | 29.7, 29.2 |

No difference these runs can show on the +z edge: a count there differs by more than twice
between runs of one binary.

| The +x edge, to 1,000 squish cancels (the cap) | Latest face only, before | Half the draws earlier, after |
|---|---|---|
| Shots | 206,465 and 184,407 | 97,861 and 76,945 |
| Frame advances, millions | 474 and 413 | 223 and 176 |
| Saves, millions | 37.5 and 34.0 | 20.6 and 15.1 |
| Loads, millions | 212.6 and 181.2 | 96.4 and 74.2 |
| Blocks, millions | 1.46 and 1.25 | 0.90 and 0.75 |
| Scripts, millions | 17.0 and 15.7 | 10.5 and 8.9 |
| Wall time (each pair side by side) | 219 and 178 s | 93 and 90 s |

On the +x edge the earlier aim reaches the same count in under half the work.

The new stage whole, 500,000 shots with the aim as it now is: 4,380 and 3,654 squish
cancels, every one replayed on the game (the second run is the committed config's stage
as written). Frame advances 1.188 and 1.194 billion, saves 79.9 and 81.3 million, loads
538 and 548 million, 2.90 and 2.86 million blocks, 32.7 and 32.5 million scripts, 500 and
461 s. That is the work of a run of `ending`, for about 30 times the squish cancels.

Each solution also records more (Mario on the frame before the squish, and the frames of
tilt it had to spare), worked out once per solution, not per frame. The air model plays a
fall now; only a test calls that so far.

Not run: the perf suite, none of whose tiers runs this stage.

## 2026-11-23: the ending's band filter is off in the committed config (ROADMAP 4.11)

Not a framework change; the ending's config and its default. `landingBand` decides
whether a dive is taken only where a rollout can keep the band, the 4 units above the top
within which the pyramid stays Mario's platform. It was on since the entry of 2026-11-22
below, as a share of 1. On this setup no dive passes then, so the ending had no dive
recover. It is now off, in the committed config and as the stage's default: a dive is
taken wherever its rollout lands in reach. The maintainer's reason: the dive recover's
solutions are crucial, and the goal is to explore the full range of states that are
possible for squish cancels, not to optimize for any one kind of solution.

The setting is a boolean since the same day. It had been a share from 0 to 1, and only 0
and 1 were measured since the entry of 2026-11-22. In the tables here and below, 1 is its
true and 0 its false. The dive no longer draws a random number for it, so a deterministic
run of the ending from a seed differs from one before this change, under the same rules.
The runs below were made before that last change, with the share at 0 and 1. The band
case of `bitfs-turn --test` runs the boolean both ways from the fourth example's last
crossing: with it off, 12 of 13 landings come from a flight above the band; with it on,
none of 7.

Measured as the `ending` stage alone on the corner resource, 16 threads, not deterministic,
no viewer, 500,000 shots, from the 100 hand-overs of the maintainer's run of 2026-11-21.
These are the runs of the entry below, all with its two moves, six with the setting at 1
and three with it at 0, and then two more of each with the committed build: the two
settings in turn, each run with the machine to itself. The wall times are of those four.
A lineage is counted by the inputs up to the departure, so squish cancels that differ
only in the fall are one.

| The ending stage, 500,000 shots | `landingBand` on (1), before | `landingBand` off (0), after |
|---|---|---|
| Squish cancels, each replayed on the game | 149, 256, 98, 144, 223, 216, 136, 128 | 96, 119, 63, 88, 108 |
| By the dive recover | none | 24, 22, 20, 30, 23 |
| Dive recover lineages that reach one | none | 12, 10, 9, 17, 14 |
| Brake lineages that reach one | 61, 59, 55, 60, 87, 56, 63, 70 | 21, 43, 21, 41, 26 |
| Normals at the squish cancel, all runs together | 4 | 10 |
| Frame advances, billions | 1.010 to 1.035 | 1.322 to 1.362 |
| Saves, millions | 77.4 to 86.6 | 87.8 to 94.7 |
| Loads, millions | 381.5 to 404.2 | 607.1 to 639.3 |
| Blocks, millions | 1.46 to 1.55 | 3.06 to 3.17 |
| Scripts, millions | 24.2 to 24.9 | 29.3 to 30.1 |
| Wall time, the last two runs of each | 337, 327 s | 483, 479 s |

What the setting buys is the range of states. Take the pyramid's normal on the frame of
the probe, to three decimals. With the filter on, the squish cancels of all eight runs have
four normals between them: x from -0.337 to -0.307, with z at -0.208 or -0.218. They are
the brake's and the run-off's. With the filter off the brake reaches the same four, and
the dive recover reaches six more that no other approach does: x from -0.287 to -0.217,
with z from -0.218 to -0.238. Three of the six came in every run. The dive recover's
squish cancels are all probed 7 frames after the departure, where the brake's are probed
after 5 or 6 (after 7 in three of 1,661).

What it costs is the search's work. A run takes about 45% more time, 481 s against 332 s,
advances about 30% more frames and holds twice the blocks. The dive recover's falls take
half of the blocks, so the brake reaches a squish cancel from about half as many
lineages, and a run finds fewer squish cancels in all: 63 to 119 against 98 to 256. The
runs with the filter on took 366 to 382 s earlier the same night (the entry below) and
327 and 337 s here, so only runs taken in turn compare.

## 2026-11-23: the ending's low-speed departure and the hover in its fall (ROADMAP 4.11)

Not a framework change; the ending's script only. Every squish cancel the dive recover
made had one shape: a leave one to three frames after the landing at 8 a frame or less,
two hover frames, and the probe 7 frames after the departure. A hover is a frame in the
air with the pyramid Mario's platform again, on which it tilts toward him and not toward
flat. The stage reached that shape by chance. Its leaves from a stop took three frames or
more, so its dive recovers stood at the edge 5 to 8 frames, and its fall left out every
stick that put the pyramid under him. Two moves now aim at it. `LEAVE_SLOW` leaves a stop
at the squish edge as soon as the stop allows it: it plays 35 small sticks in the game
and keeps the one that takes Mario off the platform slowest. `FALL_TO_CATCH` takes its
first frames, none to two as drawn, as a hover where a stick gives one.

Measured as the `ending` stage alone on the corner resource, 16 threads, not deterministic,
no viewer, 500,000 shots, from the 100 hand-overs of the maintainer's run of 2026-11-21.
"Filter on" is `landingBand` 1, the committed value when these were run. No dive passes
under it on this setup, so the ending is the brake's and the run-off's. "Filter off" is
`landingBand` 0, the dive recover wherever its rollout lands in reach. "Before" is the
stage with the landing rule of the entry below.

| The ending stage, 500,000 shots | Filter on, before | Filter on, after | Filter off, before | Filter off, after |
|---|---|---|---|---|
| Squish cancels, each replayed on the game | 118, 85, 126, 176, 227, 142, 128, 150, 125 | 149, 256, 98, 144, 223, 216 | 78, 61 | 96, 119, 63 |
| By the dive recover | | | 6, 1 | 24, 22, 20 |
| Dive recover lineages that reach one | | | 5, 1 | 12, 10, 9 |
| By the brake | 116, 83, 123, 176, 220, 130, 123, 137, 122 | 138, 253, 97, 136, 221, 208 | 72, 60 | 66, 94, 42 |
| Brake lineages that reach one | 48, 42, 57, 76, 100, 53, 54, 67, 65 | 61, 59, 55, 60, 87, 56 | 39, 37 | 21, 43, 21 |
| Wall time with the machine to itself | 363, 370, 380 s | 370, 366, 382 s | 550 s | |
| Frame advances, billions | 1.032, 1.028, 1.016, 1.018, 1.033, 1.022, 1.026, 1.025, 1.018 | 1.025, 1.012, 1.027, 1.010, 1.017, 1.028 | 1.385, 1.384 | 1.322, 1.354, 1.362 |
| Saves, millions | 87.1, 87.3, 86.1, 79.9, 87.7, 86.8, 87.4, 79.2, 79.7 | 86.6, 85.4, 86.5, 77.4, 79.3, 80.6 | 93.9, 92.4 | 92.6, 94.7, 94.3 |
| Loads, millions | 401.3, 394.7, 388.9, 380.5, 397.6, 392.9, 394.6, 390.0, 383.5 | 394.5, 390.9, 396.1, 381.5, 383.5, 392.3 | 647.2, 646.6 | 607.1, 633.3, 639.3 |
| Blocks, millions | 1.55, 1.51, 1.50, 1.50, 1.57, 1.51, 1.52, 1.53, 1.51 | 1.52, 1.47, 1.52, 1.46, 1.48, 1.49 | 3.36, 3.24 | 3.06, 3.17, 3.17 |
| Scripts, millions | 24.9, 24.7, 24.5, 25.3, 24.7, 24.6, 24.5, 24.9, 24.9 | 24.9, 24.2, 24.3, 24.4, 24.8, 24.8 | 30.9, 30.2 | 29.8, 30.1, 29.8 |

The wall times are of runs that had the machine to themselves, three each way with the
filter on, before and after in turn. The other runs ran three at a time. The second run
of "Filter off, before" carried scratch counters.

With the filter on the moves cost nothing. The time is the same, 366 to 382 s against 363
to 380, and so are the frame advances, saves, loads, blocks and scripts. The squish
cancels average 181 against 142, with ranges that overlap as they do between runs of one
binary, and the brake's lineages are the same, 63 against 62.

With the filter off the dive recover reaches a squish cancel from about ten lineages a
run where it had five and one, and makes 20 to 24 squish cancels where it had 6 and 1.
The stage's own total there, 63 to 119, is under the filter's 98 to 256: the search
spends its shots on the dive recover's falls, 3.1 million blocks against 1.5 million, and
the brake's lineages fall to about half. The maintainer chose 0 the same day (the entry
above).

Scratch builds came first, with the filter off, three runs each. The slow leave alone gave
the dive recover 19, 24 and 24 squish cancels from 6, 4 and 4 lineages. With the hover in
the fall as well it gave 16, 30 and 188 from 13, 19 and 34.

## 2026-11-23: after the departure a landing ends the ending's lineage unless it is on a NUT spot (ROADMAP 4.11)

Not a framework change; the ending's script only. After the departure Mario often lands
back on the platform: the edge sweeps under a slow fall, and the game puts him on the top.
A landing starts the fall again from no vertical speed, and the tilt across the squish
edge does not last a second fall. Landed states were two thirds of the stage's states
after the departure, and none was ever caught. The stage's validation now keeps a landing
on its first frame only, and only where a neutral frame from it, played and reverted,
drops Mario with no step of his own: a NUT spot. A hover, a frame in the air with the
pyramid his platform, is not a landing and is kept. `NUT_LAND`'s touch down is held to
the same test.

Measured as the `ending` stage alone on the corner resource, 16 threads, not deterministic,
no viewer, 500,000 shots, from the 100 hand-overs of the maintainer's run of 2026-11-21.
"Before" is the stage with the dive's gate of the entry below, six runs. "First form" is
a rule that kept any landing a neutral frame left in the air again, three runs; it was
not kept.

| The ending stage, 500,000 shots | Before | After | First form |
|---|---|---|---|
| Squish cancels, each replayed on the game | 74, 78, 139, 80, 188, 118 | 118, 85, 126, 176, 227, 142, 128 | 140, 221, 165 |
| By the brake | 71, 75, 127, 79, 188, 118 | 116, 83, 123, 176, 220, 130, 123 | 131, 217, 163 |
| By the run straight off | 3, 3, 12, 1, 0, 0 | 2, 2, 3, 0, 7, 12, 5 | 9, 4, 2 |
| Brake lineages that reach one | 32, 41, 59, 43, 65, 56 | 48, 42, 57, 76, 100, 53, 54 | 68, 71, 56 |
| Catches by the brake | 463, 551, 705, 718, 999, 998 | 716, 879, 1,038, 1,363, 1,481, 1,092, 1,077 | 961, 1,165, 907 |
| States the validation passed with a landing behind them, one counted run | 4.2 million | 180 | 2.8 million |
| Moves drawn after the departure, one counted run | 14.1 million | 8.7 million | 12.3 million |
| Wall time with the machine to itself | 387, 390 s | 363 s | |
| Frame advances, billions | 1.145, 1.136, 1.145, 1.144, 1.146, 1.150 | 1.032, 1.028, 1.016, 1.018, 1.033, 1.022, 1.026 | 1.156, 1.164, 1.147 |
| Saves, millions | 90.9, 92.4, 85.0, 90.0, 92.8, 85.1 | 87.1, 87.3, 86.1, 79.9, 87.7, 86.8, 87.4 | 94.1, 94.2, 93.7 |
| Loads, millions | 487.3, 483.1, 481.0, 485.8, 490.0, 480.6 | 401.3, 394.7, 388.9, 380.5, 397.6, 392.9, 394.6 | 496.2, 501.7, 487.4 |
| Blocks, millions | 2.15, 2.14, 2.12, 2.11, 2.23, 2.16 | 1.55, 1.51, 1.50, 1.50, 1.57, 1.51, 1.52 | 1.96, 2.01, 1.94 |
| Scripts, millions | 26.0, 26.0, 26.0, 26.0, 26.3, 26.2 | 24.9, 24.7, 24.5, 25.3, 24.7, 24.6, 24.5 | 25.7, 25.7, 25.4 |

The time is given for the runs that had the machine to themselves; the others ran three at
a time and took 660 to 780 s. The counted runs carried scratch counters inside the moves
and the validation, taken out again.

The stage does less work and finds at least as much. A run takes 6 to 7% less time, with
10% fewer frame advances, 19% fewer loads and 29% fewer blocks. The rule's own cost is one
frame played and reverted for each landing it judges, about 350,000 a run. The squish
cancels average 143 a run against 113, the brake's lineages 61 against 49 and its catches
1,092 against 739; the ranges overlap, 85 to 227 against 74 to 188, as they do between
runs of one binary. The shots the search spent on landings go to falls that never came
back to the platform: the validation passed 3.3 million states of those in the counted
run where it had passed 2.2 to 2.5 million, with 4,301 catches among them where there
were 2,013 to 3,718.

The first form kept a landing whenever a neutral frame left Mario in the air again. Most
landings near the edge pass that: his own speed steps him off the frame after. 2.8 million
landed states still passed, none of them a catch, and the stage did the same work as
before. The test that tells a NUT spot from such a step is in the game's own order of a
frame (ROADMAP 4.11): on a NUT spot the fall's first step runs on the frame he drops, so
that frame ends with a vertical speed below zero.

## 2026-11-22: the ending's dive is taken only where its rollout keeps the band (ROADMAP 4.11)

Not a framework change; the ending's script only. A rollout that flies more than 4 units
above the pyramid's top loses the pyramid as Mario's platform, and the tilt then falls a
step a frame on both axes. The dive's gate asked only that some rollout lands in reach, and
the falls after landings from above the band were over half of a run's rows for a handful
of catches. `landingBand` is now the share of dives that are taken only where the stage's
air model finds a stick whose held flight keeps the band on every frame and lands in
reach. The committed config has it at 1. The rollout's two moves take only the band's
flights wherever one exists and no longer draw for it.

Measured as the `ending` stage alone on the corner resource, 16 threads, not deterministic,
no viewer, 500,000 shots, from the 100 hand-overs of the maintainer's run of 2026-11-21
(the committed corner 3 configuration): the binary before the change with the share at
0.5 and the binary after it with the share at 1, in turn, four runs each. The third column
is one more run of the changed code, the one that carried a count inside the gate. The
fourth is the binary before the change with the dive recover switched off by its weight
(`"dive": 0`).

| The ending stage, 500,000 shots | Before | After | After, the run with the count | Before, dive weight 0 |
|---|---|---|---|---|
| Squish cancels, each replayed on the game | 120, 93, 53, 98 | 74, 78, 139, 80 | 188 | 130, 70 |
| By the brake | 112, 91, 46, 95 | 71, 75, 127, 79 | 188 | 117, 69 |
| By the run straight off | 8, 2, 3, 3 | 3, 3, 12, 1 | 0 | 13, 1 |
| By the dive recover | 0, 0, 4, 0 | 0, 0, 0, 0 | 0 | 0, 0 |
| Brake lineages that reach one | 39, 40, 23, 31 | 32, 41, 59, 43 | 65 | 59, 32 |
| Catches by the brake | 580, 299, 374, 309 | 463, 551, 705, 718 | 999 | 957, 723 |
| Catches by the dive recover | 1, 37, 8, 103 | 0, 0, 0, 0 | 0 | 0, 0 |
| Dive slides | 5,852, 5,810, 5,786, 5,954 | 0, 0, 0, 0 | 0 | 0, 0 |
| Dive recover landing stops | 2,501, 2,556, 2,502, 2,286 | 0, 0, 0, 0 | 0 | 0, 0 |
| CSV rows of the brake, thousands | 263, 242, 248, 266 | 378, 370, 367, 368 | 388 | 382, 385 |
| CSV rows of the run straight off, thousands | 52, 50, 52, 53 | 62, 62, 63, 63 | 64 | 65, 66 |
| CSV rows of the dive recover, thousands | 421, 469, 463, 414 | 0, 0, 0, 0 | 0 | 0, 0 |
| Wall time with the machine to itself | 444 s | 387, 390 s | | |
| Frame advances, billions | 1.305, 1.306, 1.292, 1.307 | 1.145, 1.136, 1.145, 1.144 | 1.146 | 1.142, 1.143 |
| Saves, millions | 85.9, 86.9, 85.2, 85.9 | 90.9, 92.4, 85.0, 90.0 | 92.8 | 94.5, 89.2 |
| Loads, millions | 564.9, 569.4, 562.9, 569.5 | 487.3, 483.1, 481.0, 485.8 | 490.0 | 487.0, 477.5 |
| Blocks, millions | 3.90, 4.05, 4.08, 3.89 | 2.15, 2.14, 2.12, 2.11 | 2.23 | 2.19, 2.20 |
| Scripts, millions | 33.0, 33.4, 33.7, 32.9 | 26.0, 26.0, 26.0, 26.0 | 26.3 | 26.6, 27.0 |

A lineage is counted by the inputs up to the departure, so two squish cancels that differ
only in the fall are one. The wall time is given for the first run before and the first
and third after; the other runs shared the machine with a build or with another run, and
took 478 to 731 s. The unchanged ending's run in the steering entry below ("Before, 0.5
again") took 436 s.

From these hand-overs no dive passes the gate, so with the share at 1 the ending here has
no dive recover. The count: in 500,000 shots the dive's move began 93,128 times and
finished its turn with the dive's 29 and the edge in reach 56,401 times. For 16,661 of
those some rollout lands in reach, which is what the gate asked before. For none does one
keep the band as well: of the 41,184 dives that land on their own frame, the rollout's
first frame ends 4 to 10 units above the top with the stick that keeps it lowest, 5 to 7
for nine in ten, where the band is under 4.

The stage does less work for the same result. The time is 12 to 13% less, with 12% fewer
frame advances and 46% fewer blocks. The rows the dive recover wrote, over 400,000 a run, are
gone, and the brake's are up by nearly half. The squish cancels are the same within what
runs differ by: 53 to 120 before, 74 to 188 after. The dive recover's own were 4 in one
run of the four before, one lineage, and none in the others. Switching the dive recover
off by its weight gives the same work and the same counts as the gate does, so the dives
that are tried and refused cost nothing that shows. ROADMAP 4.11 has the rest: the same
rule on the fourth example's hand-over, where the dive recover stays and flies in the
band, and what the catches of these runs show about which catch is cancelled.

## 2026-11-22: the dr stage keeps only turnarounds that are uphill on every frame (ROADMAP 4.26)

Not a framework change; the oscillation stage's script and its metric script only. A
turnaround takes 4 of speed a frame, and the slope takes about 0.9 more while Mario faces
uphill and gives 0.9 back while he faces downhill. His facing is fixed while he slows and
the pyramid keeps tilting under him, so a turnaround that began uphill can come to face
downhill, and then it lasts up to three frames longer. The stage's rule against that read
one frame only, and the turnaround's move plays the whole turnaround, so the rule saw
almost none of them. The metric script now carries the answer from frame to frame
(`turnaroundUphill`), the stage refuses a turnaround that is not uphill throughout, and
the draw offers a later oscillation's turnaround only after a frame that ran uphill,
whatever the weights. The first oscillation is free of the rule, as before.

Measured on the committed configuration (corner 3): the `dr` and `dr-final` stages on the
corner resource from the same fixer solution, 16 threads, not deterministic, no viewer,
four runs before and four after (seeds 6, 7, 8 and 6 again, before and after in turn).
Every solution was then replayed on the game and its last turnaround read frame by frame.

| | Before | After |
|---|---|---|
| `dr`: wall time | 24.0, 25.7, 28.6, 27.6 s | 27.2, 23.5, 27.4, 24.1 s |
| `dr`: frame advances | 50.3, 51.4, 60.4, 55.7 million | 55.1, 48.5, 57.7, 49.5 million |
| `dr`: solutions of oscillations 2 to 5 from a turnaround with a downhill frame, of 4,000 a run | 116, 150, 262, 101 | 0, 0, 0, 0 |
| `dr-final`: wall time | 323.7, 346.4, 341.8, 335.9 s | 350.1, 346.5, 342.3, 346.4 s |
| `dr-final`: frame advances | 878.8, 892.7, 889.3, 883.5 million | 859.9, 892.5, 887.2, 884.2 million |
| `dr-final`: saves | 87.4, 80.9, 81.1, 83.9 million | 83.0, 81.5, 82.6, 84.5 million |
| `dr-final`: loads | 298.6, 300.1, 298.6, 300.4 million | 291.6, 300.3, 298.8, 303.7 million |
| `dr-final`: blocks | 4.92, 4.97, 4.91, 5.04 million | 4.66, 4.97, 4.89, 5.06 million |
| `dr-final`: scripts | 89.1, 89.9, 89.2, 88.7 million | 86.7, 89.0, 88.9, 90.2 million |
| `dr-final`: crossings found in 200,000 shots | 385, 410, 385, 412 | 353, 373, 374, 454 |
| Of them, from a turnaround with a downhill frame | 48, 67, 55, 46 | 0, 0, 0, 0 |
| The 100 hand-overs: from such a turnaround | 1, 2, 0, 0 | 0, 0, 0, 0 |
| The 100 hand-overs: median crossing speed | 32.96, 33.11, 33.20, 33.16 | 33.07, 33.49, 33.40, 33.09 |
| The 100 hand-overs: fastest crossing | 35.80, 36.28, 35.79, 35.86 | 35.71, 35.83, 36.52, 35.74 |
| The 100 hand-overs: probed run, median | 36.55, 36.72, 36.60, 36.57 | 36.47, 36.68, 36.89, 36.47 |
| The 100 hand-overs: probed run, fastest | 38.46, 39.02, 39.14, 39.07 | 38.74, 39.06, 39.21, 39.08 |

Before, 4% of the `dr` stage's solutions and 14% of the final oscillation's came from a
turnaround with a downhill frame; they are the slow ones, so only 3 of the 400 hand-overs
did. After, none does, and the hand-overs' speed is the same. The final oscillation does
the same work: 886 million frame advances on average before and 881 million after. Its
wall time is 337 s on average before and 346 s after. The runs before took 324 to 346 s
and the runs after 342 to 350 s, and two of the four pairs are within half a second, so
the 3% between the averages is inside what runs of one binary differ by. The run below,
which does identical work in both binaries, took 125.1 s and 124.4 s.

The first oscillation is unchanged. The `dr` stage's leg and its first oscillation's pass
(20,000 shots), run deterministically with the cost model off by the binary before the
change and after it, gave the same counts and solution files that are byte for byte the
same: 1,000 solutions in 34 shots, 9,895 blocks and 43,187 scripts for the leg; 21
solutions, 29,989 blocks and 1,097,393 scripts for the first oscillation; 71,132,572 frame
advances, 20,067 saves and 3,535,370 loads in all.

One oscillation from a crossing of the southwest example, the searches of 2026-11-21 run
again (2,000 shots, one thread, deterministic, on the game, the conservation check off;
counts summed over the seeds). "Downhill" is a turnaround with a downhill frame, or one
begun after a frame that gained speed.

| | Before | After |
|---|---|---|
| Committed weights, fifth crossing, seeds 6 to 8: turnarounds, downhill | 113, 8 | 101, 0 |
| Crossings, from downhill turnarounds | 2,297, 210 | 1,581, 0 |
| Solutions; the fastest crossing the rules keep | 166; 29.91 | 173; 29.95 |
| Scripts, frame advances | 1.91, 41.9 million | 1.76, 38.4 million |
| Committed weights, seventh crossing, seeds 6 to 8: turnarounds, downhill | 253, 19 | 247, 0 |
| Crossings, from downhill turnarounds | 4,051, 246 | 4,092, 0 |
| Solutions; the fastest crossing the rules keep | 276; 31.06 | 281; 29.94 |
| Scripts, frame advances | 2.29, 51.4 million | 2.34, 51.9 million |
| Turnaround moves the rule refuses, both crossings | | 3,126 of 114,475 |
| Weights before the example moves, seventh crossing, seeds 6 to 8: turnarounds, downhill | 63, 21 | 44, 0 |
| Crossings, from downhill turnarounds | 14,052, 4,880 | 10,172, 0 |
| Weights before the example moves, fifth crossing, seeds 6 to 16: solutions | 370 | 429 |
| Crossings the rules keep, a seed's least and most | 3,099; 22 and 737 | 3,562; 0 and 621 |

The committed weights are lead run 6, turnaround 2, run up the axis 12, face down slope
0.67 and keep facing 0.4; the weights before the example moves are lead run 18, probe run
4, uphill turn 1, turnaround 1 and targeted oscillation 4. The binary before the change
gave the numbers of 2026-11-21 again exactly (from the seventh crossing with the earlier
weights and seed 6: 7 of 20 turnarounds downhill, 1,003 of 4,179 crossings). The crossings
from a downhill turnaround reach 28.4 at best; the uphill ones reach 29.8 to 31.1, and the
two over 31 before came from turnarounds that were uphill throughout, so the rule keeps
such a crossing and the runs after did not find one. For the earlier weights the draw
changed as well as the rule, and three seeds from the fifth crossing first said 143
solutions before and 63 after; eight more seeds reversed it. A count from a few seeds of
this search says nothing (docs/tasing.md, "Pitfalls").

## 2026-11-22: the ending's dive recover steered for the fewest frames above the band, tried and taken out (ROADMAP 4.11)

Not a framework change, and not kept: the ending's script only, measured and put back as it
was. A rollout that flies more than 4 units above the pyramid's top loses the pyramid as
Mario's platform, and on each such frame the tilt falls 0.02 where it would have held. The
`landingBand` share of the recover's moves takes only sticks whose flight has no such frame
and fails where there is none, which is nearly every dive. The change counted those frames
for each stick (`HeldLanding`) and had that share take the sticks with the fewest.

Measured as the `ending` stage alone on the corner resource, 16 threads, not deterministic,
no viewer, 500,000 shots, from the 100 hand-overs of the maintainer's run of 2026-11-21
(the committed corner 3 configuration), one run each. The first column is that run's own
ending, whose times were not kept.

| The ending stage, 500,000 shots | Before, `landingBand` 0.5 (the maintainer's run) | Before, 0.5 again | Before, 0 | After, 0.5 | After, 1 |
|---|---|---|---|---|---|
| Dive recover landing stops | 2,547 | 2,498 | 7,281 | 5,668 | 3,897 |
| Of them, three frames or fewer above the band | 4.9% | 5.1% | 4.7% | 15.1% | 39.5% |
| Of them, two frames or fewer | 0.2% | 0.2% | 0.0% | 0.2% | 0.7% |
| Catches: brake, run straight off, dive recover | 716, 43, 26 | 231, 14, 29 | 211, 3, 21 | 357, 7, 125 | 359, 4, 7 |
| Squish cancels: brake, run straight off, dive recover | 82, 36, 3 | 32, 11, 3 | 39, 2, 11 | 70, 0, 0 | 25, 0, 1 |
| Squish cancels in all, each replayed on the game | 121 | 46 | 52 | 70 | 26 |
| Wall time | | 436 s | 520 s | 477 s | 474 s |
| Frame advances | | 1.294 billion | 1.449 billion | 1.404 billion | 1.368 billion |
| Saves, loads | | 84.4, 558.6 million | 86.9, 659.4 million | 84.8, 627.0 million | 86.9, 603.8 million |
| Blocks, scripts | | 3.75, 32.3 million | 5.26, 37.7 million | 4.94, 36.6 million | 4.46, 34.9 million |

The landings keep more tilt, which is what the change was for, and nothing follows from it.
The dive recover's squish cancels are 3 and 3 before and 0 and 1 after, and each count is
one lineage, one dive and one leave with the fall's last frames a few units apart; the 11
with `landingBand` at 0 are one lineage as well. The stage's squish cancels in all are
within what two runs of the same binary differ by (121 and 46). The time is 9% more,
because the share of moves that used to fail now lands: twice the landing stops with the
share at 0.5, and the lineages after them. A change that costs time and gives nothing is a
regression, so it was taken out. ROADMAP 4.11 has what the runs show about where a dive
recover's catch cancels and why the rollout's first two air frames stay above the band.

## 2026-11-21: the dr stage's run up the axis, turnaround facing down the slope and kept facing (ROADMAP 4.12)

Not a framework change; the dr stage's script only. Three one-frame moves (the config's
`runUpAxis`, `faceDownSlope` and `keepFacing` weights, 0 by default) let the search draw
three things the example movies do in an oscillation and the stage's moves could not. The
run out is what Mario does from a crossing to
his turnaround, the way back from the turnaround to the next crossing. `RunUpAxis_1f` is a
frame of the run out up the slope, along the axis whose tilt has to flatten;
`FaceDownSlope_1f` is the frame a turnaround stops on, with the stick just past the game's
held-back angle on the downhill side; `KeepFacing_1f` is a frame of the way back that does
not turn. With the first on, the uphill-turn phase draws by the config's weights, and its
turnaround begins only after a frame that ran uphill.

With the three weights at 0 the stage is unchanged. The same configuration, run
deterministically with the cost model off by the binary before the change and after it,
gave the same solutions, shots, blocks, scripts, frame advances, saves and loads in every
pass of both oscillation stages (`dr`: 319,761,436 frame advances, 18,100 saves and
13,370,600 loads; `dr-final`: 171,093,603, 6,018 and 6,576,485), and solution files that
are byte for byte the same.

Measured as the `are-fix`, `dr` and `dr-final` stages on the corner resource (16 threads,
not deterministic, no viewer) with the corner 3 configuration, which this change commits
as `config.json`: the oscillations in corner 3, the `dr` stage's tilt window 0.61 to 0.63, the `dr-final`
stage's 0.65 to 0.67 with an axis difference of 0.3, 20,000 shots a `dr` pass and 200,000
for `dr-final`. Then the `ending` stage from each run's 100 hand-overs: 500,000 shots, the
squish over the +z edge, no target normal. The same binary with the weights that
configuration had (lead run 18, probe run 4, uphill turn 1, turnaround 1, targeted
oscillation 4) and with the new ones (lead run 6, turnaround 2, run up the axis 12, face
down slope 0.67, keep facing 0.4, the other three 0), seeds 6, 7 and 8 in that order.

| | The weights before | The new weights |
|---|---|---|
| `dr`, oscillations 2 to 4: solutions in a pass | 66 to 977, in all 20,000 shots | 1,000 each, the pass's cap, in 660 to 1,480 shots |
| `dr`, its last pass (oscillation 5): solutions | 1, 0, 0 in 20,000 shots | 1,000 each, in 7,111, 5,811 and 5,073 shots |
| `dr`: hand-overs | 1; 123 and 139 from earlier passes, by the fallback | 1,000 each |
| `dr`: the hand-overs' crossing speed, fastest | 26.1, 23.5, 23.6 | 36.1, 35.7, 35.6 |
| `dr`: the same, median | 26.1, 19.3, 18.7 | 29.3, 29.5, 29.2 |
| `dr`: wall time | 61.5, 58.4, 58.3 s | 30.9, 29.8, 27.8 s |
| `dr`: frame advances | 163.9, 164.0, 159.9 million | 60.6, 58.7, 52.6 million |
| `dr-final`: crossings found in 200,000 shots | 231, 209, 205 | 457, 390, 413 |
| `dr-final`: its 100 hand-overs' crossing speed, fastest | 29.4, 29.4, 28.2 | 35.8, 36.3, 35.8 |
| `dr-final`: the same, median | 24.9, 24.9, 23.3 | 33.4, 33.0, 33.0 |
| `dr-final`: the same, slowest | 15.3, 14.0, 14.4 | 26.2, 26.4, 25.9 |
| `dr-final`: wall time | 118.7, 125.9, 118.9 s | 347.1, 362.6, 356.6 s |
| `dr-final`: frame advances | 337.0, 354.9, 332.1 million | 884.3, 876.2, 888.8 million |
| `dr-final`: blocks, scripts | 0.26 to 0.61 million, 12.0 to 18.4 million | 5.0 to 5.3 million, 89.9 to 91.1 million |
| `ending`: squish cancels in 500,000 shots | 0, 0, 0 | 40, 43, 50, all replayed on the game |
| `ending`: wall time | 352.7, 313.4, 282.5 s | 505.5, 527.9, 514.5 s |
| `ending`: frame advances | 0.91, 0.84, 0.77 billion | 1.29, 1.33, 1.32 billion |
| `ending`: blocks, scripts | 1.3 to 1.7 million, 23.2 to 24.7 million | 4.0 to 4.1 million, 33.2 to 33.7 million |

Every hand-over of every run replayed on the game and matched. The hand-overs' normals are
the same three cells before and after, (-0.18, -0.49) to (-0.16, -0.51), at a tilt of
0.665. The `dr` stage takes half the time, since its passes reach their cap of 1,000
solutions in a fraction of their shots. `dr-final` takes three times as long for the same
200,000 shots: with more states to continue from it makes ten to twenty times the blocks
and five to seven times the scripts. Both stages together took about 180 s before and 385 s
after.
The ending found no squish cancel from the slower hand-overs on any seed and 40 to 50 from
the faster ones, about half of them with the normal (-0.32, -0.21) at the squish. On the
faster hand-overs it takes about 1.6 times as long and makes two to three times the blocks.
The first of the three runs before (352.7 s) shared the machine with a test run, so its
time is high.

The same weights on the uscz setup, measured later the same day. The setup is the
`config.json` git had before this change (065470c: oscillations in corner 4, the `dr`
stage's last pass at a tilt of 0.59 or more, `dr-final` at 0.71 to 0.73 with 0.2 between
the axes, 20,000 shots a pass) with this change's ending settings. The weights it had (lead run 9, probe run 4,
uphill turn 1, turnaround 1) against the new ones, seeds 6, 7 and 8 in that order. Then,
on seeds 6 and 7 and from the same `dr` hand-overs, `dr-final` with its window lowered to
0.67 to 0.69, and the ending from each `dr-final`.

| | The weights before | The new weights |
|---|---|---|
| `dr`, oscillations 2 to 6: shots a pass took to its 1,000 solutions | 1,041 to 14,829 | 622 to 1,416 |
| `dr`: the fastest crossing a pass carries on, oscillations 2 to 6 | 27.6 to 31.6 | 31.0 to 35.9 |
| `dr`: its 1,000 hand-overs' crossing speed, fastest | 29.5, 31.6, 29.6 | 35.9, 35.1, 35.6 |
| `dr`: the same, median | 23.2, 24.1, 23.5 | 28.7, 29.1, 29.0 |
| `dr`: hand-overs at a tilt of 0.69 or more | 368, 107, 378 | 10, 0, 29 |
| `dr`: wall time | 45.0, 37.8, 58.2 s | 26.6, 28.8, 32.5 s |
| `dr`: frame advances | 94.0, 80.1, 126.8 million | 48.0, 51.8, 58.0 million |
| `dr-final` at 0.71 to 0.73: crossings found in 20,000 shots | 453, 394, 461 | 60, 31, 40 |
| `dr-final` at 0.71 to 0.73: the fastest of them | 28.5, 28.3, 28.2 | 30.6, 29.4, 28.1 |
| `dr-final` at 0.71 to 0.73: wall time | 29.4, 30.4, 31.3 s | 35.8, 36.3, 41.2 s |
| `dr-final` at 0.71 to 0.73: frame advances | 80.9, 84.1, 80.6 million | 98.5, 98.2, 99.6 million |
| `ending` from it, seeds 6 and 7: squish cancels | 1,000 in 482,524 shots; 233 in 500,000 | 677 and 30 in 500,000 |
| `dr-final` at 0.67 to 0.69, seeds 6 and 7: shots to its 1,000 crossings | 19,732 and 7,993 | 10,472 and 11,930 |
| `dr-final` at 0.67 to 0.69: its 100 hand-overs' crossing speed, fastest | 29.5 on both | 33.1, 33.0 |
| `dr-final` at 0.67 to 0.69: the same, median | 26.6 on both | 30.1, 29.2 |
| `ending` from it, seeds 6 and 7: squish cancels | 148 and 216 in 500,000 shots | 1,000 in 53,328 shots; 1,000 in 76,377 |

Every hand-over and every squish cancel replayed on the game and matched. The `dr` rows and
the `dr-final` rows at 0.71 to 0.73 ran alone, but for seed 8's `dr-final` with the new
weights (41.2 s), which ran beside a build. The endings and the runs at 0.67 to 0.69 shared
the machine with each other and with single-thread searches, so only their shots are given.

With the new weights `dr` reaches each pass's 1,000 solutions in fewer shots and takes about
two thirds of the time, as on corner 3. Its crossings are faster and at a lower tilt: an
oscillation made with the new moves gives up tilt for speed. So `dr-final`, asked for 0.71
to 0.73, finds about a tenth of the crossings, and the ending from them finds fewer squish
cancels on both seeds. Asked for 0.67 to 0.69, both weights give `dr-final` its 1,000
crossings, the new weights' about 3 faster. From the new weights' hand-overs the ending
reaches 1,000 squish cancels in 53,328 and 76,377 shots; from the others it finds 148 and
216 in 500,000. So the gain is the new moves at the tilt where they are fast, and not the
window alone. Those squish cancels are at a lower normal, (-0.18, 0.35) and (-0.19, 0.32
to 0.34) where the window of 0.71 to 0.73 gives (-0.16, 0.41) and (-0.17, 0.40), and they
come about 45 frames later in the movie, since an oscillation of the new moves is about
five frames longer (ROADMAP 4.12).

The stage is in no perf tier, so the suite was not run.

## 2026-11-20: the ending's fall to the catch, and what a fall can reach along the edge (ROADMAP 4.11)

Not a framework change; the ending's script only. Two changes, measured together. The rule
on where a fall's catch will come along the squish edge carried Mario by his velocity
alone; it now asks whether the catch's window is within what the air's controls can still
reach (`ReachAlongEdge`), so more departed states are kept. And a new move, `FALL_TO_CATCH`
(the config's `fallToCatch` weight), plays the whole fall: each frame it tries 17 sticks in
the game (eight directions from Mario's facing at two magnitudes, and neutral), and one more
frame for a stick the model calls a catch, to ask the game whether it squishes. So the move
costs about 17 loads and frame advances for each frame of the fall.

Measured as the ending stage alone on the corner resource (16 threads, not deterministic,
no viewer), one run each, the same configuration with the old and the new source file. The
workloads: the fourth example's own last crossing (the movie as the source, frame 4418,
its corner and edge; the corner's track platform left out, since it is moving by then and
the corner refuses it); the maintainer's uscz `dr-final` hand-over of 2026-10-20 (100
roots at a tilt of 0.69, the ending set to corner 1 and the z-aligned edge); and a
`dr-final` hand-over in corner 3 at a tilt of 0.685 (100 roots, the x-aligned edge).

| The ending stage | Shots | Before | After |
|---|---|---|---|
| From the fourth example's crossing: squish cancels | 100,000 | 0 | 13, all replayed on the game |
| Wall time | | 15.9 s | 40.6 s |
| Frame advances, saves, loads | | 38.8, 5.1 and 18.4 million | 104.8, 7.6 and 73.6 million |
| Blocks, scripts | | 638,322 and 7.74 million | 619,985 and 7.47 million |
| From the uscz hand-over of 2026-10-20: squish cancels | 100,000 | 23 | 245, all replayed on the game |
| Wall time | | 54.3 s | 76.0 s |
| Frame advances, saves, loads | | 157.5, 15.6 and 19.1 million | 215.3, 17.8 and 63.0 million |
| Blocks, scripts | | 654,899 and 10.68 million | 676,335 and 10.57 million |
| From the corner 3 hand-over at 0.685: squish cancels | 40,000 | 0 | 0 |
| Wall time | | 17.0 s | 21.6 s |
| Frame advances, saves, loads | | 48.1, 6.1 and 5.1 million | 56.9, 7.0 and 12.1 million |
| Blocks, scripts | | 183,966 and 5.10 million | 192,173 and 5.14 million |

A run takes 1.3 to 2.6 times as long as it did for the same shots, and finds squish
cancels where it found none or a tenth as many: on the uscz hand-over the rate went from
0.42 squish cancels a second to 3.2.
On the game itself (the fourth example's crossing, 20,000 shots, 16 copies of the DLL)
the same change went from no squish cancel in 53 s to 3 in 126 s; a load there costs
about 140 µs with 16 threads against 1.3 µs on the corner, and the move is mostly loads.
The hand-over at 0.685 has too little tilt for this edge whatever the fall does (ROADMAP
4.11). The stage is in no perf tier, so the suite was not run.

## 2026-10-21: the dr stage's targeted oscillation (ROADMAP 4.12)

Not a framework change; the dr stage's script only. A new move, `TargetCrossing` (the
config's `targetCrossing` weight, 0 in the committed config), plays the third example's
oscillation as one move: uphill along the minor axis to the center, the turnaround with the stick
at the point under the window's normal, the run back at it and then at the chord end, to the
crossing. Measured as the `dr-final` stage alone (50,000 shots, 16 threads on the corner
resource, not deterministic, no export) on the maintainer's `dr` hand-over of 2026-10-21
21:49, five seeds each, the same binary with the weight 0 and 4; the stage's time falls with
the move because its draws end their pellets' frames sooner.

| The dr-final stage, 50,000 shots, seeds 6 to 10 | Without the move | With it, first form | Second form | Third form | Fourth form | Fifth form (the code's) |
|---|---|---|---|---|---|---|
| Hand-overs (all five seeds) | 19 | 8 | 4 | 5 | 7 | 5 |
| Crossing speed, median | 22.2 | 17.8 | 22.1 | 21.0 | 15.7 | 20.8 |
| Wall time, median of a run | 26.5 s | 18.2 s | 19.0 s | 19.1 s | 17.9 s | 18.1 s |
| Frame advances, median of a run | 71.6 million | 50.5 million | 50.5 million | 52.0 million | 50.3 million | 50.8 million |

The forms are in ROADMAP 4.12 with the censuses of the third, fourth and fifth forms' draws.
The stage is in no perf tier, so the suite was not run.

## 2026-10-21: the ending's dive recover steered by the air model (ROADMAP 4.11)

Not a framework change; the ending's script only. The rollout's air frames were steered by
a compare of 33 yaws played in the game on every frame (33 loads and advances a frame,
with their saves). Each frame now plays 33 sticks in `BitfsScEndingMetrics::AirStep`, the
game's own arithmetic for the air over the pyramid, each held to the end of the flight,
and writes one frame in the game; the dive is taken only where that model lands the
rollout in reach. Measured as the ending stage alone on the maintainer's `dr-final`
hand-over of 2026-10-20, the committed settings (500,000 shots, 16 threads, not
deterministic, no export), one run each; the run before overlapped the run after for its
first minute, so its time is high if anything.

| The ending stage, 500,000 shots | Before | After | After, with `Quickturn`'s waiting frame | After, with the punch cancel and the landing zones | After, with the band required on every frame | After, with the band favored (half the moves) | After, with the dive in the air (the maintainer's roots of 2026-10-21) | After, the landing's window check gone (the same roots) | The same, on the maintainer's roots from the third example's crossing settings |
|---|---|---|---|---|---|---|---|---|---|
| Wall time | 222 s | 238 s | 207 s | 230 s | 211 s | 222 s | 244 s | 250 s | 195 s |
| Frame advances | 663.7 million | 673.2 million | 674.5 million | 683.9 million | 656.9 million | 674.6 million | 663.3 million | 668.9 million | 594.1 million |
| Saves | 66.8 million | 69.3 million | 69.0 million | 67.8 million | 67.0 million | 68.0 million | 60.1 million | 61.5 million | 63.4 million |
| Loads | 85.5 million | 91.5 million | 93.4 million | 97.1 million | 79.7 million | 92.2 million | 113.2 million | 115.2 million | 72.2 million |
| Dive recover landing stops | 17 | 227 | 358 | 157 | 0 | 67 | 3,802 | 6,256 | 0 |
| Dive recover departed rows | 12,291 | 77,530 | 83,919 | 85,530 | 0 | 52,541 | 305,056 | 321,011 | 0 |
| Squish cancels kept (all the brake's) | 55 | 35 | 15 | 158 | 7 | 3 | 222 | 126 | 0 |

The counts rise with the dive recover's lineages, six times as many, each a block and its
pellets; the squish cancel counts are inside the seeds' spread (the maintainer's run of the
day before kept 280 on the same settings). The third run has `Quickturn` giving a
landing stop its first frame, the fourth the punch cancel and the landing zones (ROADMAP
4.11, the same day), script changes with no cost of their own; the fourth's 158 squish
cancels against the third's 15 is the seeds' spread, both all the brake's. The fifth
requires the band on every frame of the flight, which no dive from these roots can keep
(ROADMAP 4.11): no dive recover ran, and the stage's work is the brake's alone. The sixth
is the committed form, the band favored by half the recover's moves (`landingBand`
0.5); its 3 squish cancels are the seeds' spread again. The seventh adds the dive in
the air (`AIR_DIVE`, a compare of seven sticks played in the game like the strain's) and
runs on the maintainer's faster roots of that evening, so its counts are not the earlier
runs' to compare; its loads rise with the compare's. The eighth takes the catch window off
the landing's judgment (ROADMAP 4.11: the third example lands below the window and reaches
it by the dive in the air) on the seventh's roots: twice the landings, from 173 to 302
along the edge, still no dive recover catch, and 126 squish cancels, the brake's, within
the seeds' spread. The ninth is the same build on the maintainer's roots from the third
example's crossing settings (tilt 0.717): no dive recover ran at all, the stage's work is
the brake's, and ROADMAP 4.11 has the census of the dive's refusals. A build and the test
suite ran beside the eighth and ninth, so their times are high if anything. The model's own
cost is in "outside the resource", 22.6% before and 23.7% after. The ending stage is in no
perf tier, so the suite was not run.

## 2026-10-19: the downhill look-ahead's frame takes a neutral written input, never the movie's (ROADMAP 4.12)

Not a framework change; the script only (`GetMinimumDownhillWalkingAngle`, the one-frame
look-ahead `RunDownhill` makes once a frame and the metric scripts once a crossing). Its
frame used to be advanced with the movie's input at that frame (`AdvanceFrameRead`). Both
committed movies carry eight junk frames after their content (A, B, START and the C buttons
at once), and the corner resource refuses the C buttons that turn or zoom the camera, so a
lineage that reached them ended the stage. The maintainer's choice: the script must work on
whatever a movie holds, so its frame is now its own, a neutral written input
(`AdvanceFrameWrite(Inputs(0, 0, 0))`), reverted with the child as before. A written frame
does more than a read: it records the input in the child's diff and clears the per-level
caches past the frame, then the same frame advance (no new allocation: the `DownhillAngle`
row's count is unchanged). It costs about 3% a call on the game's row and about 3% a frame
of the ending stage on the corner, both within the suite's gate.

The ending stage, Release, MSVC, 16 threads on the corner, the committed config from one
`dr-final` hand-over (the pipeline run under this change: `dr-final` 660 at oscillation 9),
500,000 shots, the executable before the change kept aside and the two run alternately,
three rounds (the search is not deterministic at 16 threads, so the work differs a little
between runs; the time per frame advance is the comparison):

| Round | Before: wall, frame advances, us a frame | After: wall, frame advances, us a frame |
|---|---|---|
| 1 | 249 s, 716.1 M, 0.348 | 262 s, 735.8 M, 0.356 |
| 2 | 246 s, 720.9 M, 0.341 | 255 s, 716.8 M, 0.356 |
| 3 | 251 s, 722.1 M, 0.348 | 252 s, 713.6 M, 0.353 |

About 3% a frame (2.4, 4.3 and 1.6), the price of a script that reads nothing it was not
given. The stage's counts are the search's own either way (297, 555 and 702 squish cancels
before; 228, 389 and 628 after; the whole run's 764). The perf suite's `DownhillAngle` row
(`scripts\perf.ps1 -Filter DownhillAngle`, 1,000 calls on the game, 3 iterations), the
reference binaries run in the same session: 21.2 ms to 21.8 ms (+3.0%; +2.6% against the
saved baseline), allocations 9,012 to 9,012, no gate tripped.

## 2026-10-17: the viewer's ranges follow the filter (ROADMAP 4.4)

Not a framework change; the viewer only (`analysis/visualizer.py`, README.md "The viewer").
The maintainer asked for a range column's "seen" to follow the filter. The least and
greatest value shown under a column's boxes are now over the rows that pass the filter on
every other column, the rule the counts use, where before they were over every row. The
parse loop updates every column's range from a row that passes every filter, as before,
and one column's from a row that fails that column's filter alone; a row that fails two
filters updates none. Measured as the headless render (`--once`) of the maintainer's
293,723-row ending CSV (25 columns, 8 of them counted), wall seconds, two rounds:

| Filter | Before | After |
|---|---|---|
| None | 4.02, 4.03 | 4.03, 4.03 |
| `MarioFSpd >= 10` | 3.37, 3.38 | 3.25, 3.22 |

## 2026-10-17: the corner's decomp copies build on GCC 14 (docs/compilers.md)

Not a change of what the corner does: three edits in its copies of the decomp, for GCC
14's `-Wmaybe-uninitialized` on the first pull request to build them with it
(docs/compilers.md, docs/decomp.md). `mtxf_copy` copies the matrix through `f32` pointers
instead of `u32` ones, the same 64-byte copy; `act_freefall`'s `animation` and
`act_crazy_box_bounce`'s `minSpeed` start at their first case's value, one store each.
The corner's state and every count are unchanged. Release, MSVC, tyler-desktop: the
binaries from before the edit kept aside and run alternately with the new ones in one
session, two rounds each, the corner family plain (`tasfw-perf
--benchmark_filter='^BM_BitfsCorner_'`, the DLL and the movie given through the
environment) and the one-off cost `test_bitfs_corner.cpp` prints:

| Row | Before (rounds 1, 2) | After (rounds 1, 2) |
|---|---|---|
| `BM_BitfsCorner_FrameAdvance` | 1.83, 1.78 us | 1.81, 1.87 us |
| `BM_BitfsCorner_SaveErase` | 0.714, 0.675 us | 0.677, 0.693 us |
| `BM_BitfsCorner_Load` | 0.681, 0.681 us | 0.678, 0.689 us |
| `BM_BitfsCorner_SaveFresh/200` | 11.6, 10.8 us | 11.1, 10.8 us; allocations 4.07 in both |
| `BM_BitfsCorner_Addr` | 7.04, 8.03 ns | 7.79, 7.71 ns |
| The test's one-off frame, save, load | 1.46, 0.71, 0.68 us; 1.43, 0.67, 0.63 us | 1.41, 0.70, 0.66 us; 1.42, 0.71, 0.69 us |

Every difference is inside the spread between one binary's own two rounds. Not run: the
perf suite (its committed corner baseline still records the state size from before the
pause, so its count gate flags that row whatever the change), and GCC locally (no
container; CI's ubuntu-24.04-gcc job is the check).

## 2026-10-13: the viewer's counts follow the filter (ROADMAP 4.4)

Not a framework change; the viewer only (`analysis/visualizer.py`, README.md "The viewer").
The maintainer asked for the filter panel's counts to follow the filter. A value's count
is now how many of its rows pass the filter on every other column. Before, the parse loop
counted every row, then stopped checking a row at the first filter it failed. Now it checks
every filter of a row before counting it. Measured as a full read of the maintainer's 388,845-row
ending CSV through `RunData.poll` (24 columns, 8 of them counted), CPU seconds, best of
three, two rounds with the build before and this one alternating:

| Filter | Before | After |
|---|---|---|
| None | 2.70, 2.62 | 2.75, 2.67 |
| `Phase in SWING AIR, MarioFSpd >= 20` | 2.67, 2.67 | 2.64, 2.66 |

About 2% more with no filter, and no change with one. Tier D's viewer workloads set no
filter. Their parse is a small part of the viewer's CPU (0.1 s of 3.3 s when the panel was
measured on 2026-10-03), so 2% of it is far below the 10% gate. Not run: the perf suite.

## 2026-10-13: a corner stage's movies are exported on the corner (ROADMAP 4.23)

The maintainer found the dr stage's rewind slow next to its oscillation passes. Timed
with temporary prints, Release, MSVC, the dr stage alone on the corner: gathering the
rewind's solutions is not what is slow. It takes 0.004 s for about 910 solutions from
the pools in memory, and 0.23 s when a resumed run reads them back from the pool files.
What is slow is replaying those solutions on one thread after the stage: the replay
check on the game, 2.2 s; on the corner, 0.3 s; and the movie export, 3.0 s, a second
replay on the game. `ExportSolutionSet` now replays on the stage's first resource, a
corner for a corner stage (for a game stage it was already that resource). The movies
are the same files: a movie holds only inputs, and the replay check before the export
keeps only the solutions that end in the same state on the game and on the corner, the
state the file's name is made of. Compared byte for byte on 915 movies.

| The dr stage resumed at oscillation 5, which finds nothing; the rewind hands on 915 | Before | After |
|---|---|---|
| The export | 3.15 s | 1.17 s |
| The stage | 7.6 s | 5.7 s |
| The movies | | identical, all 915 |

A corner stage that exports now counts the export's replay in the frame advances, saves
and loads it prints, about 190,000 frames for 915 solutions: the work moved from the
game, which those counts leave out, to a corner, which they include. No perf tier
exports, so no baseline moves. The game's replay check still runs on one thread (ROADMAP
4.23).

## 2026-10-13: the downhill look-ahead keeps its facing 64 units inside the downhill half (ROADMAP 4.11, 4.20)

`GetMinimumDownhillWalkingAngle` reported the facing at the very edge of the half in which
the game runs downhill: 0x3FFF from the floor's angle, one unit inside it. The top face is
two triangles whose normals the game's vertex rounding sets up to about 15 angle units
apart, and the stick a frame writes gives a facing a few units from the one asked for. So a
facing at the edge on the look-ahead's triangle was often outside it on the triangle under
the step, and the slope then took speed away instead of adding it. On the ending's run
from the maintainer's `dr-final` roots, half of the minimum-downhill steps were uphill:
0.5 of speed lost where 1.3 is gained. With the facing `DownhillMargin` (64 units, a third
of a degree) inside the half, none of 295 steps from the same state was. The oscillation
stage's swings use the same look-ahead.

| Measure | At the edge | 64 units inside |
|---|---|---|
| `bitfs-turn --test`, the every-corner case: first-oscillation solutions within 2,000 shots in corners 1 to 4 (cap 1,000) | 768, 530, 1,000, 772 (2026-10-12) | 1,000, 478, 749, 804 |
| The dr stage from the maintainer's `are-fix` rest, one run each, not deterministic: the fastest crossings of passes 1 to 3 | 27.1 to 27.9, 30.3 to 31.1, 29.4 to 29.8 | 27.1 to 27.9, 30.2 to 30.7, 28.1 to 29.2 |

Neither measure moves beyond one run's spread. No perf tier runs the look-ahead: Tier D's
stages are tilt-target ones, and Tier C runs frozen copies. So no baseline moves.

## 2026-10-13: the ending's dive recover as three moves; the viewer reads every row (ROADMAP 4.11)

The maintainer saw no dive recover in the viewer. It ran, but as one move from its turn to
its landing stop, and the search writes a row only where a move ends; and the viewer
skipped the rows the search forced, which most of the recover's landing rows were. The
recover is now three moves: `Dive` (the turn, the dive and the pause, ending on the
slide), `Rollout` (the press and the rollout's first frame) and `Landing` (the rest of the
flight, to a landing stop in reach). Every frame after the pause is steered by the same
compare as before, and each move's row is forced. `Sampled` is a checkbox column in every
tab of the viewer, which reads every row: the `sampledOnly` switch is gone from
`Visualization`, the pipeline's keys and the viewer. What the split costs: a shot that
starts from a slide or rollout block replays the steered rollout in every pellet, about
230 frames where an average pellet runs about 6.

The ending stage on the maintainer's `dr-final` roots, Release, MSVC, on the corner,
deterministic, 30,000 shots, the build before the split against the build with it:

| Seed | Frame advances | Loads | Blocks | Seconds | Solutions | Landing stops | Slide, rollout rows |
|---|---|---|---|---|---|---|---|
| 6 | 34.28 M, 33.73 M | 8.70 M, 8.35 M | 324 k, 375 k | 159.4, 147.6 | 58, 65 | 354, 380 | 278, 359 |
| 7 | 31.61 M, 32.54 M | 6.79 M, 7.43 M | 310 k, 319 k | 135.9, 136.3 | 126, 71 | 445, 327 | 249, 311 |
| 8 | 32.30 M, 34.03 M | 7.24 M, 8.48 M | 355 k, 346 k | 129.0, 121.2 | 69, 54 | 333, 400 | 248, 341 |
| 9 | 32.02 M, 33.91 M | 6.90 M, 8.65 M | 285 k, 350 k | 134.5, (194.9) | 147, 206 | 366, 419 | 263, 355 |
| total | 130.21 M, 134.22 M (+3.1%) | 29.63 M, 32.91 M (+11%) | 1,275 k, 1,391 k | 424, 405 (seeds 6 to 8) | 400, 396 | 1,498, 1,526 | |

Saves 16.15 M and 16.32 M (+1.1%). Seed 9's run of the split shared the machine with
builds, so its time is left out. The seeds' own spread, 58 to 147 solutions with the same
code, is wider than any difference the split makes. The viewer: a 300,000-row CSV of
numbers only, as Tier D's are, rendered headless (`--once`) five times by the committed
viewer and five by this one, alternating: a median of 2.47 and 2.50 seconds, Python's
start and the drawing included. The extra work is one more counted column per row. Not
run: the perf suite. None of its benchmark rows runs the ending, and Tier D's stages force
no rows, so its viewer reads the same rows as before; its viewer rows, which gate the
viewer's CPU, were not run with this change.

## 2026-10-12: the corner resource models the pause (ROADMAP 4.22)

`BitfsCorner` now freezes the level through a pause as the game does: START enters the
pause after that frame's update, and the three frames after it update neither the level
nor the camera while the controller is read, the animations advance and the timer runs on
(level_update.c's pause entry and `play_mode_paused` as members of `BitfsCornerGame`,
ingame_menu.c's pause menu as the pinned copy `decomp/ingame_menu.inc`). The dive recover's
pause buffer, which the ending stage's dive recover is made of, works on the corner from
here (ROADMAP 4.11). Per frame in normal play the cost is one branch on the play mode, the
pause press test (three loads) and the menu's render, two compares and a store. The play
mode and the menu's cursor join the state, 12 bytes at its end so that the fields before
keep their places: `stateBytes` 41,896 to 41,904, which the count gate flags by design and
the corner family's baseline is to be re-saved for (`perf.ps1 -Filter '^BM_BitfsCorner_'
-SaveBaseline`, additive). Release, MSVC on tyler-desktop, pinned, three processes, against
the previous commit's binary built in a scratch worktree and run in the same session as
the reference (`-Reference`), the fastest repetition of each:

| Row | Reference | Now | Delta |
|---|---|---|---|
| `BM_BitfsCorner_SaveErase` | 0.7 us | 0.7 us | +0.1% |
| `BM_BitfsCorner_SaveFresh/200` | 9.5 us | 9.6 us | +0.5% |
| `BM_BitfsCorner_Load` | 0.7 us | 0.6 us | -3.8% |
| `BM_BitfsCorner_Addr` | 7.4 ns | 6.7 ns | -10.7% (below the 1 ns gate) |
| `BM_BitfsCorner_FrameAdvance` (193-frame window) | 1.6 us | 1.7 us | +3.4%; the process-to-process spread of either binary is 1.63 to 1.75 us |
| `BM_BitfsCorner_ResidentPerSlot/100` | 0.9 ms | 1.0 ms | +5.8% (a row whose spread is 5 to 8%) |
| `BM_BitfsCorner_ResidentPerSlot/1000` | 10.7 ms | 10.7 ms | +0.4%; `stateBytes` 41,896 to 41,904 |
| `BM_BitfsCornerScaling_FrameAdvance` 1 / 2 / 4 / 8 / 16 threads | 1.7 / 1.7 / 1.7 / 1.7 / 2.1 us | 1.7 / 1.7 / 1.7 / 1.8 / 2.1 us | +1.3% to +3.4% |
| `BM_BitfsCornerScaling_SaveErase` 1 to 16 threads | 0.7 to 0.8 us | 0.7 to 0.8 us | -0.3% to -0.7% |

The parity harness's fuzz now presses a pause one frame in fifty and starts its generator
fresh each segment: the corner is exact against the game over a million frames with
37,522 START presses in 19 seconds, and with the bully on Mario with 36,728 in 21. The
ending stage on the corner, 50,000 shots from the day's dr roots: 23 seconds, 432,000
blocks, 9.0 million scripts, where the run before the pause was 21 seconds, 515,000 blocks
and 10.7 million scripts (a different search: the dive recover now lands and goes on).
## 2026-10-12: the dr stage's rewind hands on every solution at the exit tilt (ROADMAP 4.21)

The maintainer saw a run end at a failed fourth oscillation: the rewind took only the
roots the nearest right-direction pass had carried (`keepTop` of them) and only those at
the exit tilt (`minXzSum`, 0.69), and a lineage that had just reached the regime had
nothing at that tilt behind it. His decision: eligibility is the solution's (the exit
tilt and the step parity), the direction the pass's, and the tilt stays `minXzSum`.
Every pass now writes its whole pool beside its pass file
(`<stage>.oscillation<n>.pool.json`), and a pass that finds nothing hands on every
eligible solution from every earlier right-direction pass's pool, the rules applied by the
rewinding run. The dr stage, Release, MSVC, deterministic, seed 6, on the corner, the same
search as before to the block: the fifth oscillation finds nothing and the rewind hands
the ending 213 solutions from the third oscillation's pool of 589 (none of the first
oscillation's 1,000 are at the exit tilt), where it handed on 3 of the 10 carried roots
before; stage time 77.5 s against 84.3 s, within the run-to-run spread. The pool files
cost a write per pass (6 MB for a pool of 10,000 solutions). The stage's own test checks
the leg's pool file beside its pass file and the rewind reading it under the rewinding
run's rules.

## 2026-10-12: what the dr stage's leg hands to the first oscillation

Commit ad9901f (this morning) raised the dr stage's `maxSolutions` from 100 to 1,000
without saying so, and the leg, which hands on its whole pool, began starting the first
oscillation from 1,000 roots instead of up to 100. The maintainer read that as `keepTop`
no longer respected and asked for the ten fastest at every hand-over, the leg's included.
Measured, the dr stage, Release, MSVC, deterministic, seed 6, on the corner, with the
look-ahead fix below in, the leg's pool of 1,000 solutions (all at tilt 0.532, speed 17.50
to 18.96, the normal's direction from (-0.45, 0.08) to (-0.31, 0.22)):

| Leg hands on | Oscillation 1 | The run's passes after it |
|---|---|---|
| all 1,000 | 1,000 solutions in 1,975 shots | 1,000 / 589 / 180 / none at 5 |
| the 10 fastest (speed 18.92 to 18.96) | 0 in 2,000 shots, 616 blocks | |
| the first 10 found | 1,000 in 996 shots | 1,000 / 688 / 95 / none at 5 |
| 10 spread over the speed order | 1,000 in 1,642 shots | 1,000 / 548 / 171 / none at 5 |
| the fastest of each cell of the normal, up to 10 | 671 in 2,000 shots | 633 / 283 / none at 4 |

The ten fastest are one end of the chord (one cell of the normal), and the first
oscillation finds nothing from them; speed grows along the chord, so any choice that
prefers speed leans to that end. The same ten-fastest rule on master's code (a scratch
copy of master with the one trim added, on the game, deterministic, seed 6, from its own
fixer's solution): the leg finds the same 1,000 solutions in 165 shots, hands on the same
ten (speed 18.92 to 18.96), and oscillation 1 finds 0 in 2,000 shots, 581 blocks. So the
ten fastest from the leg have never produced a first oscillation; master's runs worked
because its leg handed on its whole pool, capped at 100. The maintainer's decision: the
leg hands on its whole pool at the cap of 1,000 (the first row of the table), and
`keepTop` trims the oscillation passes' output as it always did. `Stages.cpp` is back to
that; the cap stays 1,000.

## 2026-10-12: the downhill look-ahead reads Mario's floor after its frame, not before (ROADMAP 4.13)

The maintainer found the dr stage's oscillation passes failing after the stand-in's removal
below ("osc 1 now usually fails when it always succeeded before"; in seven runs the second
oscillation found nothing in six). The cause: `GetMinimumDownhillWalkingAngle` kept the
`Surface*` of Mario's floor across its frame and read the normal there. The game rebuilds
its surface pool every frame, and the pyramid's six surfaces move down six slots whenever
the other pyramid's collision unloads, at 1000 units from Mario, which is right where the
oscillations turn around; the kept pointer then pointed at a slot nothing reloaded, still
holding the normal before the step, where the stand-in had answered the normal after it
(169 of 196 stale answers in 1,000 shots of a deterministic run; 6 more were Mario crossing
to the top face's other triangle, 21 the surface's own rounding). The script now reads
Mario's floor again after the frame (docs/tasing.md, "Pitfalls"); the frozen Tier C copy
had the same edit.

The dr stage, Release, MSVC, deterministic, seed 6, on the corner, every pass from the
fixer's solutions, the stand-in (a build of the commit before its removal) against the
script before and after the fix:

| Pass | Stand-in | Script, floor kept across the frame | Script, floor read after the frame |
|---|---|---|---|
| leg | 1,000 solutions in 165 shots | 1,000 in 165 | 1,000 in 165 |
| oscillation 1 | 1,000 in 1,269 | 1,000 in 996 | 1,000 in 1,975 |
| oscillation 2 | 1,000 in 1,962 | 0 in 2,000 | 1,000 in 1,204 |
| oscillation 3 | 416 in 2,000 | | 589 in 2,000 |
| oscillation 4 | 179 in 2,000 | | 180 in 2,000 |
| oscillation 5 | 0 in 2,000 | | 0 in 2,000 |

Not the stand-in's counts to the shot: its surfaces rounded differently from the game's
(6 to 30 angle units off the normal, where the game's own surface is within about 20), so
the two searches diverge within a pass; the passes themselves are back. The every-corner
case of `bitfs-turn --test` (one thread, on the game, the first oscillation's yield within
2,000 shots at the cap of 1,000) shows the same divergence: master's stand-in gives 1,000,
680, 1,000 and 1,000 in corners 1 to 4 (a scratch copy of master at that cap, since
removed), the fixed script 768, 530, 1,000 and 772. The case's bar is a fixed 200 from
2026-10-12 (the maintainer: 530 is plenty for the ten the next pass carries); whether the
exact answer wants a margin where the oscillation scripts compare the facing with it to
the unit is ROADMAP 4.20.

The same stage, same seed, on the game, is the same search to the block (the same
solutions, blocks and scripts in every pass) and takes 438.6 s to the corner's 84.3 s,
Release, deterministic (the threads serialised), so about five times faster on the corner
pass by pass: the first oscillation 80 s to 16 s, the second 101 to 26, the third 102 to
16, the fourth 78 to 13, the fifth 76 to 13. Frame advances 26,930,316 on the game to
22,902,281 on the corner, saves 1,620,234 to 3,427,111 (the corner's cheaper save is taken
more often and replays less), loads 10,082,710 on both. The maintainer's "no faster" of
the afternoon was a Debug build of the corner (README.md, "Running the pipeline").

The Tier C rows (`^BM_Framework`, both compilers, against this morning's re-saved
baseline below): `PyramidOscillation` 2.90 s to 2.88 s, its frame advances 188,621 to
188,078, loads 5,259 to 5,246, allocations 140,403 to 140,221 (the fixed look-ahead
answers differently in the stale cases, so the old oscillation script takes a slightly
different path); `DownhillAngle` and `MetricsSweep` unchanged in time and counts. The
family's baseline was re-saved for the new counts; its time gate against the 09-15
reference binaries (+326%) is the stand-in's removal, recorded below, until a whole-suite
save refreshes the reference.

## 2026-10-12: the PyramidUpdate stand-in and tasfw-core/src/decomp are gone (ROADMAP 4.13)

The maintainer's word: the stand-in is deprecated, since what it was made for the corner
resource now does, and the calculation belongs in the same script hierarchy. The downhill
look-ahead (`GetMinimumDownhillWalkingAngle`) is one script on `Sm64Resource`: a frame of
its own, reverted with it, after which it reads the pyramid's normal at the surface Mario
stood on. Its 14 callers run it as a child, `Test<GetMinimumDownhillWalkingAngle>`, where
each used to build a `PyramidUpdate` from every pyramid surface and run a top-level script
on it. The three files of `tasfw-core/src/decomp`, the stand-in's three, its drift test and
the `DownhillAngle_PyramidUpdate` row were removed; the frozen Tier C copies had the same edit.

What the pipeline's stage does with it, Release, MSVC, deterministic, seed 6, the dr stage's
first pass from the fixer's solutions, 150 shots, 1,000 solutions, before and after:

| | Frame advances | Saves | Loads | Stage time |
|---|---|---|---|---|
| dr on the corner, before | 139,675 | 277 | 9,424 | 2.3 s |
| dr on the corner, after | 139,696 | 282 | 9,424 | 2.3 s |
| dr on the game, before | 89,747 | 247 | 8,423 | 1.2 s |
| dr on the game, after | 89,659 | 247 | 8,423 | 1.1 s |

The same 3,385 blocks, 20,981 scripts and 1,000 solutions (speed 17.50 to 18.96, tilt
0.532) on both resources before and after: the stage asks for the look-ahead rarely, and
its frame now counts on the resource where the stand-in's did not.

The Tier C rows (`^BM_Framework`, MSVC, against the 2026-09-15 baseline), where the
workload changed by design and the family's baseline was re-saved:

| Row | Baseline | Now | What changed |
|---|---|---|---|
| `PyramidOscillation` | 680 ms, 42,923 frame advances, 1,389 loads, 229,042 allocations | 2.90 s, 188,621 frame advances, 5,259 loads, 140,403 allocations | the old oscillation script asks for the look-ahead every frame, and each is a game frame and a load now where it was a stand-in frame and a construction; ROADMAP 4.19 puts the row on the corner |
| `DownhillAngle` (was `DownhillAngle_PyramidUpdate`) | 2.13 ms per 1,000 calls | 21.2 ms per 1,000 calls, 1,000 frame advances and loads, 9,012 allocations (42,006 before) | a child frame on the game and its revert, where the stand-in's frame was a few hundred floating-point operations |
| `MetricsSweep` | 6.9 ms | 6.9 ms | unchanged |

On the corner the same look-ahead is about 2 us. Tier A, Tier B and Tier D do not run the
look-ahead and are untouched.

## 2026-10-12: the corner runs the camera's C-up mode (ROADMAP 4.13)

`BitfsCorner` now runs the camera's C-up mode from the game's own text (`decomp/camera.inc`),
so the ending stage, whose leave presses C-up, runs on the corner. Per frame the corner's
camera step is a few branches: in the 8-direction mode, `radial_camera_input` looks at the
C-button presses; in the C-up mode, `mode_c_up_camera` runs whole. The mode's four statics
join the state, 112 bytes: `stateBytes` 41,784 to 41,896, which the count gate flags by
design and the corner family's baseline was re-saved for (`perf.ps1 -Filter '^BM_BitfsCorner_'
-SaveBaseline`, additive). Release, MSVC on tyler-desktop, pinned, three processes, against
the 2026-10-11 baseline:

| Row | Baseline | Now | Delta |
|---|---|---|---|
| `BM_BitfsCorner_SaveErase` | 0.7 us | 0.7 us | -0.8% |
| `BM_BitfsCorner_SaveFresh/200` | 10.3 us | 10.3 us | -0.4% |
| `BM_BitfsCorner_Load` | 0.7 us | 0.7 us | +1.9% |
| `BM_BitfsCorner_Addr` | 7.5 ns | 7.7 ns | +3.6% (below the 1 ns gate) |
| `BM_BitfsCorner_FrameAdvance` (193-frame window) | 1.7 us | 1.8 us | +1.7% |
| `BM_BitfsCorner_ResidentPerSlot/1000` | 11.0 ms | 11.0 ms | -0.2%; `stateBytes` 41,784 to 41,896 |
| `BM_BitfsCornerScaling_FrameAdvance` 1 / 2 / 4 / 8 / 16 threads | 1.8 / 1.8 / 1.8 / 1.8 / 2.2 us | 1.8 / 1.8 / 1.8 / 1.8 / 2.3 us | -2% to +6.5% |
| `BM_BitfsCornerScaling_SaveErase` 16 threads | 0.7 us | 0.8 us | within noise |

Tier D on the same build, every count the same as the baseline's (frame advances
17,800,136, saves 608, loads 1,045,094, 52 solutions) and the times within the gate:
`TierD_Deterministic` 95.2 s against 93.6 (+1.7%, the reference 95.2 in the same
session), `TierD_Throughput` 63.5 against 57.8 with the reference 62.4 (+1.5%),
`TierD_DeterministicCorner` 18.1 s (18.4 on 2026-10-12 before the port; the tilt target
never presses C-up, so its counts are the game's as before). The Tier D baseline was then
saved from this build (`perf.ps1 -TierDOnly -SaveBaseline`, additive), so the corner row
and the two viewer rows gate from here on, and the game's two rows gate against this
build's times rather than the 2026-09-15 commit's; every count in it is the one above.
The ending stage, deterministic, seed 6, 300 shots from the dr solutions:
20,253 blocks and 118,508 scripts on the corner and on the game alike, no solution at
that length on either (the game found 3 in 8,000 on 2026-10-11), the corner's stage 1.3 s
against the game's 5.8 (frame advances 214,137 against 269,542: the game's threads play
the movie to the start frame, the corner's import a state; loads 36,526 on both).

A runner pitfall found on the way (fixed in `perf.ps1` the same day): a `-Filter` that
spans a scaling family and a pinned one (`^BM_BitfsCorner` for both corner families)
became one family whose name lacks "Scaling", so the runner pinned the whole process to
one logical CPU; the frame-advance scaling rows then time-shared it (3.1, 7.3 and 13.7 us
at 4, 8 and 16 threads, 3 repetitions in 3 processes agreeing, twice) while the save
scaling rows, each thread's whole run shorter than a scheduler quantum, ran one after
another and showed 0.7 us. The runner now unpins a family whose regex matches a scaling
row and says so.

## 2026-10-12: a dying Mario fails the trial (the BitFS scripts, ROADMAP 4.13)

Not a framework change: `tasfw-scripts/inc/MarioDeath.hpp` and the scripts that use it.
The maintainer's rule (2026-10-12): any death action simply fails validation, and the
level's reload is never reached. `MarioDeath::IsDying` is a lava boost, health below one
segment, a death action, or no floor; the three searches' `ValidateState` and the ARE
fixer's trials (its landing watch, its walk and its wait for the rest) fail at the first
dying frame. Before, a trial that dived into the lava ran on through Mario's death until
the game reloaded the level, which the game survives and the corner refuses; now no
trial reaches it on either. Release, MSVC, the committed config's targets:

| Run | Result | Frame advances | Saves | Loads |
|---|---|---|---|---|
| are-fixer on the game, before the rule (the 2026-10-06 entry) | hand-over at 3337, ARE (0, 0), 3 landing and 1 turn rounds | 98,549 | 19 | 8,042 |
| are-fixer on the game, with the rule | the same hand-over, position, normal and way | 72,610 | 23 | 8,042 |
| are-fixer on the corner, with the rule | the same hand-over, position, normal and way; 1 of 1 reproduced on the game | 72,460 | 39 | 8,042 |

The fixer's lava trials end at the first boost instead of 200 frames later, a quarter of
its frames. Its result is unchanged. The deterministic Tier D stage on the game and on the
corner is unchanged in every count (52 solutions, 111,860 blocks, 524,380 scripts; the
tilt target never meets a dying state there), so CI's Tier D baseline holds. A short dr
pass on the corner with the rule: 1,000 solutions in 118 shots (120 before it, two
lineages that touched the lava now rejected at the pellet), all 1,000 reproduced on the
game, 2.3 s; the fixer on the corner 0.3 s against 1.8 on the game.

## 2026-10-12: the pipeline runs a stage on the game or on the corner (ROADMAP 4.13)

Not a framework change: the pipeline (`PipelineConfig`, `Stages`, `main.cpp`) and two
additions to the corner resource (a move constructor, so a vector holds one corner per
thread, and `ReportRefusals`, which writes a refusal to stderr before it is thrown, since
a search thread cannot report an exception). A stage's `"resource"` is `game` (the DLL,
as before) or `corner`, with the objects it has and a `lead`: its corners are imported by
a script from one DLL copy `lead` frames before the start frame (default 16: the tilt
target rewinds 10 frames and reads metrics 2 earlier), and its solutions are replayed on
the game and on a corner before they count (README.md, "Configuration").

The deterministic Tier D stage on the corner, `perf/tierd-deterministic-corner.json`, now
a Tier D row of the suite (`TierD_DeterministicCorner`, the current binary only), against
the game's own run of the same day:

| | Game (`TierD_Deterministic`) | Corner (`TierD_DeterministicCorner`) |
|---|---|---|
| Wall, 8 threads | 94.6 s | 18.4 s (5.1x) |
| Shots, blocks, scripts, solutions | 600, 111,860, 524,380, 52 | the same |
| Solutions' inputs and metrics | | identical, all 52; 52 of 52 reproduced on the game by the replay check |
| CPU time: the resource's advance | 14.5 us a frame | 2.0 us a frame, 32% of the stage's CPU time; 67% outside the resource |
| Frame advances, saves, loads | 17,800,136 / 608 / 1,045,094 | 17,748,596 / 609 / 1,045,147 (each row's own: the game plays the movie to the start frame, the corner its lead and the replay check) |

A short `dr-oscillations` pass on the corner from the game's ARE-fixer solution: 1,000
solutions in 120 shots, 1,000 of 1,000 reproduced on the game, 2.1 s. The ending stage
and the ARE fixer do not run on the corner yet: the ending presses C-up (a leave move
and a button its random draw weights 0.1), which the corner refuses because its camera
is held, and a dive trial of the fixer ends in the lava, where the game plays the death
and reloads the level and the corner refuses the warp, ending the script instead of the
trial (both in ROADMAP 4.13). The game's Tier D rows are unchanged by the switch, within
1% of the reference with every count the same (the 02:20 run of the scripts' change
covers the same binary path).

## 2026-10-12: the scripts on `Sm64Resource` (ROADMAP 4.13)

Not a framework change. Every script in tasfw-scripts and the pipeline's own, and the two
test scripts on the game, are `Script<Sm64Resource>` now (one line each, bodies untouched);
`VerifyLayout` keeps the DLL's header for `LibSm64ObjectPoolCapacity`; the frozen perf
workloads stay `Script<LibSm64>`, still valid since the DLL class is a `Sm64Resource`. The
scattershot stages hand the builder `static_cast<Sm64Resource*>` pointers into the
pipeline's `LibSm64` vector until the resource switch replaces that vector. Release, MSVC,
tyler-desktop, the suite against the previous run (the shared state, below) as the
baseline: Tier D, the one tier that runs the live stage scripts, `Deterministic` 95.3 s
against the reference's 95.2 (+0.1%), `Throughput` 63.8 against 63.1 (+1.1%), every count
unchanged; Tiers A to C by construction unchanged (their scripts are the frozen copies).
The gate flagged four rows, none of this change: `Script_GetInputs_Uncached_Depth/16`
(mock resource, untouched code; +10.6% against a reference reading of 158 ns where the
baseline has 171) and the corner's three fresh-slot rows (`SaveFresh` 9.9 to 10.9 us,
`ResidentPerSlot` 10.7 to 12.5 ms), whose code did not change in this step and which have
alternated between those two readings over the last four runs of the day.

## 2026-10-12: one resource type for the game and the corner, `Sm64Resource` over the shared state `Sm64Mem` (ROADMAP 4.13)

Not a framework change: `tasfw-resources` only. For a script to run on the game (`LibSm64`)
or on the corner (`BitfsCorner`) without being written twice, the two are now kinds of one
abstract resource, `Sm64Resource : Resource<Sm64Mem>`, and share the state type `Sm64Mem`,
which holds either's savestate (`LibSm64Mem` inline, `BitfsCornerMem` behind a pointer) or
nothing until a save fills it, and refuses to hand one resource the other's. A script
becomes `Script<Sm64Resource>` (the 27 scripts follow in the next change); the operations
it reaches are `Resource`'s virtuals already, so nothing new is paid per frame. The
maintainer chose this over templating every script on the resource, which would have put
`this->template Modify<X<TResource>>(…)` on every child-script call for Clang and GCC.

Release, MSVC, tyler-desktop, the suite against the previous run (the slot manager change
of 2026-10-11, the same evening) as the baseline and the 2026-09-15 reference binaries:
0 time regressions, 6 improvements (the slot manager's and `Resource_SaveLoadState`, all
against the reference, as the previous entry), 0 count regressions, Tier D's counts
unchanged. The first build held the corner's 41 KB inline in the variant, and every
game slot's map node grew by it: the rows that allocate fresh slots moved (`SaveFresh`
+6 to +8%, `ResidentPerSlot` +4 to +12%, `Dirty/100` over the gate at +11.8%) while every
steady-state row stayed put; with the corner's alternative behind a pointer those rows are
back within 2% of the reference and `rssPerSlot` is within 0.2% of `stateBytes` on every
game row, as documented.

| Row | Before (previous run) | After |
|---|---|---|
| LibSm64Fixed_SaveErase, Load, FrameAdvance | 40.1 / 40.7 / 14.3 us | 39.4 / 40.7 / 15.0 us (the frame's +4.8% is the day's; the reference read the same 15.0) |
| LibSm64Dirty_SaveErase, Load, FrameAdvance | 7.0 / 6.8 / 14.4 us | 6.9 / 6.9 / 15.0 us |
| LibSm64Fixed_SaveFresh/200, ResidentPerSlot/1000 | 284 us, 287 ms | 278 us, 288 ms |
| LibSm64Dirty_SaveFresh/200, ResidentPerSlot/1000 | 90.2 us, 94.4 ms | 88.6 us, 90.9 ms |
| BitfsCorner_SaveErase, Load, FrameAdvance, Addr | 0.7 us, 0.7 us, 1.7 us, 6.8 ns | 0.7, 0.7, 1.7 us, 7.0 ns |
| BitfsCorner_SaveFresh/200 | 10.8 us, 3.07 allocations | 9.9 us, 4.07 allocations (the block behind the pointer, once per fresh slot; the pool recycles it) |
| BitfsCorner_ResidentPerSlot/100, /1000 | 1.0 ms, 12.5 ms | 0.9 ms, 10.7 ms |
| Framework_PyramidOscillation, DownhillAngle_PyramidUpdate, MetricsSweep | 685 ms, 1.9 ms, 7.0 ms | 691 ms, 1.8 ms, 6.9 ms; allocations identical |
| TierD_Deterministic, Throughput | 94.6 s, 63.3 s | 94.7 s, 62.8 s; every count unchanged |

The one allocation per fresh corner slot is the designed cost of the pointer; the
corner's family was re-saved with it (`-Filter '^BM_BitfsCorner_' -SaveBaseline`, both
compilers), so its `SaveFresh` row reads 4.07 from here. The scaling families' efficiency
gate fired on four rows (2 and 4 threads of both saves) with the per-thread times within
2% for the game and 0.7 to 0.8 us for the corner, and the viewer's throughput row read
+11.1% against its plain run (one launch of each, 16 threads unpinned, 1.7 to 2.8% in the
three sessions before). Run again on their own: the corner's scaling family 0 regressions
of any kind, its saves 0.7 us at 1, 2, 4 and 8 threads and 0.8 at 16, its frames
unchanged; Tier D alone 0 regressions, the viewer's throughput row -2.3% against its
plain run. Both were the gate's noise (ROADMAP 4.16), not this change.

## 2026-10-11: the slot manager pools the map's own nodes; no state is copied inside the framework (ROADMAP 4.13)

A `tasfw-core` change, on the maintainer's decision between two designs (the corner's
state behind a pointer, or the slot manager never moving a state) and his rule: a state is
copied when it is saved to or loaded from a resource, never inside the framework.
`SlotManager` kept its slots in a `std::map<int64_t, TState>` by value and its pool was a
`std::vector<TState>`: a save moved a pooled state into a fresh map node and an erase
moved it back, which for a flat state (`BitfsCornerMem`, 41 KB) copied the whole state
each way and allocated a 41 KB node per save. Now the pool holds the map's own nodes
(`std::map::extract` on erase, `insert` of the node under its new id on reuse,
`try_emplace` for a fresh slot), so a recycled slot costs the save's one copy and no
allocation, for every state type. With that, the slot manager is no longer copyable and
moves only into its new owner, and `Resource`'s move constructor passes itself; before, a
`Resource` move (compiled for the resource vectors' growth, never run) copied the manager,
left its pointer on the old resource and returned the budget twice. Two tests in
`test_slots.cpp`; public operations and `PerfAccess` unchanged.

Release, MSVC, tyler-desktop; the suite against the 2026-09-15 reference binaries (time)
and baseline (counts, allocations), the corner families against their baseline of earlier
the same day (the reference binary has no corner rows): 0 time regressions, 13
improvements, 0 allocation and 0 count regressions. "Before" is the reference binary's
reading in the same session, or for the corner rows that baseline.

| Row | Before | After | Allocations per iteration |
|---|---|---|---|
| BitfsCorner_SaveErase | 1.9 us | 0.7 us (-65%; the load's 0.7) | 3 -> 2 |
| BitfsCornerScaling_SaveErase at 1 / 2 / 4 / 8 / 16 threads | 1.9 / 2.4 / 2.4 / 3.9 / 19.6 us (efficiency 81 / 80 / 48 / 10%) | 0.7 us at every count (92 / 97 / 95 / 94%) | |
| BitfsCorner_SaveFresh/200 | 10.1 us | 10.8 us | 3.07 -> 3.07 |
| BitfsCorner_Load, FrameAdvance, Addr | 0.7 us, 1.7 us, 7.0 ns | 0.7 us, 1.7 us, 6.8 ns | 1 -> 1, 0 -> 0 |
| SlotManager_CreateErase/100, /1000, /10000 | 135 / 187 / 265 ns | 119 / 164 / 228 ns (-12 / -12 / -14%) | 3 -> 2 |
| SlotManager_CreateAtCap/100, /1000, /10000 | 151 / 181 / 209 ns | 123 / 148 / 196 ns (-19 / -18 / -6%) | 3 -> 2 |
| SlotManager_LoadSlot/100, /1000, /10000 | 67.5 / 206 / 339 ns | 68.4 / 208 / 341 ns | 1 -> 1 |
| Resource_SaveLoadState | 142 ns | 120 ns (-16%) | 4 -> 3 |
| LibSm64Fixed_SaveErase, Load | 41.3, 41.7 us | 40.1, 40.7 us | 3 -> 2, 1 -> 1 |
| LibSm64Dirty_SaveErase, Load | 7.0, 6.9 us | 7.0, 6.8 us | 3 -> 2, 1 -> 1 |
| LibSm64Full_SaveErase, Load | 173, 172 us | 177, 173 us | 3 -> 2, 1 -> 1 |
| LibSm64Scaling_SaveErase at 1 / 2 / 4 / 8 / 16 threads | 7.3 / 7.0 / 7.1 / 7.1 / 7.7 us | 6.9 / 6.9 / 7.1 / 7.0 / 7.5 us | |
| Framework_DownhillAngle_PyramidUpdate/3 | 2.1 ms | 1.9 ms (-10%) | 42,006 -> 32,006 |
| TierD_Deterministic, Throughput | 95.2 s, 63.0 s | 94.6 s, 63.3 s; every count unchanged | |

One gate fired, on a ratio: `LibSm64Scaling_SaveErase` at 8 threads read 97.5% efficiency
against the reference's 102.6%, 5.1 points over the 5-point gate, while every per-thread
time in that family improved; the efficiency is the rate at n threads over the rate at one,
and the one-thread row improved by 5% where the 8-thread row improved by 1%. Run again on
its own, the family read 99.7% at 8 threads (2.4 points under the reference, inside the
gate) and instead tripped on `FrameAdvance` at 2 and 4 threads (104.1 to 97.8, 99.8 to
94.8), rows that take no save at all, with every per-thread time within 3% of the
reference. The ratio moves by 5 to 6 points between runs of the same binaries at these
thread counts, which is the gate's noise, not this change (ROADMAP 4.16).

clang-cl, the corner's rows against their baseline of the same morning: save 1.9 to 0.7 us
(-65%), the scaling family's save 0.7 us at 1, 2, 4 and 8 threads and 0.8 at 16 (efficiency
95 / 94 / 92 / 88%, from 92 / 75 / 44 / 9%), load 0.6 us, frame 1.5 us, `addr` 5.4 ns.

## 2026-10-11: the corner resource's Tier B families (ROADMAP 4.13)

Not a framework change: `BitfsCorner` (tasfw-resources) and two Tier B families in
`tasfw-perf/src/bench_libsm64.cpp`, `^BM_BitfsCorner_` and `^BM_BitfsCornerScaling`, the
game's rows on a corner imported from the game at the rows' anchor (performance.md, "Tier
B"); the row bodies became templates the game's and the corner's rows share. The one
hot-path edit is `BitfsCorner::addr`, which compared through a `std::string` built per
lookup, an allocation for every behavior name (the scripts ask at the top of every
`execution()`); a `std::string_view` now. Release, MSVC, tyler-desktop, pinned to one
performance-core CPU, the fastest of nine repetitions in three processes:

| Row | Game, `fixed` | Corner | Ratio |
|---|---|---|---|
| FrameAdvance (3,000 neutral frames; the corner's inside its 193-frame window before Mario's death, the game's through the death and the level's reload) | 14.5 to 15.0 us | 1.82 to 1.86 us | 8x |
| SaveErase | 42.7 us | 1.87 to 1.91 us | 23x |
| SaveFresh/200 | 284 us | 10.7 to 11.3 us | 26x |
| Load | 41.2 us | 0.68 us | 61x |
| Addr | 12.5 ns | 7.7 ns | 1.6x |
| ResidentPerSlot `stateBytes` | 1,500,000 | 41,784 | 36x |

Thread scaling, the per-thread time at 1 / 2 / 4 / 8 / 16 threads and the efficiency
against one thread at 2 / 4 / 8 / 16, from the same run (the game's family in `dirty`
mode, one DLL copy per thread; the corner's one corner per thread on the shared level):

| Row | Game | Corner |
|---|---|---|
| FrameAdvance | 14.2 / 14.3 / 15.1 / 15.0 / 17.9 us (99 / 94 / 95 / 79%) | 1.81 / 1.82 / 1.82 / 1.82 / 2.34 us (99 / 99 / 99 / 77%) |
| SaveErase | 7.0 / 6.7 / 7.0 / 7.2 / 7.3 us (about 100 / 100 / 97 / 96%) | 1.92 / 2.33 / 2.53 / 4.66 / 23.3 us (82 / 76 / 41 / 8%) |

The corner's frame scales as the search needs; its save does not, and the cause is the
corner's flat state against the slot manager's move-based pool (ROADMAP 4.13): `SlotManager`
holds its slots by value in a `std::map` and moves a pooled state into a fresh node per
save and back per erase, three allocations per save on every resource (the game's rows
read `allocs=3` too); `LibSm64Mem` keeps its buffers behind pointers, so a move is a swap,
while for the corner's flat 41 KB state each move is a copy, so a save is three copies and
a 41 KB allocation where a load is one copy, and sixteen threads meet in the process heap.
The fix is in the resource, the state's bytes behind a pointer as the game's are, owed
under 4.13.

The whole suite against the 2026-09-15 baseline and its reference binaries (`e20b01b`):
0 count, allocation, efficiency and viewer regressions; the Tier D counts unchanged, its
walls 93.9 s deterministic (reference 94.1), 60.4 s throughput (61.4), the viewer rows
-0.1% and +1.7% against them; every corner row NEW. Four Tier A rows read +11 to +16%
against that reference, cycles moving with the time (`Inputs_GetClosestInputByYawHau`,
`_PartialMag`, `_ByYawExact`, `SlotManager_LoadSlot/100`). Attributed by the procedure in
performance.md (rebuild without the addition and measure the row): against a build of HEAD
`5dd4fd8` itself as the reference they read -1.9 / -0.6 / -1.3 / -3.6% and the Tier A
families 0 regressions over 42 rows, so the shift lies between the 2026-09-15 baseline
and HEAD, in commits already merged, not in this change.

clang-cl, the same rows: corner frame 1.62 to 1.66 us (game 15.1 to 15.2), save 1.95 (44
to 46), fresh save 10.5 to 10.9 (281 to 298), load 0.61 to 0.63 (43 to 44), `addr` 6.2 ns
(11.5); scaling frame 1.64 / 1.63 / 1.64 / 1.71 / 2.15 us (100 / 100 / 96 / 76%), save
1.94 / 2.10 / 2.53 / 4.48 / 20.6 us (92 / 77 / 43 / 9%).

Baselines: until now `-SaveBaseline` was a whole run (`perf_compare.py baseline` removed
every family file the run did not have) and replaced the reference binaries, so adding a
family meant re-measuring the other thirteen and making a dirty tree's build the
reference. On the maintainer's ask the save is additive when filtered: `perf.ps1 -Filter
<family> -SaveBaseline` passes `baseline --add`, which writes the run's families, keeps
the others and the saved context, and leaves `perf\reference\` alone; the added rows gate
absolute against the baseline ("(vs baseline)") until the next whole save. The two corner
families were added that way to `perf/baselines/tyler-desktop` and `tyler-desktop-clang`
from this tree at `5dd4fd8-dirty` (`windowFrames` 193, `stateBytes` 41,784 in both); the
other families' files and the 2026-09-15 reference binaries are as they were.

## 2026-10-06: the ARE fixer's regime locked, the dive start's air stick, identical landing rounds end the way (ROADMAP 4.8)

Not a framework change; `BitFsAreFixer` and `bitfs-turn --test`. Measuring the regime for
the test that locks it found two things to change: from a start in the dive the fixer held
the remaining air frames' stick straight back, 4 ways, and reached no rest near a corner-4
ask (every rest 45 to 190 units off, in corner 3); it now varies that stick as from the run
(back, neutral, at the yaw), 12 ways. And a landing round that rested where the round
before did replayed itself to the round budget (the nearest prediction for the moved target
was the play itself); such a round now ends the way. The ways from the run are unchanged
(133), so the config's stage differs only by the guard. Release, MSVC, the config's targets:

| Run | Result | Frame advances | Saves | Loads |
|---|---|---|---|---|
| exact before, stage | hand-over at 3337, ARE (0, 0), 3 landing and 1 turn rounds | 98,549 | 19 | 8,042 |
| exact after, stage | the same hand-over | 98,540 | 22 | 8,042 |
| exact before, test | the same hand-over | 433,568 | 1 | 8,042 |
| exact after, test | the same hand-over | 433,568 | 1 | 8,042 |
| from the dive (3262), corner 3, exact | hand-over at 3335, ARE (0, 0), 1 landing and 1 turn rounds, 12 ways | 183,358 | 197 | 51,988 |
| from the dive slide (3269), corner 4, exact | hand-over at 3337, ARE (0, 0), 1 landing and 4 turn rounds | 74,382 | 33 | 14,641 |
| two fine frames, corner 4, ±100 | hand-over at 3335, ARE (60, -30), 1 landing and 2 turn rounds | 237,091 | 592 | 99,482 |

Two fine frames at an exact match find no rest (a frame's 500 sticks give 250,000
combinations where three frames give 125 million, and the landing's cell is the
prediction's noise, 0.0005 by 0.0003 units): 0 played in every widening, the search ends
in the first round of every way. The regime case of `bitfs-turn --test` (one resource,
the cost model off, so every load replays from the stage's start) prints a line per case;
its run is below.

The regime case, Release, MSVC, one resource, the cost model off (every load replays
from the stage's start, so the advances are the harness's, not the stage's), the machine
shared with a 16-thread debug run and the clang build's own run of the suite; 26 cases
in 20 minutes, every one handed over:

| Case | Hand-over | Tilt | ARE | Frame advances | s |
|---|---|---|---|---|---|
| corner 1, exact, floor 0.50, from 3250 | 3336 | 0.552 | (0, 0) | 4,642,196 | 81.4 |
| corner 1, ±100, floor 0.40, from 3250 | 3331 | 0.412 | (20, -66) | 416,827 | 6.9 |
| corner 1, ±100, floor 0.50, from 3250 | 3335 | 0.552 | (60, -46) | 158,281 | 2.6 |
| corner 1, ±100, floor 0.60, from 3250 | 3337 | 0.652 | (20, 60) | 2,241,271 | 39.3 |
| corner 2, exact, floor 0.50, from 3250 | 3336 | 0.552 | (0, 0) | 1,848,224 | 32.2 |
| corner 2, ±100, floor 0.40, from 3250 | 3331 | 0.412 | (-44, 66) | 4,361,641 | 76.1 |
| corner 2, ±100, floor 0.50, from 3250 | 3335 | 0.552 | (48, -68) | 1,826,038 | 32.0 |
| corner 2, ±100, floor 0.60, from 3250 | 3335 | 0.612 | (88, -54) | 1,638,585 | 28.4 |
| corner 3, exact, floor 0.50, from 3250 | 3336 | 0.532 | (0, 0) | 10,862,721 | 182.8 |
| corner 3, ±100, floor 0.40, from 3250 | 3330 | 0.432 | (-84, 8) | 267,298 | 4.3 |
| corner 3, ±100, floor 0.50, from 3250 | 3336 | 0.552 | (-32, -92) | 278,409 | 4.5 |
| corner 3, ±100, floor 0.60, from 3250 | 3335 | 0.612 | (80, 0) | 2,406,625 | 41.1 |
| corner 4, exact, floor 0.50, from 3250 | 3337 | 0.532 | (0, 0) | 433,568 | 7.3 |
| corner 4, ±100, floor 0.40, from 3250 | 3335 | 0.432 | (16, -90) | 2,393,234 | 41.8 |
| corner 4, ±100, floor 0.50, from 3250 | 3337 | 0.532 | (-48, 42) | 282,651 | 4.6 |
| corner 4, ±100, floor 0.60, from 3250 | 3337 | 0.612 | (52, 82) | 292,042 | 4.8 |
| corner 3, exact, floor 0.40, from 3250 | 3333 | 0.432 | (0, 0) | 11,262,042 | 195.1 |
| corner 4, exact, floor 0.40, from 3250 | 3334 | 0.432 | (0, 0) | 2,996,869 | 52.1 |
| corner 1, exact, floor 0.60, from 3250 | 3338 | 0.652 | (0, 0) | 2,089,273 | 36.3 |
| corner 3, exact, floor 0.60, from 3250 | 3339 | 0.652 | (0, 0) | 6,991,348 | 119.8 |
| corner 4, exact, floor 0.60, from 3250 | 3338 | 0.612 | (0, 0) | 1,058,329 | 17.1 |
| corner 3, exact, floor 0.50, from 3262, from the dive | 3335 | 0.532 | (0, 0) | 1,983,767 | 33.8 |
| corner 4, exact, floor 0.50, from 3269, from the dive slide | 3337 | 0.532 | (0, 0) | 701,488 | 11.6 |
| corner 4, exact, floor 0.50, from 3250, the hand-over named | 3338 | 0.552 | (0, 0) | 3,199,383 | 55.0 |
| corner 4, ±100, floor 0.50, from 3250, two fine frames | 3335 | 0.532 | (60, -30) | 3,853,174 | 65.5 |
| corner 4, ±1, floor 0.50, from 3250, the former normal at tolerance 1 | 3336 | 0.573 | (1, 0) | 2,085,564 | 36.3 |

Corner 3 exact is the slow corner (the ways rest further from the x curve there; 183 and
195 s at the floors 0.5 and 0.4), corner 4 the fast one (7 s at 0.5). The whole of
`bitfs-turn --test` took 27 minutes under the same load. The clang-cl build's run of the
suite, alongside: the same 26 hand-overs with the same frame advances on every case, and
27 minutes as well.

## 2026-10-05: the ARE fixer sets one axis at a time (ROADMAP 4.8)

Not a framework change; `BitFsAreFixer`, its stage and the config's `dr` input key. The
rest sets x alone (a curve of positions, no lattice) and the turn out of a run from the
rest sets z, Mario handed over running with both axes stepping (`handoverFrame`, which
the `dr` stage starts from unchanged). The turn search plays the run and turn, eight
frames or so, up to 500 times a round from the rest, so the stage's loads rise and the
test harness, which replays every load from the stage's start, counts far more frame
advances than the stage with the cost model on. Measured on the config's targets, Release,
MSVC:

| Run | Result | Frame advances | Saves | Loads |
|---|---|---|---|---|
| exact before, stage | rest (-2091.21436, -561.290283), ARE (0, 0), 1 round | 77,000 | 6 | 2,924 |
| exact after, stage | hand-over at 3337, ARE (0, 0), 3 landing and 1 turn rounds | 98,549 | 19 | 8,042 |
| exact before, test | the same rest | 133,013 | 1 | 2,924 |
| exact after, test | the same hand-over | 433,568 | 1 | 8,042 |
| ±100 before, stage | rest, ARE (9, 24) | 76,600 | 8 | 2,917 |
| ±100 after, stage | hand-over at 3336, ARE (-71, -68) | 79,282 | 12 | 3,194 |

The `dr` stage from the hand-over: the leg in 30 shots, oscillations 1 to 4 in 73, 17, 85
and 49 shots, 394 solutions at oscillation 5 in 2,000, 31 s. Of the 24 survivor pairs nearest
the targets, 24 hand over, in 117 s for the 24 (10 by the rest alone, in 851 s).

## 2026-10-05: the ARE fixer's aim (ROADMAP 4.8)

Not a framework change; `BitFsAreFixer`. The aim's stick is chosen by its effect on the air
movement from a table of the distinct sticks (`StickEffects`, `Stick`), where the yaw
lookups returned one ray's few magnitudes (straight back, the full stick for any
magnitude, so the Newton's forward probe did nothing); the constant stick is aimed at the
rest, a Newton on the rollout and its settle with halved steps (`AimAt`), in place of the
landing Newton and the response-driven attempts after it; a way whose aim ends more than 4
units off (`NearAim`) is given up before the fine frames; and after a landing left idle
fails, the way is tried with a walk after the landing (`Walks`). The dive slide
decelerating to a stop was built as a second way to rest and taken out the same day
(ROADMAP 4.8: the slide is chaotic at the float scale). Measured on the config's targets
through `bitfs-turn --test` (cost model off) and `--stage are-fix` (cost model on),
Release, MSVC:

| Stage | Rest | Frame advances | Saves | Loads |
|---|---|---|---|---|
| ±100 before, test | (-2084.20483, -578.929077), ARE (61, -2), 1 round | 134,150 | 1 | 2,948 |
| ±100 after, test | (-2084.20435, -578.929565), ARE (9, 24), 1 round | 132,444 | 1 | 2,917 |
| ±100 before, stage | the same | 130,900 | 0 | 2,948 |
| ±100 after, stage | the same | 76,600 | 8 | 2,917 |
| exact before, test | (-2091.21436, -561.290283), ARE (0, 0), 1 round | 132,930 | 1 | 2,929 |
| exact after, test | the same | 133,013 | 1 | 2,924 |
| exact before, stage | the same | 76,837 | | |
| exact after, stage | the same | 77,000 | 6 | 2,924 |

The test harness replays every load from the stage's start, the stage from a save near the
cursor, which is the gap between the two ±100 rows: the loads are the same. Of the 24
survivor pairs nearest the targets, 10 come to an exact rest (1 before the walks, 4
with them, 8 with the slide's ways in the catalogue, every one by a rollout), in 851 s
for the 24 (the scratch `scan_targets.py`).

## 2026-10-05: the ARE fixer's exact match (ROADMAP 4.8)

Not a framework change; `BitFsAreFixer` and its stage. `tolerance` 0 is an exact match.
Validation refuses, before any frame, a target the game's arithmetic cannot hold: the least
error each axis admits under the reversibility rule (`LeastError`, milliseconds), then every
float32 rest position that holds both errors within the tolerance (`Rests`: each lattice
cell's box of positions through the game's goal arithmetic, bounded by the tilt Mario can
idle on; 0.6 s at ±100 for 133,572 positions, 21 at the config's exact match). The search
then lands at those positions in turn, the cells nearest the rest asked for first and a
cell's most central position first, each with the three ways resting nearest it, in place
of the continuous zero of the error and its ±1 bands: the settle after a landing rounds
Mario onto a staircase of rests about seven times coarser than the floats (165 landings in
one neighbourhood gave 23 distinct rests), so a given exact position is reached by about one
landing attempt in ten and the next must be tried. Candidates are played once per predicted
landing (9,521 plays had been 157 distinct landings), the prediction window is never finer
than the prediction's resolution, and the pyramid is the one the movie's own dive lands on,
the movie played to the dive slide in validation (19 frame advances and a load; at 3250
Mario stands beside the other pyramid's home). Measured through `bitfs-turn --test`, Release, cost
model off, MSVC and clang-cl identical:

| Stage | Rest | Frame advances | Saves | Loads |
|---|---|---|---|---|
| ±100 before (targets -0.17944, 0.3936) | (-2078.84448, -573.557068), ARE (-75, 12), 2 rounds | 201,296 | 1 | 4,651 |
| ±100 after | (-2084.20483, -578.929077), ARE (61, -2), 1 round | 134,150 | 1 | 2,948 |
| exact, targets -0.1792, 0.3929998875 | (-2091.21436, -561.290283), ARE (0, 0), first position, 1 round | 132,930 | 1 | 2,929 |

With the cost model on (`bitfs-turn --stage are-fix`): ±100 130,900 advances, 0 saves,
2,948 loads (was 198,046, 0, 4,651; 19 of the advances and one load are validation playing
the movie's dive to find the pyramid); the exact match 76,837 advances, 2 s of wall time
including the DLL load and layout check. Only positions within 20 units of the rest asked
for are tried (the old near-rest tolerance of 8, now a bound on positions, moved to 20 on a
measurement: three `dr` runs each from rests at tilt 0.57, through 4 of 4 on the diagonal, 6
of 6 at 10 to 13 units off, 7 of 8 at 18 to 21, 5 of 6 at 29 to 33, 2 of 8 at 37 to 41, 0 of 6
at 60 to 65): targets -0.1792 and
0.393 have one such exact position, 12.8 units off, which no landing reaches, so the run ends
unsolved after 111,882 advances, 5 s (within 8 units they were refused outright, as a target
no rest can hold at all still is, with the 19 frame advances of the pyramid check in 0.2 s);
before the bound the same
targets found an exact rest 89 units off the diagonal in 124,303 advances (178 saves,
35,907 loads), which the oscillations could not start from.

## 2026-10-04: the leg's exit speed and the first swing's weights (ROADMAP 4.6)

Not a framework change; the `dr` script and its config. A census inside the script (a
scratch patch, not committed) of a thin first oscillation (seed 6, 4 solutions) against a
full one (seed 7, 100) under the same code: the swing crosses only when it reverses within
a frame or two of the leg's end, an uphill frame that costs about a unit of speed and then
the turnaround, which the game refuses under 16 speed, so a leg handed over at the
turnaround's own 16 cannot reverse in time. `legExitSpeed` (17.5 in the config, 16 by
default) ends the leg later, and the first swing draws the uphill turn and the turnaround
as often as the run. Measured on `--stage dr`, Release, 16 threads:

| | Deterministic seeds 6 to 11, first oscillation found | 16 sequential runs, first oscillation found (full, thin) | Stage through |
|---|---|---|---|
| Before | 3 of 6 | 11 of 16 | 11 of 16 (5 runs ended by the first oscillation) |
| Exit speed 17.5 and the weights | 6 of 6 (5 full, seed 6 with 4) | 15 of 16 (9, 6) | 11 of 16 (1 run ended by the first oscillation, 4 at the fourth and fifth passes) |
| The weights alone | 4 of 6 | | |

Tried on top and out again: a return after the turnaround that ran straight at the chord's
far end instead of the downhill angle (five seeds of six found no first oscillation; 16
runs 3 full, 6 thin, 7 none); and `legMinClearance`, the least height over the lava at the
leg's end for a leg to count as a solution, at 60 where the leg's ends run 55 to 65 (seeds
6, 7 and 9 found no first oscillation at all, seed 8 found it in 50 shots, where without
it all four do), kept at 0 as a diagnostic. The census of the fixed source says the
crossing itself is the same in both seeds, 140 units toward -x and 285 out on +z at frame
3352, in the frame the turnaround finishes at 17.6 speed, 10 to 12 units over the lava.
Measured since, each on the six deterministic seeds and 16 sequential plain runs, first
oscillation found (full) and stage through: the weights raised to three times in four
against the run, 6 of 6 seeds full but 12 (7) and 9 of 16 runs, back to as often as the run;
the first crossing's speed floor at none, 6 (5) seeds and 15 (7) and 12 of 16 runs, one run
carrying a root that made no block, kept at 17. The deterministic seeds find the first
oscillation in 11 of 12 across the two builds where the plain runs find it full in about half,
with the crossing by a thread's twelfth shot against its hundredth or never; not the
threads' race, since one thread (seeds 6 to 11, `maxOscillations` 3 and `lastShots` 100 so
a run is the first oscillation's pass) found it full in 4 and never in 2, at the plain
runs' odds (3 full, 3 thin, 2 none of 8 on sixteen threads). A return frame that crosses
the moment a stick makes it (nine sticks around the downhill angle, tried in blocks that
revert) was built and taken out: seeds 6 and 7 thin, 3 solutions each, seed 8 full in
4,421 shots against 655. Carrying every leg solution (`keepTop` 100) instead of the ten
fastest: 8 full of 16 plain runs against 4 of 8. Sixteen fresh seeds in the deterministic
mode: 8 full, 2 thin, 6 none, so that mode's 11 of 12 was seeds 6 to 11 being a lucky set,
not the mode. A budget of 15,000 shots a pass (plain, the short config): 15 found, 12 full,
one none in 15,000 with its table saturated at 3,400 blocks. The fixer's rest asked at 0.55
(it rests at 0.573, frame 3327) with the committed config otherwise: 16 of 16 plain runs
through, the first oscillation found in 16 (9 full, 7 thin), last-pass solutions 54 to 1,505
at tilt 0.693, runs 36 to 64 s; the committed 0.6 rest the same hour: 11 of 16 through, 20
to 450 (the committed rest's solution file was put back after). The pre-regime block bin
given the first swing's leads (0.005 regions), speed (2-unit regions), z normal (0.005) and
the yaw in 32 regions instead of four quarters (`GetStateBin`): the first oscillation's pass
keeps about 20,000 blocks instead of 3,400 and, on the committed config and rest, 16 plain
runs found the first oscillation in all 16 (13 full) with 12 through, against 15 (9) and 11;
runs 40 to 60 s, the pass's scripts about 330,000 against 210,000. The richer bin from the
0.573 rest: 16 of 16 through, the first oscillation's pass 46 to 100 solutions in every run,
the last pass 19 to 3,434, runs 38 to 161 s (up to 184,000 blocks in a last pass).

| 16 plain runs, full config | First oscillation found (full, least thin) | Through | Last pass's solutions | A run |
|---|---|---|---|---|
| Committed: rest 0.613, the old bin | 15 (9, 2) | 11 | 5 to 273 | 37 to 64 s |
| The richer bin | 16 (13, 8) | 12 | 6 to 461 | 40 to 60 s |
| Rest 0.573 (the fixer asked 0.55), the old bin | 16 (9, 5) | 16 | 54 to 1,505 | 36 to 64 s |
| Rest 0.573, the richer bin | 16 (6, 46) | 16 | 19 to 3,434 | 38 to 161 s |

The maintainer then set the fixer's floor to 0.55 and the oscillation passes to 2,000 shots in
the committed config (2026-10-04), the rest the runs below start from.

On that config, 16 plain runs each: the leg toward A (committed) found the first oscillation in
16, full in 6 (737 to 2,000 shots), 15 through; the leg toward B (the chord's -x end) 16, 6 (407
to 1,526), 14 through. A census of seed 6 read the first swing against the second: the second
oscillation's pass runs 93 percent of its moves in the turning-uphill phase with 0.8 percent
failing and turnarounds over seventeen frames (the normal lags on the far side, the end ahead
is uphill), the first swing's pass runs the downhill run and the return with 7 to 22 percent
failing, its lineages veering off the chord for the uphill frame the turnaround rule asks for
and hitting the lava (A) or the quadrant floor (B). The first swing's turnaround freed of that
rule, on the B source: the first oscillation full in 16 of 16, 161 to 517 shots, 15 through,
runs 21 to 51 s; with the leg toward A, 16 of 16, 163 to 1,757 shots, 15 through, runs 29 to
40 s. The exemption stands (the maintainer, 2026-10-04); the leg stays at A.

A regression case for it in `bitfs-turn --test` (the maintainer's ask), one thread,
deterministic, cost model off: in each corner the fixer rests (the config's target normal
mirrored into the corner) and the first oscillation's pass comes full within 2,000 shots; it
reads the dr stage's new per-pass yield, `passSolutions` on the solution set (also written to
`solutions/dr.json`). On the config as committed (the fixer asked 0.5, the rest at 0.513) the
case passes in all four corners (the fixer rests at frames 3322 to 3327), the first
oscillation's pass 16 to 45 s on one thread, the case about two minutes.

Run times otherwise unchanged:
37 to 64 s a run through, 110 to 220 s deterministic; one thread fires 5,000 shots in 105 s.

## 2026-10-03: the dr stage's hand-over and the first oscillation's odds

Not a framework change and no suite delta (the Tier D workloads run `tilt-target`). The
`dr` stage's direction commit after the first oscillation read `solutions[0]`, an arbitrary
solution since a run's solutions come back in block order; it now follows the direction
most of the `keepTop` fastest took, and the stage logs each pass's hand-over. Measured on
`--stage dr` from the committed ARE fixer's rest, Release, 16 threads, non-deterministic as
the config runs (a run 18 to 180 s): before, 4 runs, the first oscillation 100 solutions
each time and 2 runs through, the other two carrying 3 and 1 solutions of the minority
direction into a pass that made no block; after, 6 runs, 2 through, the first oscillation
15, 0, 100, 0, 3, 100. The odds left are the first swing's race against the lava on the
sinking end (ROADMAP 4.6), unchanged by 1,000 roots (4 of 6 through), 20,000 shots a pass
(4 of 6), a root restart every 10 shots (3 of 6), or `minAxis` 0.02 or 0.0 (2 and 3 of 6).
The config's `minFirstCrossingSpeed` went from 0 to 17 on the hand-over table of all 58
runs (under 16.1 every next pass died, over 17.5 every one continued): six runs, 4 through,
none dead at the second oscillation. Two rules added to the script and left at none in
the config after measuring: a ceiling on a carried solution's tilt, `maxXzSum`, at 0.733
starved the late passes (runs reaching the fourth oscillation: 1 in 3 through, 0 in 5 when
the last pass was held to it too, against about 17 in 20 without); a least height over the
lava, `minLavaClearance`, at 20 gave the first oscillation 100 solutions in 7 runs of 14,
the same as without (5 and 10: 1 and 2 in 6). Run times with the rules at none are the
committed pipeline's: 18 to 95 s a dr run in Release.

## 2026-10-04: the first swing's retreat limit (ROADMAP 4.6)

Not a framework change; the `dr` script and its config. The search draws its base block
uniformly from the table, so the sinking end, where the first swing's population runs,
takes the shots and the lineage that turns starves. `maxRetreat` refuses a first-swing
state that has fallen back more than that many units from the leg's end along the way to
the swing's target, so those states never fill the table. Measured on `--stage dr`,
Release, 16 threads, non-deterministic, 16 sequential runs a setting with nothing else on
the machine:

| `maxRetreat` | First oscillation found (full, thin) | Stage through | A run |
|---|---|---|---|
| none | 8, 3 | 11 of 16 | 17 to 52 s |
| 90 | 8, 1 | 9 of 16 | 12 s failed, 33 to 52 s through |

The rule does nothing and the config asks none. A first table taken while series
overlapped on the machine (a queued series had started on a stale exit marker) had read
14 of 16 at 90 against 11 without, with 3 of 16 at 60 and 8 of 16 at 120; it is not
evidence, since the lottery turns on thread interleaving, and the lesson is one search at
a time.

## 2026-10-04: a retry for a pass that yields too few (ROADMAP 4.6)

Not a framework change; the `dr` stage. `passRetries` (3 in the config) reruns a pass that
yields fewer than `keepTop` solutions (the last pass, none) from the same roots under the
run's seed plus 7,919 times the attempt, pooling the solutions. Measured on `--stage dr`,
Release, 16 threads, non-deterministic, 16 sequential runs of the committed config:

| | Without the retry (the 16 runs above, none row) | With `passRetries` 3 |
|---|---|---|
| Stage through | 11 of 16 | 13 of 16 |
| Runs ended by the first oscillation | 5 | 0 |
| Runs ended at the last pass | 0 | 3 (0 solutions after 3 retries each) |
| Retries used | | 21 over 16 runs, 9 at the first oscillation, 12 at the last pass |
| A run | 17 to 52 s | 33 to 157 s (median 55) |

With the retries the first oscillation ended no run: every pass that came up empty or thin
was recovered within three. What ended a run was the last pass at the tilt ceiling (roots
at 0.75, where the swing's ends sink under the lava), which a retry from the same roots
cannot change. The committed config nonetheless asks no retries (the maintainer: a retry
re-rolls the first oscillation's lottery rather than removing it, and the cause is to be
fixed); the knob stays as a diagnostic.

## 2026-10-03: the viewer's filter panel

Not a framework change; the viewer only (`analysis/visualizer.py`, README.md "The viewer").
The panel needs facts about every CSV column that the viewer did not keep: the least and
greatest value seen and, for a column the run names categorical, how many sampled rows
hold each value. Gathering them is per-row work in the parse loop, which the Tier D viewer
rows gate through the headless follow mode. Measured as a full read of a 143,149-row `dr`
CSV through `RunData.poll` (15 columns, Release-independent, the venv's Python 3.9, best of
three), the working copy against the commit before it:

| | Before | After, no categorical column | After, five categorical columns |
|---|---|---|---|
| Full read | 0.300 s | 0.506 s | 0.563 s |
| Per row | 2.09 µs | 3.53 µs | 3.93 µs |

Per row the loop converts every cell once (it converted the plot's six) and updates the
ranges; a categorical column adds a dictionary increment (the five here: `Sampled`,
`MarioAction`, `Oscillation`, `Crossing`, `Phase`). Against the gated rows the parse is a
sliver: the throughput viewer row read 25,991 rows for 3.3 CPU seconds (5.5% of one core
over the run), of which the parse was 0.05 s before and is 0.1 s after, a tenth of a point
of one core against the 10% gate. The suite was not re-run for this; the Tier D viewer rows
gate it at the next run.

## 2026-09-21: the first oscillation's lineup (ROADMAP 4.6)

Not a framework change and no suite delta (Tiers A to C untouched; the Tier D workloads run
the `tilt-target` stage, not `dr-oscillations`). The `dr` stage's search changed what it
does, so its counts are new numbers, not a regression to gate: a scripted lineup for the
initial phase, every frame of every move tried through the game until the pyramid keeps
stepping (`StepFrame`: a load and an advance per stick tried, usually one), the oscillation
starting at a tilt of 0.6, and the fixer resting only on a normal whose steps round back
exactly (`StepsReversibly`), so the error the search conserves exactly can survive. From
the fixer's rest in the target corner, deterministic, 16 threads, MSVC Release, cost model
on; the "after" column of the first table held the error to a neighborhood of the target
while the drift was still taken for the game's doing, the second table is the exact check
on a reversible rest:

| Pass | Before (random lineup) | After (neighborhood) |
|---|---|---|
| First (the lineup) at 0.69 | 0 solutions in 300 shots, 39,742 blocks, 246,444 scripts, 325,128 frame advances, 25,249 loads, 6 s | 100 in 16 shots, 490 blocks, 8,039 scripts, 67,186 advances, 3,348 loads, 0.4 s |
| First at 0.6 | 0 in 300 shots | 100 in 186 shots, 1,092 blocks, 14,683 scripts |
| Second (the first crossing) at 0.6 | 0 in 3,000 shots (1 block: nothing to fire from) | 4 in 3,000 shots, 9,825 blocks, 193,804 scripts |
| Third, fourth, fifth at 0.6 | never reached | 100 in 267, 880 and 842 shots |
| Sixth, the last, the regime's tilt (0.69) required | never reached | 12 in 3,000 shots, 113,763 blocks, 1,051,316 scripts |
| The stage end to end (3,000 shots a pass) | 0 solutions | 12 solutions, 345 s, 14,048,221 frame advances, 612,870 saves, 4,651,408 loads |

| Pass, exact check, reversible rest, 3,000 shots a pass | Seed 6 | Seed 7 | Seed 8 |
|---|---|---|---|
| First (the lineup) at 0.6 | 100 in 189 shots, 1,027 blocks | 100 in 115 shots, 366 blocks | 100 in 52 shots, 202 blocks |
| Second (the first crossing) | 4 in 3,000 shots, 9,973 blocks | 6 in 3,000 shots, 16,108 blocks | 0 in 3,000 shots, 266 blocks |
| Third | 100 in 240 shots | 100 in 143 shots | |
| Fourth | 0 in 3,000 shots, 45,716 blocks | 100 in 315 shots | |
| Fifth | | 100 in 996 shots | |
| Sixth, the last, tilt 0.69 required | | 5 in 3,000 shots, 109,205 blocks, 1,021,953 scripts | |
| The stage end to end | 0 in 145 s (6,327,597 frame advances) | 5 in 335 s | 0 in 7 s |

A move that looked for the first crossing itself (short plans played ahead in a reverted
sandbox, kept when the metric recorded a crossing) was measured against the second row of
that table and removed: offered in the run-downhill phases 1, 0 and 0 first crossings in
3,000 shots for seeds 6, 7 and 8; offered near the handover as well 0, 0 and 0, with the
lineups slower (100 in 1,565 and 171 shots, 97 in 3,000).

The run-downhill move's deviation from the minimum angle drawn toward the target as well
as toward the floor (the return run's crossing needs the reversing axis's velocity): the
first crossing 30 in 3,000 shots (14,932 blocks, 237,017 scripts) for seed 6 against the
table's 4, 15 (16,770 blocks, 302,454 scripts) for seed 7 against 6, and 0 for seed 8 as
before (its 266 blocks never reach a return run). Seven more seeds, the deviation against
the unchanged search at 3,000 shots:

| Seed | 1 | 2 | 3 | 4 | 5 | 9 | 10 |
|---|---|---|---|---|---|---|---|
| Unchanged | 5 | 4 | 3 | 3 | 2 | 4 | 3 |
| Deviation | 37 | 34 | 53 | 25 | 10 | 50 | 57 |

The lineup's own variants, all measured worse and undone (first crossings in 3,000 shots,
the deviation kept throughout): the initial phase ending at the first axis reversal with the
uphill turn offered (seed 6: no lineup at all in 3,000 shots), the same with a two-frame
aim-and-jump move (no lineup on seeds 6, 7 and 8), a lead floor of 0.035 on both axes with
the walk allowed to 90 degrees (69, 71 and 68 lineups in 3,000 shots for seeds 6, 7 and 8,
0 first crossings), and the 45-degree walk without its brake with half the draws from the
outer half of the range (71 to 94 lineups in 3,000 shots, 0 first crossings on seeds 1, 2,
6, 7, 8, 9 and 10). A handover tilt of 0.55, 0.65 or 0.69 gives 0 first crossings on seeds
6, 7, 9 and 10.

The first leg from the rest (the maintainer's go to move the handover into the fixer's
domain): the initial phase runs toward the chord's end until Mario can turn around, the
tilt starting at the rest's own and kept in the corner's quadrant (`minAxis` 0.05). The
first pass finds 100 roots in 16 shots on every seed (513 blocks, 9,166 scripts on seed
6; the corner lineup took 52 to 189 shots). With the crossing-speed rule as it stands,
seed 6 reaches the third oscillation and stops (0 in 3,000 shots, 101,988 blocks), seed 8
the fifth (135,663 blocks), seed 7 stops at the first (5,615 blocks); with the rule off,
seed 6 runs ten oscillations in 128.9 s (the first and third 42 and 20 in 3,000 shots, the
others 100 in 23 to 495) and its last pass finds 523 solutions at 0.69 or more in 3,000
shots (349,489 blocks, 1,712,729 scripts); seed 7 likewise in 117.2 s, its first
oscillation 4 in 3,000 shots, its third 100 in 1,829, the rest 100 in 21 to 201, and its
last pass 327 solutions (317,265 blocks, 1,602,509 scripts); seed 8 in 121.1 s, its first
oscillation 68 in 3,000, the rest 100 in 35 to 630, and its last pass 545 (380,120 blocks,
1,863,011 scripts). The first leg toward the other chord end gives no first oscillation on
seeds 6, 7 and 8. The maintainer first kept the rule's downhill half only (the crossings' own speeds no
longer compared); measured, that form stops seeds 6, 7 and 8 at the third oscillation as well (0 in
3,000 shots, 104,559, 102,045 and 137,362 blocks), the first oscillation 70, 28 and 100 in
3,000, 3,000 and 2,402 shots; with the last pass at the third oscillation and the tilt
required, 0, 1 and 60 solutions in 3,000 shots. The committed config (`maxOscillations` 3,
`firstShots` 1,000, `shots` and `lastShots` 30,000) on seed 6: the first leg 100 in 16
shots, the first oscillation 100 in 17,736, the second 100 in 331, and the last pass 3,365
solutions at 0.69 by 24,000 shots (907,723 blocks; the run ended there without its
summary). Then the rule's original form again, applied only between crossings at the same
tilt (the maintainer's clarification, 2026-09-22: while the normal grows toward the target
sum the crossings are not comparable): seeds 7 and 8 run ten oscillations, 701 and 80
last-pass solutions at 3,000 shots a pass in 120 and 161 s, seed 6's first oscillation 0 in
that stream. The leg's handover then decoupled from the regime floor (`startXzSum` is the
floor only, `minXzSum` by default): floors of 0.65 and 0.69 leave 0 to 16 first oscillations
and nothing after (1 to 10 blocks), 0.6 leaves 26 and 36 first oscillations for seeds 7 and 8
(0 for seed 6) and then ten oscillations, 317 and 25 last-pass solutions in 209 and 411 s;
0.55 leaves 100, 100 and 95 first oscillations (2,456, 2,401 and 3,000 shots) for seeds 6, 7
and 8 and then ten oscillations, 539, 882 and 21 last-pass solutions in 398, 157 and 107 s;
no floor (0.483) gives the first oscillation 26, 0, 152, 0, 226, 140 and 118 over seeds 1 to
5, 7 and 8. The committed config: `startXzSum` 0.6, `maxOscillations` 5, the fixer request
unchanged then (the one other solvable request, rest (-2035, -553), gives 0, 0, 0, 0, 266, 0
and 223 over the same seeds).

The fixer's rest constrained (the maintainer's point, 2026-09-23): its normal in the target's
corner and its tilt at least `minXzSum`, so the oscillation starts near its regime. At 0.6
every reachable rest lands z-heavy and its first oscillation is nothing on seeds 6, 7 and 8
(2,800 to 3,800 blocks at either floor; the leg's first frame cannot step both axes toward
the A end from there). At 0.55, the requests (-2140, -570) and (-2150, -560) with two slide
frames rest on the diagonal at tilts 0.573 and 0.593, and the first oscillation from them
finds 616 and 519 solutions in 1,500 shots on seed 6 against 0 to 226 in 3,000 from the old
rest; the config takes the second. From it, with the tilt also held from the first frame at
0.05 below the rest's own (without that, seed 7's second oscillation started from wandering
paths whose tilt had fallen to 0.35 and found nothing), ten oscillations at 3,000 shots a
pass: at the 0.6 floor the first oscillation 100 in 2,335 shots, 3 in 3,000 and 100 in 2,568
for seeds 6, 7 and 8, and the last pass 574, 1,017 and 407 solutions (117,885, 151,359 and
106,541 blocks) in 95.1, 138.5 and 121.9 s; at 0.55 the first oscillation 6, 100 and 16 and
the last pass 103, 940 and 27. The committed config keeps the 0.6 floor.

The dive redirected (the maintainer's point, 2026-09-23): the fixer starts on the run before
the movie's dive (frame 3255, three run frames before the B press; every stage's start frame
moves with it), steers those frames to a dive yaw (the movie's or up to three steps of 1,024
to either side) and runs the landing search for each, with the dive's air frames holding the
stick back (held at the yaw the dive flies some 500 units and lands beyond the rollout's
reach); the rest's tilt floor is stated in the config (0.553, the target normal's sum less
0.02; the maintainer wants it explicit, so the stage requires it). Fifteen requests
give rests from z-heavy to x-heavy; the best, (-163, 138) from the home at tilt 0.553 from
the request (-2150, -560) with no slide frames, runs its first leg toward the +x end and finds
1,331 first oscillations in 1,500 shots on seed 6 against 100 in 2,335 to 2,568 from the
diagonal rest (the z-heavy rests 0, the x-heavy ones further out 0). The fixer's own cost in
`bitfs-turn --test` rises from 26,644 to 520,993 frame advances (each dive-yaw candidate that
does not rest inside the tolerance costs its rounds before the next is tried; the rest it
settles on is the same one, solved in one round); with the movie's dive again and the
distance candidates in place it is 29,415 on the test's resource (the stage's own counters
unchanged at 2,243 advances, 5 saves and 1,519 loads). From that rest, ten oscillations at the 0.6
floor: seeds 6 and 7 run through (the first oscillation 100 in 1,335 shots and 37 in 3,000,
the last pass 241 and 259 in 135.0 and 114.3 s), seed 8 stops at the fourth. The committed
config keeps the diagonal rest and the movie's dive (574, 1,017 and 407 on all three seeds).

The dive's distance and the first leg's stick (the maintainer's word, 2026-09-23: the dive is
never a limiter). The fixer's candidates are now yaw times air stick (`diveAirCandidates`:
back, neutral, at the yaw), and from frame 3250 with six run frames it rests at tilts 0.65 to
0.75 in 40,000 to 155,000 frame advances a request (the movie's dive: 2,248). A first-leg
stick from the slope's own rule (the downhill boundary on the end's side plus one to eight
steps of 256 toward the corner, the other end when the rule's has no first frame; ROADMAP
4.6 has the model) was tried against the chord's deviations on seeds 6 to 12, first
oscillations per 3,000 shots from the committed rest (deterministic, three oscillations
configured so the pass is not the last): 14/100, 100/0, 2/0, 100/0, 100/0, 100/3 and
100/100, the chord's stick first (its hundreds in 580 to 2,150 shots); on seed 6 the new
stick ran the stage through (the last pass 353 solutions in 313 s, a build alongside) and
on seeds 7 and 8 it stopped at the first oscillation in 30 to 35 s, so the chord's
deviations stay (docs/tasing.md, the seed-spread pitfall: seed 6 alone said the opposite).
From the
rests at 0.65 and above the first oscillation stays at 0 in 3,000 shots (eight rests) and in
10,000 (the 0.653 diagonal and 0.693 near-diagonal ones, seed 6), the cause the lava's
limit on a crossing's steepness; loosening the rest's tilt floor to 0.15 below the rest
changes none of them and drops the committed rest from 100 to 0, so the floor stays.

The way onto the platform is the fixer's own (the maintainer, 2026-09-23: the movement is not
the config's to spell out): `runFrames`, `diveYawSteps`, `diveAirCandidates` and `slideFrames`
are gone (`restX`/`restZ` stay as an override), and the fixer asks for the corner's diagonal
at the radius whose resting tilt is `minXzSum` plus 0.02, plays every way once with a straight
rollout to its rest in a block that reverts (run lengths to 12, the movie's dive yaw and up to
four steps of 1,024 either side, three air sticks, 0 to 3 slide frames: 1,404 ways, of which
133 rest on the platform from frame 3250), and runs the landing search on the ways nearest
that rest first, the landing aimed by the way's own rest-to-landing offset and re-aimed along
the radius when the first rest's tilt misses. On the committed config (`quadrant` 4,
`minXzSum` 0.67, every stage from 3250) it solves in one round and 1 s of wall time: 6 run
frames, the dive yaw two steps left of the movie's, the air stick back, 3 slide frames, rest
(-193, 236) from the home at tilt 0.733, 77,551 frame advances, 8 saves and 2,942 loads (the
movie's own dive slide from 3269 reaches tilts up to about 0.6 only, which is why the
maintainer's 0.67 found nothing there). Then, for a rest nearer the diagonal (the
maintainer's next point), the landing search brings each way's rest to the one asked for
through the rest's measured response to the landing (`Response`, the ARE rounds' own, up to
three shifts of at most 60 units) and the ways whose rest comes within 20 units are taken
before any other: at 0.65 no way's rest gets nearer than about 20 units of the diagonal
point at tilt 0.67, so the second pass takes the nearest, (-204, 178) at tilt 0.673, normal
(-0.36, 0.31), 6 run frames, the dive yaw three steps left of the movie's, air back, 2 slide
frames, in 3 s, 96,021 frame advances, 36 saves and 10,658 loads; at 0.67 the rest is
(-187, 195) at 0.673, normal (-0.33, 0.34), 7 run frames, two steps left, back, 3 slides,
81,488 advances; at 0.55 the rest is (-158, 155) at 0.573 and at 0.6 (-172, 168) at 0.613,
both within 3 units of the point asked for, in 2 s each. `bitfs-turn --test`: the fixer 420,546 frame advances, 1 save and 10,658
loads on its resource (29,415 from the dive slide at 0.55; the near-first pass over the ways
at 0.67 is most of it), the dr stage's first pass 20 lineups in 109,260 advances, 39 saves
and 9,213 loads (4,535, 2 and 638 from the 0.593 rest: the first frame from a rest at 0.67
is the needle ROADMAP 4.6 describes).

The first crossing's speed as a knob (the maintainer, 2026-09-23): `minFirstCrossingSpeed`
rejects a first crossing slower than it (0, the default, asks none). From the 0.573 rest the
fixer finds at floor 0.55 (seed 6, deterministic, 3,000-shot pass): floor 0 gives 6 first
oscillations and the second pass 122 solutions in 100 shots; floor 20 gives 1 and 256; floor
24 gives none. A faster first crossing is rarer and pays off in the passes after it.

With the committed search (the chord's stick) the rests the fixer finds at floors 0.67 and
0.63, (-187, 195) at tilt 0.673 and (-186, 182) at 0.653, both near the diagonal, give no
first oscillation in 10,000 shots on seed 6 with the regime floor at 0.6 and no speed floor
(90 and 95 s): the lava's limit on a crossing's steepness, not the floors, is what stops the
first oscillation from a rest at 0.65 or more (the maintainer's run at floor 0.67 with
`startXzSum` 0.67 and `minFirstCrossingSpeed` 25 died at the floor first: every pellet in
the swing phases at a sum of exactly 0.673).

The first swing steered by the leads (`LeadRun_1f`, the maintainer's go, 2026-09-24; ROADMAP
4.6 has the census and the geometry behind it): in the two phases before the first crossing
the frame's stick is the one of five around the face yaw that leaves the thinner lead
largest among those keeping both axes stepping, five plays that revert and one for keeps a
frame. First oscillations per 3,000 shots from the 0.573 rest, seeds 6 to 12, the previous
moves against it: 6/100 (in 1,031 shots), 4/26, 14/16, 3/38, 0/100 (1,441), 0/100 (1,321),
18/100 (1,743): better on every seed. From the 0.673 rests it stays at 0 (the swing meets
the platform's edge before the outward lead is built). End to end from that rest (ten
oscillations, 3,000 shots a pass, floor 0.6, no speed floor): seeds 6, 7 and 8 all run
through, the last pass 552, 6 and 365 solutions at the regime's tilt in 423, 421 and 329 s;
the third oscillation is now the slow pass (10, 4 and 2 in 3,000 shots) where the first was.
Then the fan widened to a quarter turn either side in steps of 4096 (nine sticks a frame) and
the first swing freed of the turn-uphill phase's 16-speed floor (the maintainer, 2026-09-25:
the swing may reverse at low speed): seeds 6 to 12 from the 0.573 rest 100 (in 677 shots),
24, 100 (1,455), 100 (1,605), 19, 100 (687), 100 (1,573) against the narrower fan's 100, 26,
16, 38, 100, 100, 100; kept. A walking return move (each frame the stick leaving the least
outward lead, the search drawing its start) found nothing at 0.673 and dropped the 0.573
rest to 9 in 3,000; out again (ROADMAP 4.6). The fixer's near-rest tolerance tightened from 20
to 8 units after rests 20 units off the diagonal at tilt 0.6 gave no first oscillation where
one 8 off gave 100 in 3,000: floors 0.58 and 0.6 now rest at (-166, 174) and (-172, 168),
tilt 0.613, in 3 and 2 s (106,363 and 76,924 frame advances), and cross (100 in 3,000 and
2,613 shots).

The old handover back as a mode (the maintainer, 2026-09-25, who had oscillated from starts
above 0.7 before the fixer): a `startXzSum` above the rest's tilt makes the first pass the
lineup, random sticks with the chord leg and a corner-ward lead run mixed in, until the tilt
is there; the stage passes the rest's tilt in `NormalSpecsDto::restXzSum`. From the diagonal
0.573 rest at 0.69, seed 6: 3 handovers in 10,000 shots (271 s), then the first oscillation
100 in 926, and the whole stage runs through, 99 solutions at the last pass in 955 s; seed 7:
6 handovers and no first oscillation in 3,000. From the old-style z-heavy rest at the target
normal the lineup never passes 0.593. A lineup of the corner-ward lead run alone dies on its
first frame (0.0095 of goal an axis from idle). `bitfs-turn --test`'s first-pass case now
sets `startXzSum` to 0 so it checks the leg whatever the config's handover; the fixer's
count there is 133,979 frame advances at the config's floor of 0.55 (368,591 at 0.58, the
near-first pass trying more ways).

The handover on its own switch (`normalSpecs.handoverXzSum`, 0 none), after a day on
`startXzSum` itself, which had made the working configuration (a 0.573 rest under the 0.6
floor) run the lineup. Then the lead run in every swing (the maintainer, 2026-09-26: every
oscillation must build speed and tilt without a huge shot count): the per-pass census had
the third oscillation losing 49,000 pellets to moves without a stepping stick and 18,000 to
the regime floor, the fourth 107,000 and 21,000. Five passes from the 0.573 rest, 3,000
shots each: seed 6 37, 396, 43, 177, 137 and the last 124 in 3,000 (from 37, 1,439, 29, 25
in 3,000 and 818); seed 7 28, 1,456, 25, 79 and the last 393. Ten oscillations on seeds 6
to 8 climb two hundredths of tilt a swing at the crossings and stop at the sixth, the
platform's ceiling at 0.75; a speed-first score once both leads passed 0.05 was tried and
dropped the first oscillation to 33, 46 and 0 in 3,000.

The maintainer's hand-made oscillations (`movies/bitfs-osc-final-jp.m64`, 3315 to 3604),
traced with `dllcheck --trace` (which prints the pyramid's normal now): exact from frame
3365 on, the chord across the corner at a held tilt of 0.693 and 0.713, reversals at 17 to
28 speed, the stick-back turnaround. The search's seed 6 solution from the 0.573 rest is the
same motion at 16 to 25 speed with the tilt climbing 0.593 to 0.733 (ROADMAP 4.6). The
movie's start, a low tilt run up with the normal chasing, tried as a low rest: the fixer at
`minXzSum` 0.3 rests at tilt 0.333 in 154,757 frame advances (2 s); the handover to 0.69
from it 27, 20 and 14 in 10,000 shots on seeds 6 to 8 (208 to 249 s a stage) and the first
oscillation 0, 1 and 0 in 3,000 under the 0.67 floor; to 0.5 and 0.6, 100 handovers in 36
and 35 shots and 0 continuations in 3,000 (the whole stage 7 to 10 s); the plain leg from
that rest 100 in 23 shots and 0 in 3,000; under a 0.6 floor instead, the same counts.

The turnaround gate on the metric's `ranUphill` and the climb below the regime with one
shift of 0.02 outstanding (the maintainer, 2026-09-26; ROADMAP 4.6), 3,000 shots a pass, five
oscillations. From the committed rest (0.613) under the 0.6 floor, seeds 6 to 8: 24, 2,764,
0; 23, 15, 55, 135, 291; 25, 1,251, 66, 91, 87 before; 24, 1,420, 53, 17, 29, 0; 23, 6, 40,
83, 186; 25, 12, 54, 77, 158 after (35 to 90 s a stage before, 75 to 147 after). From the
0.333 rest under the 0.67 floor with the last pass at 0.69: the 0.6 handover on seed 6 44,
90 in 3,000, 48, 77, 57 in 3,000 and 111 at the last pass (112 s); the 0.5 handover 36, 72,
16, 57, 47, 30 (129 s); 0.69 27 in 10,000 and 0; none 23 and 0; seeds 7 and 8 at 0.6, 31 and
38 lineups and 0 in 3,000 (6 s); a lineup counting only with 0.05 of lead on both axes,
tried and reverted, gave seeds 6 and 7 45 lineups and 0 and seed 8 44, 40, 123, 1,174, 0.
With the stage's `maxSolutions` at 1,000 instead (every pass, 3,000 shots each) the same
start runs through on every seed: seed 6 721, 218, 795, 1,000 in 2,399, 417, 408 (309 s);
seed 7 746, 1,000 in 1,847, 1,000 in 976, 1,000 in 1,999, 471, 186 (312 s); seed 8 722, 79,
1,000 in 2,210, 551, 194, 46 (267 s). The MSVC and clang binaries give
the same counts (seed 6 at 0.6 on both). The single-thread first-pass test: 20 lineups in
4,172 frame advances, 2 saves and 434 loads (4,535, 2 and 638 before the gate).

The single-thread first pass `bitfs-turn --test` runs (cost model off, every count exact):
20 lineups in 4,535 frame advances, 2 saves and 638 loads (4,082, 2 and 277 before the
rest's tilt floor and `minAxis`), after the fixer's 29,415 advances, 1 save and 1,519 loads
(26,644, 1 and 1,526 before the dive's candidates) from the new rest (one round; the old rest took two,
51,090 advances; the reversibility criterion cost it nothing here). The `TurnAround`,
`RunDownhill_1f` and `TurnUphill_1f` moves cost more per frame than before only when the
stick asked for snaps the normal, where the old move wrote the frame and validation threw
the pellet away.

## 2026-09-21: the ARE fixer (ROADMAP 4.8)

Not a framework change and no suite delta: a new stage whose work replaces the three
tilt-target stages' searches. `BitFsAreFixer` (`are-fixer` stage type, `are-fix` in
config.json) on the pinned movie from frame 3269, the movie's dive slide, with the config's
target and the ±100 ULP tolerance, MSVC Release, cost model on: solved in two rounds, ARE
(-57, 21), steps (13, 49), equilibrium frame 3331, about 6,000 frame advances (6,017 and
6,035 in two runs: the automatic saves are timing-dependent), 8 saves, 3,055 loads, 0.4 s
of one thread. Cost model off (`bitfs-turn --test`, the resource's counters
including the 3,269-frame seek): 51,090 frame advances, 1 save, 3,055 loads, identical on
MSVC and clang-cl; as a stage, 47,821 frame advances, 0 saves, 3,055 loads and 1.1 s
against 0.4 s. The loads are the same either way, one per lattice stick, from the
`TestAdhoc` that reverts it; with the cost model on the framework's 8 saves make each a
restore (load 34% of the CPU time at 46 us, advance 40%), and off, each replays some
fifteen frames from the one save at the rollout's start (advance 78%), 2.75 times the wall
for the same result. The Tier D tilt-target run for comparison: 17.8 million frame advances
and 1.05 million loads for 52 solutions on one axis (perf/baselines/tyler-desktop/TierD.json).
Where the fixer's frames go: about 100 in Newton on the rollout's constant stick, 200 in the
two probe landings that measure the rest's response to the landing, 1,500 per round in the
three fine frames' lattices (a `TestAdhoc` per stick: a load and an advance), and about 95
per played landing, each flown from the rollout's first frame since the script's cursor
never leaves it.

The branch's one framework change, the pointer the status-carrying `ExecuteAdhoc<T>` and
`ModifyAdhoc<T>` hand their body (ROADMAP 4.8), went through the suite's Tiers A to C
against the e20b01b reference the same afternoon: every count, allocation and efficiency
row unchanged, and one time row over the gate, `BM_LibSm64Fixed_Addr` at 14.4 ns against
the reference's 12.2. Master's own binary (6f1ce5d, built in a worktree for the check)
reads 14.3 ns on that row, 0.1% from the branch: the reference is 34 commits behind master
and the drift is master's, not the branch's. The Tier D workloads did not run (`-NoTierD`;
the machine was in use, and the pre-flight refused the attribution run until it was skipped
for that relative comparison).

## 2026-09-21: Tier C on frozen copies of its scripts

The Tier C workloads run on frozen copies of the scripts under `tasfw-perf/workloads/`
(`BitFsPyramidOscillation` and its children, `General.hpp`'s three, `ScriptMath.hpp`,
`BitfsDrMetrics` with `NormalSpecsDto`), verbatim from `tasfw-scripts/` at fa89730, and
`tasfw-perf` links no script library any more (docs/performance.md, "Tier C"): the live
scripts are about to change with the brute forcer (ROADMAP 4.6 to 4.9) and the rows
measure the framework, not them. No hot path changed. The family on both binaries
against the committed baselines, counts only as CI runs it, one run each: every count
identical (frame advances 42,923 / 1,000 / 500, loads 1,389 / 1,000 / 1, saves 0,
solutions 0, output frames 20); allocations 190,692 and 32,006 on the first two rows,
where master has stood since the access contract below (2026-09-15), the committed
baseline of that afternoon predating it; wall +4.5%, -5.2% and +7.8% on MSVC and
+5.3%, -13.4% and +2.9% on clang, single runs without the reference binaries, so
placement and the day's machine, not the change: the code is the same.

## 2026-09-19: the viewer's cost, gated (ROADMAP 4.10)

Two Tier D rows more, `TierD_DeterministicViewer` and `TierD_ThroughputViewer`: the same
workloads with a CSV every tenth novel block and the viewer tailing the run headless
(`TASFW_VISUALIZER_HEADLESS=1`, the window's polling, binning and redraw schedule on the Agg
backend, a summary of the cost beside the CSV). The current binary only, gated within the
session: the viewer's CPU at 10% of one core, its longest redraw at a second, the wall
against the plain row at the 10% threshold, the deterministic counts identical
(docs/performance.md, "Tier D"). Two sessions on MSVC Release, High performance plan, the
second with the viewer stretching its interval to keep a redraw under 5% of the wait
before it:

| | Deterministic, with the viewer | Throughput, with the viewer |
|---|---|---|
| Viewer CPU, share of one core | 1.71%, then 1.66% | 4.08%, then 5.50% |
| Longest redraw | 117 ms, 118 ms | 259 ms, 274 ms |
| Redraws, rows read | 20, 16,596 | 13, 25,991 |
| Wall against the plain run | +0.3%, +0.6% | +1.7%, -0.2% |
| Counts | identical to the baseline both times | rates only |

The throughput viewer's share moved from 4.1 to 5.5% between the sessions for the same
redraws and rows: the viewer runs at below-normal priority and unpinned while the sixteen
search threads hold the performance cores, so where the scheduler puts it decides how many
CPU seconds its work takes. The 5% gate first planned had no room for that; the maintainer
set 10%. The plain rows were unchanged: the deterministic run 93.6 s against 93.6 s of
reference, the throughput run 59.8 s against 61.2 s.

## 2026-09-19: the run's viewer (ROADMAP 4.4)

`Visualization` and `Visualize()` on the scattershot builders: the launch of
`analysis/visualizer.py` when a run's CSV opens and the rewrite of its parameters file when
the run ends (ARCHITECTURE.md, "Viewer"). Nothing per frame, per script or per shot: one
JSON file and one detached `std::system` at the start of a run, one file at its end, and
only for a run with a CSV and a viewer configured; the Tier D workloads have neither. The
suite against the reference binaries, MSVC Release, the same session: 0 regressions over
10%, 1 improvement, 0 allocation, count or efficiency regressions, and the deterministic
run's counts are the baseline's to the frame advance (17,800,136; 608 saves; 1,045,094
loads; 111,860 blocks; 52 solutions; 524,380 scripts).

| | Reference | Current |
|---|---|---|
| Deterministic: wall | 97.6 s | 94.2 s (-3.5%) |
| Throughput: wall | 61.0 s | 59.0 s (-3.3%) |

The viewer's cost is the machine's, not the run's: below-normal priority, a `stat` per tab
per tick on a quiet CSV, and a redraw of the selected tab only when rows arrived.

## 2026-09-19: a savestate cache per block, assessed and closed (ROADMAP 4.3)

No code changed. The 3.8 profiles put block decoding at 2.3% of the throughput run and
8.4% of the `dr-oscillations` stage's first pass, so the cache 4.3 asked for was sized
before it was built: `scripts/decode_cache_model.py` models the block tree under the
search's own selection rule with a least-recently-used cache of decoded chain states per
thread (per thread because a `LibSm64Mem` cannot leave its DLL copy, docs/libsm64.md).
Share of the replayed decode scripts saved:

| Cache per thread (16 threads, `fixed` states) | `dr` pass, 30,000 shots | 200,000 shots | Tier D tilt-target |
|---|---|---|---|
| 64 states, 1.5 GB | 35% | 26% | 45% |
| 256 states, 6 GB | 49% | 37% | 52% |
| 1,024 states, 24 GB | 60% | 46% | 52% |

The cache costs 2 to 6 extra saves per shot. About 4% of the `dr` stage for 6 GB. Closed by the maintainer with the numbers, with the
obstacles a build would have met (states carrying their metrics, an import into a running
level) recorded at ROADMAP 4.3.

## 2026-09-15: state trackers are metric scripts

A rename, no code changed: `StateTracker` is `MetricScript` and `TrackedState` is `Metrics`
throughout (the maintainer, 2026-09-15: the old words were vague), so `GetTrackedState` is
`GetMetrics`, `TrackState` is `RecordMetrics`, the BitFS ones are `BitfsDrMetrics` and its
kin next to `BitfsOscFinalMetrics`, and the three benchmark rows that carried the word are
`Script_AdvanceFrameWrite_TrivialMetrics`, `_RecursiveMetrics` and `Framework_MetricsSweep`,
their keys renamed in the committed baselines with the numbers untouched. Entries above this
one use the new names; entries below keep the names the code had. MSVC 19.51, Release:
0 regressions, every count identical, the deterministic Tier D run -0.1%; the three renamed
rows have no reference row and read +4% against the baseline with the machine factor at
1.04.

## 2026-09-15: the scattershot's file layout (ROADMAP 3.20)

No functional change, measured because tasfw-scattershot moved: one header per concept out
of Scattershot.hpp, and one member order for Scattershot and ScattershotThread with their
.t.hpp files in the header's order. MSVC 19.51, Release, against the reference saved from
35ebcc8: 0 regressions, every Tier C and D count identical, the Scattershot and
BinaryStateBin rows within 2.2%, the deterministic Tier D run -0.8% and the throughput run
-3.3%. The Script family, which the change does not touch, keeps the day's swing
(`AdvanceFrameWrite_Save` +8.2% against a reference that itself reads above the baseline,
`GetInputs_Uncached` +7% at depths 4 and 16, `ExecuteAdhoc_Empty` +5%), placement as in
the runs before it.

## 2026-09-15: `GetTrackedState(frame)` names no tracker

`Script` gained overloads of `GetTrackedState` and `TrackedStateExists` that take the tracker
from the calling class through a C++23 explicit object parameter (`TrackerOf`: a tracker
reads its own state, a root or a stage script its tracker's, a child the alias it declares),
and the 96 sites that named a type stopped naming one. The overload inlines to the call it
replaces, so the code that runs is the same; measured because tasfw-core changed. MSVC 19.51,
Release, against the reference saved from 35ebcc8: 0 regressions, every Tier C and D count
identical, the deterministic Tier D run -0.4%, the throughput run +2.7%, the Script family
within 6% either way as the day's other runs. The compare flagged three thread-scaling
efficiency rows (`LibSm64Scaling_SaveErase` at 2, 4 and 8 threads, 5 to 8 points below the
reference); a rerun of that family read all of them within a point, and it drives the
resource directly, never a script.

## 2026-09-15: the core's file layout (ROADMAP 3.20)

No functional change, measured because tasfw-core moved: one header per concept, one member
order per class with the `.t.hpp` files in the header's order, and the compare family's entry
points as a member include (`Script.compare.hpp`). Every declaration's text is what it was;
only the order in which the compiler meets definitions changed, which moves code placement.
MSVC 19.51, Release, against the reference saved from 35ebcc8: 0 regressions, every Tier C
and D count identical, the deterministic Tier D run +0.0%, `Resource_SaveLoadState` -0.1%,
`SlotManager_*` within 5%. The Script family swings within 6% either way and not the same
way twice (`AdvanceFrameRead` +6.4% in the full run, -4.1% in a rerun of the family;
`GetInputs_Uncached_Depth/16` +2.1% then +5.7%): placement, as the day's other rows. The two
rows the compare calls improvements are the access contract's (`Framework_DownhillAngle_PyramidUpdate`,
which the 35ebcc8 reference predates) and the throughput Tier D run's reference reading 82 s
against a 58 s baseline and a 58 s current run, the machine busy during it.

## 2026-09-15: the access contract; `resource` private (ROADMAP 3.2, third stage)

`ReadState("symbol")` on `Script` replaces the 203 `resource->addr()` reads in script code
(an inline call onto the same `addr`), `ExportSave<UState>(params...)` replaces the 23
`ImportSave<PyramidUpdateMem>(GetCurrentFrame(), *resource, pyramid)` sites through
`Resource::State`, and `resource` is private. One measured effect, not by intent: the
exported state used to be copied twice on its way into the run, once into `ImportedSave`
and once into the configured builder, and both now move, so `Framework_DownhillAngle_PyramidUpdate`
(1,000 imports) drops from 42,006 to 32,006 allocations per iteration and 14% of its time,
and `Framework_PyramidOscillation` from 229,042 to 190,692 allocations (time within 1%).
MSVC 19.51, Release, against the reference saved from 35ebcc8: 0 regressions, every Tier
C and D count identical, the Script family within 3% either way but
`LongLoad_RewindToRoot_Depth/16` +5.9% (a path the change does not touch; placement), the
deterministic Tier D run -0.2%. The throughput Tier D run read 88 s for both the reference
and the current binary against a 58 s baseline: the machine was busy that hour (the 16
unpinned threads see it, the pinned deterministic run does not); the interleaved reference
cancels it, +0.9%.

## 2026-09-15: the resource's surface (ROADMAP 3.2, second stage)

No hot-path change by intent, measured because the change is under tasfw-core: the slot
manager and the start save went behind `Resource` (`DisposeState` is the one-line wrapper
`EraseSlot` was, the start-save operations are what `TopLevelScript` did by hand), and the
tests and benchmarks that reach the slot manager do so through `PerfAccess`. MSVC 19.51,
Release, against the reference saved from 35ebcc8: 0 regressions, allocations and every
Tier C and D count identical, `SlotManager_*` within 1.7% and `Resource_SaveLoadState`
-0.4%, the Script family within 5% either way (`Execute_ChildEmpty` +4.7%, the rest under
2%), Tier D -1.3% and -1.8%.

## 2026-09-15: the input walk's front-end cost (ROADMAP 3.19)

Two measured optimizations behind unchanged interfaces, found while root-causing the 3.2
rows below. `LevelStack::Grow()` is `TAS_FW_NOINLINE`: MSVC 19.51 had inlined it, vector
growth and allocation included, into `operator[]` and then inlined the accessor nowhere
(docs/compilers.md); with the keyword the accessor is 23 instructions and inlines into every
caller again, so the walk and `AdvanceFrameWrite` make no accessor calls (their only
`Grow` references are the cold branches). And the walk writes into the caller's object:
`GetInputsMetadata(frame, metadata)` is the recursion, each level adjusting the parent's
answer in place, and `GetInputsMetadata(frame)` is that object built in the caller's return
slot, where returning temporaries on some paths and a named local on another had made
MSVC copy the 40 bytes at the end of every level. No behavior changes; the engine tests
pin the walk's answers.

MSVC 19.51, Release, against master built with the same toolset (`-Reference`) and the
committed 19.44 baseline; every Tier C and D count identical (deterministic Tier D: 52
solutions, 111,860 blocks, 524,380 scripts on both), allocations identical, 0 regressions,
15 rows faster:

| | 19.44 baseline | master, 19.51 | this change | vs master | vs 19.44 |
|---|---|---|---|---|---|
| AdvanceFrameWrite | 49.4 ns | 66.3 ns | 52.2 ns | -21.3% | +5.6% |
| AdvanceFrameRead | 85.9 ns | 100.8 ns | 92.2 ns | -8.5% | +7.3% |
| Write_RewindOne | 127.3 ns | 144.4 ns | 124.9 ns | -13.5% | -1.9% |
| ExecuteAdhoc_Empty | 25.5 ns | 32.4 ns | 24.3 ns | -24.9% | -4.7% |
| ModifyAdhoc_OneFrame | 125.2 ns | 163.0 ns | 122.6 ns | -24.8% | -2.1% |
| Execute_ChildOneFrame | 815.0 ns | 717.8 ns | 604.5 ns | -15.8% | -25.8% |
| Modify_ChildOneFrame | 708.5 ns | 639.8 ns | 564.6 ns | -11.8% | -20.3% |
| GetInputs_Uncached_Depth/1 | 44.3 ns | 50.1 ns | 45.7 ns | -8.7% | +3.3% |
| GetInputs_Uncached_Depth/4 | 73.2 ns | 85.5 ns | 70.3 ns | -17.8% | -3.9% |
| GetInputs_Uncached_Depth/16 | 200.5 ns | 242.9 ns | 163.5 ns | -32.7% | -18.5% |
| LongLoad_RewindToRoot_Depth/16 | 208.7 ns | 227.1 ns | 193.9 ns | -14.6% | -7.1% |
| AdvanceFrameWrite_TrivialTracker | 426.1 ns | 530.1 ns | 435.0 ns | -17.9% | +2.1% |
| AdvanceFrameWrite_RecursiveTracker | 584.1 ns | 701.6 ns | 580.9 ns | -17.2% | -0.6% |
| Framework_PyramidOscillation | 663.5 ms | 675.7 ms | 675.1 ms | -0.1% | +1.8% |
| Framework_TrackerSweep | 6.9 ms | 7.1 ms | 6.9 ms | -2.7% | +0.9% |
| TierD_Deterministic | 95.1 s | 94.6 s | 93.8 s | -0.8% | -1.4% |
| TierD_Throughput | 67.9 s | 58.9 s | 57.9 s | -1.7% | -14.7% |

The Script family is where the framework's own bookkeeping shows; the game workloads are
bounded by the DLL and read within noise. What 19.51 still reads over 19.44 on the four
rows above is the toolset's, the change closed the rest. clang-cl 22, against master built
with it: `GetInputs_Uncached_Depth/16` 181.9 to 148.7 ns (-18.3%, the return copy), every
other Script row within 5%, 0 regressions; clang's inliner never had the accessor problem.

The placement sensitivity of the 3.2 entry below went with the cause: the same never-run
benchmark appended to this code moves the uncached rows -1.2%, -0.1% and -5.9% against
the code's own binary (master's moved +28.4%, +19.4% and +14.6%), so those rows need no
rule of their own. The baselines and references of both compilers were then re-saved from
this code on the new toolset (ROADMAP 3.18).

## 2026-09-15: ScriptFriend retired, and the walk the root keeps (ROADMAP 3.2)

The first change measured on Visual Studio 2026's toolset (MSVC 19.51, clang-cl 22;
`scripts\build.ps1` takes the latest install). The committed baselines and the reference
under `perf\reference\tyler-desktop` are 19.44's, so this table's reference is master built
with 19.51 in a worktree and passed with `-Reference` (`perf\reference\tyler-desktop-master-19.51`,
gitignored), interleaved as usual. The "vs base" column then reads the toolchain, not the
change: against 19.44's baseline, 19.51 runs most of the Script family 14 to 35% slower,
the child-script rows 9 to 12% faster and the throughput Tier D 12% faster. Re-saving the
baselines on 19.51 is the maintainer's call.

The change: `Script` befriends `TopLevelScript` and the accessor class is gone; a tracker's
own frames skip the root's `TrackState` at the call site instead of being asked;
`startSaveHandle` and the root's `_m64` are private (docs/compilers.md, ROADMAP 3.2). Every
Tier C and D count identical on both binaries (deterministic Tier D: 52 solutions, 111,860
blocks, 524,380 scripts), allocations identical, Tier D and the framework workloads within
noise. Release, MSVC 19.51, min of nine:

| | reference (master, 19.51) | current | vs ref |
|---|---|---|---|
| AdvanceFrameWrite | 63.0 ns | 63.2 ns | +0.4% |
| AdvanceFrameRead | 99.1 ns | 97.5 ns | -1.6% |
| AdvanceFrameWrite_TrivialTracker | 531.9 ns | 506.5 ns | -4.8% |
| AdvanceFrameWrite_RecursiveTracker | 668.5 ns | 660.2 ns | -1.2% |
| GetInputs_Uncached_Depth/1 | 49.9 ns | 54.9 ns | +10.0%; re-run 51.5 / 54.9 ns, +6.6% |
| GetInputs_Uncached_Depth/4 | 83.2 ns | 90.6 ns | +8.9%; re-run +8.8% |
| GetInputs_Uncached_Depth/16 | 244.9 ns | 253.7 ns | +3.6%; re-run +5.6% |
| LongLoad_RewindToRoot_Depth/16 | 227.8 ns | 221.8 ns | -2.6% |
| Framework_PyramidOscillation | 680.9 ms | 687.8 ms | +1.0% |
| Framework_TrackerSweep | 6.9 ms | 7.0 ms | +1.5% |
| TierD_Deterministic | 94.7 s | 95.1 s | +0.4% |
| TierD_Throughput | 59.0 s | 59.6 s | +1.0% |

The uncached `GetInputs` rows read 5 to 9 ns over the reference. Root cause, established
on symbolized Release-codegen builds of master and the branch (the `/Zi /O2 /Ob2` recipe,
which reproduced the gap: 52.1 against 54.8 ns at depth 1):

- The code that runs is the same. `dumpbin /disasm` of `Script::GetInputsMetadata`, the
  root's override, `GetInputsMetadataAndCache` and the container accessors is
  instruction-identical between the two binaries (addresses aside). Only
  `DepthScript::execution`, the benchmark fixture, differs, by the four instructions of the
  inlined tracker check in its `LongLoad` path, which moved every function after it: the
  walk sits at a different 64-byte-line phase in each binary (start mod 64: 16 against 32)
  and the timed loop's head at mod 16 = 0 against 6.
- The hardware counters say what changed. Timer samples every 0.12 ms carrying the CPU's
  cumulative counters, the loop's intervals told from the fixture's by the sampled PC,
  depth 1, 8,000,000 iterations, per iteration:

  | | master | branch |
  |---|---|---|
  | instructions retired | 911 | 936 |
  | retired branch mispredicts | 0.027 | 0.043 |
  | cache misses, LLC misses | 1.42 | 1.44 |
  | unhalted core cycles | 203 | 230 |
  | IPC | 4.48 | 4.07 |

  Same work, the same predictions and the same misses to within noise, 27 more cycles per
  lookup: instruction delivery. The 0.12 ms heat map of the walk puts the extra samples on
  the instructions after its call returns and taken branches (+368 on the `test` after the
  first `LevelStack::operator[]` return, +178 on the `sar` that follows), with master's
  surplus on other branch targets of the same code; a redistribution over identical
  instructions, not a stalled one. xperf exposes no front-end event on this machine (the
  PMU cannot drive sampling interrupts here at all), so which structure is charged, uop
  cache lines or fetch alignment, stays unnamed.
- Placement alone reproduces it: master's own source with one benchmark appended to the
  M64 family, never run under the Script filter, read against master's reference binary
  +28.4% at depth 1, +19.4% at depth 4 and +14.6% at depth 16 (64.8, 102.9 and 279.5 ns
  against 50.5, 86.2 and 243.8), every other Script row within 4%.

Why this loop is so sensitive, from the same profile, both binaries alike: the walk is
front-end bound at IPC 4.5, and on MSVC 19.51 `LevelStack::operator[]` is not inlined into
it (a call per container per level, twelve per lookup at depth 1, 22% of the loop's
samples; LevelStack.hpp's note says 19.44 inlined it, and the 19.44 baseline's Script rows
are 14 to 35% faster), and the walk returns its 40-byte result by copying a local it has
just assembled (34% of its samples on the `vmovsd` after that copy). Both are ROADMAP 3.19.
On this toolset these rows move by more than the gate with code that did not change
(performance.md, noise control; ROADMAP 3.18).

Tried and dropped: one walk for every script, `Script::GetInputsMetadata` ending in a
private virtual the root overrides for the movie (`GetM64Inputs`, the `GetM64Metadata`
shape), so that the root's copy of the walk goes. Three forms, Script family only, each
against the same reference:

| form | Depth/1 | Depth/4 | Depth/16 | AdvanceFrameWrite |
|---|---|---|---|---|
| the fallback returns an object the walk then adjusts (owner, level, inputs) | +30.2% (+15 ns) | +18.6% | +7.3% | +8.9% |
| the same, the walk `__declspec(noinline)` | +33.1% | +24.2% | +7.8% | +10.3% |
| the fallback builds the answer in place, the walk non-virtual | +13.7% (+7 ns) | +16.1% | +13.7% | -2.6% |
| the same, the walk virtual with no override | +36.0% | +25.0% | +10.5% | +0.5% |
| the root's own walk kept, reached through the friend (as landed) | -1.1% | +3.3% | -0.4% | +1.2% |

Not explained (inlining is ruled out by the second row, and a virtual per hop was the shape
before too) and not pursued: the real workloads never moved, but the row is gated and the
duplicate walk costs nothing at run time. The root keeps its walk; the comment on
`TopLevelScript::GetInputsMetadata` says why.

## 2026-09-14: the ticket wait blocks past a bounded spin (ROADMAP 3.15)

Designed under hard rule 10 and agreed the same evening. `WaitForTurn` spun with
`_mm_pause` and a yield every 1,024 spins; on clang-cl's libomp that burned a core per
waiting thread where the barriers it replaced had slept (the clang-cl suite's deterministic
Tier D: wall -40% against the pre-branch binaries, process cycles +57%). It now spins for
`SpinBudget` (4,096) pauses, about a turn of typical length, and then waits on the turn
counter (`std::atomic::wait`), which `PassTurn` notifies after its store; no new state, the
same order of turns, so the counts are unchanged. Deterministic Tier D, Tier D alone, each
compiler's Release built by the perf script against its interleaved pre-branch reference:

| | Reference | Spin (before) | Spin, then wait |
|---|---|---|---|
| MSVC wall | 130.4 s | 92.3 s | 93.8 s |
| MSVC cycles against the reference | | -29% | -59% |
| MSVC CPU time, outside the resource | | 725 s, 55.8% | 426 s, 24.0% |
| clang-cl wall | 144.9 s | 89.9 s | 93.9 s |
| clang-cl cycles against the reference | | +57% | -5% |
| clang-cl CPU time, outside the resource | | | 430 s, 24.6% |
| throughput wall (no queue), MSVC / clang-cl | 110.3 / 105.8 s | 89.1 / 89.7 s | 91.6 / 87.4 s |

A budget of 16,384 pauses was measured too, on clang-cl: wall 92.4 s, cycles +14% against
the reference, 524 s of CPU with 38.8% outside the resource, so 1.5 s of wall for 22% more
CPU; not taken. Counts on both compilers: 52 solutions, 111,860 blocks, 524,380 scripts,
17,800,136 frame advances, 608 saves, 1,045,094 loads, the ticket queue's to the number.

## 2026-09-14: `M64::save` walks its frames once (ROADMAP 3.16)

An xperf profile of `BM_M64_Save_10k` on clang-cl builds with symbols (Release codegen),
current tree against the FrameMap commit's parent: 34.7% of the current build's samples in
`FrameMap<unsigned long long, Inputs>::operator[]`, a call per lookup that clang-cl does not
inline into the save loop (`contains` and three `frames[i]` per frame), against 0% in the
parent, whose `std::map` lookups were inlined into `M64::save` (40% of its samples there);
MSVC inlines both, which is why its row had gained. The loop now walks the sorted frames
once, a zero input for every frame not in it, behind the unchanged `save` (the round-trip,
gap-filling and libsm64 identity tests check the file):

| Row | Reference (5238d9b) | This change |
|---|---|---|
| BM_M64_Save_10k, clang-cl | 1.4 ms | 0.8 ms |
| BM_M64_Save_10k, MSVC | 2.1 ms | 0.8 ms |
| BM_M64_Load_10k, both | unchanged from the branch (0.6 ms) | |

The same walk, one write per frame and one write per 4 KB chunk had each read as "no
change" earlier the same day: `perf.ps1 -NoBuild` after `test.ps1`, which builds only the
tests target, measured the previous perf binary every time.

## 2026-09-14: the piped-in inputs handed out in rounds (ROADMAP 3.14)

A determinism fix in `ScattershotThread::Initialize`, behind the unchanged interface: the
input solutions of a piped-in run go to the threads in rounds keyed on the thread id, one
queue call per thread per round, instead of through a shared index in timing order that
left the threads with different call counts (the second pass of the dr stage differed run
to run and could hang). No hot-path change: the hand-out is a few calls per run. Counts of
stages with inputs change once (the dr scratch stage's first pass, 9 solutions, 212,436
blocks and 2,910,119 scripts, is now 148, 211,753 and 2,983,279, and its second pass
1,004 blocks and 15,047 scripts on every run and build); the no-input workloads keep theirs
(CI-sized Tier D: every count identical).

## 2026-09-14: a search's own movement options (C++23, ROADMAP Phase 5)

Designed under hard rule 10 and prototyped on a branch for the maintainer's decision. The
three movement-option calls gain overloads on the search's own nested
`enum class CustomMoves`, taken from the object through a C++23 explicit object
parameter; the selected options go in a second per-thread bit vector, and the weighted
draw of 3.8 is one template over either enum (`DrawOption`), which the `BasicMoves`
overloads now call. Nothing on the hot path changes shape: the `BasicMoves` calls do
what they did through the same helpers, the second vector is cleared per script like the
first (a fill over an empty vector in a search without the enum), and no scenario's
script changed, so every count is expected identical and was checked exactly (MSVC
Release, the ticket-queue commit a9c14a9 against this change):

| Workload | a9c14a9 | This change |
|---|---|---|
| CI-sized Tier D (`perf/tierd-ci.json`: 4 threads, deterministic, 100 shots) | 88,778 scripts, 34,241 blocks, 12 solutions, 2,948,886 advances, 104 saves, 174,384 loads | identical |
| dr scratch stage (8 threads pinned, deterministic, 3,000 shots) | 9 solutions, 212,436 blocks, 2,910,119 scripts | identical |

The names are the maintainer's: the framework's enum `MovementOption` became `BasicMoves`
and the magic name `CustomMoves`, the three calls unchanged, every entry keeping its
spelling. The five searches then moved their moves out of `BasicMoves` into their own `CustomMoves`
(`Scattershot_BitfsDr`, `Scattershot_BitfsDrApproach`, `Scattershot_BitfsDrRecover`,
`BitfsOscFinal`; `TiltTargetShot` only ever added `NO_SCRIPT` and never checked it, so that
line is gone and it declares none), each enum listing its moves in the order they had in
`BasicMoves`. The weighted draw walks a list in enum order, so every draw maps the RNG
to the same choice as before, and `BasicMoves` is the three input groups only. Checked
exactly on the same two workloads (the CI-sized Tier D and the dr scratch stage, whose
search is the DR script): every count identical.

The Linux builds of the same change (GCC 14 and 15, Clang 18 and 21, warnings as errors;
docs/compilers.md) rejected an unused copy of the tracked state in
`TiltTargetShot::SelectRandomInputs`, a leftover that became a warning when that status
turned into arrays (3.7). The copy primed the tracker's cache for a frame nothing read
there and is removed, which changes nothing the search decides: the CI-sized Tier D workload, whose stage is that script, repeats every count above
to the frame advance, save and load (the lookup was a cache hit every time).

The perf suite (MSVC Release, three processes, the reference being the 5238d9b binaries
interleaved, the branch's only reference; the deltas are the branch's and are logged per
change above) shows no regression: 0 over 10%, 24 improvements, 0 allocation increases.
The rows this change could touch:

| Row | Reference (5238d9b) | This branch | Allocs |
|---|---|---|---|
| BM_Scattershot_UpsertBlock_Redundant | 64.5 ns | 27.6 ns | 2 to 0 |
| BM_Scattershot_UpsertBlock_Improve | 92.3 ns | 54.4 ns | 3 to 1 |
| BM_Scattershot_UpsertBlock_Novel/50000 | 6.2 ms | 3.7 ms | 150,005 to 50,003 |
| BM_Scattershot_GetHash/0 | 20.9 ns | 20.6 ns | 0 |
| BM_Script_AdvanceFrameWrite | 145.9 ns | 49.8 ns | 2 to 0 |
| BM_Framework_PyramidOscillation | 680.7 ms | 669.0 ms | 404,555 to 229,042 |
| TierD_Deterministic (wall) | 129.1 s | 91.7 s | |
| TierD_Throughput (wall) | 105.7 s | 87.6 s | |

The one count flag is the deterministic Tier D row against the pre-branch baseline: its
counts (52 solutions, 111,860 blocks, 524,380 scripts, 17,800,136 advances, 608 saves,
1,045,094 loads) are the ticket queue's to the number, so the baseline is what moves at
the merge (`-SaveBaseline`). Tier D alone, rerun on the tree with the searches migrated:
deterministic 92.3 s against the reference's 130.2 s with the same counts, throughput 89.1 s
against 107.5 s. The one efficiency flag, the
DLL's frame advance at 8 threads (97.0 to 91.6 points), is not this change's code and did
not reproduce: the family rerun alone put the row within a point of the reference (94.1 to
93.4) with no flag. 

The clang-cl suite (same shape, the `tyler-desktop-clang` reference) passed the same
gates with one time flag that reproduced on two family reruns: `BM_M64_Save_10k`, 1.4 to
1.7 ms (MSVC's build of the same row is 16% faster than its reference). Bisected over the
branch's clang-cl builds run as the reference against this tree: the FrameMap commit
0fb3aaf has the slow row (1.8 ms), its parent 54e52e7 the fast one (1.4 ms). Resolved as
ROADMAP 3.16, below. (The entry first said that rewrites of the frame loop changed nothing;
those were measured on a stale perf binary, see 3.16.) Its
efficiency flag (frame advance at 2 threads) did not reproduce on the family rerun, and
the 16-thread `SaveErase` row, a save path nothing here touches, read +0.9% in the suite
and +14.9% on that rerun, the 16-thread noise seen all day. The deterministic row's counts
are the ticket queue's on this compiler too; its process cycles rose 57% against the
pre-branch binaries while wall time fell 40%, the ticket wait spinning where libomp's
barriers slept (ROADMAP 3.15). Tier D alone on the migrated tree, clang-cl: deterministic
89.9 s against the reference's 144.5 s with the same counts, throughput 89.7 s against
104.0 s.

## 2026-09-14: the deterministic queue as a ticket (ROADMAP 3.8)

Designed under hard rule 10, prototyped on a branch and accepted by the maintainer on the
numbers below, with the implementation in `ScattershotThread.t.hpp` and a four- and
three-thread reproduction added to the mock test. Deterministic mode
ran every script's upsert through `QueueThreadById`, a barrier and then one barrier per
thread, so every thread waited for the slowest at every round: 58% of the deterministic
Tier D run's CPU was that spin-wait (the 3.8 profile). The prototype replaces the barriers
with a ticket: each thread numbers its calls, call k of thread i is ticket k·N+i, one
shared turn serves tickets in order, and a thread waits only for its own turn, so its next
script runs while others are still on the previous round. Base-block selection and the
end-of-shot counts take tickets too, since they read the block table and the solution
count, and a thread retires from the queue under its turn when its shots are done, which
replaces the barrier loop `MultiThread` ran at the exit. The upserts keep the barriers'
total order; what changes is the table a thread sees when it selects a block, the one at
its ticket rather than the one after a lockstep round, so the deterministic workloads
follow a different path and their counts change once.

Measured on the deterministic Tier D workload (8 threads pinned, cost model off, MSVC
Release, the same hour as the barrier version's 112.1 s and 867 s of CPU):

| | Barriers | Ticket, run 1 | Ticket, run 2 |
|---|---|---|---|
| Wall | 112.1 s | 92.1 s | 91.9 s |
| CPU time, outside the resource | 867 s, 62.8% | 725 s, 55.8% | 725 s, 55.9% |
| Solutions, blocks, scripts | 55; 109,958; 520,052 | 52; 111,860; 524,380 | the same |
| Frame advances, saves, loads | 18,014,927; 608; 1,038,084 | 17,800,136; 608; 1,045,094 | the same |

Two runs agree to the last count, which is the property the mode exists for; the mock
test's two-, three- and four-thread reproductions pass; the throughput workload is
untouched (not deterministic). The deterministic counts changed once with it:
`perf/baselines/tierd-ci.json` was regenerated from the CI-sized workload through
`perf_compare.py tierd` (the new counts are in docs/performance.md, "Tier D"), and the
perf baselines' `TierD_Deterministic` row reads as a count change until the next
`-SaveBaseline`. The suite (`perf.ps1`, MSVC Release, reference 5238d9b interleaved):
0 time regressions on 74 rows, 24 rows faster, allocations identical, `TierD_Deterministic`
130.1 -> 91.7 s against the reference (-29.5%) with exactly the count change above flagged,
`TierD_Throughput` 70.9 -> 60.9 s; the CI-sized workload reads the same counts in `fixed`
and `dirty` mode (2,948,886 frame advances, 12 solutions) and on two builds. Not changed by it:
deterministic mode with piped-in inputs (open, above), and the CSV export, whose sampling
and row order were never in the queue in either scheme (`AddCsvRow` runs outside it, under
its own critical sections, in arrival order); the solutions a stage exports come from the
upserts and are in the queue in both.

## 2026-09-14: the movement-option weights as lists, the options as a bit mask (ROADMAP 3.8)

`AddRandomMovementOption` took a `std::map<MovementOption, double>` by value and every one
of its 33 call sites passed a braced list of three or four pairs, so every call built a map
(a node per entry) and freed it; `RandomInputs` took its button probabilities the same way;
and `movementOptions` was an `unordered_set` reassigned per script. On the `dr` stage, whose
scripts are one frame each, that was 4.1% of the CPU. Both take an
`std::initializer_list<std::pair<..., double>>` now, which the same braced lists initialize
with nothing allocated, walked in key order after a four-element insertion sort with a
duplicate key keeping its first weight, which is the order and the meaning the map had, so
the draw consumes the RNG exactly as before; the options are one bit each in a
`std::vector<bool>` that grows to the largest option a script on the thread ever selects
(a handful of times in a run) and is cleared in place per script, so no size is assumed of
an enum that grows with every scenario and no script allocates for it. A single weighted
list is walked from a stack array of 64 entries, a bound on one draw's candidates, not on
the enum. Call sites unchanged. That the search is the same was checked on the `dr` stage in
deterministic mode (8 threads pinned, 3,000 first shots from one tilt-target solution): the
first pass, 3,172,883 scripts with a weighted draw in each, reached the same 62 solutions
and 226,173 blocks before and after, and on a second run after. Wall 28.6 -> 24.5 s (-14%),
CPU 223 -> 195 s, outside the resource 68.3 -> 64.3% (the mode's barrier wait included).
The suite (`perf.ps1`, MSVC Release, reference 5238d9b interleaved), run twice: 0
regressions on 74 rows, 23 rows faster, counts and allocations identical to the previous
change's; the tilt-target workloads use no weighted option, and read `TierD_Deterministic`
112.1 s and `TierD_Throughput` 57.2 s against the reference's 129.3 and 68.7 s, the day's
drift. The first pass had flagged the 16-thread `LibSm64Scaling_SaveErase` row at +21%
against the reference and read `Script_Execute_ChildOneFrame` at 826 ns; the second read
them at +6% and 619 ns, a noisy unpinned row and the heap-layout flip performance.md
describes, neither reached by this change.

Found on the way, not fixed: the stage's second pass, which starts from the 62 solutions
piped in from the first, does not reproduce between two runs of one binary in deterministic
mode (8,334 and 7,788 scripts). `Initialize` hands the input solutions out one per thread
per iteration and each thread makes one queue call per iteration, so with a solution count
that is not a multiple of the thread count the threads leave the loop after different
numbers of calls and the barriers pair up across the boundary in timing order. No committed
stage runs deterministic with inputs (`tilt-x` has none); ROADMAP 3.8 carries it.

## 2026-09-14: the Tier D rows carry the share outside the resource (ROADMAP 3.8)

`perf_compare.py tierd` reads the stage summary's `CPU time` line into the row as
`overheadPct`, the share of the process CPU time outside the resource, and the compare
gates it as it gates Tier C's: an increase over `--overhead-tolerance` points (2) against
the anchor is a regression. Reported once the 3.8 profile made the number the one to watch;
gated now that its spread is known: on 2026-09-14, runs of one binary read 24.0 and 24.3%
(throughput, morning), 19.1 and 19.2% (after the FrameMap), 68.9 and 68.8% (deterministic),
while the day's three changes moved it 24.0 -> 22.7 -> 19.2 -> 10.7%. Baselines saved before
this lack the counter, so the compare reports it without a gate until they are re-saved.

## 2026-09-14: where the `dr-oscillations` stage's CPU time goes (ROADMAP 3.8)

The two suspects on the hotspot list that no suite workload runs, the `PyramidUpdateMem`
import and `CalculateOscillations`, live in `StateTracker_BitfsDr`, the `dr` stage's
tracker. No code changed. The stage was profiled the way the Tier D workloads were (xperf,
20 ms, the symbolized build of `bd598ca`, 16 threads unpinned, High performance plan) on a
scratch configuration: the committed `dr` stage fed one tilt-target solution of the
deterministic Tier D run in place of `tilt-range`'s (its equilibrium frame 3347), with
`firstShots` 30,000 instead of 50,000 and the later oscillations cut to 3,000 shots. The
first pass is the sample: 30,000 shots in 31.8 s, 13,870,041 scripts, 304 solutions,
281,650 blocks; the second pass found nothing at oscillation 1 and the stage stopped. The
`CPU time` line: 506 s, advance 64.9% (20.7 us each), save 0.6%, load 16.9% (63.4 us
each, 1,352,165 loads), outside the resource 17.6%.

- **Items 2 and 3 of the list are nothing here.** `CalculateOscillations` 0.01% of the
  samples, `CalculatePhase` 0.02%, `GetMinimumDownhillWalkingAngle` 0.02%, the
  `PyramidUpdateMem` import below one sample in 25,478: the crossing path, with its
  up-to-50-frame lookahead and one import per frame of it, runs at crossings, and the
  search crosses rarely for what it advances. The whole tracker is 2.1% inclusive, 3.3%
  with `ExecuteStateTracker`.
- **The DR scripts are one frame each** (15.9 M frame advances for 13.9 M scripts), so
  the per-script costs weigh more than in tilt-target: `ChooseScriptAndApply` 73% inclusive,
  of which `SelectMovementOptions` 4.1% (2.7% of the CPU in the allocator under it: every
  `AddRandomMovementOption` call takes its `std::map<MovementOption, double>` of weights by
  value, constructed from a braced list per call, a node per option), `movementOptions`
  reassigned as a fresh `std::unordered_set` per script 0.5%, `RandomInputs` 1.3% and
  `GetClosestInputByYawHau` 0.9% exclusive.
- **Loads are second to the game**: 16.5% in `LibSm64::load`'s `memcpy`, one load per ten
  scripts from the `REWIND` movement option and the decode replays, against two per script
  in tilt-target but for scripts thirty times longer.
- **Block decoding is 8.4%** inclusive at 281,650 blocks after 30,000 shots, against 2 to
  3% on the tilt-target workloads; the list's first item (ROADMAP 4.3) is this stage's,
  and grows with the run.
- Heap 6.4%, map code 5.3% (the weight maps, the tracked-state nodes, `GetInputsMetadata`
  1.7%), `UpsertBlock` 0.6%, barriers 0.3% (the stage is not deterministic), the tracker's
  `crossingData` vector copies below the threshold.

## 2026-09-14: the trackers' status objects as arrays (ROADMAP 3.8)

The 3.8 profile's largest item outside the framework: `TiltTargetShotMetrics::CustomScriptStatus`
held thirteen `std::vector`s for three-element values, constructed per tracked frame and
copied whole wherever a `GetTrackedState` result was taken by value, 7.0% of the throughput
run's CPU in the allocator and most of its 8.9% in `std::vector` code. The per-axis values
are `std::array<float, 3>` and `std::array<int, 3>` now, in that tracker, in
`BitfsOscFinalMetrics`, in `StateTracker_BitfsDr` and `Scattershot_BitfsDr`, and in their
solutions (`Stages.cpp`'s metrics writer takes any per-axis range), and the tilt-target
tracker reads its previous states by reference (`const auto&`), which the tracked states'
node container keeps valid across the other frames it may track meanwhile. Stage scripts
only; no framework header changed. MSVC Release, High performance plan, the same hour,
before and after this change alone:

| | Before | After |
|---|---|---|
| Throughput: wall, scripts/s, frame advances/s | 64.7 s, 15.8 k, 532 k | 59.1 s, 17.2 k, 601 k |
| Throughput: CPU outside the resource | 19.1% (0.191 ms per script) | 10.7% (0.098 ms per script) |
| Deterministic: wall, CPU time (counts identical) | 123.1 s, 970 s | 109.5 s, 867 s |

The deterministic run's counts are the baseline's to the last frame advance (18,014,927;
608 saves; 1,038,084 loads; 109,958 blocks; 55 solutions; 520,052 scripts). Over the
day's three changes the throughput run went from 69.8 s and 24.0% outside the resource
to 59.1 s and 10.7%, the deterministic run from 133.7 s to 109.5 s.

The suite (`perf.ps1`, MSVC Release, reference 5238d9b interleaved): 0 regressions on 74
rows, 23 rows faster, counts identical, allocations down where this change reaches:
`Framework_TrackerSweep` 14,548 -> 3,034 allocations for 500 tracked frames (6 per frame,
from 17 after the FrameMap and 29 at the start of the day) at 7.5 -> 7.0 ms;
`TierD_Deterministic` 129.7 -> 109.3 s (-15.7%) and `TierD_Throughput` 67.9 -> 58.0 s
(-14.6%) against the reference, of which this change is -11.2% and -11.9% against the
FrameMap head's result of an hour earlier. In that last compare, without an interleaved
reference, `LibSm64Fixed_Load` read 38.3 -> 42.3 us; the row is a 1.5 MB `memcpy` this
change does not reach, it read 42.0, 38.3 and 42.3 us across the day's three suite runs,
and the reference-interleaved gate has it within noise.

## 2026-09-14: the frame-keyed containers as sorted vectors (ROADMAP 3.7)

`M64Base::frames` (the source movie and every diff) and `Script`'s five per-level
containers (`inputsCache`, `saveCache`, `frameCounter`, `saveBank`, `loadTracker`) are
`FrameMap`s and a `FrameSet` (`tasfw/FrameMap.hpp`): a vector sorted by frame with the
subset of `std::map`'s interface the framework uses and the same meanings, no allocation
until the first entry, storage kept across `clear()`. The 3.8 census had found that every
one of the 11 allocations of an empty child script and both of an empty ad-hoc call were
`std::map` sentinel nodes, which MSVC allocates whenever a map is constructed or
move-constructed, and a status object carries an `M64Diff` map through every sandbox,
`Run` and result. The tracked states stay a `std::map` per owner and level: a tracker
reads its previous states by reference while it may track another frame, which a vector's
reallocation would break, and their node is 0.24% of the run. Design presented under hard
rule 10, prototyped on a branch at the maintainer's request and accepted on these numbers.
`test_framemap.cpp` pins the map meanings kept (ordered by key, insert and emplace do not
overwrite, `operator[]` default-constructs, erase by key, position and range, the ordered
lookups, `std::insert_iterator`, equality by contents).

The suite, MSVC Release, reference 5238d9b interleaved (machine factor 1.00): 0 regressions
on 74 rows, 21 rows faster, every count identical (Tier C frame advances, saves and loads;
Tier D shots, scripts, blocks, solutions, frame advances, saves, loads), allocations down on
every row that touches a map. Against the same day's `hotspots` head (the symbol table in,
this change alone; fastest of three, single-thread rows pinned):

| Row | Before | After | Allocations |
|---|---|---|---|
| `Script_AdvanceFrameWrite` | 151 ns | 50 ns | 2 -> 0 |
| `Script_AdvanceFrameRead` | 253 ns | 86 ns | 1 -> 0 |
| `Script_AdvanceFrameWrite_Save` | 765 ns | 441 ns | 7 -> 3 |
| `Script_Write_RewindOne` (a write into the middle of the diff) | 172 ns | 129 ns | 3 -> 1 |
| `Script_ExecuteAdhoc_Empty` | 73 ns | 25 ns | 2 -> 0 |
| `Script_ModifyAdhoc_OneFrame` | 302 ns | 127 ns | 5 -> 1 |
| `Script_Execute_ChildEmpty` | 424 ns | 197 ns | 11 -> 2 |
| `Script_Execute_ChildOneFrame` / `Modify_ChildOneFrame` | 995 ns / 1.07 us | 626 / 550 ns | 31 -> 14 / 13 |
| `Script_GetInputs_Uncached_Depth` 1 / 4 / 16 | 143 / 171 / 299 ns | 47 / 76 / 208 ns | 1 -> 0 |
| `Script_LongLoad_RewindToRoot_Depth` 1 / 4 / 16 | 204 / 204 / 217 ns | 212 / 210 / 212 ns | unchanged |
| `Script_AdvanceFrameWrite_TrivialTracker` / `RecursiveTracker` | 745 / 952 ns | 452 / 590 ns | 14 -> 3 / 19 -> 6 |
| `M64_Load_10k` / `M64_Save_10k` | 1.1 / 2.1 ms | 0.6 / 2.0 ms | 10,004 -> 27 / 0 |
| `Scattershot_UpsertBlock` novel (50k) / redundant / improve | 6.4 ms / 65 / 93 ns | 3.7 ms / 28 / 55 ns | 150,005 -> 50,005 / 2 -> 0 / 3 -> 1 |
| `Framework_PyramidOscillation` (42,923 frames) | 692 ms | 674 ms | 404,555 -> 229,042 |
| `Framework_DownhillAngle_PyramidUpdate` (1,000 calls) | 2.4 ms | 2.1 ms | 56,018 -> 42,006 |
| `Framework_TrackerSweep` (500 tracked frames) | 7.3 ms | 7.1 ms | 14,548 -> 8,541 |
| `TierD_Deterministic` (counts identical) | 128.4 s | 123.1 s | |
| `TierD_Throughput` | 67.8 s | 65.8 s | |

`UpsertBlock` and the movie's load were not targets: a `ScattershotSolution` carries a diff,
so every block insert constructed one, and the movie's 10,000 frames were 10,000 nodes.
The `LongLoad` rows are the one place the ancestor walk touches every level's containers
without a lookup that the vectors speed up; they read +3 to +4%, under the gate and within
what those rows move between runs. The throughput run's `CPU time` line reads 66.4%
advance, 0.7% save, 13.7% load, 19.2% outside the resource (22.7% after the symbol table,
24.0% before it); the deterministic run's CPU time 970 s against 1,052 s that afternoon.

Also removed in the same change: the 16-thread `LibSm64Scaling_Addr` row added earlier the
same day. Between two runs of one binary it read 48.9 and 59.6 ns, which the 10% time gate
would have called a regression once the row was baselined: a 16 ns lookup's per-thread
time on 16 unpinned threads is the hybrid scheduler's, and the contention the row was
added to show is gone with the loader lock. `LibSm64Fixed_Addr`, pinned and single-thread,
stays (14 to 16 ns across the day's runs). Baselines are not re-saved here: the allocation
decreases are the reviewer's to confirm and re-baseline (performance.md, "Reporting and gating").

## 2026-09-14: `LibSm64::addr` answers from its own table (ROADMAP 3.7)

The scripts ask for `gMarioState`, `gCamera`, `gObjectPool` and the pyramid behavior at the
top of every `validation()`, `execution()` and helper, and `addr()` went to the OS loader
each time. `GetProcAddress` is 61 ns alone, but `LdrGetProcedureAddressForCaller` takes the
loader lock, and the threads of a search queue on it: the 3.8 profile read 1.5% of the
throughput run's CPU in the loader, its lock and `RtlBackoff`. `LibSm64::addr` now resolves
a name once (the loader, then the alias table, as before) and keeps it in a table looked up
by `string_view` (a name is copied when first seen, never after; a resource belongs to one
thread, so no lock). `Resource::addr`'s contract note follows: a script may ask per
execution; one that needs a symbol every frame still caches the pointer. Two Tier B rows
were added to measure it, `LibSm64Fixed_Addr` (one thread, pinned) and `LibSm64Scaling_Addr`
(1 to 16 threads, one DLL copy each, unpinned), cycling through the four names; MSVC
Release, five repetitions, means:

| `addr()` per call | Through the loader | From the table |
|---|---|---|
| 1 thread | 61.1 ns (scaling row 69.1 ns) | 16.6 ns (16.6 ns) |
| 2 threads | 167 ns | 16.2 ns |
| 4 threads | 362 ns | 20.7 ns |
| 8 threads | 995 ns | 24.1 ns |
| 16 threads | 5,628 ns | 45.0 ns |

The throughput Tier D workload (16 threads, cost model on; not deterministic, so its rates
and the `CPU time` line compare, not its counts), MSVC Release, the same hour, High
performance plan, unpinned: 14,485 scripts/s and 493 k frame advances/s with 24.0% of the
CPU outside the resource before; 14,507 scripts/s and 507 k frame advances/s with 22.7%
outside after. The CPU outside the resource per script went from 0.263 to 0.248 ms, the
1.5% the profile had attributed to the loader; the wall time of this workload moves more
than that between runs of the same binary. The deterministic workload's counts cannot
change (no frame advance, save or load is involved).

The suite (`perf.ps1`, MSVC Release, reference 5238d9b interleaved, machine factor 1.00):
0 regressions on 74 rows, allocations and counts identical, efficiency within 5 points.
Rows that moved: `Framework_DownhillAngle_PyramidUpdate` 2.7 -> 2.4 ms (-13%, the only
row past the gate's 10%: the `PyramidUpdateMem` import asked for its symbols on every
call), `Framework_TrackerSweep` 7.8 -> 7.3 ms (-5.8%: `StateTracker_BitfsDr` asks per
tracked frame), `TierD_Deterministic` 132.3 -> 128.4 s (-2.9%; counts identical),
`TierD_Throughput` 68.0 -> 67.8 s (-0.3%). Everything else within noise, the largest
`ModifyAdhoc_OneFrame` +5.0% (288 -> 302 ns, a row that touches nothing changed; the
2026-09-08 note on code layout). The scaling `Addr` row was then cut to 1 and 16 threads:
at 8 unpinned threads its efficiency read 69% in one run and 47% in the next for the same
binary (80% both times at 4), the hybrid scheduler's doing on a 16 ns lookup, which the
efficiency gate would have called a regression once the row was baselined.

## 2026-09-14: where the Tier D CPU time goes (ROADMAP 3.8)

No hot path changed. `bitfs-turn`'s stage summary gained the `CPU time` line (the resource's
advance, save and load as shares of the process CPU time over the stage; performance.md,
"Existing instrumentation"), and both Tier D workloads were sampled with the Windows
Performance Toolkit (`xperf -on PROC_THREAD+LOADER+PROFILE -stackwalk Profile`, 4 ms, every
CPU) on a Release-codegen build with debug information (`RelWithDebInfo` preset with
`/O2 /Ob2 /Zi` and `/debug /OPT:REF /OPT:ICF /INCREMENTAL:NO`; 1,274,368 bytes against
Release's 1,273,856, counts identical, wall 133.2 s against 133.7 s). The dump's stacks were
aggregated by module, by function and by inclusive bucket (a sample counts once per bucket
whose regex matches any frame of its stack). Machine as for the suite: High performance plan,
High priority, the deterministic run pinned to `0x5555`, the throughput run unpinned.

| | Deterministic: 8 threads, cost model off, 600 shots | Throughput: 16 threads, cost model on, 1,200 shots |
|---|---|---|
| Wall, CPU time | 133.7 s, 1,052 s | 72.9 s, 1,151 s |
| Scripts, frame advances, saves, loads | 520,052; 18,014,927; 608; 1,038,084 | 1,031,571; 35,768,962; 68,287; 2,072,761 |
| CPU per script | 2.02 ms | 1.12 ms |
| Frame advance (`advance`, the game) | 26.5%, 15.5 us each, 34.6 per script | 61.7%, 19.9 us each, 34.7 per script |
| Load (`fixed` slices, 1.5 MB) | 4.6%, 46.7 us each, 2.0 per script | 13.3%, 74.0 us each, 2.0 per script |
| Save | 0.0%, 77 us each | 0.6%, 108 us each |
| Outside the resource | 68.9% | 24.3% |
| of which OpenMP barrier spin-wait (`_vcomp::PartialBarrierN::Block` and its `NtDelayExecution` / `SwitchToThread` calls) | 58.5% (55.9% at the per-script `QueueThreadById`, 2.1% in decode, 0.4% at the exit) | 0.2% |
| of which heap allocation and free (`RtlpLowFragHeapAllocFromContext`, `RtlFreeHeap`, ...) | 4.5% | 11.1% |
| of which `std::map` and `std::_Tree` code | 2.1% | 5.0% |
| of which `GetInputsMetadata` (inclusive) | 1.5% | 3.3% |
| of which symbol resolution (`LdrpResolveProcedureAddress`, the loader lock, `RtlBackoff`) | 0.6% | 1.5% |
| `bitfs-turn.exe` code, exclusive | 4.5% | 10.4% |
| Block decode (`DecodeBaseBlockDiffAndApply`, inclusive) | 3.0% | 2.3% |
| `UpsertBlock`, `PrintStatus` | 0.02%, 0 | 0.04%, 0 |

What the two runs say together:

- **The per-script cost outside the resource is the same in both runs**, about 0.26 ms
  (deterministic: 2.02 ms less 1.18 ms of barrier wait, 0.54 ms of game and 0.09 ms of
  loads; throughput: 1.12 ms less 0.69 ms of game, 0.15 ms of loads and 0.01 ms of saves).
  The deterministic run's 69% outside the resource is 58 points of waiting: `QueueThreadById`
  puts a barrier and then one barrier per thread around every script's `UpsertBlock`, and
  every thread waits for the slowest one each time, spinning (vcomp spins through
  `SwitchToThread` and `NtDelayExecution`, so the wait is CPU time and shows in the
  `process cycles` row). The wait is the variance of a script's cost, not the barriers'
  own cost; the gate run's cycles measure waiting, and the throughput run is the one whose
  outside share is work.
- **Replays are the game time.** `AdvanceFrameRead` holds 68% of the throughput run's CPU
  against 3.7% for `AdvanceFrameWrite`: about 95% of the frame advances replay known inputs.
  The replay is the search's evaluation: after each script `TiltTargetShot` runs the game to
  the pyramid's equilibrium through `GetEquilibriumTrackedState` (`Load(frame + 1)` frame by
  frame, up to 200, each tracked by `TiltTargetShotMetrics`), 67% of the CPU inclusive,
  plus the rewinds `ApplyMovement` makes, which replay from the shot's base save (cost model
  off) or the nearest automatic save (on). The later calls of the same lookahead in
  `ValidateState`, `GetStateBin` and `GetStateFitness` find the tracked states cached (1.4%,
  2.8%, 0.6%), so the framework's caching holds across the sandboxes; the cost is the first
  evaluation, about 33 game frames per script, and only fewer or cheaper evaluation frames
  change it (ROADMAP 4.3, and `PyramidUpdate` as the stand-in it was written to be).
  Decoding the base block from the root, the list's first suspect, is 2 to 3%.
- **The tracker's status object is the heap.** Of the 11.1% in the heap on the throughput
  run, 7.0% is `TiltTargetShotMetrics::CustomScriptStatus`: thirteen `std::vector` members
  for three-element arrays, constructed per tracked frame and copied whole wherever a
  `GetTrackedState` result is taken by value (its constructor alone 4.2%, `CheckEquilibrium`
  0.8%, `GetEquilibriumTrackedState` 0.7%, the destructor and `operator=` 0.9%,
  `execution` 0.4%). `std::vector` code is another 8.9% inclusive, mostly the same copies.
  That is the stage script, not the framework. The framework's own allocations are about
  3.5%: `BaseScriptStatus` per sandbox (0.6%), `Script::Run` (0.5%), `GetInputsMetadata`'s
  cache nodes (0.4%), `~Script` (0.3%), `LoadBase`'s save-cache and load-tracker nodes
  (0.3%), `LevelStack::Grow` (0.3%), the tracked-state map nodes (0.5%), which with the
  5.0% of map code is the remainder of ROADMAP 3.7 with a number on it: about 9% of the
  production run.
- **`resource->addr()` per call is 1.5%** on 16 threads, and not only the 62 ns
  `GetProcAddress`: `LdrGetProcedureAddressForCaller` takes the loader lock, so the threads
  contend on it (`RtlEnterCriticalSection`, `RtlAcquireSRWLockShared`, `RtlBackoff` in the
  profile). The scripts resolve `gMarioState`, `gCamera` and the pyramid behavior at the
  top of every `validation()`, `execution()` and helper (performance.md, the non-zero-cost
  list; ROADMAP 3.2's access contract).
- **Loads are memory bandwidth.** The `fixed` load is one `memcpy` of 1.5 MB: 41 us alone,
  46.7 us with 8 threads on the performance cores, 74 us with 16 threads on every core.
  Two loads per script in both runs.
- Not hotspots on this workload: `UpsertBlock` and the `blocks` critical section
  (0.04%), console output under the `print` section (0), `GetHash` (0.01%),
  `M64Diff`/`Inputs` (0.2%), the slot manager (no eviction, 3 or 28 slots live).

The Tier C family under the same profiler (1 ms, one performance-core CPU): the family is
the nested-script pyramid oscillation (96% of its samples; 718 ms, 42,923 frame advances
for 20 output frames, a replay ratio of 2,146), which is 91% game, 74% of it on the replay
path (`AdvanceFrameRead` 74% against `AdvanceFrameWrite` 17%), with the `PyramidUpdateMem`
import at 2.5%, `GetMinimumDownhillWalkingAngle` at 1.6% and the heap at 2.7%; its
`overheadPct` reads 5.3. The other two rows, sampled at 0.12 ms over 40 repetitions: the
downhill-angle call is 3.2 us and 56 allocations, of which the `PyramidUpdateMem`
construction itself (reading and transforming the surfaces out of the DLL state) is about
30%, the stand-in's own physics 5%, and the rest the `TopLevelScript`, `Resource` and
`SlotManager` the call builds and tears down around that one frame, with `Script::Run`'s
sandboxes and their `BaseScriptStatus` (heap 17% of the trace's samples, `Sm64Object::operator=`,
`LoadSurfaces`, `MainFromSave`, the resource and script constructors and destructors the
owners). The tracker sweep is 15.7 us and 29 allocations per tracked frame at 12.4%
overhead: 91% the game frame (14.3 us here, Tier B's number for this point of the movie),
1.4 us in `ExecuteStateTracker`, of which about 0.9 us is allocation (`BaseScriptStatus`,
`LevelStack::Grow`, the tracker's `CustomScriptStatus` vectors, `Script::Run`), the 3.7
remainder again. It never crosses (500 frames, 500 advances; `CalculateOscillations`
0.1%), so the list's third item is not measured by any workload in the suite and needs the
`dr-oscillations` stage.

Method notes for the next investigation: the aggregation script and the trace commands are
not in the repository (a session's scratch); `perf.ps1`'s pinning and priority were
reproduced by hand, and xperf's default dump symbolizes every process in the trace, so a
warm symbol cache (`_NT_SYMCACHE_PATH`) is worth keeping between runs. LTO folds identical
functions under `/OPT:ICF`, so a `std::_Tree` node insert can carry the name of an unrelated
map's instantiation; read those as "map insert".

## 2026-09-14: a saved state's lifecycle has two ends

A state's contents live from `Resource::save` until its slot is erased. A state type that
holds a reference to something outside itself now defines `dispose()`, which
`SlotManager::EraseSlot` calls at that point, resolved at compile time like `LevelStack`'s
`Reset()`, and `LibSm64Mem` uses it to give its dirty baseline its reference back. The
dirty mode's baseline bookkeeping is reference counts kept at save and dispose instead of a
walk over the slot table at each baseline, so `LibSm64` no longer names the slot manager;
neither does `SlotHandle`, which releases and checks a slot through `Resource::DisposeState`
and `HasState`; and a resource's limit is the one argument of `Resource`'s constructor.
`FakeResource` is `MockResource`. Measured, MSVC Release against the reference, the two
families the erase path touches: `SlotManager_CreateErase` at 100, 1,000 and 10,000 live
slots +0.6%, -0.1%, -1.1%, `LoadSlot` and `CreateAtCap` within +2.0% .. -1.5%,
`LibSm64Dirty_SaveErase` 6.9 us both, `SaveFresh` -0.7%, `Load` -0.9%, `FrameAdvance`
-1.0%; allocations and counts unchanged. The dirty-baseline test now checks the reference
counts across a run and its erases.

## 2026-09-14: a process-wide savestate budget (ROADMAP 3.5)

`SlotBudget` is a budget and a balance for the whole process: a resource subtracts its
limit from the balance when it is created, or throws if the balance is too low, and adds
it back when it dies. The pipeline sets the budget from `resources.savestateBudgetMB`
(default 8192) and gives each thread's game resource an equal share less the 16 MB a
script's `PyramidUpdate` takes per thread. One subtraction per resource created, nothing on
the save or load path. Checked with the CI-sized Tier D stage (100 shots, 4 threads,
`fixed`, cost model off): at the default, counts identical to the committed baseline
(2,981,801 frame advances, 104 saves, 184,344 loads, 10 solutions, 36,347 blocks, 93,774
scripts) with the slot line at 3 live per thread and 0 evictions; at 80 MB, which leaves
each thread two saves, the slot line reads 2 live and 4 evictions and every count is still
identical, the evicted save never being loaded again. Nothing this pipeline does comes near
the default: 27 savestates per thread at most (previous entry).

## 2026-09-13: one counter struct, one clock, and the forward jump that never fired (ROADMAP 3.6, 3.11)

`Resource` keeps its counts and cycles in one struct now, `ResourceWork work`, which also
carries the slot manager's high-water marks, pool reuses and evictions; the Tier C
benchmarks and `bitfs-turn` read it instead of copying six fields, and the stage summary
prints the slot line. `ExecuteAdhocBase` times the ad-hoc body with `get_time()` like every
other duration: it was the one place that went through `std::chrono::high_resolution_clock`
and stored milliseconds, and that clock call was the dearer of the two. And `LoadBase` and
`LongLoad` compare a found save's frame with the cursor instead of the target, so a forward
load with a save between the cursor and the target loads it when `shouldLoad` says the
skipped frames cost more than a load. Written wrong on 2022-03-22, corrected in `Load` on
2022-04-09, lost when `Load` became `LoadBase` on 2022-06-14 and copied into `LongLoad` that
August, the branch could not fire until now (ROADMAP 3.11).

MSVC Release, `scripts\perf.ps1` with Tiers A to D against the reference (the baseline
commit's binaries, interleaved; machine factor 0.97), fastest of the repetitions. Every gated
count identical: Tier C scripts, saves, loads and allocations, and Tier D deterministic
18,014,927 frame advances, 608 saves, 1,038,084 loads, 55 solutions, 109,958 blocks,
520,052 scripts. Those workloads run with the cost model off, where the fixed branch stays
dead by construction.

| row | reference | current | delta |
|---|---|---|---|
| `Script_ExecuteAdhoc_Empty` | 85.3 ns | 72.5 ns | -15.0% (the clock; -14.3% under clang-cl) |
| `Script_ExecuteAdhoc_OneFrame` | 275.6 ns | 260.0 ns | -5.7% |
| `Script_Execute_ChildEmpty` | 446.0 ns | 403.7 ns | -9.5% |
| `Script_AdvanceFrameWrite` | 144.1 ns, 151.0 ns | 163.5 ns, 163.0 ns | +13.4%, +8.0% in two runs; see below |
| `Script_AdvanceFrameRead` | 246.1 ns | 237.7 ns | -3.4% |
| `Script_LongLoad_RewindToRoot_Depth/4` | 470.1 ns | 202.9 ns | -56.9%, allocations 1 -> 2 per iteration |
| `Script_LongLoad_RewindToRoot_Depth/16` | 3.58 us | 204.2 ns | -94.3%, allocations 1.02 -> 2.02 |
| Tier B, every `LibSm64Full`, `LibSm64Fixed`, `LibSm64Dirty`, `SlotManager` and `Resource` row | | | within -1.5% .. +0.8% |
| Tier C `PyramidOscillation`, `DownhillAngle_PyramidUpdate`, `TrackerSweep` | 681.5 ms, 2.8 ms, 7.4 ms | 682.8 ms, 2.8 ms, 7.4 ms | +0.2%, -1.1%, +0.2% |
| `TierD_Deterministic` (8 threads, cost model off) | 132.5 s | 131.5 s | -0.7% |
| `TierD_Throughput` (16 threads, cost model on) | 69.3 s | 69.5 s | +0.3% |

Two things the gate flags are not regressions:

- `Script_AdvanceFrameWrite` +13.4%, and +8.0% on a rerun of the family: the current MSVC
  binary is consistently about 12 ns slower on it. Nothing on that path changed but the two
  counter increments inside `FrameAdvance`, which `AdvanceFrameRead` shares and reads faster;
  and clang-cl, same source against its own reference, has the row at +3.2% with
  `AdvanceFrameRead` at +0.5%. MSVC code layout, the sensitivity these rows are on record for.
- The two `LongLoad_RewindToRoot` rows are the fixed branch at work. The benchmark rewinds to
  the root's save and loads forward to where it was; the save it made there on the previous
  iteration now serves that load as a jump instead of a replay through every level, so the
  row measures two loads instead of one load and a replay. The extra allocation per
  iteration is the touch-order node `SlotManager::LoadSlot` inserts for any load. At depth 1
  the cost model declines the jump (two frames of replay are cheaper than a load on the fake
  resource) and the row is unchanged. These two rows and the three faster ones were
  re-baselined on 2026-09-14 (`-SaveBaseline` at commit 5238d9b, MSVC and clang-cl), so
  the committed baselines and the reference binaries are this build's.

What the fixed branch does with the cost model on: the deterministic Tier D stage with
`costModel: true` (8 threads, `fixed` saves, seed 3, 600 shots), reference and current
binaries alternated twice at the suite's priority and placement. The search is the same in
all four runs (55 solutions, 109,958 blocks, 520,052 scripts); the rest is per run:

| | frame advances | saves | loads | wall | process cycles | peak resident |
|---|---|---|---|---|---|---|
| reference, run 1 | 17,797,387 | 41,724 | 1,038,084 | 132.1 s | 3.133e12 | 358 MB |
| current, run 1 | 17,750,784 | 41,071 | 1,041,776 | 131.4 s | 3.119e12 | 321 MB |
| reference, run 2 | 17,796,971 | 41,966 | 1,038,084 | 131.8 s | 3.129e12 | 359 MB |
| current, run 2 | 17,750,204 | 41,309 | 1,041,784 | 131.0 s | 3.110e12 | 325 MB |

The reference loads exactly as often as with the cost model off, in both runs: a dead
branch's signature. The fix makes about 3,700 more loads (+0.4%) and 46,600 fewer frame
advances (-0.3%) per run, about 650 fewer automatic saves since a jumped stretch
accumulates no replay history, and a 0.5% shorter run in wall time and process cycles,
which is what 3,700 fixed-slice loads at 40 us against 46,600 advances at 14 us predicts;
peak resident memory is 35 MB lower in both pairs. On the throughput run (cost model on,
16 threads, not deterministic) the same shift shows as loads +1.6% and advances -0.2%
against the reference at unchanged wall time.

The slot line, printed per stage from now on: the deterministic run holds at most 3
savestates per thread (4 MB), the cost-model-on and throughput runs 25 to 27 (35 to 38 MB),
with zero evictions in every run, so nothing this pipeline does comes near the per-thread
8 GB cap (ROADMAP 3.5).

## 2026-09-13: the compare concepts constrain (ROADMAP 3.10)

The concepts behind the `Compare` family (`ScriptCompareHelper.hpp`, and
`constructible_from_tuple` in `SharedLib.hpp`) are constraints on the call's result type
now, instead of `requires { expr; }` blocks that only asked whether the expression was
well-formed (docs/compilers.md, "A concept-id as a requirement expression is always
satisfied"). Compile-time only: no caller changed, nothing instantiates differently, and
`-Wno-missing-requires` left `add_optimization_flags`. The MSVC Release binaries before and
after were compared function by function through their `.pdata` tables: `dllcheck.exe` and
`m64splice.exe` have a byte-identical `.text`; `bitfs-turn.exe` (2417 functions) and
`tasfw-perf.exe` (1976) have the same functions at the same sizes, 97% and 91% of them at
the same address with the same bytes, and the rest the same instruction stream once call
targets and RIP-relative operands are ignored (six checked by disassembly diff): the old
header emitted a few bytes of static data per instantiation, and their removal moved a
handful of functions and shifted `.rdata` constants by 8 to 16 bytes.

Measured anyway, MSVC Release, `scripts\perf.ps1` with Tiers A to D against the reference
(machine factor 1.01), fastest of the repetitions. Every count identical (Tier C scripts,
Tier D frame advances, saves, loads, blocks and solutions), no allocation change, and the
Tier B and D rows:

| row | reference | current | delta |
|---|---|---|---|
| `LibSm64Fixed_FrameAdvance` | 14.1 us | 14.5 us | +2.3% |
| `LibSm64Fixed_SaveErase` | 41.3 us | 42.8 us | +3.6% |
| `LibSm64Fixed_Load` | 40.7 us | 41.8 us | +2.6% |
| `LibSm64Dirty_SaveErase` | 7.1 us | 7.1 us | -0.1% |
| `LibSm64Dirty_Load` | 6.9 us | 6.9 us | -0.3% |
| `LibSm64Full_SaveErase` | 176.0 us | 181.5 us | +3.1% |
| `LibSm64Full_Load` | 176.9 us | 175.7 us | -0.7% |
| `Framework_PyramidOscillation` | 688.2 ms | 688.4 ms | +0.0% |
| `TierD_Deterministic` | 133.6 s | 137.8 s | +3.1% |
| `TierD_Throughput` | 75.5 s | 74.7 s | -1.1% |

The scaling family's two efficiency flags (`FrameAdvance` at 2 and 4 threads, 95% and 94%
against the reference's 101% and 100%) are the reference binary's own 1-thread row reading
15.3 us in that run against 14.5 us for the current one; the 2- and 4-thread times are
within 1% of the reference.

Three Tier A rows on unchanged code moved, and moved the same way on a re-run of the
`Script` and `SlotManager` families (`-Filter 'BM_Script_|BM_SlotManager_' -NoBuild
-NoTierD`), the layout signature performance.md describes (a tight loop's alignment follows
the functions around it):

| row | reference (run 1 / run 2) | run 1 | run 2 |
|---|---|---|---|
| `Script_AdvanceFrameWrite` | 169.3 / 176.4 ns | 146.2 ns (-13.7%) | 150.5 ns (-14.7%) |
| `Script_AdvanceFrameRead` | 235.4 / 229.5 ns | 251.9 ns (+7.0%) | 253.9 ns (+10.6%) |
| `SlotManager_CreateAtCap/10000` | 220.9 / 230.2 ns | 240.9 ns (+9.0%) | 244.5 ns (+6.2%) |

`Script::AdvanceFrameRead` and `AdvanceFrameWrite` did not change and their instruction
streams are identical in the two `tasfw-perf.exe`; the read row's +10.6% on the second run
is over the gate, so it is recorded here as layout and the `tyler-desktop` baseline
re-saved (`-SaveBaseline`, a third run of the whole suite, calibration 1.03 against the
previous baseline; its `tasfw-perf.exe` and `bitfs-turn.exe` are the reference now).
clang-cl was built and tested, not measured.

## 2026-09-13: a savestate is the game's bytes only (ROADMAP 3.12, hard rule 7)

The DLL's `.data` and `.bss` end in the mingw-w64 runtime's own state, which the Windows
loader writes from every thread of the process (the DLL's TLS callback at each thread's
exit takes a critical section in the last page of `.bss`). A `dirty` or `full` load that
restored that page under an exiting thread was the sixteen-thread hang of the scaling
family (ROADMAP 3.12; docs/libsm64.md, "The game's bytes"). `LibSm64` now copies and
restores only the game's bytes of each section: `full` two ranges instead of two whole
sections (3 KB less), `fixed` its slices cut to the ranges (32 bytes less), `dirty` each
page whole except the four edge pages, which it copies in part. The per-page cost is one
span lookup and a branch on its length (the whole-page case keeps the constant-size
`memcpy`); the fault handler is untouched. Interface unchanged; `LibSm64::gameBytes()` is
read-only, for `dllcheck` and the tests.

Measured, MSVC Release, `scripts\perf.ps1` with Tiers A to D against the reference (the
baseline commit's binaries, interleaved; machine factor 1.02 against the committed
baseline), fastest of the repetitions. The Tier B rows, the `dirty` ones being what the
scaling family and the Linux CI run, and the Tier D workloads:

| row | reference | current | delta |
|---|---|---|---|
| `LibSm64Full_SaveErase` | 178.8 us | 181.0 us | +1.2% |
| `LibSm64Full_Load` | 174.0 us | 180.3 us | +3.6% |
| `LibSm64Full_SaveFresh` | 1.18 ms | 1.19 ms | +0.7% |
| `LibSm64Full_ResidentPerSlot/100`, stateBytes | 7,279,456 | 7,276,192 | -3,264 B |
| `LibSm64Fixed_SaveErase` | 41.4 us | 41.4 us | +0.0% |
| `LibSm64Fixed_Load` | 41.8 us | 42.0 us | +0.5% |
| `LibSm64Fixed_SaveFresh` | 282.7 us | 284.1 us | +0.5% |
| `LibSm64Dirty_SaveErase` | 7.1 us | 7.1 us | -0.4% |
| `LibSm64Dirty_Load` | 7.0 us | 7.0 us | +0.1% |
| `LibSm64Dirty_SaveFresh` | 90.3 us | 91.6 us | +1.5% |
| `LibSm64Scaling_SaveErase`, 16 threads | 7.7 us | 7.7 us | +0.4% (efficiency 92 -> 93%) |
| `LibSm64Scaling_FrameAdvance`, 16 threads | 18.2 us | 18.0 us | -1.3% (efficiency 81 -> 84%) |
| `TierD_Deterministic` | 139.9 s | 139.5 s | -0.3% |
| `TierD_Throughput` | 74.1 s | 75.1 s | +1.3% |

Frame advances unchanged on every row; allocations identical; every exact count (Tier C
and D) identical; no efficiency row moved by more than 5 points. The only row past the
gate's threshold anywhere in the run is an improvement unrelated to this change
(`Script_AdvanceFrameWrite`, -19.6%, the day's reading of a Tier A row). The `full` load's
+3.6% is two `memcpy` calls of ranges 3 KB shorter than before; the reference itself read
+7.3% against the committed baseline on that row, so it is the day, not the change.

## 2026-09-13: scattershot's byte hash becomes the framework's own (ROADMAP 3.4, hard rule 3)

`Scattershot::GetHash` (the block table's state-bin hash) and `ScattershotThread::GetHash`
(the RNG chain behind `GetRng`/`GetTempRng`) mixed `std::hash<std::byte>` per byte, which
MSVC's STL implements as FNV-1a over the byte and libstdc++ as the byte itself, so the same
seed took a different search path on Linux from the first pellet (docs/compilers.md). Both
now call `HashByte` in `Scattershot.hpp`, FNV-1a over the byte, the value MSVC computed all
along; `test_scattershot_hash.cpp` pins it and the chain from seed 3. Interface unchanged.

Measured, MSVC Release, the `^BM_Scattershot` family against the reference (machine factor
1.00), fastest of nine:

| row | reference | current | delta | cycles |
|---|---|---|---|---|
| `Scattershot_GetHash/0` | 21.7 ns | 21.6 ns | -0.3% | -0.7% |
| `Scattershot_GetHash/1` | 10.1 ns | 10.0 ns | -0.9% | -0.8% |
| `Scattershot_UpsertBlock_Novel/1000` | 0.1 ms | 0.1 ms | +0.3% | +0.1% |
| `Scattershot_UpsertBlock_Novel/50000` | 6.2 ms | 6.4 ms | +2.8% | +3.1% |
| `Scattershot_UpsertBlock_Redundant` | 65.3 ns | 65.9 ns | +1.0% | +0.8% |
| `Scattershot_UpsertBlock_Improve` | 93.5 ns | 93.8 ns | +0.3% | +0.2% |

Allocations identical on every row. Exact counts: the CI-sized Tier D workload reads its
committed counts unchanged on the fixed MSVC build (2,981,801 frame advances, 10
solutions), and on Linux, where it read 2,867,262 and 11 before, it now reads the same
2,981,801 and 10 with GCC 15 and Clang 21; `perf/baselines/tierd-ci-linux.json` is gone.
Builds clean with warnings as errors on MSVC, clang-cl, GCC 15 and Clang 21; 57 tests pass.
Not measured: the full Tier D workloads, whose Windows counts cannot change (the hash value
is the same function) and whose times do not depend on this.

## 2026-09-12: relative gate, performance-core pinning, pre-flight checks, CPU cycles (ROADMAP 1.3)

No framework code changed (`tasfw-core`, `tasfw-scattershot`, `tasfw-resources` untouched).
The runner and the harness did, as "Running the suite" now describes: `perf.ps1` runs the
baseline commit's binaries from `perf\reference\` interleaved with the current ones and
`perf_compare.py --reference` gates time and efficiency against them; Tier D is pinned to
the performance cores (`0x5555` deterministic, `0xFFFF` throughput) and the scaling family
to `0xFFFF`; a pre-flight refuses a VM or a busy CPU, notes missing Defender exclusions,
switches the power plan and calibrates; every benchmark reports `cycles`
(`tasfw-perf/src/measure.cpp`: `QueryThreadCycleTime`, a per-thread `perf_event` on Linux
where the kernel allows one), and `bitfs-turn` prints `process cycles` per stage
(`ProcessCycles.cpp`, `QueryProcessCycleTime`, an inherited `perf_event` on Linux). The
harness call sites moved from `AllocCount`/`ReportAllocs` to `BeginMeasure`/`EndMeasure`.
The reason is the drift history in the Tier D section: three days of false regressions
from the machine, not the code.

Measured while setting it up (MSVC Release; reference = the 63b8ee3 binaries that produced
the committed baseline, saved that evening):

- Calibration, `LibSm64Fixed_FrameAdvance` on the reference binary: 14.39 and 14.62 us on
  two launches against 14.81 us in the baseline (machine factor 0.97 and 0.99), under the
  High performance plan.
- `BinaryStateBin_Pack`, reference 114.5 ns against current 115.2 ns (+0.7%; -1.6% against
  the baseline's 117.1 ns), 344 cycles per iteration, a 3.0 GHz effective clock.
- The cooked `Win32_PerfFormattedData` CPU counter is unusable at script start-up: its first
  call reported 13% (the previous interval, which was the script's own start) and the next
  ones 0%, and the first full launch refused itself. The raw idle-time delta over the same
  three seconds reads 3.8 to 4.0% on the idle desktop (Corsair services and Edge); the
  check uses that and gates at 8%.
- Cost: Tier A to C launch twice as many processes (66 instead of 33); Tier D takes about
  ten minutes instead of five. A full run is about 22 minutes.
- The full MSVC run (reference interleaved, 74 rows): machine factor 0.96, the High
  performance plan and the pinning reading 4% faster than the day the baseline was saved.
  Against the reference, 71 rows within +8% / -6%, every exact count identical, allocations
  identical, efficiency within 5 points; Tier D deterministic 134.0 s reference against
  132.7 s current (-1.0%; the committed baseline said 149.1 s, which the old absolute gate
  would have read as an 11% improvement of nothing), throughput 70.6 against 71.8 s
  (+1.7%). Over the gate: `Script_AdvanceFrameWrite` +12.1%, `Script_GetInputs_Uncached_Depth/1`
  +16.6% and `/4` +16.5%, the three layout-sensitive rows the noise-control notes already
  name, each about 19 ns, on framework code that did not change; the reference build is the
  perf binary without the harness addition, so the attribution procedure above has already
  run.
- The full clang-cl run: machine factor 0.96 as well; counts, allocations and efficiency
  as MSVC's; Tier D deterministic 144.9 s reference against 150.0 s current (+3.5%),
  throughput 70.1 against 68.6 s (-2.1%). Over the gate, different rows from MSVC's, which
  is the layout signature the noise-control notes describe: `Inputs_GetClosestInputByYawHau_PartialMag`
  +15.2%, `Inputs_GetClosestInputByYawExact` +12.6%, `Script_GetInputs_Uncached_Depth/1`
  +15.3% (`GetClosestInputByYawHau` +9.9%, `/4` +9.3%, `/16` +8.6% under it); the same
  rows on MSVC moved -2.5% to +0.3%. `Inputs.cpp` and the framework are byte-identical
  between the two binaries. Baselines and reference binaries for both compilers re-saved
  from these runs; the next change's compare will carry the `cycles` column on every row.
- Linux: GCC 13 and Clang 17 (the CI container) and GCC 15.2 and Clang 21.1 (26.04) build
  the new files with warnings as errors and pass the DLL-free tests; in the containers the
  kernel refuses the `perf_event`, so the rows carry `allocs` and no `cycles`, as intended.
- The first full run stalled for 45 minutes on the last scaling launch: the family had been
  pinned to the performance cores' 16 logical CPUs (`0xFFFF`) for this change, and one
  thread of the 16-thread `FrameAdvance` row died with `STATUS_RESOURCE_NOT_OWNED` while
  the rest waited at the end barrier with 5 s of CPU between them. Ten launches per
  configuration afterwards (`scripts\perf_scaling_hang.ps1`): current pinned 9 ok 1 hung,
  reference pinned 9 ok 1 hung, current unpinned 10 ok, reference unpinned 10 ok. The
  pinning was the trigger, the bug is older than this change (ROADMAP 3.12). The family
  and the throughput run are unpinned as before; only the deterministic Tier D run is
  pinned, one thread per core.

## 2026-09-12: `dirty` re-baseline measured and dropped; copy-on-write baselines; benchmark rows re-anchored; baselines re-saved (ROADMAP 2.3)

The ROADMAP 2.3 follow-up, tried and measured: `LibSm64` in `dirty` mode took a new
baseline at a save once the loads under the current one had written back four times the
size of both sections, which in the scattershot is the base save opening each shot after
the previous shot's ~1,700 loads. To make baselines cheap enough for that, a baseline now
holds copy-on-write pages the fault handler fills in before a page's first write instead
of a whole-section snapshot (no copy when a baseline is taken, memory only for the pages
written since it began, kept while a live slot's state names it); that part stays. The
re-baseline rule does not: interleaved runs of the pre-change build (A), the build with the
rule (B) and the same build in `fixed` (F), each triple back to back on the idle machine,
MSVC Release, VM stopped:

| Workload | A `dirty` before | B `dirty` with the rule | F `fixed` |
|---|---|---|---|
| Tier D deterministic, 8 threads, cost model off | 152.6 s | 149.7 s (79 baselines per thread) | 133.8 s |
| Tier D throughput, 16 threads, cost model on | 86.4 s | 87.3 s (977 baselines per thread) | 72.6 s |

Counts identical on the deterministic workload. The set regrows to 526 pages within a shot
whatever the baseline (pellets die, the level reloads), so a shot's loads restore as much
as before; with the cost model saving every ~100 loads the rule fired at nearly every save,
7.8 million first-write faults in the run, and the baseline's cost inside `save` made the
cost model save less. Final code (copy-on-write baselines, taken at the first save of a
run only), the same triple:

| Workload | A `dirty` before | C `dirty` final | F `fixed` |
|---|---|---|---|
| Tier D deterministic, 8 threads, cost model off | 173.0 s | 161.7 s | 147.2 s |
| Tier D throughput, 16 threads, cost model on | 105.7 s | 106.0 s | 84.8 s |

Counts identical on the deterministic workload (55 / 18,014,927 / 608 / 1,038,084). The
copy-on-write baselines change no per-save or per-load work: `dllcheck` on the pinned DLL
reads 7.2 us per dirty save and 7.0 us per load 60 frames into the run, leak scan zero
bytes, as before. The machine drifted between triples with nothing else running (`fixed`
133.8 s in one triple, 147.2 s in the next), so only the columns of one triple compare
with each other; across the four triples `dirty` came out 10 to 12% behind `fixed` on the
deterministic workload and 19 to 25% behind on the 16-thread one.

The `BM_LibSm64*` families now anchor 60 frames after the run's first slot (the `dirty`
save and load rows read 7.1 and 7.0 us instead of the 0.1 us of an empty set) with the
frame-advance row registered last in each family, so the save and load rows measure the
warm-up set (3,000 idle frames from a moving Mario can end in a death, which reloads the
level and quadruples the set). Both committed baselines (`perf/baselines/tyler-desktop.json`
and `-clang.json`) were re-saved from the final code, so the `Light` rows are gone and the
`Fixed` and `Dirty` rows are gated from here on: `dirty` save and erase 7.1 us, load 7.0 us
(clang 7.2 / 7.1), thread scaling 7.2 us at one thread to 9.8 us at sixteen (clang 7.6 to
10.3), Tier D 149.1 s and 83.5 s (clang 151.5 s and 85.7 s) as the machine ran that hour,
about 10% slower than its fast readings earlier in the day.

Measurement note: the same workloads launched from a detached, hidden PowerShell host read
20 to 45% slower (deterministic `fixed` 162 s, `dirty` 203 s) than when launched from the
agent's tool or a console, with nothing else running and the CPU at full clock. Launch
measurements from a console.

## 2026-09-12: three save modes in `LibSm64`; `dirty` measured against `fixed` (ROADMAP 2.3)

`LibSm64Config::saveMode` replaces the `lightweight` flag: `full` (both sections), `fixed`
(the hand-tuned slices, unchanged) and `dirty` (write-protected pages, copy what the game
wrote since a baseline the resource takes at the first save of a run; docs/libsm64.md,
"Savestates"). The Tier B families are now `^BM_LibSm64Full`, `^BM_LibSm64Fixed` and
`^BM_LibSm64Dirty`; the baselines still carry the old `Light` rows, which read `MISSING`,
and the `Fixed` and `Dirty` rows read `NEW` until the baseline is re-saved after review.
The scaling family and the Tier C and D workloads ran in `dirty`. MSVC Release, VM stopped.

| Tier | Result |
|---|---|
| A time rows | 0 regressions; `Script_GetInputs_Uncached_Depth/1` and `/4` -15% (the layout-sensitive rows on record) |
| B, `Fixed` family (new rows) | save and erase 43.0 us, load 43.5 us, fresh save 277 us, frame advance 14.3 us, 28.3 ms / 285 ms resident for 100 / 1,000 slots: the old `Light` numbers |
| B, `Dirty` family (new rows) | as written, the benchmark anchors right after the first slot, so its saves and loads had nothing to copy (0.1 us); the meaningful number is `dllcheck`'s, measured 60 frames into the run: 7.3 us save, 7.0 us load for 122 pages |
| B, `Full` family | unchanged (175 to 185 us) |
| B, thread scaling | frame advance flat; save and erase 6.8 / 6.8 / 7.0 / 6.9 / 9.6 us at 1 / 2 / 4 / 8 / 16 threads against 40 to 62 us (-83%), with about 120 dirty pages per state |
| allocations, exact counts | 0 / 0 regressions |
| C (oscillation, downhill, sweep) | -6.7%, -5.1%, -2.7%, counts identical |
| D deterministic, 8 threads, cost model off | counts identical (55 / 109,958 / 520,052 / 0). Paired runs of the same build: `fixed` 134.9 s, `dirty` 139.8 s (+3.6%); the suite read 141.5 s against the 139.6 s baseline (+1.4%). Each thread's dirty set reaches 525 pages (2.1 MB) because pellets die and the level reloads, so every load restores more than the 1.5 MB slices |
| D throughput, 16 threads, cost model on | `dirty` 87.5 s against the 74.9 s baseline (+17%) and a paired `fixed` run at 71.9 s (+22%); the cost model, measuring dearer saves, made 30,568 automatic saves instead of 69,786 and replayed 3% more frames. Not count-gated (non-deterministic) |

Conclusion for this workload: `dirty` wins by 5 to 6x per save or load while the set is
small, loses once the search's set has grown to 2.1 MB, and the 16-thread run pays most.
Decision (maintainer, 2026-09-12): the committed pipeline config and both Tier D workloads
select `fixed`, the faster mode for the BitFS search as it stands, so the gated Tier D rows
keep measuring what the pipeline runs; `dirty` stays the code default for tests, tools,
other builds and Linux. With `fixed` in the committed configs the suite reads 135.1 s
(-3.2%) and 74.2 s (-0.9%) against the baselines, counts identical, zero regressions. A
resource-internal re-baseline when many loads have hit a large set would recover the gap
(ROADMAP 2.3); it is not implemented.

A first suite run read the deterministic row at 221.8 s (+59%); it did not reproduce in
three later runs (139.8, 141.5 s) and is treated as interference, like the 156 s reading
on 2026-09-08.

Same day, after the maintainer's review of how scripts and the framework relate (AGENTS.md
hard rules 9 and 10): the layout check left `LibSm64` and the framework. It is now the
`VerifyLayout` script in tasfw-scripts, reading through `resource->addr()`; the pipeline
runs it once on one resource before its first stage instead of once per thread through a
`Resource` virtual, the dry run and `dllcheck` print its report, and the fixed-slice
coverage report moved into `dllcheck`. `Resource::verifyLayout` is gone, and the
`PlayMovie` helper that had briefly been added to `Resource.hpp` with it. Sixteen start-up
checks became one; nothing on the search path changed. Re-measured in `fixed` after the
machine had idled: deterministic 134.5 s (baseline 139.6 s, -3.7%), throughput 69.5 s
(baseline 74.9 s, -7.2%), counts identical, zero regressions. An earlier suite run that
started three minutes after a two-compiler build-and-test pass read 192.8 s and 89.1 s with
the same phase split as the fast runs (load 6%, frame advance 25%, other 67%), so the whole
process was slowed uniformly; reruns on the idle machine came back at the numbers above.
Third such reading today: do not take Tier D right after a large build.

## 2026-09-08: hardcoded object slots verified at start-up (ROADMAP 2.4)

Nothing on a per-frame path changed. `LibSm64::objectCheckReport` runs inside
`layoutCheckReport`, so once per scattershot thread from `verifyLayout` (three `addr`
lookups and a handful of compares per declared slot), and `bitfs-turn --dry-run` plays to
the first stage's frame once. MSVC Release against the committed baselines, Docker Desktop's
VM stopped:

| Tier | Result |
|---|---|
| A and B time rows | 0 regressions over 10%; 4 rows faster (`LibSm64Scaling_SaveErase` at 1, 2 and 4 threads, -13% to -17%; `Resource_SaveLoadState` -56%, the layout-sensitive row already on record). The untouched DLL rows drifted +1% to +5% (`FrameAdvance` 13.7 -> 14.4 us). |
| allocations, exact counts | 0 / 0 regressions |
| scaling efficiency | 1 flag: `SaveErase` at 8 threads fell more than 5 points below the baseline's efficiency because its 1-thread row ran 13% faster than baseline while the 8-thread row ran 6% faster. Every absolute time in the family improved; the gate reads a ratio, and a faster single thread lowers it. |
| C (oscillation, downhill, sweep) | +5.2%, -1.2%, +4.2% |
| D exact counts | identical: 55 solutions, 109,958 blocks, 520,052 scripts, 0 validation failures |
| D wall | 142.3 s (+1.9%) and 75.6 s (+0.9%); the machine was back at baseline pace for this run |

## 2026-09-08: renamed-symbol fallback in `LibSm64::addr`; the Linux `.so` measured (ROADMAP 2.1, 3.4)

`LibSm64::addr` now resolves a symbol with the new non-throwing `SharedLib::tryGet` and,
only when that fails, looks the name up in `LibSm64SymbolAliases` for the decomp's renamed
spelling (docs/libsm64.md, "Renamed symbols"); the lightweight slice-coverage checks in
`layoutCheckReport` are skipped where lightweight saves do not exist (Linux). On the pinned
DLL every symbol the search asks for resolves on the first lookup, so the per-call work is
the same single `GetProcAddress` as before plus a null test; nothing per frame changed.
MSVC Release against the committed baselines, Docker Desktop's VM stopped:

| Tier | Result |
|---|---|
| A and B (time rows) | 0 regressions over 10%; 3 rows faster (`Script_GetInputs_Uncached_Depth/1` -10.9%, `/4` -12.2%, `Resource_SaveLoadState` -56.3%, the layout-sensitive rows noise control already lists). Everything else within +1% to +6%, the DLL's own `FrameAdvance` rows included (13.7 -> 14.3 us), so the day's drift, not the change. |
| allocations, exact counts, scaling efficiency | 0 / 0 / 0 regressions |
| C (oscillation, downhill, sweep) | +2.2%, -7.2%, -1.0% |
| D exact counts | identical: 55 solutions, 109,958 blocks, 520,052 scripts, 0 validation failures |
| D wall | see below |

The Tier D wall rows tripped the gate and took an hour to run down. The suite read
155.5 s / 85.7 s (deterministic / throughput; +11% / +14%), two `-TierDOnly` reruns 153.0 /
86.2 and 154.0 / 86.9, and a stash A/B of the pre-change tree in between read 141.9 / 71.1,
which looked like a real regression with identical counts. Bisecting said otherwise: with
only the `addr` body reverted the run read 155.1 / 84.2, and with `LibSm64.hpp`/`.cpp` at
HEAD and only the unused `tryGet` added it read 165.8 / 90.5, a binary that cannot be
slower for any reason. Four interleaved runs of the deterministic workload then read
pre 159.0, post 162.6, pre 160.7, post 158.1 s: pre and post agree within 0.3% and the
machine, with no VM and no other process above 1% CPU, had simply drifted from 140 s to
160 s on the same workload over the afternoon (commit charge was 33.6 of 36.3 GB). The
change costs nothing measurable. Two things learned for the procedure: a single A/B on a
drifting machine can point the wrong way, so a Tier D wall regression with identical counts
needs interleaved pre/post runs before it counts (Tier D section); and a suite run right
after long builds and container work is a poor sample.

Linux, first numbers (`dllcheck` on bitfs-sbb's JP `.so` at frame 3330, Ubuntu 26.04
container on this machine, so not comparable with the Windows rows): frame advance 21.0 us
(GCC 15) / 22.4 us (Clang 21), dirty-page save 44.9 / 46.4 us, load 44.1 / 41.6 us, `dlsym`
33 / 37 ns. Windows `dllcheck` on bitfs-sbb's 2026 JP DLL: 8.5 us per frame, 41.0 us
lightweight save, 41.8 us load, 583 ns `GetProcAddress`, all layout checks passing.

## 2026-09-08: warning levels raised on every compiler (ROADMAP 1.7)

About 300 edits across the tree so that MSVC at `/W3`, clang-cl at `/W4` and GCC and Clang
at `-Wall -Wextra` build clean with warnings as errors: explicit casts of conversions that
were already happening (`float(a * b - c * d)` keeps the integer arithmetic and the
result), deleted dead locals and fields (several were `resource->addr()` lookups per call,
so a little less work), unnamed unused parameters, `int64_t` for the tracked-state hooks'
ad-hoc levels and `BitFsPyramidOscillation_Iteration`'s frames, a virtual destructor on
`Resource`, `snprintf` for `sprintf`. Exact counts identical everywhere: the deterministic
Tier D run gives 55 solutions, 109,958 blocks, 520,052 scripts and 0 validation failures on
both compilers, and the drift test still matches the DLL bit for bit.

Against the committed baselines (Tier A and B fastest of nine; Tier C exact; Tier D on the
`perf/tierd-*.json` workloads):

| Compiler | Tier A/B time rows over 10% | Allocation / count / efficiency regressions | Tier C (oscillation, downhill, sweep) | Tier D deterministic / throughput |
|---|---|---|---|---|
| MSVC | 0 (`M64_Load_10k` -11%, its layout flip back to 1.1 ms; re-saved) | 0 / 0 / 0 | +5.4%, -1.3%, +3.6% | 139.6 -> 140.8 s, 74.9 -> 73.3 s |
| clang-cl | 3, `Script_GetInputs_Uncached_Depth/1`, `/4`, `/16` (+17%, +12%, +14%) | 0 / 0 / 0 | +4.2%, +4.3%, +2.5% | 145.0 -> 145.9 s, 73.2 -> 75.5 s |

Two things were run down. The first full MSVC run read the deterministic Tier D at 156 s
(+11.7%); Docker Desktop's VM, started for the Linux checks, was running at the time, and
with it stopped the run reads 140.8 s. Do not measure with the VM up. Second, an A/B against
the pre-change tree (stash, rebuild the perf binary, measure, restore) on the rows that
moved: the MSVC oscillation row reads 772.8 ms before and 777.4 ms after (+0.6%; the rest of
its +5% against the baseline is the day's drift, present before the change), and clang-cl's
uncached `GetInputs` rows read 178 / 212 / 304 ns before and 201 / 226 / 334 ns after. That
path changed only in that `GetAdhocLevel` returns `int64_t` (one sign extension fewer) and
`Script::_initialFrame` widened into what was padding, and on MSVC the same rows moved the
other way (-10%); it is the code-layout sensitivity of these rows that noise control
already describes, so they were re-saved. The search itself did not move on either compiler.

## 2026-09-08: Tier B thread scaling and memory per slot (ROADMAP 1.3); json 3.12

No framework code changed. The new Tier B rows on both compilers (per-thread times;
efficiency relative to one thread, from each run's own rows):

| Row | 1 thread | 2 | 4 | 8 | 16 |
|---|---|---|---|---|---|
| `Scaling_FrameAdvance`, MSVC | 14.2 us | 99.7% | 98.6% | 96.1% | 80.3% |
| `Scaling_FrameAdvance`, clang-cl | 14.4 us | 99.9% | 99.9% | 98.6% | 82.8% |
| `Scaling_SaveErase` (lightweight), MSVC | 40.4 us | 97.9% | 98.6% | 92.9% | 65.0% |
| `Scaling_SaveErase` (lightweight), clang-cl | 40.8 us | 102% | 102% | 94.5% | 66.7% |

Efficiency moved up to 4 points between the family run and the full run that followed it
on the same binary (8-thread saves 92.9 to 89.0 on MSVC), which is why the gate is 5 points
and stops at 8 threads.

| Row | Time | `stateBytes` | `rssPerSlot` |
|---|---|---|---|
| `Full_ResidentPerSlot/100` | 121 ms | 7,279,456 | 7,282,688 |
| `Light_ResidentPerSlot/100` | 27.3 ms | 1,500,000 | 1,498,317 |
| `Light_ResidentPerSlot/1000` | 279 ms | 1,500,000 | 1,502,552 |

The full runs against the committed baselines: Tier C within 5% and Tier D within 2% on
both compilers with identical counts (55 solutions, 109,958 blocks, 520,052 scripts, 0
validation failures); no allocation, count or efficiency regression. Six Tier A and B time
rows were over the gate on unchanged code and were re-saved, each after a re-run and, where
the number was large, a perf binary built without the new benchmark code to attribute it:

| Row | Baseline | Now | Cause |
|---|---|---|---|
| `LibSm64Light_SaveErase`, `_Load` (both compilers) | 37 us | 41 to 42 us | the 1.5 MB copy's second state, every run today but one (noise control) |
| `Resource_SaveLoadState`, MSVC | 149 ns | 340 ns | the perf binary's own layout: 150 ns when built without the new benchmarks |
| `Scattershot_UpsertBlock_Improve`, clang-cl | 91.5 ns | 128 ns | same: 93.7 ns without them |
| `Script_GetInputs_Uncached_Depth/1`, `/4`, MSVC | 125 / 158 ns | 140 / 176 ns | layout from earlier today (138 / 172 ns without the new benchmarks too); the rows noise control already names |
| `SlotManager_LoadSlot/100`, clang-cl | 110 ns | 89 ns | layout the other way (90.5 ns without them) |

`M64_Load_10k` on MSVC, re-saved at 1.2 ms earlier in the day, read 1.1 ms again (-5.7%):
the same layout sensitivity, inside the gate this time.

## 2026-09-08: `tasfw-scripts-scattershot-bitfs-dr` gets the shared optimization flags (ROADMAP 1.5)

The library holding `Scattershot_BitfsDr.cpp` and `StateTracker_BitfsDr.cpp` was the one
first-party target never passed to `add_optimization_flags`, so it built without LTO (and,
on GCC, without the `-Wno-missing-requires` every sibling has, which is how the omission
surfaced: the only warnings left in the GCC job). No source under measurement changed; the
same change fixed the last MSVC warnings (an `int` literal for a float in
`StateTracker_BitfsDr.cpp`) and moved the test helpers' `getenv` into `tasfw-testing`.

Against the committed baselines (Tier A and B fastest of nine, Tier C exact counts, Tier D
on the two `perf/tierd-*.json` workloads):

| Compiler | Time rows over 10% | Allocation / count regressions | Tier C (oscillation, downhill, tracker sweep) | Tier D |
|---|---|---|---|---|
| MSVC | 3 on the first run, see below | 0 / 0 | +2.4%, -0.6%, +1.0% | deterministic 139.6 -> 140.7 s, 141.0 s on re-run, identical counts (55 solutions, 109,958 blocks, 520,052 scripts, 0 validation failures); throughput 74.9 -> 77.3 s, 73.5 s on re-run |
| clang-cl | 1 (`LibSm64Light_SaveErase` +13%) | 0 / 0 | +0.7%, -1.1%, -0.5% | deterministic 145.0 -> 145.9 s, identical counts; throughput 73.2 -> 70.7 s |

The MSVC rows over the gate: `Resource_SaveLoadState` read 217.9 ns, its known bimodal
value, and 148.4 ns on a re-run of its family; `LibSm64Light_SaveErase` +15.6%, then +0.3%
on re-run; both are the placement-sensitive rows described under noise control.
`M64_Load_10k` stayed at 1.2 ms against 1.1 ms across three runs (+13.0%, +11.7%, +13.8%)
and returned to 1.1 ms (+2.1%) when the `add_optimization_flags` line alone was removed and
the perf binary relinked; clang-cl's row moved +3.6%. m64 loading calls nothing in that
library, so this is link-time code layout on MSVC, and the `BM_M64` family rows in
`perf/baselines/tyler-desktop.json` were re-saved from the run with the change; every other
family keeps its baseline rows.

## 2026-09-08: Tier C and Tier D land (ROADMAP 1.3); first numbers

No code under measurement changed; these are the first baselines for the new rows, on the
pinned DLL and movie at frame 3330, MSVC and clang-cl agreeing on every count.

Tier C (`^BM_Framework`, cost model off, per iteration):

| Workload | Wall | Frame advances | Saves | Loads | Allocs | Overhead |
|---|---|---|---|---|---|---|
| `PyramidOscillation` (quadrant 4, does not assert from here; 20 output frames) | 750 ms | 42,923 | 0 | 1,389 | 404.6 k | 5% |
| `DownhillAngle_PyramidUpdate` (1,000 calls) | 3.0 ms MSVC, 2.4 ms clang-cl | 1,000 | 0 | 1,000 | 56.0 k | n/a |
| `TrackerSweep` (500 frames) | 7.7 ms | 500 | 0 | 1 | 14.5 k | 14.5% |

Read the allocation column: about 9 heap allocations per frame advanced in the nested-script
oscillation, 56 per downhill-angle call (the `PyramidUpdateMem` import), 29 per tracked
frame. That is the remainder of ROADMAP 3.7 and the input to 3.8.

Tier D (`bitfs-turn`, `tilt-target` from frame 3330, 100 pellets per shot):

| Run | Wall | Counts |
|---|---|---|
| Deterministic, 600 shots, 8 threads, cost model off | 140 s | 520,052 scripts, 109,958 blocks, 55 solutions, 18,014,927 frame advances, 608 saves, 1,038,084 loads, 0 validation failures; 121 MB peak resident |
| Throughput, 1,200 shots, 16 threads, cost model on | 74 s | 16.1 shots/s, 13.7 k scripts/s, 475 k frame advances/s; 686 MB peak resident |

An 800-shot deterministic run gave the same counts on MSVC and clang-cl to the last frame
advance (24,229,711), which is the reproducibility ROADMAP 4.5 restored.

The gates were checked by mutation before the baselines were committed: one extra
save/advance/load per `LoadBase` call fails Tier C on counts (`frameAdvances 42923 -> 44331`
in the oscillation, `500 -> 501` in the sweep) as well as time and allocations; a 3x
`GetHash` loop fails Tier A at +189% and +273%. One row of the first MSVC baseline run,
`Resource_SaveLoadState`, read 217 ns against 155 ns before on unchanged code and 149 ns on
a re-run of its family: the per-process bimodality described under noise control. The
family's rows in the baseline were taken from the re-run.

## 2026-09-08: `Revert` drops a reverted child's desynced saves (ROADMAP 4.5)

Correctness fix on a per-script path. `Revert` used to move every save of a reverted child
into the parent's bank when none of them was synced; it now moves only saves at or before the
child's first written frame (in practice none, so the bank is simply dropped and its slots
recycled). Less work, fewer live slots, and the parent's bank no longer accumulates a save
per reverted pellet.

Tier A and Tier B, fastest of nine, against the committed baselines:

| Compiler | Rows | Regressions > 10% | Allocation regressions | Notes |
|---|---|---|---|---|
| MSVC | 52 | 0 | 0 | every row within -9.5% .. +3.3% |
| clang-cl | 52 | 0 | 0 | `GetInputs_Uncached_Depth/1` -11% and `LibSm64Light_SaveErase` -13%, the two rows already known to flip with code layout and process placement |

The end-to-end workload (400-shot deterministic `tilt-target` at frame 3330, seed 3, 100
pellets per shot; old `Revert` -> new, back-to-back on the same machine, counts summed over
threads as `bitfs-turn` prints them):

| Run | Validation failures | Wall | Frame advances | Saves | Loads |
|---|---|---|---|---|---|
| 4 threads, lightweight | 10 -> 0 | 147 -> 157 s | 10.88 M -> 11.97 M (+10%) | 26.3 k -> 28.9 k (+10%) | 676 k -> 710 k (+5%) |
| 4 threads, full saves | 0 -> 0 | 214 -> 215 s | 11.70 M -> 12.04 M (+3%) | 2.7 k -> 2.9 k (+9%) | 716 k -> 710 k (-1%) |
| 1 thread, lightweight | 5 to 8 -> 0 | 283 to 291 s -> 329 s | (binary without counters) | | |

Read the counts, not the wall column: the same binary ran the full-save workload in 249 s
and 215 s an hour apart, so wall time swings by up to 15% here. The extra frame advances are
replays that used to stop at a save made with reverted inputs, and the old runs also skipped
the pellets of every failed shot (10 of 400 in the lightweight run). Saves rise because a
pellet's automatic saves are now dropped with the pellet and the next one earns its own.

What the fix buys besides correctness: the lightweight and full-save runs now perform the
identical search (26 solutions and 709,843 loads in both), so the outcome of a deterministic
run no longer depends on which savestates the cost model happened to create. Before, the two
modes found 27 and 38 solutions from the same seed.

## 2026-09-08: recycled savestate buffers (ROADMAP 3.9) and the first Tier B benchmarks

`SlotManager` used to construct a fresh `TState` for every save (`save()` then grew empty
vectors, zero-filling them) and destroy it on erase or eviction. Erased and evicted states
now go to a bounded pool (32 states, pooled memory counted against the slot budget) and the
next `CreateSlot` reuses one, so the save is a single copy into already-sized buffers.

`dllcheck`, MSVC, single thread (before -> after):

| Primitive | Save | Load |
|---|---|---|
| Full (7.3 MB) | 1561 -> 191 us | 197 -> 222 us |
| Lightweight (1.5 MB) | 285 -> 50 us | 42 -> 53 us |

The Tier B family that now gates this (`bench_libsm64.cpp`, fastest of nine, MSVC / clang-cl):

| Benchmark | MSVC | clang-cl | allocs/iter |
|---|---|---|---|
| `LibSm64Full_SaveErase` (recycled) | 189 us | 192 us | 3 |
| `LibSm64Full_SaveFresh` | 1.26 ms | 1.26 ms | 5.25 |
| `LibSm64Full_Load` | 189 us | 189 us | 1 |
| `LibSm64Light_SaveErase` (recycled) | 42 us | 44 us | 3 |
| `LibSm64Light_SaveFresh` | 278 us | 284 us | 5.07 |
| `LibSm64Light_Load` | 44 us | 41 us | 1 |
| `LibSm64*_FrameAdvance` (neutral inputs at frame 3330) | 14.3 us | 14.2 us | 0 |

A recycled save now costs the same as a load in both modes (the 3.9 bar was 2x). The three
allocations per recycled save are the slot's map node and the two access-order map nodes;
the fresh save adds the two buffers (and their growth). Tier A on MSVC: 0 regressions, 10
improvements, among them `SlotManager` create + erase -22 to -56% and create at the cap -15
to -26% (the fake state is 256 bytes, so that is the map churn the pool removes, not the
copy). clang-cl: the same `SlotManager` gains, and four rows the pool does not touch read +12 to
+19% against the previous baseline. Re-run: `LoadSlot` at 100 slots flips between 93 and
104 ns from process to process (the bimodality described under noise control), while
`GetInputs` uncached at depths 1, 4 and 16 is stable at 200 / 226 / 333 ns, against
169 / 202 / 296 in the previous baseline and 204 / 246 / 406 before the 3.7 work. That
loop calls nothing the change touched and MSVC's rows did not move, so this is the
code-layout sensitivity noted under noise control; the baseline was re-saved with the new
values.

## 2026-09-07: allocation-free ad-hoc levels, cheaper child scripts and trackers (ROADMAP 3.7)

Measured first with the new allocation counter: a frame advance with a trivial tracker cost
64 heap allocations on MSVC, an empty child script 53, an empty `ExecuteAdhoc` 9. MSVC's
`std::map` allocates a head node in its constructor, a `Script` holds six such containers
per ad-hoc level, and every pop replaced a level by assigning a fresh `T()`. Changes:
`LevelStack` constructs every level (including 0) on first use and resets popped levels in
place (`clear()`, `BaseScriptStatus::Reset()`); `ExecuteAdhocBase` and `Initialize` no
longer pre-create containers; `Revert`/`ApplyChildDiff` take the child's save bank as a
pointer that is null when the child never saved; tracked-state entries are created on first
insert and looked up with `find()`; the `dynamic_cast` in `GetTrackedState` became a type-tag
compare; statuses are moved out of finished scripts and `GetTrackedState` returns a
reference. While at it, a `SlotHandle` move that copied the slot id (so every save a child
handed to its parent on `Modify` was erased by the child's bank and later replayed) was
fixed and pinned by a test, and `LevelStack::operator[]` was split so MSVC keeps inlining it
(docs/compilers.md).

Before and after are both measured with the counting binary, fastest of nine:

| Benchmark | allocs/iter | MSVC | clang-cl |
|---|---|---|---|
| Frame advance with a trivial tracker | 64 → 14 | 2.18 → 0.83 us (-62%) | 2.41 → 0.96 us (-60%) |
| Frame advance with a recursive tracker | 65 → 19 | 2.36 → 1.08 us (-54%) | 2.72 → 1.26 us (-54%) |
| `Execute<EmptyScript>` | 53 → 11 | 1.48 → 0.67 us (-55%) | 2.37 → 0.43 us (-82%) |
| `Execute` / `Modify<OneFrameScript>` | 62 → 31 | 1.97 / 2.06 → 1.13 / 1.17 us (-43%) | 2.05 / 2.15 → 1.02 / 1.14 us (-50% / -47%) |
| `ExecuteAdhoc`, one frame + revert | 15 → 5 | 571 → 296 ns (-48%) | 566 → 271 ns (-52%) |
| `ModifyAdhoc`, one frame | 15 → 5 | 608 → 328 ns (-46%) | 657 → 358 ns (-46%) |
| `ExecuteAdhoc`, empty lambda | 9 → 2 | 262 → 283 ns (+8%) | 248 → 81 ns (-68%) |
| `AdvanceFrameWrite` / `AdvanceFrameRead` | 2 / 1 | 179 / 259 → 170 / 229 ns | 252 / 354 → 224 / 366 ns |
| Write one frame + `Load` back | 3 | 202 → 176 ns (-13%) | 215 → 171 ns (-21%) |
| `LongLoad` to root and back, depth 1 / 16 | 1 | 243 / 4130 → 209 / 3880 ns | 252 / 4390 → 194 / 2630 ns |
| `GetInputs` uncached, depth 1 / 16 | 1 | 126 / 322 → 138 / 315 ns | 204 / 406 → 169 / 296 ns |

Clang-cl: 16 improvements, 0 regressions. MSVC: 10 improvements; the two `GetInputs` depth
1 and 4 rows read +10% against an unusually fast before-run but are 8% and 4% faster than
the committed baseline, and the empty `ExecuteAdhoc` is the one MSVC case that got slower:
its two remaining allocations are MSVC's `std::map` move constructor (it gives the moved-from
map a new head) and the returned status's own diff, which cost more than the seven it no
longer does. All 616 test assertions unchanged on both compilers. Other families: all
within noise, allocation counts identical.

Two effects of the counting binary itself, visible against the previous baselines and now
baked into the re-saved ones: `SlotManager_CreateErase/100` measures 350 ns in the suite and
215 ns standalone (the per-process heap-layout effect described above), and clang-cl's
`Execute<EmptyScript>` rose from 1.5 to 2.4 us before any core change, consistent with
clang eliding new/delete pairs when `operator new` is the library's and no longer being able
to once a replacement is visible under LTO. Both compilers now measure the un-elided cost,
which is the honest one for code that runs on MSVC as well.

What remains in a tracked frame (0.8 us, 14 allocations): the head nodes MSVC allocates for
the containers the tracker actually touches, one `inputsCache` node per frame, the
`unordered_map` entry for the tracker's own tracked states, and the moved status. A flat or
pooled per-level container would remove most of it (ROADMAP 3.7, remaining).

## 2026-09-07: per-level bookkeeping as a `LevelStack` (ROADMAP 3.7)

`Script` kept six `std::unordered_map<int64_t, ...>` keyed by ad-hoc level, hashed on every
access and allocated on every level push. Levels are a stack, so they are now a
`LevelStack<T>` (`tasfw/LevelStack.hpp`): level 0 inline, higher levels heap-allocated once
and reused after pop. Tier A, MSVC, fastest of nine:

| Benchmark | before | after | delta |
|---|---|---|---|
| `ExecuteAdhoc`, empty lambda | 619 ns | 271 ns | -56% |
| `ExecuteAdhoc`, one frame + revert | 843 ns | 575 ns | -32% |
| `Execute<EmptyScript>` | 2.29 us | 1.56 us | -32% |
| `Execute<OneFrameScript>` | 2.69 us | 2.05 us | -24% |
| Frame advance with a trivial state tracker | 2.83 us | 2.22 us | -22% |
| `AdvanceFrameWrite` / `AdvanceFrameRead` | 216 / 297 ns | 192 / 265 ns | -11% |
| Write one frame + `Load` back | 270 ns | 201 ns | -25% |
| `LongLoad` to root and back, depth 16 | 7.53 us | 4.06 us | -46% |
| `GetInputs` uncached, depth 16 | 482 ns | 328 ns | -32% |

15 improvements, 0 regressions; all 536 test assertions unchanged. What remains in a
tracked frame (about 2.2 us) is constructing the tracker script object (six `std::map`s,
each of which allocates a head node on MSVC's STL), its three lifecycle sandboxes, and
copying its `CustomStatus` (which for the real trackers holds `std::vector`s). Those are the
next targets.

## 2026-09-07: cached symbol pointers in `LibSm64` (ROADMAP 3.7)

`Script::SetInputs` resolved `gControllerPads` three times per frame, `advance()` resolved
`sm64_update` and `getCurrentFrame()` resolved `gGlobalTimer` on every call, all through
`GetProcAddress`. `Resource` gained `setInputs()`; `LibSm64` caches the three pointers at
construction. Measured `GetProcAddress` cost on this DLL is 62 ns (`dllcheck` prints it), so
the frame-advance change is within noise (9.9 vs 9.7 us); hygiene, not a headline. Scripts
that call `addr()` per frame pay that 62 ns per call.

## First measurements (Tier A, 2026-09-07)

32-thread desktop at 3.0 GHz. MSVC 19.44 with `/arch:AVX2 /fp:precise /GL`; clang-cl 19.1 with
`-march=native -ffp-contract=off -flto=thin`. Fastest of nine pinned repetitions. Rounded.
These are the numbers to beat, and the ones that make "zero-cost" concrete.

| Operation | MSVC | clang-cl |
|---|---|---|
| `AdvanceFrameWrite`, root script, no tracker | 216 ns | 297 ns |
| `AdvanceFrameRead` (includes uncached input lookup) | 296 ns | 382 ns |
| `AdvanceFrameWrite` + `Save` | 0.94 us | 1.32 us |
| Write one frame, `Load` back to the previous save | 270 ns | 285 ns |
| `ExecuteAdhoc` with an empty lambda | 619 ns | 433 ns |
| `ExecuteAdhoc` writing one frame, then revert | 843 ns | 846 ns |
| `Execute<EmptyScript>` | 2.29 us | 2.11 us |
| `Execute<OneFrameScript>` | 2.69 us | 2.73 us |
| `AdvanceFrameWrite` with a trivial state tracker | 2.83 us | 3.08 us |
| `AdvanceFrameWrite` with a recursive state tracker | 3.08 us | 3.39 us |
| `GetInputs`, uncached, hierarchy depth 1 / 4 / 16 | 139 / 202 / 482 ns | 226 / 289 / 545 ns |
| `LongLoad` to root save and back, depth 1 / 4 / 16 | 0.36 / 0.88 / 7.5 us | 0.35 / 0.83 / 6.6 us |
| `SlotManager` create + erase at 100 / 10,000 live slots | 196 / 375 ns | 258 / 607 ns |
| `SlotManager` load at 1,000 / 10,000 live slots | 208 / 337 ns | 146 / 246 ns |
| `Scattershot::GetHash` on a 16-byte bin | 21 ns | 13 ns |
| `UpsertBlock` novel / redundant / improved | 104 / 67 / 95 ns | 100 / 64 / 93 ns |
| `Inputs::GetClosestInputByYawHau` (full magnitude) | 58 ns | 57 ns |
| `M64::save` / `M64::load`, 10,000 frames | 2.1 / 1.1 ms | 1.4 / 1.3 ms |

### First Tier B numbers (from `dllcheck`, 2026-09-07)

`dllcheck.exe res\sm64_jp_0.dll movies\bitfs-pyramid-jp.m64 3330 [--lightweight]`,
MSVC build, single thread, idle machine:

| Primitive | Cost |
|---|---|
| Frame advance (`sm64_update` plus `SetInputs`) | 9.5 to 10 us |
| Save, lightweight (1.5 MB) | 285 us |
| Load, lightweight | 42 us |
| Save, full (7.3 MB) | 1.4 ms |
| Load, full | 190 us |

A save cost 5 to 7 times its load in both modes at that point: every `SaveState` allocated and
zero-filled fresh vectors because slots were never reused. That is fixed (ROADMAP 3.9; the
2026-09-08 entry above has the after numbers): a save now costs about what a load does, so a
lightweight save is worth about 5 frame advances and a lightweight load about 5, which is what
the `shouldSave`/`shouldLoad` cost model is trading against.

What the Tier A and B numbers say together:

- The bare per-frame framework cost (216 ns on MSVC then, 170 ns now) is about 2% of a 10 us
  game frame. The hierarchy itself is close to zero-cost.
- A **state tracker cost about 2.6 us per frame** at that point, a quarter of a game frame,
  on every frame of every thread: every tracked frame instantiates a script, runs all three
  lifecycle phases inside ad-hoc sandboxes and reverts. The 3.7 entries above brought it
  to about 0.8 us.
- **Instantiating a child script cost about 2.2 us** even when it did nothing (0.7 us since
  3.7). Scripts that are run per frame (the downhill angle probes) pay this every time.
- `LongLoad` at depth 16 is 20x depth 1; the ancestor walk is linear and not free.
- Slot bookkeeping grows with live slots (three `std::map`s per slot).
- **The two compilers disagree by up to 60% on individual paths, in both directions**, with
  the same MSVC STL headers underneath. MSVC is ahead on the map-heavy slot and per-frame
  bookkeeping; clang is ahead on hashing, m64 writing, and ad-hoc sandbox setup. Any
  "optimization" measured on one compiler alone is suspect.
