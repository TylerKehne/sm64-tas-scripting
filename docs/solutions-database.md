# The solutions database (ROADMAP 4.7): design

**Status: a design, built but for one check.** All five of its pull requests are built:
the run manifest, `bitfs-turn --export-row` and `scripts/sc_db.py` on a store in a local
folder (2026-12-03), then the database viewer on that folder, the official build with the
rerun, the store on R2 with the first two runs published to it, and the bully pushes
(2026-12-04; "Built"). A reader's key is checked last, and until then everything uses the
publisher's key (the maintainer, 2026-12-04). Written
2026-12-03, and revised with the maintainer's answers that
day and the next. All of them are under "What is decided", among them the host,
Cloudflare R2, what reads the store, DuckDB on plain Parquet files, and the game builds a
run may be made on. No decision is left open.

## What it is for

The brute forcer finds squish cancels by the tens of thousands a run. The plan is to run it
over every setup, in sweeps and in targeted runs, and to publish all of it. Today a run's
squish cancels are one JSON file and a folder of movies on one machine. The database is one
shared place for all of them. A person filters it by where Mario is, how fast he is, which
way he faces, the pyramid's normal, the kind of squish cancel and the bully pushes that
cancel it, and gets the movie of any row they pick.

What the maintainer asked for (2026-12-03):

1. Hosted in the cloud and shared with a few named people.
2. Free or cheap. The bill must not be able to jump because a lot of data was pushed. No
   host that puts a hard limit on the size.
3. A row is a squish cancel with its state. With it go its run's parameters, seed, commit
   and branch.
4. The schema grows over time, so any column added later can be empty in older rows.
5. No whole movies are stored. A row carries what is needed to make its movie again.
6. A run is published only from a binary whose checksum is the one recorded for its
   commit, so that nothing uncommitted went into the data.
7. The movie of any one row can be fetched.
8. Very many rows: every sweep and every targeted run is published. Filtering speed comes
   first, and no kind of filter is ruled out.
9. The bully pushes that cancel each squish are stored too.
10. A light app like the viewer, over the store: filters that make the query, SQL written
    by hand as well, the result drawn with arrows as the viewer draws a run, all of it
    however many rows it has, in bins when they are more than the plot draws, and movies
    exported from it (asked the same evening and the next day; "The database viewer").

## Words used here

- **Run**: one stage of the pipeline run once. Here that is the ending, whose solutions
  are the squish cancels. A published run says where its rows came from: the commit, the
  seed, the config.
- **Row**: one squish cancel.
- **Duplicate**: a squish cancel with the same setup and the same state as another,
  whatever its inputs and its run, unless both say whether Mario touched the track
  platform and they say it differently. The store keeps one copy of each ("Duplicates").
- **Store**: the folder the database's files are in. It can be a folder on a disk or a
  bucket on Cloudflare R2, the host. The files are the same either way.
- **Parquet**: a file format that holds a table column by column, compressed. A reader
  can fetch one column, or one part of the file, without the rest.
- **DuckDB**: a database engine that runs inside the reader's own program and reads
  Parquet files where they are. There is no server.
- **Inputs**: a squish cancel's controller inputs from the stages' start frame (3279 on
  the track movie) to the frame before the squish, 4 bytes a frame as in an .m64 file.
- **Input tree**: a run's inputs, stored so that what several squish cancels share is
  stored once. A node holds the frames it adds to its parent node.
- **Tail**: the last frames of a row's inputs, which no other row has. The row holds them
  itself.
- **Deterministic mode**: the search's mode in which the threads take turns
  (`"deterministic": true`). The same seed and thread count then give the same run. In
  the normal mode they do not.
- **Rerun**: making a run again from its seed, with its own build, config and hand-overs,
  to get its squish cancels back. It works only for a run made in the deterministic mode.
- **Official build**: `bitfs-turn` as CI built it from a pushed commit, released on GitHub
  with its checksum (README.md, "The official build"). Any other build is a **local
  build**, and says so when it starts.
- **Determinism check**: one deterministic run made by an official build on two machines,
  and the two runs compared. A rerun rests on it.
- **Placement**: one place the squish probe puts the bully, behind Mario. There are up to
  130 for a squish: 26 push distances from 52.1 to 114.9 units, each in 5 directions,
  aimed from that squish's own geometry.
- **Push**: a placement played in the game (AGENTS.md's glossary has the push itself). It
  either cancels the squish or does not.
- **Angle of collision**: the direction from the bully to Mario when it pushes him, the
  game's `pushAngle`. The knockback's speed transfer, which sets how fast and which way
  each of them moves after it, works along that line. Only the angle's HAU, the angle
  divided by 16, counts there, so the knockback tells 4096 angles apart.
- **Table of pushes**: `bully_pushes`, a row for every push the probe can make: each of
  the 26 distances at each of the 4096 angles, 106,496 rows. A squish cancel's row lists
  the ones whose push cancels its squish. Two macros give a push's distance and angle
  from its number, as the table has them: `push_distance(push)` and `push_angle(push)`.
- **Row group**: a block of about 120,000 rows inside a Parquet file. The file notes each
  column's smallest and largest value in the block, so a reader skips a block that cannot
  hold what a filter asks for.
- **Scan**: reading a column for every row, because nothing lets the reader skip any.
- **Mirror**: a folder on a reader's disk that holds the squish cancels of a store that
  pass a filter, with what their movies need (the maintainer, 2026-12-09). Until that day
  a mirror was a copy of the store's files, whole or of some setups.
- **Sync (of a mirror)**: bringing a mirror up to date with its store, by the mirror's own
  filter: the rows of the runs the store has gained since, less those of its retracted
  runs and the rows that newer copies replaced. Only the reader starts one ("Mirrors").

## What was measured

All on 2026-12-03 on tyler-desktop, with the Release build of 2026-12-02. The measuring
scripts were throwaway and are not in the repository. The tree builder among them is
what step 2 under "Build order" builds properly.

### One run's squish cancels

The file is `analysis/solutions/ending.json` as the run of 2026-12-02 23:39 wrote it.

| | |
|---|---|
| squish cancels | 68,264 |
| the file | 1.37 GB (JSON, indented) |
| frames of input in each, from frame 3279 | 329 to 350, 338 at the median: 1,352 bytes |
| frames no other squish cancel of the run shares | 5 at the median, at most 7 for nine in ten |
| lineages (the same inputs to the departure) | 4,852 |

So the squish cancels of a run are nearly the same movie. They share the hand-over's
inputs, then their lineage's, and differ in the fall.

Stored as an input tree:

| | |
|---|---|
| inner nodes of the tree | 11,849, holding 104 KB: 1.5 bytes a row |
| the rows' own tails | 17.2 bytes a row before compression |
| inputs rebuilt from the tree and compared with the file's | 68,264 of 68,264 the same |
| nodes walked to rebuild one | 14 on average, 24 at most |

The same run as a Parquet file, with every number in its own type (the game's floats as
32-bit floats, which is what they are). zstd is the compressor. Byte-stream-split is a
Parquet setting that lets floats compress better:

| row order and encoding | bytes a row |
|---|---|
| as found, zstd, the writer's defaults | 67.5 |
| as found, zstd, floats byte-stream-split | 53.5 |
| sorted by the normal, the approach and the place along the edge, the same encoding | 48.8 |
| the same at zstd level 9 | **45.1** |

Of those 45.1 bytes the inputs are 9.9 (the tail 8.1, the parent node 1.7). The tree's own
file adds 1.35 a row. So keeping every squish cancel's exact inputs costs 11.2 bytes a row
on this run, a quarter of the whole. The 35 numbers that describe the squish cancel cost
about 34.

Two things about that 11.2 belong to this run and may not hold for another. The tree's
file is 92 KB whatever the run finds: 1.35 bytes a row over 68,264 rows, and 92 bytes a
row for a run that finds 1,000. And a tail is as long as what its row shares with no
other, which is 5 frames here because these squish cancels differ only in the fall.

### The search's deterministic mode

A run can be made again from its seed only in the deterministic mode. The ending alone,
3,000 shots, 16 threads, the corner resource, the 64 hand-overs of 2026-12-02:

| mode | search | CPU time | squish cancels |
|---|---|---|---|
| normal | 4.1 s | 43.5 s | 207 |
| deterministic | 28.7 s | 181.7 s | 210 |
| normal again | 4.2 s | 48.0 s | 87 |

The deterministic mode takes 7 times as long for the same shots. The two normal runs show
why a seed alone does not make a normal run again: the same binary, config and seed gave
207 squish cancels and then 87.

### Filtering 102 million rows

There is not yet real data at this size, so the run above was copied 1,500 times. Each
copy has its normals moved by whole steps of 0.01, up to ten either way on each axis, and
its state jittered (position by up to 2 units, speed by 1, facing by 400). That stands
for one setup's folder after about two weeks of one machine: 102 million rows, 4 GB, 834
row groups. Real runs of different cells differ more than these copies do, which makes
skipping easier, not harder.

The same rows were written in several orders, and five filters run on each with DuckDB
1.4. Three orders are shown. A fourth, by the normal and then a Morton order over four
other columns, did no better than the second. The first number is what a reader over the
network has to fetch for the filter's columns, worked out from the files' own notes on
each row group. The second is how many of the 834 row groups cannot be skipped.

| filter | as found | by the normal, then the place along the edge | balanced over five columns |
|---|---|---|---|
| one cell of the normal, 10 units of the edge, a speed range, a facing range | 780 MB, 703 | 4.2 MB, 5 | 9.8 MB, 11 |
| a range of the normal and a speed range | 357 MB, 730 | 7.8 MB, 18 | 30 MB, 78 |
| a 4-unit box of position, any normal | 712 MB, 834 | 540 MB, 809 | 179 MB, 221 |
| tilt to spare, and fast | 348 MB, 834 | 278 MB, 674 | 55 MB, 173 |
| a speed range and a facing range, nothing else | 578 MB, 834 | 400 MB, 601 | 9.8 MB, 18 |

"Balanced" is a Morton order over the normal's x and z, the place along the edge, the
speed and the facing: the rows are sorted so that each of the five columns gets an equal
share of the order. Then a filter on any of them skips row groups. The position box is
helped although the order does not name the world position: the place along the edge is
the world x here, and the height follows from the edge.

On a local disk, with the files in memory, every one of these filters took under a
second in every order: 0.3 to 0.9 s as found, 0.04 to 0.2 s in the balanced order.

### Bully pushes: a row for each push

This is the first shape looked at for the pushes: every push a row of its own, with where
the bully stands and what becomes of Mario. The maintainer has since chosen a smaller
shape, measured in the next section. This one is kept for the day a push's own numbers
are wanted.

The probe does not record a squish cancel's pushes yet (ROADMAP 4.31), so the pushes here
are made up. The data is 300 of the copies above in the balanced order, 20.5 million
squish cancels. Each was given 1 to 30 pushes, next to each other among the 130
placements, 15.5 on average: 317 million pushes. A push has its placement's number, its
distance, the bully's two offsets from Mario, and Mario's speed and height after it. The
last two are random numbers, so real ones should compress no worse.

Three ways to store them were written:

- **In the row**: the squish cancel's row holds the list of its pushes. Tried with row
  groups of 122,880 rows and of 16,384.
- **A table, paired**: one row for each push, in the same order as the squish cancels.
  Each push carries its squish cancel's place in that order, and the join is on it.
- **A table, by run**: one row for each push, sorted by run and number, joined on those.

The table takes about a fifth more room. With the pushes in the row a squish cancel is
177 bytes all told. With the paired table it is 209: 26 for the row and 183 for its
pushes. A push in the table is 11.8 bytes: the bully's offsets 5.9, Mario's speed and
height 4.6, what names its squish cancel 0.7, its number and distance 0.4.

What a reader over the network fetches was measured, not worked out: the files were
served over HTTP on the same machine, DuckDB 1.4 read them through its network reader,
and the server counted the bytes and the requests of each query.

| question | in the row | in the row, small row groups | a table, paired | a table, by run |
|---|---|---|---|---|
| the pushes of the 237 squish cancels a narrow filter finds | 26 MB, 32 requests | 12 MB, 81 | **10 MB, 36** | 123 MB, 2,050 |
| the pushes of the 21,113 a broad filter finds | 422 MB, 224 | 112 MB, 421 | **91 MB, 1,765** | 166 MB, 2,696 |
| a filter on the pushes alone, with the speed of the squish cancels it finds | 3.2 GB, 337 | 3.5 GB, 2,534 | **2.0 GB, 5,512** | not run |

The two filters are the first two of the table further up. The squish cancels alone cost
7.3 MB and 12.9 MB of those figures. So the paired table adds 3 MB for the narrow
filter's pushes, out of a push table of 3.7 GB.

Why the paired table does best: its pushes are in the squish cancels' order, so the ones
a filter needs are next to each other, and DuckDB skips the rest by the place they carry.
In the row, a row group with the pushes in it is seven times the size, and DuckDB fetches
whole row groups. By run, the pushes a filter needs are spread over the whole table.

On a local disk, with the files in memory, for a question about the pushes themselves:

| question | in the row | a table |
|---|---|---|
| squish cancels that some push with the bully under 55 away leaves Mario at over 429 of speed | 1.6 s | 1.2 s |
| squish cancels with 10 units of push distance to choose from | 2.0 s | 1.4 s |

Between merges a setup's rows are in several files, each sorted by itself. A third of the
data was written again as one sorted set and as three, each with its own file of pushes:

| the pushes of the squish cancels found by | one sorted set | three sets, one join over all files | three sets, a join for each pair of files | three sets, joined on run and number |
|---|---|---|---|---|
| the narrow filter | 6.4 MB | 24 MB | 12.5 MB | 54 MB |
| the broad filter | 34 MB | 46 MB | 36 MB | 60 MB |

So the skipping holds across several sorted files when each file of squish cancels is
joined with its own file of pushes. One join over all the files skips less. DuckDB then
gives every push file the same one range of places to read, from the lowest place found
in any file to the highest.

### Bully pushes: a list of placements in the squish cancel's row

The maintainer's shape (2026-12-03): one small table, and in each squish cancel's row a
column that lists the rows of the table whose push cancels its squish. It was measured
first with the 130 placements as the table. The table became one of every distance and
angle the same day (the next section). What is given up against a row for each push: the
bully's exact offsets and Mario's state after each push are not stored. They can be had
for any one push by replaying the row.

The pushes are made up again, on the same 20.5 million squish cancels, and less regular
than before: nine in ten begin at the shortest push, each covers 2 to 9 distances, and
each direction starts and stops up to two distances apart from the others. That gives
19.8 pushes a squish cancel, 405 million in all. Three ways to write the column:

- **A text list**, `"0,2,5,6,7"`.
- **A typed list** of small numbers. It is the same list, as a list and not as text.
- **Five masks**, one number for each direction, with a bit for each of the 26 distances.

Beside them are three summary columns: how many pushes cancel the squish, and the
shortest and the longest of them.

| | text list | typed list | five masks | summary columns |
|---|---|---|---|---|
| bytes a squish cancel | 7.8 | 6.6 | 3.1 | 1.4 |
| is placement 37 among them | 1.8 s | 164 ms | 13 ms | |
| does a push of 100 units or more cancel it, in one direction | 2.0 s | 315 ms | 13 ms | |
| do at least 20 pushes cancel it | 1.7 s | 139 ms | 55 ms | 13 ms |
| are the shortest and the longest 10 units apart | | 223 ms | | 15 ms |

Those are scans of all 20.5 million squish cancels on a local disk, the best of three. A
row for each push would be about 235 bytes a squish cancel at this many pushes, and took
1.2 to 1.4 s for questions of this kind.

The typed list also joins to the table of placements: every push of the squish cancels
at 2 to 4 of speed, as a row with its distance, was 82 million rows in 115 ms.

Over the network, measured as before:

| question | the squish cancels alone | with the typed list | with the masks |
|---|---|---|---|
| a narrow filter's 237 squish cancels and their pushes | 8.0 MB | 8.2 MB | 7.8 MB |
| a broad filter's 21,113 and their pushes | 12.7 MB | 30 MB | 21 MB |
| a filter on the pushes alone: placement 37 cancels it | | 196 MB | 75 MB |

A row for each push fetched 10 MB, 91 MB and 2.0 GB for the like questions in the
section before.

So the list in the row is about 35 times smaller than a row for each push, and faster on
every question tried. The text form is no smaller than the typed list and ten times
slower to filter. The masks are the smallest and the fastest, and the hardest to read.

### The bully's angle: a table of every distance and angle

The maintainer's need (2026-12-03): a query joins the pushes to a small table, to filter
on the push's distance and on the angle of collision, by its number. The table of
placements gives the distance as it is, since the 26 distances are the same for every
squish cancel. It gives the angle only as one of the five kinds of push. The angle itself
is each squish cancel's own: `CatchPlacements` works the push's direction out from where
Mario is inside the edge and from the strip the squished walk can use.

His shape for it, the same day: a table with a row for every push the probe might make,
and in the squish cancel's row the list of the row numbers of those that cancel its
squish. The knockback tells 4096 angles apart, so the table has a row for each of the 26
distances at each of them: 106,496 rows, under 100 kB as a Parquet file. A push's row
number is its distance's step times 4096, plus its angle in HAU. The probe stays as it
is, and each push it plays falls on one of the rows.

Measured on the same 20.5 million squish cancels and their made-up pushes, 19.8 each.
Each push's angle was made up from the geometry `CatchPlacements` uses. The push runs
downhill along the squish edge, and inward as far as puts the spot at its kind's depth in
the strip. Mario is from 1 unit outside the edge to 6 inside it. The angle is the game's
`atan2s` of that direction, which is the angle of collision when the knockback comes on
the probe's frame. In that data one placement's angle spreads over 5 to 9 degrees from
one squish cancel to the next, and the five kinds overlap. No two pushes of a squish
cancel fell on one row: their spots are a unit or more apart in depth, so their angles
are about 6 HAU or more apart even at the longest push.

| what the row holds | bytes a squish cancel | what a query gets |
|---|---|---|
| the list of placements | 6.6 | the distance, and the angle as one of five kinds |
| the list of placements, and a list of their angles beside it | 6.6 and 21.2; 6.6 and 12.4 in HAU | the distance and the angle |
| the list of rows of the table of every distance and angle | 19.0 | the distance and the angle's HAU |
| the list of rows of a table of fixed angles, every 16, 8 or 4 HAU | 5.5, 11.3 or 15.8 | the distance, and the angle to within 16, 8 or 4 HAU |

The list of rows holds as many numbers as the list of placements. But each number says
which of 4096 angles as well as which distance, so it compresses less well. It costs as
much as the second shape with its angles in HAU, 6.6 and 12.4 bytes, but in one list.
Numbered the other way round, the angle's HAU times 26 plus the distance's step, the list
took 16.3 bytes on 4 million of the squish cancels, where the numbering above took 18.9.
That numbering ties the table to 26 distances, so it was not taken. The fixed angles
would need the probe to play every angle of the grid across the strip, not the five it
aims at: 25, 51 or 102 of the grid's pushes would cancel each squish, where 19.8 of the
probe's do now.

| question, on all 20.5 million on a local disk, the best of five rounds in one session | the list of placements | the list of rows |
|---|---|---|
| a push of 100 units or more (the join) | 232 ms | 368 ms |
| a push of 100 units or more, its angle in a band 6 HAU wide (the join) | | 240 ms |
| the same, read from the row number itself | | 252 ms |
| the 82 million pushes of the squish cancels at 2 to 4 of speed, each as a row with its distance (and its angle, from the list of rows) | 105 ms | 149 ms |

Over the network, a narrow filter's 237 squish cancels fetched 6.5 MB with their list of
placements and 8.2 MB with their list of rows. A broad filter's 21,113 fetched 30 MB and
66 MB. A filter on the angle alone reads the whole list: 451 MB. A query that names no
push fetches none of it, since Parquet keeps each column apart.

The list of rows makes a row 65 bytes where it was 53, about a quarter larger.

### Filters that nothing lets skip

A filter that is not a range on a sorted column reads its columns for every row: a scan.
On the same 20.5 million squish cancels and 317 million pushes, on a local disk with the
files in memory, the best of three, 32 threads:

| question | time | a row |
|---|---|---|
| one column read whole | 16 ms | 0.8 ns |
| an expression on three columns: the distance from a point, and the facing through its sine | 52 ms | 2.6 ns |
| the same distance, joined to the runs table for one sweep cell's deterministic runs | 51 ms | 2.5 ns |
| a grouping by approach and speed, with the average height | 41 ms | 2.0 ns |
| the same with the median height | 129 ms | 6.3 ns |
| one column of the pushes read whole | 572 ms | 1.8 ns a push |
| a filter on the pushes, joined back to their squish cancels | 1.2 s | 3.9 ns a push |

Over the network the same expression filter fetched 129 MB in 503 requests: the whole of
its three columns, of a file of 540 MB.

## What is decided

The maintainer's answers of 2026-12-03 to the first version's four questions and to two
later ones, and one addition of his.

### A row leads back to its movie in two ways

Both ways are supported, and a run is published with either or with both:

- **Stored inputs.** The row holds its tail and names its parent node, and the run's
  input tree is stored. The movie takes seconds, and any build that plays a movie makes
  it.
- **A rerun from the seed.** The row holds only its run and its number in it. The movie
  comes from making the run again with its own official build, config and hand-overs.
  This works only for a run made in the deterministic mode.

`deterministic` is a column of the run and of every row, and so is `inputsStored`.
Publishing refuses a run with neither way back, which is a normal run without its inputs.

The first version recommended stored inputs alone, on one run's 11.2 bytes a row. The
maintainer's objection: the runs to come start from other source movies and other
scenarios, and inputs may not be that cheap there. The measurement does not settle that:
the 11.2 comes from one run, which finds many squish cancels that differ only in the
fall (see "One run's squish cancels"). So the cost is measured for each run. The
publishing tool prints a run's input bytes a row before it uploads, and the publisher
chooses.

| | stored inputs | a rerun |
|---|---|---|
| bytes a row | 11.2 on the run measured; more for a run that finds few squish cancels | none |
| the search's speed | normal | a seventh of normal |
| one movie | seconds | the run's whole search again: about an hour for the ending's 500,000 shots. After that every movie of that run is at hand |
| what it needs to keep working | a build that plays a movie | the run's own official build, thread count, game and movie, and a search that repeats on the reader's machine |

A deterministic run gives the same squish cancels on another machine. That was shown on
2026-12-04, on three machines. The official build of one commit made the determinism
check's run on two GitHub runners, Windows Server 2022 and 2025 on AMD EPYC processors,
and on the maintainer's desktop, Windows 11 on an Intel Core i9-13900K. The three runs
kept the same solutions file, made the same number of frame advances, saves and loads,
and wrote the same movie ("Built"). With every official build the workflow makes that
run on two machines again and compares them (README.md, "The official build"). That is
one run of 5,000 shots. A published run is longer, and is not made twice. If its rerun
does not repeat it, the reader gets no movie rather than a wrong one: `m64` checks that
the rerun kept as many squish cancels as the run, and that the row's squish cancel is the
same bit for bit.

A third way, each row holding the seeds of its segments, was looked at and set aside. A
seed is 8 bytes that do not compress, so it is no smaller than the inputs. It needs the
exact binary like the rerun. And it needs a change to scattershot (a solution would have
to carry its segment chain), which the other two do not.

### No host with a hard limit

The first version recommended Hugging Face's free tier, which stops at 100 GB. That is
out, with every other host that sets a ceiling: the free tiers of MotherDuck (10 GB) and
of the Postgres hosts (0.5 to 1 GB), and Hugging Face's paid tier (1 TB). What is left is
storage billed by the gigabyte with no ceiling. Of that the maintainer chose Cloudflare
R2 (the next section).

With no ceiling, the bill follows what is stored. The design keeps it to that as far as
the host allows. There is no charge for a query and no machine left running, and R2
charges nothing for downloads.

### The host: Cloudflare R2

The maintainer's choice, the same day, after a comparison of sixteen hosts: "I can afford
that and it seems more reliable."

The comparison read each host's own pages, status trackers and published measurements,
and what users say on Hacker News, vendor forums and review sites. Reddit could not be
read. It was a report for the maintainer and is not in the repository. Prices here are
list prices of 2026-12-03, in US dollars before tax.

**What it costs.** $15 a TB a month for what is stored, with the first 10 GB free. That is
R2's Standard class. Its Infrequent Access class is not used: it charges for every read.

| stored | a month |
|---|---|
| 160 GB, about one machine's year | $2.25 |
| 650 GB, the planning size | $9.60 |
| 2 TB | $29.85 |
| 10 TB | $149.85 |

Downloads are free, however much the readers copy. The one charge readers can add is for
reads: past 10 million requests in a month, each million costs $0.36. A query makes one
request for each piece of a file it fetches, so 10 million requests is many thousands of
queries, and 50 million in a month would cost $14.40. Writes and listings cost $4.50 a
million past the first million a month; a publish makes a handful. That R2 bills a
request for part of a file as one read is an inference: its pages do not say.

**No cap on the bill.** R2 sends email alerts at amounts the owner sets, and they stop
nothing. So the publishing tool watches the bill: it shows the store's size and its price
a month before and after every upload, and asks before an upload that takes the price past
a figure the maintainer sets. That figure is his own and he can change it. It is not a
ceiling. He set it at $20 a month (2026-12-04): an upload that leaves the price over $20 is
asked about even when the publisher said `--yes`, and refused when nobody is there to
answer. The environment variable `SC_DB_ASK_ABOVE` changes the figure. The size is the
whole bucket's, since R2 bills the bucket. A reader can add to the bill only through
reads. A program that queried in a loop all month could add tens to hundreds of dollars;
the alert would show it, and deleting that reader's key stops it.

**Readers' keys.** Each reader gets an API token of their own, "Object Read only",
limited to this bucket. Deleting a token shuts that reader out within about a minute.

**DuckDB.** It knows R2 by name: a secret of type `r2` holds the key, the secret and the
account's id, and a file's path starts with `r2://`. On Windows it has an open fault
(duckdb-httpfs issue #470): a certificate check that fails now and then. Pointing the
`ca_cert_file` setting at a certificate bundle cures it, and `sc_db.py sql` sets that on
Windows until the fault is fixed.

**What else to know.**

- It answers a small request in 63 to 122 ms, as measured from cloud machines in 2026; B2
  answered in 17 to 23. A query over the network waits that long for each round trip. A
  mirror waits for none.
- It had two global outages in 2025, of 59 and 67 minutes, both from operators' mistakes,
  and lost no data in them. In 2026 its status page shows a run of short regional
  incidents and one of about three and a half hours (2026-07-16). A bucket is in one
  region, so an incident there takes the whole store offline while it lasts.
- A reader sees a file as soon as it is written, a new `manifest.json` included.
- It keeps no old versions of a file. Overwriting `manifest.json` leaves nothing behind
  to pay for. But a file deleted by mistake is gone, so the publisher keeps a mirror of
  the store as its backup, and only publishers hold a key that can write.
- Nothing limits a bucket's size, and one file can be up to 5 TiB.

**The others, and why not.** Each of these breaks one of the maintainer's rules:

| hosts | why |
|---|---|
| AWS S3, Google Cloud Storage, Azure | They bill the owner for every download, $0.09 to $0.12 a GB, and no spending cap covers it. One copy of a 2 TB store costs $165 to $228. |
| MotherDuck, ClickHouse Cloud, BigQuery | They bill for queries, and they keep the data inside their own engine, not as files a reader can copy. |
| Storj, Scaleway | They bill downloads, so one copy of the store costs as much as a month of storage, or more. |
| Tigris | $20 a TB a month. |
| Wasabi | Its terms let it limit or suspend an account whose downloads in a month pass what it stores. A month in which several readers each copy the store is that case. |
| Hetzner | Its sites are in Europe only, and a capacity incident at one of its sites was open from January to at least April 2026. |
| Hugging Face | $9 a month for 1 TB, then $18 a TB, downloads included. But its rate limits apply to the owner's whole account, separate reader accounts need a paid organization, and its pages say a dataset nobody else will reuse suits other platforms better. |

Two others were left beside R2. Backblaze B2 costs about half as much a TB ($6.95; $4.45
a month for the 650 GB planned) and answered small
requests faster in two tests. But it bills downloads past three copies of the store a
month, slows a busy client down by answering `503 SlowDown`, and had incidents of several
days on downloads in October and November 2026. IDrive e2 bills at least 1 TB, and has
the least independent evidence of the three. The comparison recommended B2. The
maintainer chose R2: he can afford its price, and judged it the more reliable.

The store is plain files, so the host can still change later by copying them.

**Before the first real upload**, a test of about a week, which costs a few dollars. It
comes first in the build order. A few real Parquet files and a manifest go on R2, and two
Windows home machines read them. It checks:

- a read-only key for each reader, and that deleting one shuts that reader out;
- DuckDB's settings for R2, and the certificate fault;
- the time of a count, a narrow filter and a wide scan, cold and warm, and again on a
  weekday evening;
- three or four heavy queries at once, and whether DuckDB retries a failed request or
  gives up;
- the reads billed for a known number of queries;
- a whole copy with rclone, checked against the manifest;
- DuckDB 2.0 on the same queries, and the DuckLake catalog of "What reads the store, and
  what keeps its list of files": that it opens only the files a filter can touch, and
  that a mirror can use it.

The test does not choose the host again. It finds the settings and the numbers before
runs are published. It needs the bucket and the keys of "Setting up the store on R2", a
second Windows machine with a reader's key, Python 3.11 or later for DuckDB 2.0 on the
machine that runs it, and rclone. Its files can be made from a run's solutions file as
the pipeline writes it today, so the test waits for none of the building.

**The test's first evening, 2026-12-03.** It ran on the maintainer's machine alone, with
his own key; no reader has a key yet. The files are one setup's folder at the planned
file size: four files of about 1 GB, 3.94 GB in all, 68 million rows in 556 row groups.
They were made as in "Filtering 102 million rows": the run of "One run's squish cancels"
copied 1,000 times, in the balanced order. Each row has made-up pushes, 19.2 bytes a row
as in "The bully's angle". `bully_pushes` and a manifest sit beside them, under
`weektest/` in the bucket. His internet connection uploads at 200 Mbit/s and downloads
at 300. Every request
DuckDB made was counted from DuckDB's own log.

- The key writes, reads and lists the bucket. A small request took 63 to 103 ms. Reading
  a small file in a new session took 140 to 320 ms.
- rclone uploaded the four files in 155 s, at the connection's 24 MiB/s. It copied them all back
  in 106 s, at 36 MiB/s. `rclone check` found the copy the same as the store, with every
  file the manifest names in it.
- Opening the store took 0.5 to 0.9 s: the manifest and two footers. A 1 GB file's footer
  is 0.5 to 0.8 MB, as planned.

The first query of a new session, and what it fetched. The filters are those of
"Filtering 102 million rows". The scan is an expression over three whole columns. The
pushes question is the one in "The table of pushes", at 70 units where it says 100,
since the made-up pushes reach 82 at the most:

| query | DuckDB 1.5.6 | DuckDB 2.0.1 |
|---|---|---|
| a count, no filter | 0.36 to 0.60 s, 2.3 MB | 0.28 to 0.30 s, 1.5 MB |
| the narrow filter, a count | 0.80 to 1.50 s, 8 MB | 0.50 to 0.58 s, 11 MB |
| the narrow filter, whole rows | 1.14 to 1.25 s, 15 MB | 2.35 to 2.61 s, 73 MB |
| the broad filter, a count | 0.95 to 1.69 s, 24 MB | 0.86 to 1.23 s, 28 MB |
| a scan of three columns | 13.6 to 13.7 s, 504 MB | 14.0 to 14.8 s, once 26.7 s, 505 to 540 MB |
| the pushes question | 14.9 to 15.4 s, 554 MB | 20.1 to 21.0 s, 757 MB |

- The same query again in the same session took 1 to 260 ms on both versions, and
  fetched little or nothing. The exception is the pushes question on 2.0.1: it took 12.7 to
  13.5 s and fetched 477 MB again.
- A scan runs as fast as the connection downloads: 504 MB in 13.6 s is 37 MB/s, the
  speed rclone got. A setup at the planning size is about ten times these files, so a
  scan of it over this connection takes minutes. That is the case for a mirror, as planned.
- Four scans at once, in four processes. On 1.5.6 each took 54 to 57 s: the connection was
  shared evenly, and no request failed. DuckDB 2.0.1 as installed took 57 to 221 s. It
  sends many more requests at once (`async_threads` is 128). Some of them waited 1 to 3
  minutes, timed out after 30 s, or lost their connection. DuckDB retried them, and every
  answer was right. With `async_threads = 8`, 2.0.1 took 53 to 54 s with no failure, and a
  query run alone was no slower. With 16, one of the four still took 74 s.
- None of about 54,000 requests met the Windows certificate fault, on either version,
  without the `ca_cert_file` setting.
- The two queries that fetch more on 2.0.1 fetched just as much with any of
  `parquet_prefetch_column_gap = 0`, `external_file_cache_request_sizing = 'EXACT'` or
  `external_file_cache_spill = true`.
- DuckLake on 2.0.1 skips registered files properly. Of the four files, the narrow filter
  opened the two that their statistics leave possible. That settles the fault #1442 of
  "What reads the store". The catalog stores a registered file's whole `r2://` address.
  A mirror cannot use such a catalog: DuckLake joins the mirror's folder to that address,
  and the path does not exist. Relative paths fix it. In the catalog's own tables, the
  schema's folder was emptied and each file's path cut to the part under
  `squish_cancels/`. Then the same catalog worked on R2, opening the same files, and on a
  mirror, with no request at all; there the narrow and broad filters took 30 to 50 ms. The
  catalog is 4.5 MB, and 20 kB compressed.
- The queries made about 53,100 GETs and 460 HEADs, and received about 33 GB. R2 bills
  neither the bytes nor, within its free ten million a month, the reads. The bucket's
  metrics on the R2 page should show about 54,000 Class B operations for that evening.

**Decided: DuckDB 2.0, with `async_threads = 8`** (the maintainer, 2026-12-03, choosing
2.0.1 over 1.5.6). The catalog of "What reads the store" needs 2.0, since 1.5.6's
DuckLake does not skip registered files. With that setting 2.0.1 shares the connection
as evenly as 1.5.6. What 2.0.1 fetches beyond 1.5.6, for whole rows and for the pushes
question, costs time only over the network, never on a mirror. So `sc_db.py` needs
Python 3.11 or later, which DuckDB 2.0's Python package does.

Still to run: the same queries in the daytime and on other days of the week; a reader's
key on a second machine, and that deleting it shuts the reader out; and the reads billed,
against the bucket's metrics.

### Which builds may publish: the official build

As proposed and agreed.

A local build cannot be counted on to match a recorded checksum. The build picks its
`/arch` flag from the machine it runs on (`cmake/AddOptimizationFlags.cmake`), and MSVC
stamps a binary with the time it was built unless told not to. So "the binary matches the
checksum of its commit" means: the binary is the one CI built.

- A CI job builds `bitfs-turn` in Release from a pushed commit, with a fixed `/arch`
  flag, and publishes the binary as a GitHub release named for the commit, with the
  file's SHA-256 beside it. The job runs on a push to `master`, and by hand for any
  branch.
- CI builds the commit and the branch into that binary. A local build has neither and
  says so.
- At the start of a run `bitfs-turn` hashes its own file and writes the hash, its commit
  and its branch into the run's manifest.
- The publishing tool looks the commit's release up and compares the hash. No release, or
  another hash: it refuses, and says to use the official build.

The comparison is in the publishing tool, not in `bitfs-turn`, so that the search binary
needs no network code. What this proves: the run came from committed, pushed code built
one known way. What it does not prove: that nobody edited the files between the run and
the upload. Publishers are trusted with that. A run with stored inputs has a second check
that needs no trust: anyone can play a row and see whether the squish cancel is there.

The release is also what makes a rerun possible for someone else: it is where a reader
gets the exact binary a run was made with.

### Which game builds a run may be made on

The maintainer's decision, 2026-12-04: either of two builds of the game.

- bitfs-sbb's, which `scripts/unlock_libsm64.py` unlocks. CI runs on it, and a reader gets
  the game from that script.
- wafel v0.8.1's, the build docs/libsm64.md calls pinned. Every test and run of the JP
  game on the maintainer's machine has been made on it.

The two agree on everything compared so far. CI runs bitfs-sbb's build against values
measured on v0.8.1, and they match: Mario's exact state at frame 3330, and the exact work
counts of the perf suite's framework workloads, its Tier C (docs/libsm64.md). Ten squish
cancels' movies made on both builds were the same file ("Built"). With every pull request
CI also plays three published squish cancels of runs made on v0.8.1 on bitfs-sbb's
build, and fails unless each reaches its row's state (`scripts/sc_db_movie_test.py`;
ROADMAP 4.52).

A run records the build it was made on (`dllSha256`). A reader makes a row's movie on
their own build, and gets it only if the game reaches the row's state bit for bit. So a
row on which the two builds disagreed would get no movie, never a wrong one. A rerun is checked the
same way, against the run's rows.

### No kind of filter is assumed

The first version asked which columns people filter by, so that the rows could be sorted
for them, and treated that order as what makes a filter fast. The maintainer's answer: do
not assume any limit on how complex a filter is. So the design promises two things that
do not depend on the filter, and treats the order as a help on top:

- Any filter can be written. A reader has the whole of SQL in their own DuckDB, over
  every table: ranges, expressions, joins, groupings.
- Any filter can be run fast, on a mirror. Its cost there is a scan of the columns it
  names.

"Filtering" under "The design" has the numbers.

### The bully pushes are stored

The maintainer's addition, with his answers on it, all of 2026-12-03.

**What is stored.** A table of every push the probe can make, `bully_pushes`: a row for
each of the 26 push distances at each of the 4096 angles of collision the knockback tells
apart, 106,496 rows. In each squish cancel's row, a column listing the rows whose push
cancels its squish. That is his shape: a small table of every push the probe might test,
in each squish cancel's row the list of the row numbers of those that cancel, and a join
on the list for a filter on the pushes. A list in the row was measured against a row for
each push: it is about 35 times smaller and faster on every question tried ("Bully
pushes: a list of placements in the squish cancel's row"). That row for each push held
the push's own numbers. A bare table of squish cancel and push takes 1.6 to 3 times the
list's room (ROADMAP 4.7, measured 2026-12-09), and the maintainer kept the list that day.
A filter on the pushes no longer needs the join: two macros give a push's distance and
angle from its number ("The table of pushes, and a squish cancel's pushes"). Three
summary columns go beside the list, so that the common questions do not open it.

**Where it is worked out.** In the export, not in the search. The ending's probe stays
as it is: it stops at the first push that cancels the squish. After the search, and after
a corner stage's replay check on the game, a step of its own replays every solution,
plays every placement at the solution's last frame, and writes the list into the
solution. It replays on the stage's own resources, a thread for each: the corners of a
stage on the corner, the copies of the game of a stage on the game (the maintainer,
2026-12-04). The corner plays the bully's push as the game does, bit for bit, and a test
compares the two. On 16 corners the pushes of 100,000 squish cancels took 11.3 s,
where 16 copies of the game took 101.5 s. The stage's CSV, which the viewer reads, gets
none of it for now.

**How the export places the bully.** Placing the bully is a write to the game's memory.
Hard rule 1 allowed that in one place, the probe inside the ending's metric script
(`BitfsScEndingMetrics::Probe`). The export gets a metric script of its own, derived from
the ending's and used by nothing else. At the squish's frame it saves, as the probe does.
Then it plays every placement through the probe's own step for one placement
(`ProbeOnce`) and records which ones cancel the squish. The write is the same marked
write, through the same code, under the same rules for its sandbox. The maintainer
extended hard rule 1's exception to this script (2026-12-03), and the rule names it beside
the ending's probe. It gets the test the probe has: that the state after it is the same as
a replay without it.

Two small changes to the ending's code come with it, and neither changes what the probe
does: `ProbeOnce` becomes reachable from a derived class, and each placement carries the
step of its distance among the 26. Two other ways were set aside: a setting on the probe
itself, off in the search, which changes the probe's loop; and a script of the export's
own, with its own copy of the bully's placing.

How many placements a squish is played with, and what that adds, was not known until it was
built. On an ending that kept 100,000 squish cancels it was 55.4 placements a squish cancel
of the 130 at most, and 31.4 of them cancelled the squish. The step took 101.5 s on 16
threads, where the search took 377 s (2026-12-04; "Built").

**The list, not masks.** The maintainer's answer on the masks (2026-12-03): queries
have to join the pushes to a table, to filter on the push's distance and the bully's
angle. The list joins; bit masks cannot. So the list stays and no masks are added.

**Every angle has a row.** The angle a filter needs is the angle of collision, by its
actual number, not the kind of push (the maintainer, the same day). The game works it out
when the bully knocks Mario back. `push_mario_out_of_object` takes `pushAngle`, the
`atan2s` of Mario's offset from the bully, and sets Mario 115 units from the bully along
it. `transfer_bully_speed` then works along the line between the two. Only the angle's
top 12 bits, its HAU, reach that line, since `sins` and `coss` read an angle that way. So
4096 angles, 65536 divided by 16, are all the knockback tells apart. A table with a row
for each, at every distance, holds every push the probe can make: that was his point. The
probe stays as it is. It aims its five directions at each distance from the squish's own
geometry, and each push it plays falls on one of the rows.

**What the angles cost.** On made-up angles the list is 19.0 bytes a squish cancel,
where the list of placements was 6.6: as many numbers, but each says more. A row is 65
bytes where it was 53, about a quarter larger, and the planning size costs $9.60 a month
on R2 where it cost $7.80. A filter on the pushes takes up to 1.6 times as long: 368 ms
where the placements took 232, for 20.5 million squish cancels ("The bully's angle: a
table of every distance and angle"). The real pushes cost less: on a run of 100,000
squish cancels, with 31.4 pushes each, the list and its summary columns took 11.9 bytes a
row ("Built").

**What the list holds.** The pushes the probe played and found to cancel the squish. At
each distance the probe plays five angles, so a squish cancel lists at most 130 of the
table's rows. A filter on an angle finds a squish cancel when one of its played pushes
has that angle. Whether a push at an angle between two played ones cancels the squish is
not stored. A probe that plays more angles later makes the lists longer, and the table
does not change.

The export works the angle out as the game does. The probe plays one frame
(`probeFrames` is 1). On that frame the game first moves the pyramid, and carries Mario
with it if it was his platform. Then it finds which objects touch, and runs Mario's
interactions before anything else moves him or the bully. Under the squish edge the
pyramid is not his platform, and the export checks that. So the angle comes from Mario's
place and the bully's after the probe's write, through the decomp's own `atan2s` in
32-bit floats. Its HAU and the push's distance give the row. A test checks the angle
against the game: worked through the speed transfer, it has to give Mario the facing the
game gives him after the knockback. In one case the row's angle would not be the one the
transfer uses: after the push the game moves Mario out of any wall within 50 units, and
the transfer then works along another line. The test shows such a push. What to store
for one is decided if one is found. None has been: the test's 1,006 pushes that cancel a
squish, from two movies, each give the game's facing and speed bit for bit.

**The pushes and the track platform** (2026-12-06; ROADMAP 4.28). The search plays the
squish's frame under one push, the first that cancels the squish. The export plays it
under every push the row lists, on the resources the search ran on. Where those are
corners that record Mario's contacts with the track platform, the export reads the
record after each push. The row's `trackPlatformContact` is set where Mario touches the
platform under any of its pushes, so a row without a contact has none under any push it
lists. The export also compares the record after the first push with the search's, as
it compares that push's speed and height. A difference is a desync and stops the run.

No run has had such a push, so a test in `bitfs-turn --test` makes one (2026-12-07; the
maintainer: "if any successful probes involve the track platform the flag should be
set"). Before the stage runs, it writes the platform onto the corner so that one of its
walls is beside the squish on the squish's frame. With the wall where only the longest
pushes land Mario, the search sets no contact, and the export sets it on 5 of the run's
8 squish cancels. With the wall where the search's own push lands him, the search sets
the contact itself, and the export's replay agrees with it (ROADMAP 4.28, "A punch and a
push").

### What reads the store, and what keeps its list of files

The maintainer asked what there is besides DuckDB, and what each choice would mean here
(2026-12-03). He took the recommendation below the same day. "The database" is three
choices in this design:

- **The engine**, the program that runs a reader's query. The design: DuckDB, on the
  reader's own machine.
- **The table layer**, what says which files make up the store and keeps track of new
  columns and withdrawn runs. The design: the store's own `manifest.json`, kept by
  `sc_db.py`.
- **The file format.** The design: Parquet.

They were compared on 2026-12-03 from the projects' own pages and issue trackers and from
what users say, and the table layers were measured.

**Engines.** DuckDB stays; the others, and why not:

| engine | what it would mean here |
|---|---|
| DuckDB | Full SQL, runs on Windows, and knows R2 by name. It skips row groups by their statistics, and from 2.0 pages within them too. It keeps what it fetched for the rest of a session. 2.0 came out on 2026-10-21 and is supported until October 2027. Its Python package needs Python 3.11 or later. |
| Polars | A dataframe library with part of SQL. It reads the same files, so a reader who prefers it can use it as things are. It skips row groups but not pages: it fetched three times DuckDB's bytes for the narrow filter below, and took 2.2 s for the broad one where DuckDB took 1.2, and 31 s over 528 files where DuckDB took 12. Its pages do not mention R2. |
| DataFusion | Full SQL and good skipping, but more work to set up, and how to point it at R2 from Python is not documented. It offers nothing here that DuckDB lacks. |
| chDB, clickhouse-local | They run on Windows only inside WSL. |
| Basin SQL, Cloudflare's own (R2 SQL until 2026-10-01) | It runs queries on Iceberg tables in R2, with nothing installed on the reader's side. It charges $2.50 for each TB a query reads, as far as its pages show to the account that owns the bucket, and it cannot unnest a list, so the lists of pushes are closed to it. A charge for each query is what "No host with a hard limit" ruled out. |
| a server (ClickHouse, PostgreSQL) | The fastest, with real indexes, but €150 to €260 a month for a machine that holds the store, and its upkeep. "Filtering" already leaves it for later. |

**File formats.** Parquet stays. Lance has indexes for range filters and adds a column
without rewriting files, and DuckDB reads it on Windows. But its savings in size are shown
on text, not on numbers like ours, and nothing says DuckDB uses its indexes for a filter.
Vortex has no 1.0 release, and its DuckDB extension has no Windows build. DuckDB 2.0
writes Parquet's page index, which lets a filter skip parts of a row group.

**Table layers.** Two formats were looked at beside the manifest. Both keep, for every
file, its size and the smallest and largest value of each column, so a query can skip
whole files without opening them. Both keep snapshots of the table to go back to, and can
delete single rows.

- **DuckLake**, DuckDB's own format: 1.0 in April 2026, 1.1 since October. Its catalog
  is a DuckDB file, kept beside the data. It matches columns by an id, deletes rows,
  merges small files (`ducklake_merge_adjacent_files`) in an order the table names, which
  may be an expression, and has readers in Spark, Trino and DataFusion. A catalog file
  has one writer at a time, as the manifest has. For us: readers need DuckDB with the
  `ducklake` extension. A deleted row stays in its file until the file is rewritten, so
  the files alone no longer say what the store holds. Faults met in the measurement
  below: files registered from outside (`ducklake_add_data_files`) were stored by
  absolute path, so a reader's mirror cannot point the catalog at its own copy, and they
  were not skipped properly. Open faults on Windows: #1956, registered remote files
  cannot be read when the catalog's data folder is local; #1957, a lake on a disk cannot
  be moved. A user on Hacker News in October 2026 advised reading its bug tracker first:
  the format's spec is at 1.0, its implementation not yet.
- **Iceberg in Cloudflare's Basin Catalog** (R2 Data Catalog until 2026-10-01, generally
  available since then, billed since 2026-08-03). The standard format, with readers in
  most engines. The catalog's operations cost $9 a million past the first million a
  month, nothing at this size. It removes old snapshots by itself, for free. Its
  compaction only joins files, so it would undo the sorted order, and Iceberg cannot
  record a Morton order; `merge` would stay the store's own. A read-only key for one
  catalog became possible on 2026-12-03, and nobody has reported using it yet. DuckDB
  reads and writes these tables from 2.0, with faults still being fixed in November 2026.
  Publishing would go through PyIceberg, at version 0.12. A delete leaves a file of
  deleted rows that every reader applies until a rewrite. Iceberg's metadata holds
  absolute paths, so a copy elsewhere is read only by engines that can rewrite them, as
  DuckDB can (`allow_moved_paths`). And readers would depend on Cloudflare's catalog
  service as well as on R2.

**What was measured.** The same 68 million rows (the run of "One run's squish cancels",
replicated with jitter, in the balanced order) in 33 files of 77 MB. One setup at the
planning size has 41 files of 1 GB. They were read as plain Parquet named by a
manifest, as a DuckLake over the same files, and as an Iceberg table over them that
PyIceberg wrote. Polars read the plain files the same way. A local server answered every
request after 80 ms, as R2 does (63 to 122 ms), and shared 50 MB/s among all its
answers, as a home line would. Each query ran in a new DuckDB 1.5.6, so nothing was kept
from before, and then once more in the same session. The time is the best of two runs,
from opening the store to the result:

| first query of a session | narrow count | narrow, whole rows | broad count |
|---|---|---|---|
| plain Parquet and the manifest | 1.08 s | 1.37 s | 1.37 s |
| the same, DuckDB told the files never change | 1.00 s | 1.28 s | 1.22 s |
| DuckLake, its catalog read over the network | 2.38 s | 2.67 s | 2.66 s |
| DuckLake, its catalog downloaded first | 0.81 s | 1.12 s | 1.06 s |
| Iceberg | 1.20 s | 1.49 s | 1.50 s |

The narrow and broad filters are those of "Filtering 102 million rows". At 120 ms a
request every row but the downloaded catalog, which was not run again, kept its place, a
third to a half slower.

What the numbers say:

- Opening the store takes time before any query. The manifest and one file's footer, the
  part of a Parquet file that says what each row group holds, took 0.25 s. Iceberg read
  five files one after another: 0.47 s. DuckLake's catalog, read
  over the network, took fifteen reads one after another: 1.3 s. Downloaded in one
  request, the same catalog took 0.2 s.
- Plain Parquet asks each file's size, then fetches its footer, before it can skip
  anything: 65 requests and 4.2 MB for the 33 files. DuckLake knows the sizes from its
  catalog. DuckLake and Iceberg both skip whole files: Iceberg opened 5 of the 33 for the
  narrow filter. At 33 files that saved bytes more
  than time, since the files are fetched side by side.
- DuckLake opened 21 files where its own catalog needed 5. Files registered from outside
  are not skipped properly in the DuckLake that comes with DuckDB 1.5.6: a fault closed
  on 2026-10-10 (#1442), most likely fixed only in DuckLake for DuckDB 2.0. On files
  DuckLake wrote itself it opened exactly the files its catalog allowed. Those files had
  lost the sorted order, because DuckLake writes in parallel, so 19 of its 61 were
  needed.
- The second query of a session took 2 to 166 ms on plain Parquet with the settings, and
  3 to 191 ms on DuckLake. Iceberg took 169 to 289 ms: it read its metadata again for
  every query. Plain Parquet without the settings took 199 to 295 ms: it asked every file
  whether it had changed.
- Over many files the footers add up. The same files linked 16 times, 528 files, about
  four fifths of what all 16 setups have at the planning size: a count with no filter
  fetched 69 MB in 1,055 requests and took about 3.5 s, before any data. Without the
  settings every later query asked all 528 files again and took 1.7 to 2.2 s; with them,
  4 to 665 ms. A footer grows with a file's row groups: 55 kB here, about 0.7 MB for a
  1 GB file of the planning size. That is about 29 MB for one setup and 460 MB for all
  16, so the first query of a session over the whole store would take about nine seconds
  longer at 50 MB/s. A filter that names the setup opens a sixteenth of the files. A
  format that skips files would open only those a filter can touch.

Not measured: DuckDB 2.0, which sends many more requests to an object store at once,
because its Python package needs Python 3.11 and the machine that measured had 3.9 and
3.10. R2 itself, where a new connection also costs an encryption handshake. Files of
1 GB. Basin Catalog's own service, which adds a request to it before Iceberg's metadata.
The week's test measured the first three on R2 on 2026-12-03 ("Before the first real
upload").

**Decided: the plain files and the manifest, as designed, with DuckDB told that the files
never change.** The files stay the whole truth: any engine reads them, a mirror is a
plain copy, `merge` keeps the sorted order, and no software that is still new stands
between a reader and the data. On the 33 files a first query took about a second,
and the ones after it a fraction of that.

**The speed-up to plan: a DuckLake catalog over the same files.** `sc_db.py publish` would
build it from the manifest at every publish, and a reader's tool would download it at the
start of a session. DuckLake's own site describes this use as a "frozen" DuckLake. It was
the fastest here, and it opens only the files a filter can touch, which matters most for
a query over many setups. It would be an index, not the store: the manifest and the files
stay as they are, and a reader without it loses only speed. Two things to settle first,
in the week's test with DuckDB 2.0: that DuckLake then skips registered files properly,
and how it stores their paths. The test's first evening settled both. DuckLake 2.0.1
skips the files properly. It stores each file's whole address, which a mirror cannot
use, and the catalog works on both R2 and a mirror once its paths are made relative to
the store ("Before the first real upload").

**Set aside:**

- DuckLake as the store itself, its catalog the truth and DuckLake writing and merging the
  files. The files alone would no longer say what the store holds, the sorted order would
  rest on a sort key not yet tried, and every reader would meet the faults above.
- Iceberg in Basin Catalog. It was slower than both here, it adds a catalog service to
  depend on, its compaction would undo the order, publishing would go through PyIceberg
  0.12, and a mirror is readable only by engines that rewrite its paths.

What would change this: several people publishing at the same time, which needs a catalog
with a server (DuckLake on PostgreSQL, or Basin Catalog); or a need to see the store as it
was at an earlier date, which snapshots give. The first no longer applies since the store
went on R2 (2026-12-04): R2 writes a file on a condition, so the manifest is written only
if nobody changed it since it was read. Publishes at the same time to different setups
each add their run in turn. Of two to the same setup, the second is refused and has to be
run again, since its check for duplicates did not see the other run's rows (the
maintainer, 2026-12-05; "The store", "Duplicates").

### One copy of each squish cancel

The maintainer's decisions (2026-12-05): `publish` must not add duplicates. Two squish
cancels are duplicates when their state is the same, while their inputs and their run's
details, such as its seed, may differ. The copy already in the store stays, unless the new
one has more information, as when a column was added after the stored row was published:
then the new copy replaces it. Retracting a run removes all its squish cancels from the
store, also those that another run found too, whose copies were left out. Of two publishes
to one setup at the same time, the second is refused and has to be run again: `publish`
does not check again and retry by itself. "Duplicates" under "The design" has how.

The maintainer's decision of 2026-12-12: two copies that both say whether Mario touched
the track platform, and say it differently, are not duplicates. They reached the state by
different ways, and the store keeps both. A copy that says nothing of the platform is
still a duplicate of one that does.

### A folder for each answer on the track platform

The maintainer's request (2026-12-12): the squish cancels divide at three points, the
oscillation corner, the squish edge and whether Mario touched the track platform. A
typical mirror holds one combination of the three, and sometimes several. A filter on one
combination should not have to read the rest of the store. The corner and the edge were
already folders, with the pyramid: the setup's folder ("The store"). Whether Mario
touched the platform was a column in the files, and a filter on a column reads that
column for every row it cannot skip. So since that day each setup's folder has a folder
for each answer: true, false, and no record, for the rows of runs that could not know it.
The answer is in the folder's name and no longer in the files. A filter that names the
setup and the answer reads one folder, and one that names several combinations reads
their folders.

Two more decisions of the same day, on copies of `sc_db.py` from before it: such a copy is
not stopped from writing to a store in the new layout, and `sc_db.py migrate` repairs the
store when its publish has broken it ("The two layouts" under "The store").

### No second copy of a published run

The maintainer's decision (2026-12-08): once a run's data is published, the repository
does not keep a second copy of it of comparable size. A mirror of the store is the one
exception, when its folder is in the repository.

The copy is the ending's solutions file, `solutions/<stage>.json`. `publish` reads the
run's squish cancels and their inputs from it. Once the run is in the store with its
inputs, the store has everything the file has. The file is also the largest a run writes:
792 MB of a run's 1,450 MB for 37,884 squish cancels (run 9 of the sweep of 2026-12-08),
about 2 GB at 100,000, and about 21 GB at the 1,000,000 a run may keep since 2026-12-09.
The first nine runs of that sweep left 1.4 GB of them.

So `publish` removes the file as its last step, once the store's manifest lists the run.
It says so, with the file's size. The file stays in three cases, and `publish` says which:

- The store has not got the run's inputs (`--inputs none`). The inputs are nearly all of
  the file, and it is then their only copy. A rerun's solutions file, which `m64` keeps
  in `analysis/reruns/<run>/`, stays for the same reason: a rerun is made only for a run
  whose inputs are not in the store.
- The run was retracted.
- The file is not the one the run wrote: its SHA-256 is not the run manifest's.

A run can be in the store with its file still on the disk: one published before this
rule, or by a publish that was stopped before its last step. Give `publish` that run
again. It removes the file under the same three conditions, and then refuses the run as
already in the store, as it did before.

What a run keeps on the disk: its run manifest, its hand-overs (1.8 MB, which the stage
is run again from), the other stages' solutions and pass files, its CSVs and its log.
None of those is a copy of the store's data. The ending's CSV has a row for each squish
cancel, but they are 12 MB of its 396 MB in that run; the rest are the search's sampled
states, which the store does not hold.

Three things follow from the file being gone:

- `scripts/ending_coverage.py` reads solutions files, so it cannot read a published run.
  What such a run covers is read from the database, with `sql` or in the database viewer.
- The squish cancels `publish` left out as duplicates are removed with the file. Each is
  in the store as another row, with that row's inputs ("One copy of each squish cancel").
- A run is published to one store. A second `publish` of it, to another store, is refused
  because the file is gone; a mirror copies from a store what passes its filter.

## The design

### The store

```
<store>/
  schema.json              every column: name, type, unit, meaning, whether it is
                           categorical, the commit it came with
  manifest.json            the files that are live in each table
  runs/                    one row for each published run
  configs/<sha256>.json    each distinct config, once
  handovers/<sha256>.json  the hand-overs a run started from, once each
  movies/<sha256>.m64      the source movie a run played, once each
  squish_cancels/pyramid=84/corner=3/edge=x/trackPlatformContact=true/part-*.parquet
  bully_pushes.parquet     every push the probe can make: 26 distances, 4096 angles
  inputs/part-*.parquet    the input trees of the runs that store their inputs
```

The files are Parquet. A reader's DuckDB opens them where they are, over the network or
on a disk, and fetches only the columns and the row groups a filter needs. Nothing runs
in the cloud, so there is no compute to pay for and none to keep alive.

The squish cancels are in one folder for each setup: the pyramid (slot 84 or 83), the
oscillation corner (1 to 4) and the squish edge (x or z), 16 setups in all. Inside each is
a folder for each answer on the track platform: `trackPlatformContact=true` where Mario
touched it, `trackPlatformContact=false` where he did not, and `trackPlatformContact=NULL`
for the rows of runs that could not know it ("A row"). That makes 48 folders at most. A
filter that names the setup opens that setup's folders only, and one that names the
answer as well opens one folder (the maintainer, 2026-12-12; "A folder for each answer on
the track platform").

A data file is never changed once written; `manifest.json` is the one file that is. A
publish adds files. Small files are merged into large sorted ones now and then (`merge`
below), which writes new files and then drops the old ones from `manifest.json`. A reader
goes by the manifest, so a merge under way is never seen half done. The reader's view
names the files the manifest lists, so DuckDB never has to list the bucket: a listing is
slow, and R2 bills it at the price of a write. The manifest can be made again from the
files, since each file records which runs it holds and which files it replaced.

Besides the live files, the manifest lists the retracted runs, each with who withdrew it,
when and why ("A run"); the rows that a copy with values in more columns replaced, each with the run
of that copy and when (`replacedRows`, "Duplicates"); and the files a merge replaced, each
with when. A replaced file
stays in the store for 24 hours, so that a reader whose session opened the store before
the merge, or a sync of a mirror that read the manifest before it, still finds it. A merge
run after that time deletes it.

A merge does two kinds of work, kept apart (the maintainer, 2026-12-09). It combines a
folder's small files, those under half the size it writes (1 GB), into large sorted ones.
And it writes again, on its own, a file that is not among them and holds rows to drop: a
retracted run's, replaced rows, or a column dropped from its table. A file written again
on its own holds only runs it held before. A mirror has checked those runs already, so a
sync does not read the file ("Mirrors"). Combined with other files, it would hold their
runs too, and a sync would read the whole of it for the new ones. Small files that add up
to more than half a gigabyte become files of half a gigabyte to 1 GB each, which later
merges leave alone, so the next merge combines only what was published since and what was
left small. A written file can come out a little smaller than the files it was made from,
most where rows were dropped: in a test on a folder with the store's own rows, 1.5%
smaller with no row dropped, and 7.7% smaller with 5.9% of the rows dropped. One that
comes out under half a gigabyte is combined again by the next merge. Small files that add
up to less than half a gigabyte become one small file, which each merge combines again
with what was published since, as it did for the 99 MB of the store on R2 on 2026-12-09.
The next sync of a mirror then reads the new runs' rows out of that one file.

The manifest and `schema.json` are written only if nobody changed them since they were
read: R2 takes a condition on a write, the file's version as it was read. A publish whose
condition fails reads the manifest again and adds its run to that. So two publishes at
once both get in without a catalog server, when they go to different setups. When both go
to the same setup, the one that writes the manifest second is refused instead and has to
be run again, since its check for duplicates did not see the other run's rows
("Duplicates"). A data
file is written only where there is no
file of its name, so no upload replaces a file a reader may be reading.

A mirror is a store in a folder whose manifest names the store it copies (`mirrorOf`) and
the filter it was made with (`mirrorFilter`). It is only read: `publish`, `merge` and
`retract` refuse it ("Mirrors" below).

A run's hand-overs are kept for every run, as the solutions file the stage read. A rerun
needs them, and anyone can go on from them. Runs that start from the same hand-overs
share one file.

A run's source movie is kept as well, under `movies/` and named by its SHA-256 (the
maintainer, 2026-12-12; ROADMAP 4.52). The database viewer's release has no clone of the
repository, and begins each row's movie with that file ("Getting a row's movie"). Runs
made from the same movie share one file. The 124 runs on R2 on 2026-12-12 all used one movie, the track
movie, published before the store kept it. The first run published from it after that
uploaded it: 20261213-045459-bd783822, made by the official build of 1052c63 on
2026-12-13. Since then every run on R2 has its source movie in the store.

**The two layouts.** Until 2026-12-12 the squish cancels had a folder for each setup and
no folders inside it, and their files had the column `trackPlatformContact`: the first
layout. The folder for each answer is the second. `manifest.json` says which layout a
store is in, as its `store`: 2 for the second, 1 or nothing for the first. The current
`sc_db.py` refuses a store or a mirror in the first layout and says to run `migrate`.
In the database viewer's release it names the store window's Move to the new layout
instead, which runs `migrate` on a mirror (ROADMAP 4.52, "The update").
Every command, `migrate` among them, refuses a layout newer than the one it reads. It
would not know that layout's folders, and a command that writes the manifest would put
the older number back. It says that a newer `sc_db.py` reads the store, or a newer
release of the database viewer (ROADMAP 4.52). `mirror --delete` still deletes such a
mirror.
`sc_db.py migrate` moves a store, or a mirror given as `--store <its folder>`, from the
first to the second. It writes each file of the squish cancels again, as one file in the
folder of each answer its rows have, under the file's own name, with the rows in the same
order and without that column. It checks that the new files hold as many rows as the old
one, and as the manifest says. The new files go in first. Then `manifest.json` is written
with the new files in the old ones' place and the layout's number, and nothing else
changed. It is written only if nobody changed it since `migrate` read it. Otherwise
`migrate` deletes the new files and refuses, and can be run again. In a store the old
files stay for 24 hours, as the files a merge replaces do, and a merge after that deletes
them. In a mirror they are deleted at once. The input trees, the runs table and the table
of pushes are the same in both layouts, and `migrate` does not touch them. On a store on
R2 it downloads each file once and works on that copy.

An `sc_db.py` from before 2026-12-12 is not stopped from writing to a store in the second
layout (the maintainer, 2026-12-12). It reads the same `manifest.json`. Its publish puts
the run's file in the setup's folder, beside the answers' folders, and removes the run's
solutions file, as every publish does. DuckDB refuses to read files of both layouts in
one view. So from then on every query on the store fails ("Hive partition mismatch"),
whichever `sc_db.py` makes it, a query on the runs table among them. `migrate` repairs
such a store (the maintainer, the same day). Run on a store in the second layout, it moves
the files of the first layout that the manifest lists, as it moves a whole store, and
leaves the others. The run's squish cancels are kept. The likeliest cause of such a
publish is the official build of an earlier commit, run in a clone at its commit as
README.md asks ("The official build"): the pipeline publishes with that commit's
`sc_db.py`. A merge and a retraction by an older `sc_db.py` were tried as well, on a copy
of the store. Both left it readable, with the same rows less those of the run retracted.
The merge combines the files of an answer's folder, and writes the answer into the merged
file as a column too, with the value the folder's name gives.

### Mirrors

The maintainer's workflow (2026-12-09). A query on R2 always reads the store as it is. A
reader seldom works on R2 itself: they keep mirrors on their own disk, each with the
squish cancels that pass a filter, and work on those. A mirror is brought up to date from the app
or with `sc_db.py mirror`, by the filter it was made with, and never by itself. A machine
can have several mirrors, of different filters, and a mirror can be deleted. A publish goes
to the store alone, and the reader brings their mirrors up to date when they want. His
concern was that making a mirror might download the whole store. Before that day a mirror
copied the store's files, all of them or those of some setups, and a publish from the
machine brought its mirrors up to date (the maintainer, 2026-12-05); both are gone.

**What a mirror holds.** The squish cancels that pass its filter, in files of its own,
`squish_cancels/<setup folder>/trackPlatformContact=<answer>/part-mirror-<time>-<6 hex
digits>.parquet`: one for each folder at each sync that added rows to it. The input trees
of those rows' runs, in
`inputs/part-mirror-...parquet`, each cut to the nodes the rows' inputs go through, from
their last frames up to the root, so a movie is made from the mirror alone. The store's
files of the runs table and the table of pushes, whole: they are small. `schema.json`, the
configs of the runs it has rows of, and their source movies, which the database viewer's
release begins its movies with (ROADMAP 4.52). A sync fetches any source
movie of the mirror's runs that the mirror lacks, so a mirror made before the store kept
them gets them at its next sync. When the store has no copy of one yet, the sync says so.
Not the runs' hand-overs: a push (`m64 --push`) and a rerun read a run's hand-overs from
the store the first time they need them, and keep them in the mirror. A movie of a row
whose run stores its inputs needs neither. A run's hand-overs were 1.6 MB on 2026-12-09,
and a mirror of R2 with 706 squish cancels of 25
runs was 40 MB with them and 0.56 MB without. Making movies is a common workflow, and it
has to be fast (the maintainer, 2026-12-09). Measured that day on a row of that mirror,
the same movie byte for byte: 0.50 s from the mirror and 2.9 s from R2. The first push
played for any row of a run fetches the run's hand-overs: it took 1.04 s, and later ones
0.60 s. The hand-overs are fetched on first use because they do not touch a movie: the
agent's reading of that
requirement, which the maintainer gave when asked whether to copy them at every sync.

Its manifest lists those files, the store's retracted runs as they were at the last sync,
and a list of replaced rows of its own (below). It also says when the mirror was made
(`madeAt`) and last brought up to date (`mirroredAt`), and which of the store's runs it
has checked (`mirrorRuns`), with rows or without.

**A sync.** A sync reads the store's manifest and takes the runs the mirror has not
checked, less the retracted ones. It first copies the runs table and the table of pushes
whole: they are small. The store's manifest names the runs in each of its files, so the
sync reads only the files that hold such a run. DuckDB reads those files through the
store's view, with its rows kept as the view keeps them, and only the new runs' rows that
pass the filter go into the mirror's new file. The filter may also ask the runs table
about a row's run, as New mirror… writes the database viewer's filter on the runs'
settings (the maintainer, 2026-12-12). The sync answers that from its copy of the runs table, so it
reads no more of the store. It reads only the columns
and the parts of the files it needs: for a filter on the setup or on the answer on the
track platform, no row of the other folders, only the footers of their files, where DuckDB
finds which columns a file has; for `fSpd >= 25` on R2, 27 MB of the store's 99 MB file
of squish cancels. It names each folder that gave rows, and counts those that gave none.
It writes the rows to the disk as it reads them, with DuckDB's memory held to 1 GB, four
threads, and a folder to spill to, so the disk never holds more than the mirror. Uncapped,
DuckDB took 2.6 GB of memory for ten copies of the store's file; capped so, about 600 MB
for 1, 10 and 40 copies alike (ROADMAP 4.7). Then it finds the rows of the mirror that the
new runs replaced: the store keeps one copy of each squish cancel of a setup, so a new
run's row with the state of a row the mirror holds is the copy that replaced it, unless
the two give different answers on whether Mario touched the track platform
("Duplicates"). A copy with an answer can replace a row without one, and the two are then
in different folders of the setup, so the sync looks through all of the setup's new rows.
That holds whether or not the new copy passes the filter. Those rows go on
the mirror's own list of replaced rows, which its views leave out, since its files keep
them. It writes the new rows' input trees, copies the schema, and fetches the new runs'
configs. The manifest is written last, only if
nobody changed it since the sync read it. Then the files the manifest does not list are
removed: the store's runs files that a merge replaced, and any file a stopped sync left. A
sync that is stopped therefore leaves the mirror as it was. A sync with no new run reads
no file of the store.

A file that a merge of the store wrote again only to drop rows holds runs the mirror has
checked, so a sync does not read it ("The store", the merge's two kinds of work). The rows
it dropped are already out of the mirror's views: a retracted run's by the store's list,
which every sync copies, and a replaced row by the mirror's own list.

A run's rows are filtered once, by the sync that first reads the run. Two things follow for
a filter that asks the runs table. A config that a `merge` fills in later, for a run
published before that column, is not looked at: the run had no config when the sync read
it, so its rows passed no filter on the settings. The store on R2 has no such run: each of
its 124 runs had a config on 2026-12-12. And a filter that compares a run with the others,
such as the five latest runs, judges each run against the runs table of the sync that
first read it. A run it passed then stays in the mirror after later runs would leave it
out.

**Making and deleting one.** `sc_db.py mirror <folder>` with `--where`, `--setup`, both
or neither makes a mirror in a new or empty folder and syncs it. `--setup 84/3/x` names a
setup, and `--setup 84/3/x/true` one of its folders: `true`, `false`, or `null` for the
rows of runs that kept no record of the track platform. Each `--setup` may be given more
than once, and the mirror then holds the rows of any of them. Run again on the folder,
it syncs it; given another filter, it refuses, since another filter is another mirror. The
filter is checked against the columns of the squish cancels' view and of the runs table
before anything is written. `mirror <folder>
--delete` deletes a mirror's files, the manifest last, and its folder unless that holds
files of the reader's. A machine's mirrors are listed in its settings file, which the
database viewer reads, and a delete takes a mirror off the list. A mirror made before
2026-12-09 has no `mirrorRuns`: a sync refuses it, and says to delete it and make it again.
A mirror in the first layout is refused too, and `sc_db.py migrate --store <its folder>`
moves it to the second ("The two layouts" under "The store"), as Move to the new layout
does in the database viewer's store window. A sync of a store that is
still in the first layout is refused the same way.

**Measured** (2026-12-09). On a store in a folder of 45 runs, the 41 of R2 and four made
from them for the test, in two setups, four mirrors of different filters were made. They
were brought up to date through changes to the store: publishes, a run whose rows replaced
500 rows of another, a retraction, two merges, and a run whose rows replaced 300 rows in a
file a merge had written. After each step every mirror held the rows of the store's view under its filter,
row for row, and the movies' inputs of 400 of its rows rebuilt as the store's did. A sync
after a merge read only the file the merge had combined, never the files it had written
again on their own. A sync stopped half way left the manifest as it was, and the next
removed what it had left. From R2, a mirror by `fSpd >= 25`, 706 squish cancels from 25
of the store's 41 runs, took 5 s and downloaded 31 MB: 27 MB of the squish cancels' file
and 4 MB of input trees, of which it kept the 1,636 nodes its rows need out of 671,695.

**What a mirror does not do.** It does not drop a repeat of a squish cancel that a merge
of the store drops: a repeat published before `publish` looked for them. The store on R2
has had none since it was emptied on 2026-12-08, and every publish since has looked for
them.

### Setting up the store on R2

The maintainer does this once, in Cloudflare's dashboard. The menu names are those on
Cloudflare's own pages in November 2026, and may have moved since.

1. **An account**, with two-factor login on. It owns the bucket and the bill.
2. **R2.** It has to be bought before anything else, in a checkout on the dashboard's R2
   page, which most likely asks for a card. The free part still applies: 10 GB stored, a
   million writes and ten million reads a month.
3. **A budget alert**: Manage Account, Billing, Billable Usage, "Create budget alert". It
   sends an email when the month's usage-based spend passes an amount, and stops nothing.
   A low amount, such as $5, shows a runaway reader early ("No cap on the bill").
4. **The bucket**: on the R2 page, "Create bucket".
   - A name of lowercase letters, digits and hyphens. Every reader's paths start with it
     (`r2://<name>/`), so it is chosen once.
   - A location hint where most readers are: `enam` for eastern North America, `wnam` for
     western, `weur` and `eeur` for Europe, `apac` for Asia, `oc` for Oceania. A query
     makes many requests, and each goes to that region. The hint counts only when the
     bucket is first made.
   - No jurisdiction, and the Standard storage class.
   - Nothing public: no `r2.dev` address and no custom domain. Readers come in with keys.
   - No lifecycle rules, which delete files by age, and no Basin Catalog.
5. **The publisher's key**: on the R2 page, "Manage API tokens", then "Create Account API
   token", with "Object Read & Write" on this bucket alone. The page then shows an Access
   Key ID and a Secret Access Key, the secret only once. They go into a password manager,
   and on the publisher's machine into the key file, beside the account's id that the R2
   page shows: with Key… in the database viewer's store window, which saves them once R2
   takes them, or by hand (README.md, "The solutions database", has the file's place and
   its text). `sc_db.py` reads them from there. They never go into the repository, the
   pipeline's config, an environment variable or a chat.
6. **A reader's key** for each person: the same, with "Object Read only" on this bucket,
   named after its reader. The pair goes to that reader alone, who keeps it the same way.
   Deleting the token shuts them out within about a minute.

**Where the key is kept** (the maintainer, 2026-12-12). In a file of the user's, the key
file, and nowhere else on the machine. Not in environment variables, for two reasons.
Names such as `R2_ACCESS_KEY_ID` are the ones any other project on R2 would choose, and a
user's variables are shared by all of the user's programs, so two projects would overwrite
each other's. And every program the user starts gets a copy of each variable: every shell
an agent runs, every child process, and a full memory dump of any of those. On Linux the
variables would also live in a shell's startup file, which a program started from the
desktop often does not read. The key file is read only by the tool that needs it, and it
has one place on each system, the folder of the tool's settings file. It is plain text, as
a variable is in the Windows registry; on Linux and macOS the tool refuses it while other
users can read it, as ssh refuses such a key. It is a file of its own, apart from the
settings file: the tool rewrites the settings file, and people and agents open it to look
at the list of mirrors. It is not in the repository, even ignored by git, since agents
read and search the repository all the time. The operating system's own store of
passwords (Windows Credential Manager, the macOS Keychain, GNOME Keyring) was weighed too:
the maintainer judged it more than the key needs, and doubtful on Linux, where a machine
with no desktop has none.

The user writes the file, in an editor or with Key… in the database viewer's store window
(the maintainer, the same day; docs/viewers.md, "The key window"). Key… takes the three
values in boxes and saves them for the bucket of the store in the window's box. It saves
them only once R2 has taken the key, with one read of the bucket, so that a value copied
wrong is found at once, in plain words, and never reaches the file. No command of
`sc_db.py` writes the file: the commands only read it.

### A row

One squish cancel. Its columns are the ending's solution metrics under the names they
have today, so the database, the stage's CSV and `scripts/ending_coverage.py` use one
vocabulary. Each number has the game's own type.

| columns | what they are |
|---|---|
| `run`, `ordinal` | the run, and the squish cancel's number in the run's solutions file: together the row's name. A squish cancel left out as a duplicate leaves a gap in the numbers ("Duplicates") |
| `marioX`, `marioY`, `marioZ`, `fSpd`, `ySpeed`, `faceYaw` | Mario on the frame before the squish, where the row's inputs end |
| `pyraNormX`, `pyraNormY`, `pyraNormZ`, `xzSum` | the pyramid's normal on that frame |
| `edgeAlong`, `edgeOutside`, `heightAboveLava`, `edgeFacing` | the same Mario in the squish edge's own terms, which mean the same on every setup |
| `squishFrame`, `probeNormX`, `probeNormZ` | the squish's frame and the normal on it |
| `probeIndex`, `probeDx`, `probeDz`, `probeSpeed`, `probeHeight` | the first push that cancels the squish: where the bully is, and Mario after it |
| `pushes` | the pushes that cancel the squish, as a list of their rows in the table of pushes; empty for a run that did not work them out |
| `pushCount`, `pushShortest`, `pushLongest`, `placementsPlayed` | how many pushes cancel the squish, the shortest and the longest of them in units, and how many placements were played |
| `framesToSpare`, `ceilingStop` | the tilt left over, and whether the fall ended in a ceiling stop |
| `approach`, `boosted`, `departureFrame`, `leaveAction`, `leaveSpeed`, `leaveYaw`, `quickturn`, `leaveEdgeDistance`, `strainBackFrames`, `nutLandings` | how Mario got there |
| `checkedOnGame` | whether the squish cancel was played on the game before it was kept, repeated from the run |
| `deterministic`, `inputsStored` | the run's two ways back to the movie, repeated in the row |
| `inputsParent`, `inputsTail` | the row's inputs: its parent node in the run's tree, and its own last frames. Empty when the run does not store inputs |
| `trackPlatformContact`, `trackPlatformIndex` | whether Mario touched the track platform after he started it, and the platform's index on the frame before the squish, 0 for a platform that never started. Each is empty where the run could not know it (below) |
| `xSpeed`, `zSpeed`, `xzSpeed`, `xzYaw` | Mario's velocity over the ground on the frame before the squish: its x and z parts, its size, and its direction as a game angle like `faceYaw`, 0 toward +z and 16384 toward +x, 0 for a Mario who does not move. In a fall it is not `fSpd` along `faceYaw`, since the strain moves him sideways. The database viewer draws its arrows from the last two under its Velocity button, and from `faceYaw` and `fSpd` under Facing, the choice at every start. Empty in a row published before 2026-12-07 (below) |
| `squishAction` | Mario's action on the frame before the squish, as `leaveAction` is his action on the frame before the departure. Empty in a row published before 2026-12-08 (below) |
| `leaveFirstPerson` | whether Mario left the platform by the C-up NUT spot trick (the glossary in AGENTS.md): in first person he began a frame on a NUT spot, walking or slowing down at 1 of speed or under, and fell on that frame with no step of his own on the ground. His vertical speed at that frame's end, -4, shows it. True as well where he departs later: after a hover on that frame, from the air, or after a landing back on a NUT spot, which drops him again. A corrected flag: the builds from before 2026-12-16 set it for every departure in first person ("A corrected flag" below). Empty in a row published before 2026-12-09 (below) |

The setup is in the folders' names, and so is `trackPlatformContact` since 2026-12-12
("The store"). DuckDB shows them as the columns `pyramid`, `corner`, `edge` and
`trackPlatformContact`, and the files do not hold them.

`deterministic`, `inputsStored` and `checkedOnGame` are the run's, and the reader's view
could take them from the runs table. They are in the row's file too, so that a filter on them needs no
join. A column that is the same for a whole run costs at most a bit a row.

Rules for growth:

- Every column but `run` and `ordinal` may be empty. A new column is in the files written
  after it was added, and reads as empty in the older ones. In a store that has no file
  with it yet, it reads as empty in every row: `sc_db.py` adds to each view the columns
  of its table that none of the view's files has.
- A column is never renamed and never changes type or meaning. A changed meaning is a new
  column.
- A column that turns out to say nothing is dropped, by the maintainer's decision only
  ("A dropped column" below).
- A flag whose stored values are wrong for what it is meant to say is corrected, by the
  maintainer's decision only (the maintainer, 2026-12-16). It keeps its name, one rule
  corrects its values wherever a row is read, and the files are written again with them
  ("A corrected flag" below).
- Numbered kinds (`approach`, `leaveAction`, `squishAction`) are stored as their numbers.
  Their names are in `schema.json`, and the reader's view adds them as text, in the
  columns `approachName`, `leaveActionName` and `squishActionName`. A row never stores a
  name. Mario's actions are 4-byte numbers, and `sc_db.py sql` and the database viewer
  show them in hex, as the game's header and the stages' CSVs write them: `0x0C400201`
  is `ACT_IDLE` (the maintainer, 2026-12-08).

A row's inputs end on the frame before the squish. The bully that cancels it is not in
them, as it is not in a row's movie. The `probe` columns say where it has to
be for the first push that cancels the squish. `pushes` lists every push that cancels it,
that one included.

The two columns about the track platform were added on 2026-12-06 (the maintainer;
ROADMAP 4.28; README.md, "On the track movie"). `trackPlatformIndex` is how many times
the platform had updated since its last frame at rest, on the frame before the squish.
It is 0 for a platform that never started, as on the pyramid movie, and it is stored
then too. `trackPlatformContact` is true where Mario touched the platform after he
started it: one of his collision checks found a triangle of the platform, with the
platform's index at 100 or more. Standing on the platform to start it is at a lower
index and does not count. The value covers every frame the stage played up to the
squish, and the squish's own frame under every push the row lists.

Only a stage on the corner resource, with the platform among the corner's objects, knows
the contact: the game's state does not keep what Mario touched within a frame. So the
contact is empty for a stage on the game and for a corner without the platform. The
index is empty for a corner without the platform. Both are empty in every row published
before the columns existed. The threshold of 100 is the code's
(`BitFsTrackPlatformContactFrom`), not a column: a row stores the flag, not the index
of the contact.

The four columns of Mario's velocity over the ground were added on 2026-12-07 (the
maintainer). `xSpeed` and `zSpeed` are the game's own two values, `vel[0]` and `vel[2]`,
on the frame before the squish. `xzSpeed` is their size, the square root of the sum of
their squares in the game's 32-bit floats. `xzYaw` is their direction, the game's own
`atan2s` of z and x. The size and the direction follow from the two parts. They are
stored all the same, so that a filter and the database viewer's arrows need no
arithmetic. The four take 11.8 bytes a row, 5.1 of them the size and the direction, in a
file of 13,302 squish cancels (docs/performance-changelog.md, 2026-12-07). Mario's forward speed and facing, `fSpd` and `faceYaw`, say how he will move
on the ground. In a fall the strain moves him 10 units a frame sideways as well, so
where he is going is the velocity. In a run of 517 squish cancels, 457 had an `xzSpeed`
more than 0.5 away from their forward speed. The duplicates rule does not go by the new
columns: the ten values of a squish cancel's state are as they were ("Duplicates"). The
four are empty in every row published before they existed. A run that finds one of those
squish cancels again replaces its row. Whether to fill them in for the stored rows
otherwise is open in ROADMAP 4.7.

The column of Mario's action on the frame before the squish, `squishAction`, was added on
2026-12-08 (the maintainer). With it a row says how the fall ended, which before only the
run's CSV said: a squish cancel that ends in a dive has `ACT_DIVE` there, one that ends in
a plain fall `ACT_FREEFALL`. It is read from the game on the same frame as `marioX` and
Mario's other values. It is empty in every row published before it existed, and a run that finds one of
those squish cancels again replaces its row, as for the velocity.

The column `leaveFirstPerson` was added on 2026-12-09, in the place of `leaveCUp` (the
maintainer). What changes Mario is first person, not the C-up button. A C-up press turns
the camera's C-up mode on, and from the next frame Mario's update puts him in first person
while his action allows it. A walk then becomes a brake, or under 16 of speed a slowdown of
1 a frame, and the stick ends neither. A Mario who stops stands still in the game's
first-person action. A press with the camera zoomed out only zooms it back in. The source
movies zoom the camera out on their way to the level, so until that day the ending's C-up
move never put Mario in first person (ROADMAP 4.11). Until 2026-12-16 the value was read
on the departure frame, from Mario's input flags: whether the update that took him off the
platform found him in first person. That is true of every step off the edge in first
person, and the column is meant to say one thing, the C-up NUT spot trick (the maintainer,
2026-12-16; "A corrected flag" below). Since that day the ending's metric script tells the
trick by the game's state on the frame of its fall. Mario's update found him in first
person and off his floor. He came into the frame walking or slowing down, at 1 of speed or
under. And the frame ended with his vertical speed at -4, which is the proof that the
fall's step ran on it (the maintainer, 2026-12-16). Where that step left him is not asked:
in the air, in a hover, or landed back on the top. The column is empty in every row
published before it existed, and a run that finds one of those squish cancels again
replaces its row, as for the velocity.

Columns expected next, none of them needed for the first version: the hand-over a row came
from with its crossing's speed and normal, and what the targeted mode aims at with its
error.

### A dropped column

A column that says nothing is dropped from the store, by the maintainer's decision only.
The first was `leaveCUp`, on 2026-12-09. It said whether C-up was held on the input of the
frame Mario left the platform on. That tells nothing about Mario: a press changes him a
frame later, and only where it turns the camera's C-up mode on, which with the camera
zoomed out it does not ("A row"). `leaveFirstPerson` says what does.

A data file is never changed, so a dropped column stays in the files written before the
drop until a merge rewrites them. `sc_db.py` lists the dropped columns of each table
(`DROPPED_COLUMNS`), and its commands deal with them as follows:

- The views leave them out, so a query and the database viewer never see them, whether a
  file has them or not.
- `publish` takes the solutions file of a run made by a build from before the drop, which
  still has such a metric, and leaves the metric out of the rows.
- `merge` rewrites every file of the table that still has such a column, whatever its
  size, without it, and takes the column out of `schema.json`. A `publish` takes it out of
  `schema.json` too.
- The name stays in the list, so no later column can have it.

An `sc_db.py` from before the drop still opens a store that `merge` has rewritten. It
shows the column as empty, as it shows any column of its own that no file has. Its
`publish` writes the column again in the rows it adds. A squish cancel it publishes that
the store has already then has a value where the stored row has none, so the new copy
replaces the stored row ("Duplicates"). Its `merge` keeps the column. A current
`sc_db.py` still leaves the column out of its views, and its next `merge` drops it again.

### A corrected flag

`leaveFirstPerson` is a corrected flag since 2026-12-16: its stored values were wrong for
what it is meant to say, and they are corrected in the rows the store has. The column
keeps its name.

The maintainer's report: the flag is meant to say the C-up NUT spot trick (the glossary in
AGENTS.md), and it did not. The builds set it for every departure in first person. Nearly
every such departure is a step off the edge. Mario is over 1 of speed, keeps some of it
through the first-person slowdown, and takes a step on the ground that carries him over
the edge. The trick is the other case. He begins the frame at 1 of speed or under, the
slowdown stops him, and he falls on that same frame with no step of his own. The
maintainer asked for the existing rows to be corrected.

Until that day the store's rule was that a changed meaning is a new column, with no
exception. The maintainer decided (2026-12-16) that the column keeps its name, and the
rule got a line for this case ("Rules for growth"): a flag whose stored values are wrong
for what it is meant to say is corrected, by the maintainer's decision only.

A row's other columns tell the cases apart, so no run has to be made again.
`leaveAction` and `leaveSpeed` are Mario's action and forward speed as the update that
took him off the platform began. A leave by the trick is one of three kinds:

- He departs on the frame of the trick's fall. `leaveAction` is a walk or a slowdown
  (`ACT_WALKING`, `ACT_DECELERATING`) at 1 of speed or under, forward or backward. A step
  off the edge in first person has more than 1.
- The first frame of the trick's fall is a hover, and he departs a frame or more later.
  `leaveAction` is an action in the air. A build from before 2026-12-16 never marked such
  a row: the game puts Mario in first person only in an action on the ground.
- The first frame of the trick's fall lands him back on the top, on a NUT spot, and the
  next frame drops him again. `leaveAction` is the landing, `ACT_FREEFALL_LAND`. No
  marked row of the store had that leave when the rule was written. One row had it, from
  a run before the column existed, so its flag is empty. The same leave comes of a
  landing on a later frame: the trick's frame is a hover, the next frame lands him on a
  NUT spot, and the frame after that drops him. A run with `moves.airNutSpot` above 0
  makes such rows since 2026-12-16 (ROADMAP 4.56). Their `nutLandings` is 0, since that
  count begins at the departure and the landing comes before it.

So the rule is: a true value stays only where the leave's action is a walk or a slowdown
at 1 of speed or under, an action in the air, or that landing. A false or an empty value
stays as it is, so the rule marks no row, and applying it twice changes nothing. A true
value on a row with no leave action or no leave speed becomes empty, since nothing says
which case it was; the store has no such row. It changes no row of a build since
2026-12-16: those are marked only for the trick, whose leave is one of the three kinds.

For the rows that the builds from before 2026-12-16 published to R2 the rule gives the
right answer: none was the trick, and it unmarks all of them (the counts below). There is
one kind of row it cannot judge. Such a build marked any departure in first person, and
a departure from that landing with the C-up mode on is one. The rule keeps that mark, and
the row does not say whether the fall before the landing began by the trick. R2 had no
such row: of its 2,762,116 rows one left from that landing, and its flag is empty. That
row is no trick and no NUT spot. Played on the game, its fall lands back on the top and
then steps off the edge at 1.8 of speed, and the frame of that step ends with no
vertical speed. A store in a folder that an older build published to could have a
marked row of that kind.

`sc_db.py` has the rule once (`CORRECTED_FLAGS`) and applies it wherever a row passes
through:

- The views give the corrected value. A query, the database viewer and a mirror's sync
  never see the old one, whatever the files hold. A mirror copies its rows from the
  store's view, so a mirror made or synced since holds the corrected values in its own
  files. A mirror made before keeps the old values in its files, and its views correct
  them.
- `publish` corrects a run's rows before it writes them, and says how many values it
  changed. That is for a run made by a build from before 2026-12-16.
- `merge` writes a file again when one of its rows has a value the rule changes, whatever
  the file's size, and says how many rows it corrected. It also puts the column's meaning,
  as `sc_db.py` has it, into `schema.json`. A `publish` does that too.

The views are right without the files being written again. The files are written again
for the readers that do not have the rule: an `sc_db.py` or a release of the database
viewer from before 2026-12-16, and anyone who reads the Parquet files with another tool.

In the views the value is written as the stored flag AND a second part, not as a CASE,
which has the same values. DuckDB takes a filter on it apart at the AND and gives the
stored flag to its scan of the files. So a query for the marked rows still skips the row
groups that hold none, as it did before the rule. The second part is true for an empty
flag, so an empty flag stays empty and does not become false. A query that reads the flag
also reads `leaveAction` and `leaveSpeed`. Measured on the store on R2 on 2026-12-16, at
2,762,116 rows, four times each, a process for each query:

| Query | The view of the commit before | The view with the rule |
|---|---|---|
| a count of the marked rows | 3.9 to 4.2 s | 4.1 to 4.3 s |
| a count of the rows by the flag's value | 3.9 to 4.2 s | 4.2 to 4.4 s |
| a count under a filter on another column (`fSpd`) | 4.1 to 4.3 s | 4.1 to 4.4 s |
| a count of all rows | 3.8 to 4.0 s | 3.9 to 4.1 s |

Opening the store takes most of each time. The rule costs 0.1 to 0.3 s on a query that
reads the flag, and nothing that can be measured on one that does not.

What the store on R2 held on 2026-12-16, before its files were written again: 2,762,116
squish cancels in 140 runs, 7,489 of them marked, in 49 runs. All 7,489 left by a walk
(5,423, at 1.61 to 17.70 of speed), a slowdown (2,011, at 2.24 to 12.54) or a brake (55,
at 7.02 to 17.02). None is the trick, so the rule unmarks every one. 1,157,102 rows were
unmarked and stay so. 1,597,525 are empty, from runs made before the column existed.

The files on R2 were written again that day, at the maintainer's go. `merge` made one
file of each table's 100 and said it had corrected `leaveFirstPerson` in 7,489 rows. Read
back afterwards, the store holds what it held: 2,762,116 squish cancels, 140 runs and
1,278,560 nodes of input. The flag is false in 1,164,591 rows and empty in 1,597,525. No
file holds a true value any more: the `sc_db.py` of the commit before, which has no rule,
gives the same two counts. The 300 files the merge replaced stay for 24 hours, as after
any merge.

`scripts/sc_db_corrected_test.py` checks all of it without the game: the rule on 38
made-up rows, each with the value it has to give, the three kinds of leave among them and
the ground actions that are none of them; the numbers the rule names, against the copied
game header; a publish's correction; the test store through its view; a mirror of it; and
a merge of a copy of it, with a second merge after it that finds nothing to do. The test
store is kept as it was published, by a build from before 2026-12-16: one marked row in
its file, a slowdown at 6.2 of speed, and the column's old meaning in its `schema.json`.
CI runs the check after the pyramid check.

### The table of pushes, and a squish cancel's pushes

The table of pushes, `bully_pushes`, has 106,496 rows. It says what a push's number
means:

| columns | what they are |
|---|---|
| `push` | 0 to 106,495: the distance's step times 4096, plus the angle's HAU |
| `distanceStep`, `distance` | which of the 26 push distances, and the distance itself: 52.1 units for the shortest, 2.512 more for each step, 114.9 for the longest |
| `hau`, `angle` | the angle of collision: its HAU, 0 to 4095, and the same angle in the game's own units, the HAU times 16, from -32768 to 32752 |

The distances are the probe's own. The angles are all that the knockback tells apart, so
every push the probe makes at those distances has a row. A probe with other distances
later adds rows for them, numbered from 106,496 on, and the rows before keep their
meaning.

A squish cancel's `pushes` column lists the rows whose push cancels its squish. A
distance alone is a range of numbers: `list_max(pushes) >= 20 * 4096` asks whether a push
of step 20 or more cancels it, 102.3 units or more. Unnesting the list and joining it to
the table gives a row for each push, with its distance and its angle. A query on both:

```sql
SELECT run, ordinal, distance, hau
FROM (SELECT run, ordinal, unnest(pushes) AS push
      FROM squish_cancels
      WHERE fSpd BETWEEN 2 AND 4)
JOIN bully_pushes USING (push)
WHERE distance >= 100 AND hau BETWEEN 3090 AND 3110;
```

Two macros give a push's distance and angle from its number, the values of its row in the
table, with no join: `push_distance(push)` and `push_angle(push)` (2026-12-09). `sc_db.py
sql` makes them with the views and prints them. With them a filter keeps a squish cancel
by its pushes without unnesting its list. This query finds, each once, the squish cancels
whose squish a push of 100 units or more cancels at an angle from -16500 to -16000:

```sql
SELECT *
FROM squish_cancels
WHERE fSpd BETWEEN 2 AND 4
  AND len(list_filter(pushes, lambda push:
              push_distance(push) >= 100
              AND push_angle(push) BETWEEN -16500 AND -16000)) > 0;
```

That is how the database viewer filters on the pushes. Write a filter on the pushes in one
of these two forms: the squish cancels filtered first and their lists unnested after, as
in the query before, or `list_filter` over the list. DuckDB runs an `EXISTS` over
`unnest(squish_cancels.pushes)`, or a `CROSS JOIN unnest` with the filter after it, as a
join on the lists themselves, and its time grows faster than the rows. On 22 million
squish cancels such queries took 29 to 41 s, where the two forms took about a second
(docs/viewers.md, "What it costs").

What the list does not hold is where exactly the bully stands for a push, and Mario's
state after it. For the first push that cancels the squish the row has both (the `probe`
columns). For any other, `sc_db.py m64 <run> <ordinal> --push <push>` replays the row,
plays the probe's push on that row, and prints the bully's place and Mario after it.

The pushes are worked out when a run's solutions are exported, from every placement the
squish's geometry admits (`CatchPlacements`; "The bully pushes are stored" has how). A run
published before that exists has an empty `pushes`, and its run says so (`pushesStored`).

### The input tree's table

As proposed and agreed (the maintainer, 2026-12-03). The idea, the row's two columns
(`inputsParent`, `inputsTail`) and the numbers measured on one run come first in this
design. This is the table under `inputs/`, one row for each node of a run's tree, sorted
by run and then node:

| column | type | what it is |
|---|---|---|
| `run` | as in the runs table | whose tree |
| `node` | uint32 | the node's number in its run's tree, from 1. Node 0 is the root: the run's start frame, with no frames of its own |
| `parent` | uint32 | the parent node's number, 0 for the root |
| `start` | uint16 | how many frames after the run's start frame this node's frames begin |
| `frames` | blob | the frames the node adds to its parent, 4 bytes each, as in an .m64 file |

A row's inputs are put back together by walking from its `inputsParent` up to the root,
14 nodes on average and 24 at most on the run measured. The nodes' frames go in order of
`start`, then the row's tail. The whole must end on the frame before the squish: the
run's start frame plus the number of frames is `squishFrame`. Anything else is an error.

- `start` costs one number a node: 11,849 nodes for 68,264 rows on the run measured. It
  gives the rebuild its check. It also lets plain SQL say where a squish cancel parts from
  its nearest relative in its run, without walking the tree: where its parent node ends.
- A node's number means nothing outside its run. A run's tree is written once, when the
  run is published, and nothing renumbers it later.
- Sorted by run, one run's tree is a few row groups: 104 kB on the run measured.
- A row whose inputs are the beginning of another row's has an empty tail. Rows with the
  same inputs have the same parent and the same tail.
- A run whose rows share no frames, such as a run of one squish cancel, has no node at
  all, and no row in the table under `inputs/`. Each of its rows has the root as its
  parent, and its tail holds all its inputs.

### A run

One row for each published run:

| columns | what they are |
|---|---|
| `run` | the run's id: its start time and 8 digits of its manifest's hash, so ids sort by time |
| `commit`, `branch`, `exeSha256`, `compiler`, `platform` | the official build that ran |
| `game`, `dllSha256`, `movie`, `movieSha256` | the game and the source movie |
| `stage`, `stageType`, `startFrame`, `seed`, `threads`, `deterministic`, `shots`, `maxSolutions` | the search |
| `inputsStored`, `pushesStored` | whether the rows' inputs are in the store; whether their pushes were worked out |
| `pyramid`, `corner`, `edge`, `targetNx`, `targetNz` | the setup |
| `configSha256` | the whole config, kept once under `configs/` |
| `config` | the run's settings, so that a filter can name them: the config as JSON, without its comments and without its keys that start with `_`, which `bitfs-turn` ignores too (README.md, "Configuration"). The file under `configs/` keeps all of it, and a rerun runs from that file. DuckDB reads the column as JSON ("Filtering"). A run published before the column has it once a `merge` has rewritten the run's row, from its file under `configs/` |
| `inputSha256`, `inputRun`, `handOvers` | the hand-overs it started from, kept under `handovers/`, and the run that made them when that was published |
| `solutions`, `replayedOnGame`, `checkedOnGame`, `seconds`, `frameAdvances` | what it found, whether it was checked on the game, and what it cost |
| `sweep`, `sweepRun` | the sweep it belongs to, by the sweep's name and start time, and its name in that sweep: its number, its tilt and, in a sweep over the axis difference too, its difference (`03-t0.6432`, `03-t0.6432-d0.39`). A run of a sweep made before 2026-12-15 also has the floor of its window, after the number (`03-w0.63-t0.6432-d0.39`). Both come from the run manifest, which a run of a sweep fills (README.md, "Sweeps"); empty for any other run, and absent from the files published before 2026-12-08, where the views give NULL |
| `minCrossingAxisDiff` | the least axis difference at a crossing in the oscillation stage that made the hand-overs: the config's `minCrossingAxisDiff` of the ending's input stage, 0 for none. The hand-overs have the first difference a crossing can have at or above it, or a higher one (AGENTS.md, the glossary). From the run manifest; empty for a run whose manifest does not have it, made by a `bitfs-turn` from before the column, the first official sweep's among them |
| `mode` | pipeline or targeted; empty until the targeted mode exists |
| `publishedBy`, `publishedAt`, `retracted` | who published it and when; whether it was withdrawn |

A run found to be wrong is withdrawn by marking it. The reader's view leaves its rows out
at once, and the next merge drops them. A fault in one commit can be withdrawn by commit.
The mark is in the manifest, since the files never change: `sc_db.py retract <run>...
[--commit <sha>] [--reason <text>]` adds the runs to its list of retracted runs. The views
leave out their squish cancels and input trees, and the `runs` view says `retracted` for
them. The next merge drops those rows from the files and writes `retracted` into the
run's own row, which stays.

`solutions` is the run's own count of squish cancels. The store can hold fewer of its
rows, since `publish` leaves out duplicates ("Duplicates").

### Publishing

1. `bitfs-turn` runs as it does today and writes `solutions/<stage>.json`. New: beside it
   a run manifest, `solutions/<stage>.run.json`, with everything the run's row needs.
2. `sc_db.py publish <output directory> [--inputs stored|none]` checks, and refuses on
   any failure:
   - the binary's hash is the official build's for its commit;
   - the game DLL's hash is bitfs-sbb's unlocked build's, which `scripts/unlock_libsm64.py`
     pins, or wafel v0.8.1's ("Which game builds a run may be made on");
   - the movie is the file committed under that path at that commit;
   - the run has a way back to its movies: it is deterministic, or its inputs are being
     stored;
   - at least one of its squish cancels is not a duplicate ("Duplicates").

   A run whose squish cancels were not played on the game is published too: a stage on
   the corner with its replay check turned off (`"replayOnGame": false`). The maintainer
   made the check optional for the time it takes (2026-12-04): 668.4 s of an ending
   that kept 100,000 squish cancels, where its search took 352 s. The rows say
   whether their squish cancels were played on the game (`checkedOnGame`), and in a
   clone a row's movie is checked on the game when it is made ("Getting a row's movie").
3. It leaves out the run's duplicates ("Duplicates"). With stored inputs it builds the
   input tree from the rows it keeps, rebuilds every row's inputs from it and compares
   them. It sorts the rows and writes the Parquet files: one for each answer on the
   track platform that the run's squish cancels have, in that answer's folder ("The
   store").
4. It shows what it is about to upload: the rows, the bytes, this run's input bytes a
   row, and the store's size and price a month after. It asks, unless told not to, and
   always when the price after is over the maintainer's figure ("No cap on the bill").
   Then it uploads the files, each where there is none of its name, and adds them to the
   manifest, which it writes only if nobody changed it since it read it ("The store").
   Among them are the run's config, its hand-overs and its source movie, each named by its
   SHA-256, uploaded only when the store has no file of that name. The movie is the file
   committed under its path at the run's commit.
5. It removes the run's solutions file, which the store now has all of, unless the inputs
   were not stored ("No second copy of a published run").

Inputs are stored unless the publisher says `--inputs none`, which is allowed for a
deterministic run only.

The pipeline publishes an ending stage's run itself, as soon as the stage ends, when it
is the official build and its config names `scripts/sc_db.py` as `publish` (the
maintainer, 2026-12-05; the committed config does). It runs steps 2 to 4 as `sc_db.py
publish <run manifest> --yes`, with nothing sent to its input, so it never waits for an
answer: an upload that takes the price over the maintainer's figure is not added.
`publish` exits 0 only when the run is in the store. When it does not, the run prints
the command that publishes the run by hand, and goes on.

The tool is a Python script with its own environment, like the viewer's. The pipeline
gets no Parquet or network code: to publish, it starts the script, as it starts the
viewer.

### Duplicates

The store keeps one copy of each squish cancel (the maintainer, 2026-12-05). Two squish
cancels of one setup are duplicates when their state is the same: the ten values that
`--export-row` checks against the game, which are the squish frame, Mario's x, y and z,
his forward and vertical speed, his facing, and the pyramid's normal's x, y and z
(`EXPORT_STATE` in `sc_db.py`). They are compared as numbers, so 0 and -0 count as the
same. Everything else may differ: the inputs, how Mario left the platform, the run and its
seed. The row's other state columns follow from those ten. The one exception is the track
platform: two copies that both say whether Mario touched it, and say it differently, are
not duplicates (the maintainer, 2026-12-12; below).

Which copy the store keeps:

- Of a run's own copies, the first in its solutions file. A later copy is kept in its
  place only if it has a value in every column where the first has one, and in at least
  one more.
- Against the store, the row already there. The run's copy replaces that row only if it
  has a value in every column where the row has one, and in at least one where the row
  has none. That happens when a column was added after the row was published, or when the
  run worked out its pushes or stored its inputs and the row's run did not. The views
  leave a replaced row out at once. The manifest lists it under `replacedRows`, with the
  run whose copy replaced it, and the next merge deletes it.
- The rows of retracted runs do not count, nor rows replaced before.

What `publish` does about them:

- Before it asks whether to go ahead, it says how many of the run's squish cancels are
  duplicates and which runs hold their copies, and how many rows of the store their copies
  replace.
- The rows it adds keep their numbers from the solutions file, with gaps where copies were
  left out. A rerun makes a row's movie by that number, so the number cannot change. `m64` of a number
  that was left out or replaced says so.
- A run whose squish cancels are all duplicates is refused, since there is nothing to add.
- If another publish adds a run to the same setup while this one runs, this one is refused
  and has to be run again, since it was not checked against that run's rows. Otherwise
  two runs could each keep a squish cancel the other has. `publish` does not check again
  and retry by itself (the maintainer, 2026-12-05).

A retract takes a run's squish cancels with it, also those that another run found too,
since that run's copy is not in the store (the maintainer, 2026-12-05). `merge` drops
replaced rows from the files. It also drops repeats published before `publish` looked for
them, among the files it merges together, and keeps the earliest run's row. A file that
`merge` leaves as it is keeps any repeats in it. Only files published before the check can
hold repeats. The store on R2 has no such file: its first two runs' files were the only
ones, and they went when the store was emptied on 2026-12-08 ("Built", "The store
emptied").

What the check costs. It reads the ten columns for every row of the setup, about 10 bytes a
row in the store's files, and the other columns only for the states the run shares with
the store. On the store on R2 with its two runs (168,226 rows), a run of 6,602 new squish
cancels was checked in 1.3 to 1.5 s. Opening the store took about 1 s of that, which every
command pays. A run of 81,907 squish cancels that were all in the store took 2.7 to 3.1 s,
since every row's other columns were read too. At the planning size, 625 million rows for
a setup, the ten columns are about 6 GB. That is about 3 minutes from R2 at the 37 MB/s
of "The test's first evening", and seconds from a mirror on an SSD.

Measured on 2026-12-05, before the check was built. The store on R2 had 5 states twice in
168,226 rows, each pair inside one run. In four of the pairs the only difference was
whether C-up was held on the departure frame, which turns the camera and not Mario. Four
runs in the normal mode from the same hand-overs had 10,083 squish cancels and shared 3
states. One deterministic run made on both game builds gave the same 46 states twice. So
duplicates come mostly from a deterministic run published twice.

The first two runs on R2 were published before the column `checkedOnGame` existed. A
copy of one of their squish cancels published after that, with its inputs, had a value in
that column where their row had none, so it replaced their row. Those two runs are no
longer in the store ("Built", "The store emptied").

The two columns about the track platform (2026-12-06) work the same way. A copy made by
a stage on a corner with the platform has a value in both, where every row published
before has none. It replaces such a row when it also has a value in every other column
the row has. Checked on 2026-12-06 in a store in a scratch folder, with two runs of the
determinism check's config: the first on a corner without the platform, the second with
it. The first run's 61 rows had both columns empty, and the second run's 61 copies
replaced all of them.

The ten values of the state do not include the two new ones. Until 2026-12-12 the store
kept one copy of a state, with that copy's own inputs, contact and index, and left out a
second copy that reached the same state another way, also when only one of the two had
touched the platform on its way. Since that day the contact counts (the maintainer). Two
copies that both say whether Mario touched the platform, and say it differently, reached
the state by different ways, and the store keeps both, each in the folder of its answer
("The store"). A copy that says nothing of the platform is still a duplicate of one that
does. Of a run's own copies of a state, the first of each answer is kept, as above, and a
copy with no answer is left out when the run has a copy with one. Against the store, a
copy with no answer is left out where a row has an answer, since it has no value where
the row has one. A copy with an answer replaces a row without one, by the rule above,
when it has a value in every other column the row has. So a run can replace a row of
another folder of its setup. The index still does not count: two copies that differ only
in it, as when one of them paused and the other did not, are duplicates. No pair that
differs in either had been seen by then (ROADMAP 4.28), and on 2026-12-12 every one of
the 2.16 million squish cancels on R2 said Mario did not touch the platform.

### Getting a row's movie

`sc_db.py m64 <run> <ordinal> -o out.m64` takes the quick way when the run has it.

**From stored inputs**, in seconds:

1. It fetches the row and its run's input tree, and joins the row's inputs.
2. It writes them as a solutions file of one solution, the format the stages already
   read, with the row's state as its metrics.
3. It runs `bitfs-turn --export-row <file> --movie <the run's movie> --out out.m64`,
   once it has checked that the movie under the run's path in the reader's repository is
   the run's (`movieSha256`). New, and small: the pipeline plays the source movie to the
   start frame, applies the inputs, compares Mario and the normal at the end with the
   row's, bit for bit, and writes the movie. A difference is an error that names what
   differs. What it compares is the frame (`squishFrame`), Mario's position, speeds and
   facing, and the normal of the setup's pyramid. The movie goes on for five seconds past
   the row's inputs, 150 frames with no input, played on the game after the comparison
   (`ExportRow::PaddingFrames`). Without them an emulator that closes when a movie ends
   closes on the frame before the squish (the maintainer, 2026-12-12).

**By a rerun**, for a deterministic run without stored inputs:

1. It fetches the run's row, its config and its hand-overs, and the official build of the
   run's commit from its release, whose hash it checks.
2. It runs that build: `bitfs-turn --config <the run's> --stage <stage>
   --export-solution <ordinal> --out out.m64`. New, and small: the stage runs as it did,
   and the solution asked for is played on the game, checked as a row is, and written as
   a movie.
3. It compares that solution's state with the row's, bit for bit. A difference means the
   rerun did not repeat the run, and is an error.
4. It keeps the rerun's solutions file in its own folder, so the next movie of the same
   run takes seconds.

A rerun's movies are made by the run's own build. A build made before the five seconds of
no input were added (2026-12-12) writes them without those frames.

In a clone, either way the movie is made by the framework, not by joining bytes in
Python, and every fetch checks the row against the game. The released viewer has neither
`bitfs-turn` nor the game (the maintainer, 2026-12-12). It writes a row's movie itself, as
`ExportRow` writes it: the run's source movie up to its start frame, then the row's
inputs, then five seconds of no input. It does this for every row, a row whose squish
cancel was never played on the game (`checkedOnGame` false) among them, and the game
checks none of these movies. A row of a run that stored no inputs gets no movie there:
it needs a rerun, so a clone. The released viewer plays no push. A test in CI, on the
game, makes movies both ways and requires them to be the same, byte for byte. The
released viewer reads the source movie from the store it reads, or from the mirror, and
checks it by the run's `movieSha256` (`m64_without_game` in `sc_db.py`; README.md, "The
database viewer as a download").

### Filtering

A reader needs DuckDB 2.0 and a key. `sc_db.py sql` prints the statements that open the
store, and then it is SQL. They are an `r2` secret for the key, the certificate setting
on Windows, a view over each table, and four settings that tell DuckDB the files never
change: `enable_http_metadata_cache`, `parquet_metadata_cache` and
`httpfs_connection_caching` on, and `validate_external_file_cache` set to
`NO_VALIDATION`. With them a second query in a session fetches nothing it already has,
and asks no file whether it changed ("What reads the store, and what keeps its list of
files"). One more setting, `async_threads = 8`, keeps DuckDB from sending so many
requests at once that some wait minutes or time out, as several heavy queries at once
did in the week's test ("Before the first real upload"). A query:

```sql
SELECT run, ordinal, marioX, marioY, marioZ, fSpd, faceYaw, approachName
FROM squish_cancels
WHERE pyramid = 84 AND corner = 3 AND edge = 'x'
  AND probeNormX BETWEEN -0.2625 AND -0.2525
  AND probeNormZ BETWEEN -0.2255 AND -0.2155
  AND edgeAlong BETWEEN -320 AND -310
  AND fSpd BETWEEN 2 AND 4
  AND framesToSpare >= 1;
```

A filter on a run's settings reads `config` in `runs` ("A run"), with DuckDB's JSON
functions. `->>` gives a setting as text, so a number is cast before it is compared. A
setting at the top level of the config is named by its path:
`(config->>'$.targetNz')::DOUBLE`. A stage's setting needs the stage first, found by its
name, since `stages` is a list. This query counts the squish cancels of each run whose
`dr-final` had its window floor (`startXzSum`) at 0.62 or more:

```sql
SELECT r.sweepRun, (s->>'$.args.normalSpecs.startXzSum')::DOUBLE AS startXzSum, count(*) AS squishCancels
FROM runs r, unnest(CAST(r.config->'$.stages' AS JSON[])) AS listed(s)
JOIN squish_cancels c ON c.run = r.run
WHERE s->>'$.name' = 'dr-final'
  AND (s->>'$.args.normalSpecs.startXzSum')::DOUBLE >= 0.62
GROUP BY ALL ORDER BY 1;
```

A run's config is about 4,000 characters. To look at the table itself, leave it out:
`SELECT * EXCLUDE (config) FROM runs`.

The database viewer's panel writes such a filter itself, in its Run config group, for each
setting that differs between the runs: a min and a max for a setting of numbers, a box for
text in the stages' titles and the sweep's run names, and a checkbox for each value of any
other (docs/viewers.md, "The filter panel and the query it writes"). It finds a stage in
`stages` by its name with `list_filter`, so that its condition is one expression on a
run's config:
`(list_filter(CAST(config->'$.stages' AS JSON[]), lambda s: s->>'$.name' = 'dr-final')[1]->>'$.args.normalSpecs.startXzSum')::DOUBLE`.
Its query joins each squish cancel to its run's config, `JOIN (SELECT run, config FROM
runs) USING (run)`, and has those conditions in its `WHERE`. It also selects each filtered
setting as a column, named as the panel names it. A mirror can be made by such
a filter too ("Mirrors"): New mirror… writes it as a condition, `run IN (SELECT run FROM
runs WHERE ...)`.

No kind of filter is assumed. The tables are `squish_cancels`, `bully_pushes`, `runs` and
`inputs`, and a filter may be anything DuckDB's SQL can say over them: an expression (a
distance from a point, the angle between two facings), a join (squish cancels with their
pushes, or with their runs' seeds and configs), a grouping, a filter on the result of
another. The files are plain Parquet, so any other tool that reads Parquet can be used
in DuckDB's place. Two sets of macros come with the views: a push's distance and angle from
its number ("The table of pushes, and a squish cancel's pushes"), and the pyramid on a frame
near the squish ("The pyramid on a frame").

What a filter costs follows from one rule: it reads the columns it names, for every row
it cannot skip. Two things let it skip.

- The folders. A filter that names the setup reads that setup's folders only, one setup of
  16, and one that also names the answer on the track platform (`trackPlatformContact =
  true`, `= false` or `IS NULL`) reads one folder of its three. Several combinations
  joined by `OR` read their folders only. DuckDB still reads the footers of the other
  files the view names, a few kilobytes each, but none of their rows.
- The rows' order. Merged files are sorted in the balanced order of "Filtering 102
  million rows". A filter with a range on the normal, the place along the edge, the speed
  or the facing skips most row groups: 10 to 180 MB to fetch in that test, where a scan
  fetches 350 to 780. The five columns are a guess at what is filtered most. The order is
  not part of the schema: it is how `merge` sorts, so it can change by merging again, and
  nothing a reader wrote breaks.
Where neither helps, the filter is a scan. A scan over the network fetches
the whole of the columns it names: 129 MB for an expression on three columns of 20
million squish cancels, and in proportion as the store grows. So the answer that holds
for every filter is a mirror ("Mirrors"): a folder on a local disk with the squish cancels
of a filter, made and brought up to date by `sc_db.py mirror` or the database viewer.
Making it reads what its filter needs of the store once, and a sync reads only the runs
published since. A mirror is read with `--store <folder>`, like any store in a folder (the
maintainer, 2026-12-04; there is no `--mirror`). On a mirror nothing is fetched and a scan
runs at the machine's speed.

What a scan costs on a mirror is measured above: 1 to 6 billionths of a second a row,
and 12 to 21 for a question on the pushes' distance or angle. At the planning size one
setup is about 625 million squish cancels. At those rates a scan of a few of its columns
takes half a second to 4 seconds, and one that opens the list of pushes 7 to 13 seconds.
All 16 setups take 16 times that. These are multiplications, not measurements, and they
hold only while the disk delivers the columns as fast as they are read. A mirror of one
setup would be about 41 GB. Measured on 2026-12-05 on the week's test files (68 million
rows in four files of 1 GB), each query cold, with Windows' file cache emptied before
it: from an NVMe SSD, a count, a binned plot, the panel's ranges, a plot of every row
and a narrow filter's whole rows took 0.07 to 0.44 s, 1.3 to 2 times their time from
memory, so the processor set the pace. From a 7,200 rpm hard disk they took 22 to 35
times as long: the plot of every row 9.5 s with 4 threads and 16.4 s with 32, against
0.43 s. A query reads a few columns, in pieces of 250 to 375 KB spread through each
file, and the disk moves its head to each, so it delivered 38 to 65 MB/s, about a home
connection's speed; read from end to end, a file came at 152 MB/s. A mirror therefore
belongs on an SSD. Those queries read 73 to 889 MB, which the SSD delivered at 0.9 to 2
GB/s, so an SSD on a 20 Gbps USB port should keep up, and one on a 10 Gbps port take up
to twice as long for the largest of them.

What is not designed: a machine in the cloud that runs filters for readers who cannot
hold a mirror. It would be a rented server with the store's files on its own disk, at a
fixed price a month. The files would not change for it. It is worth looking at once the
store is larger than the readers' disks, and not before. For a store of terabytes too,
the maintainer's answer is a mirror on an SSD for a reader who wants the speed, and R2
for one without (2026-12-05).

### The pyramid on a frame

The maintainer's request (2026-12-13): filters on the pyramid as it is on a frame near the
squish, the frame chosen by the reader, on its normal and on the height of its top at a
point. They are worked out from a row's columns. With them come DuckDB functions for the
calculations, so that other software can filter the same way. Two of the maintainer's
rules bind them: the results are the game's to the bit, and they need nothing installed
that `sc_db.py` does not need already. They were asked for to see where the top is when
the bully moves after its push, on the squish's own frame, and so to find the squish
cancels whose bully can step up onto it. Later that day the maintainer asked for two more
filters at the point, on the pyramid's ceiling there: its height, and the y of its normal.
Then the maintainer asked for three changes: a frame named by its offset from the row's
`squishFrame`, with the values at the frame's start; the macros named after the database
viewer's columns; and the viewer's result to have the six values as columns whenever its
point is given.

The maintainer's decisions, the same day:

- Mario does not count. The functions assume he is off the pyramid on every frame, so each
  part of the normal steps 0.01 toward flat, (0, 1, 0), on every frame.
- A frame is named by its offset from the row's `squishFrame`, and its values are the ones
  at its start (the maintainer, later that day). So offset 0 has the values the row holds:
  its normal is `pyraNormX`, `pyraNormY` and `pyraNormZ`. In every frame the game moves
  the pyramid first, before Mario and the bully, so the collision data a frame uses is
  there at the start of the next frame. Offset 1 therefore has the pyramid the squish
  cancel uses, and its normal is the row's `probeNormX` and `probeNormZ`, to the bit.
  Until then a frame was counted with that pyramid at 0, which was the agent's choice.
- The earliest offset is the row's departure, `departureFrame - squishFrame`: the first
  frame at which the pyramid was not Mario's platform. Before it the pyramid tilted toward
  Mario, so a row has no normal there (NULL), and passes no filter on one. In the test
  store's rows it is -7 to -5.
- Later frames follow the same rule: the normal steps toward flat until it is flat, and
  stays so. A squish cancel succeeds only if Mario slides off the platform during the
  bully's push on the squish's frame (the maintainer, the same day), so the push itself
  leaves him off the pyramid.
- The functions are DuckDB macros, made with the views as the push macros are (`push_macros`).
  The database viewer, its release and `sc_db.py sql` have them, and `sc_db.py sql` with no
  query prints them, for any other DuckDB. They are named after the viewer's columns (the
  maintainer, later that day): the floor's two were `pyramid_top_height` and
  `pyramid_top_triangles` until then.

The point is in the level's units, as `marioX` and `marioZ` are. The height is the one the
game's floor search (`find_floor`) finds on the top at that point. A point the top is not
over has no height (NULL). Two of the floor search's tests are left out: it looks for a
floor only up to 78 units above the height it searches from, and it takes the lava, the
level's own floor, where that is higher than the top.

The ceiling at a point is the pyramid's side over the point, the one the game's ceiling
search (`find_ceil`) takes there: its height at the point, and the y of its normal. The four
sides face down, so the game counts each as a ceiling while its normal's y is under -0.01.
A point the top is not over has no side over it either (NULL). Two of the ceiling search's
tests are left out, as the floor search's are: it takes a ceiling only where it is no more
than 78 units below the height it searches from, and it can take another ceiling over the
point instead, the level's own or another object's.

The macros (`pyramid_macros` in `sc_db.py`):

| macro | what it gives |
|---|---|
| `pyramid_step(v, goal)` | one frame of one part of the normal: the game's `approach_by_increment(goal, v, 0.01f)` |
| `pyramid_step_back(w, goal)` | the frame before: the one value that steps to `w`; NULL where no value does, or more than one, as at the goal itself |
| `pyramid_steps(v, goal, frames)` | that many frames on, or back for a negative number |
| `pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, frameOffset)` | the normal at the start of the frame `frameOffset` frames after `squishFrame`, a `STRUCT(x, y, z)` of `FLOAT`s; NULL before the departure |
| `pyramid_flat_frame_offset(pyraNormX, pyraNormY, pyraNormZ)` | the offset of the first frame that starts with the normal flat |
| `pyramid_floor_height(pyramid, normal, x, z)` | the height of the top at the point; NULL where the top is not over it |
| `pyramid_ceil_height(pyramid, normal, x, z)` | the height of the side over the point, the one the ceiling search takes; NULL where no side is over it |
| `pyramid_ceil_normal_y(pyramid, normal, x, z)` | the y of that side's normal; NULL where `pyramid_ceil_height` is |
| `pyramid_floor_triangles(pyramid, normal)` | the top's two triangles as the game stores them: the corners, the normal and the `originOffset` |
| `pyramid_ceil_triangles(pyramid, normal)` | the four sides as the game stores them, each with its `index` in the order the game loads them, in the order the ceiling search tests them |

`pyramid` is the pyramid's slot, 84 or 83, the column of that name. The normal is any
struct with `x`, `y` and `z`, such as `pyramid_normal`'s, and the point any two numbers.
This query takes the height of the top where the probe put the bully for the first push
that cancels the squish, on the pyramid the squish cancel uses:

```sql
SELECT run, ordinal,
       pyramid_floor_height(pyramid, pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, 1),
                            marioX + probeDx, marioZ + probeDz) AS floorAtBully
FROM squish_cancels
WHERE corner = 3 AND edge = 'x'
LIMIT 10;
```

How they stay the game's: every value goes through 32-bit floats and integers, one
operation at a time, in the game's order. That is the matrix the game makes from the
normal (`mtxf_align_terrain_normal`), the top's corners through it, cut to whole units
(`transform_object_vertices`), the triangles' normals and offsets (`read_surface_data`,
which takes one reciprocal in 64 bits), and the floor search's whole-number tests on the
point, which it cuts to whole units too (`find_floor`). DuckDB keeps `FLOAT` arithmetic in
`FLOAT`. Its square root gives a 64-bit result, and that rounded to 32 bits is the 32-bit
square root exactly. A cut to 16 bits is the game's: to a 32-bit integer first, then its
low 16 bits. The top's corners are in the order of the game's collision data, A, D, B and
C, and its two triangles in the order the game loads them and so searches them, ADB then
ABC. That order matters only for a point on the line from A to B, which both triangles
contain. The four sides are made the same way, from the top's corners and the tip, O. The
game loads them BDO, OCB, AOD and OAC, and its ceiling search tests them from the lowest
first corner up, those with the same first corner in the order loaded, so which side it
tests first depends on the tilt. A point is over a floor when each of three tests on it is
0 or more, and under a ceiling when each is 0 or less. The order of the sides matters only
on a line from the tip to a corner of the top, which two sides share.

`scripts/sc_db_pyramid_test.py` checks them against the game. `dllcheck --pyramid` prints,
frame by frame, Mario with his floor and his ceiling, and each pyramid's normal, its top's
triangles and its sides as the game holds them, with the order the game tests them in (the
`PyramidTrace` script). The test compares every frame's top with `pyramid_floor_triangles`,
and its sides, in that order, with `pyramid_ceil_triangles`. On every frame on which
Mario's floor is a pyramid's top, it compares his floor's height with `pyramid_floor_height`
at his place. On every frame on which his ceiling is a pyramid's side, it compares his
ceiling's height with `pyramid_ceil_height`, and the side's normal's y with
`pyramid_ceil_normal_y`, at his place as the frame starts. The game looks for his ceiling
once a frame, before his action moves him, and keeps it for the rest of the frame: a
squished Mario under a steep side moves 10 units a frame away from it, and the ceiling he
then holds is the one over where he started. A frame that starts with him on a platform
is left out, since the platform moves him before the game looks. On 2026-12-13 none was
left out. And for each of the test store's 199 squish
cancels, it plays the row's movie and compares the game's normal with `pyramid_normal` from
the departure on: the normal at the start of frame f with the offset `f - squishFrame`, as
`dllcheck --pyramid` prints a frame's values at its start. A frame is compared only where
the pyramid was not Mario's platform on any
frame between it and the squish. Where it was, the game's pyramid tilted toward him, and by
the first decision the macros' never does. On 2026-12-13 every value was the game's: 13,068
pyramids, their tops and their sides, on the last 600 frames of three movies and around the
squish cancels; Mario's floor height on 8,567 frames, and his ceiling on 3,661; and the
normal on 1,358 frames from the departures to the rows' `squishFrame`, and on 4,977 after
it. It left out 9 frames up to `squishFrame`: three squish cancels have two hovers each in
their fall, and in each the frames from the departure to the last hover were left out. It
left out 3,182 frames after `squishFrame`. The movies have no bully, so
nothing pushes Mario in them and the squish is not cancelled. After the squish their Mario
is often back on the pyramid. In a squish cancel, the bully's push slides him off the
platform. CI runs the test on Windows when it has the game.

What they cost: DuckDB has no way to name a value inside an expression, so the macros
name one with a list of one element and a lambda. Each such level doubles the time DuckDB
takes to plan a query, and `pyramid_floor_height` has six. Its first form had over twenty,
and a query of ten rows took 47 s, all of it planning; one takes 0.1 s to plan now. On
2.16 million rows in memory, on 32 threads, a filter on the height took 0.54 s at frame
offset 1 and 1.2 s at frame offset -5, since a step back costs more than a step on. The
ceiling's two macros have the same six levels and more in each, four sides where the top
has two: each takes 0.16 s to plan. At frame offset -2, on the same rows, a filter on the
top's height took 0.89 s, on
the ceiling's height 1.33 s and on its normal's y 1.35 s. DuckDB works out a filter only on
the rows the filters before it in the query passed, so three of them together took 3.4 s
where the first two passed every row and 1.8 s where the first passed none. The database
viewer's counts work the macros out once for each set of a pyramid, a normal and a
departure, not for each row (docs/viewers.md, "What it costs"). Its result has the six
values as columns when its point is given, and DuckDB then plans the six macros each time
a Run sends the query: about a second more for a Run.

### The database viewer

The maintainer's decisions (2026-12-03): an app of its own, sharing code with the viewer
where that makes sense, and a plot of positions with arrows, as the viewer draws, with no
colours for now. And on 2026-12-04: the plot draws 200,000 arrows at the most, the
viewer's cap, one for each row of the result. A result with more rows is binned by the
query itself: the app writes the `GROUP BY` into the query box, where the reader can read
and change the bin sizes, and the table lists the bins with their counts. Zooming only
magnifies. Later that day: the base query's size, the binned result's size and the bin
size are shown explicitly; the plot is square to its units by default, with a box to
stretch it; and a resize redraws the plot once, when it has ended. docs/viewers.md is the
spec of this app and of the viewer, and of the code they share.

- It is `analysis/db_viewer.py`, started by a reader with a double click on its launcher,
  with no argument (the maintainer, 2026-12-05). The store is chosen in the app's first
  window, which starts with the one chosen last and waits for the reader, and `--store`
  opens another at once, for one start. It opens the store as `sc_db.py sql` does, on R2
  or on a mirror, and runs in `sc_db.py`'s environment. It makes that environment on its
  first start, as the viewer makes its own, from a Python of 3.11 or later, which DuckDB
  2.0 needs. For a store on R2 the first window also saves the key for the store's
  bucket in the key file, with Key…, once R2 has taken it (the maintainer, 2026-12-12;
  "Where the key is kept").
- Each Run reads the store's manifest first, and when the store has changed since the
  views were made, it makes them again before the query (the maintainer, 2026-12-09: a
  query on R2 reads the store as it is). Until that day the views were made when the store
  was opened, and a store open in the app showed what it had then.
- The mirror operations (the maintainer, 2026-12-09; "Mirrors"). The store line names the
  store, and for a mirror the store it copies, its filter and its last sync. New mirror…
  makes a mirror of the store open, or for a mirror of the store it copies, by the panel's
  filter, which the reader can edit, in a folder under `analysis/mirrors/` or any new or
  empty one. The filter may name the runs' settings (since 2026-12-12). Sync brings the
  open mirror up to date by its own filter. The store window
  lists the machine's mirrors, says what the folder in its box holds, and deletes a
  mirror, never the one open. Making and syncing run `sc_db.py mirror` in a process of its
  own, whose output the app shows as it comes and which Stop ends. Queries go on while a
  mirror is made; they wait for a Sync of the mirror they read, since a sync may remove
  files of the runs table that the views name.
- It shares the viewer's filter panel and its arrows. They move into a module the two
  import, and the viewer works as it did. Reading a CSV, and the port through which the
  search hands a run to the viewer, stay in the viewer.
- The window has the partition section over the filter panel on the left, the plot, a
  box with the query under the plot, and a table of the result's rows.
- The partition section (the maintainer, 2026-12-12) has the four things the squish
  cancels divide by first, the levels of the store's folders: the pyramid (since
  2026-12-14), the corner, the axis the squish edge runs along, and whether Mario touched
  the track platform ("A folder for each answer on the track platform"). It is always
  shown, with a checkbox for each value, the pyramids as X- and X+ and the corners laid
  out as the plot shows the level. A corner box is the corner the squish
  cancels are at (the maintainer, 2026-12-13). The store's corner is the one the
  oscillations ran in, and the section works it out from the box and the axis. Any boxes
  may be checked together. At every start the work in hand is checked: X+, the box X-, Z+,
  along x, and unassisted, where Mario did not touch the platform. That is the pyramid at
  slot 84 and the store's corner 3 along x. Its conditions come first in the panel's query, so DuckDB
  reads only the folders it passes, and the panel's counts, its ranges and New mirror…
  take them (docs/viewers.md, "The partition section").
- The filter panel lists the other columns of `squish_cancels`. A column that `schema.json`
  marks categorical gets checkboxes with counts, any other a least and a greatest value.
  As in the viewer, a column's counts and range are over the rows that pass every filter
  but its own.
- The panel also filters on a push's distance and angle, two columns of the table of
  pushes (the maintainer, 2026-12-08). For them the query joins each squish cancel's
  list of pushes to that table, as "The bully's angle: a table of every distance and
  angle" planned, and keeps a squish cancel when one of its pushes is within both ranges
  (docs/viewers.md, "The filter panel and the query it writes").
- The panel also filters on the pyramid on a frame (the maintainer, 2026-12-13; "The
  pyramid on a frame"): its normal on the frame, and the height of its top at a point.
  The frame and the point are values in boxes of their own, not filters. The frame takes
  only the frames on which some row that the rest of the filter passes has a normal.
- The panel writes the query into the box: a `WHERE` with a condition for each filter.
  The query can be edited, or written from scratch, and Run sends it. While the box holds
  a query the panel did not write, the panel says so, until Apply puts the panel's query
  back. Reset puts the filters and the query back as they are at start (2026-12-14).
- Nothing is queried before Run is pressed, except what the reader asks of the plot: a
  click on an arrow lists its rows, and a switch of the Arrows buttons runs the query of
  the result on the plot again with the new columns (the maintainer, 2026-12-08). Over R2
  a query takes a second or more ("Before the first real upload").
- The plot has Mario's position from the row's `marioX` across and `marioZ` down, -x on
  the left and -z at the top, as the viewer has them (the maintainer, 2026-12-09; until
  then `marioZ` was across and `marioX` up). Each row is an arrow, as the viewer draws a run's states: along a
  direction, from half a speed behind the position to the position, where the tip of its
  head is (until 2026-12-08 an arrow went on one unit past the position and ended in a
  dot). The window's Arrows
  buttons choose the direction and the speed (the maintainer, 2026-12-08): Facing, the
  choice at start, takes his facing and forward speed, `faceYaw` and `fSpd`; Velocity
  takes his velocity over the ground, `xzYaw` and `xzSpeed`, and for a row with no
  velocity the direction from `faceYaw`, so that his head points the way he faces (the
  maintainer, 2026-12-08). Before the buttons, the
  arrows showed the velocity alone from 2026-12-07, and the facing alone until then. Half is
  the share the window starts with, and its Arrow length box changes it (the maintainer,
  2026-12-08; docs/viewers.md, "The arrows"). Every arrow has one colour. A row published
  before the velocity's columns existed has neither, and under Velocity it is not drawn
  (docs/viewers.md, "The plot, the cap and the binning").
- The plot draws 200,000 arrows at the most, the viewer's cap. A result with more rows is
  binned in the query, not in the app. The app writes a query into the box that groups
  the result's rows by `floor(value / size)` along the four columns, as the viewer bins a
  run's states, and runs it. Each row it gives is a bin, with the bin's centre and `n`,
  how many rows are in it, the fullest first. The sizes start from the viewer's smallest,
  0.1 units of place, 16 of facing and 0.1 of speed, and are doubled until there are
  200,000 bins or fewer. They stand on one line of the query, where the reader can change
  them. Sizes that make more than 200,000 bins are doubled too, and the app says so.
- Three lines above the plot say what it shows: the base query's rows (of a binning, the
  rows of the query it bins), the binned result's bins, and the bins' size with where it
  came from: the smallest, as asked, and how many times doubled.
- A zoom or a pan only magnifies or moves the plot: it queries nothing.
- A query written by hand is drawn when its result has those four columns, and gives
  movies when it has `run` and `ordinal`. Otherwise the app says which are missing.
- The table shows the first 1,000 rows of the result: of a binned result, the 1,000
  fullest bins. Clicking an arrow shows its row instead, or its bin's rows.
- Movies: for the rows selected in the table, or for the whole result up to a number the
  reader sets, the app runs `sc_db.py m64` and writes the movies to a folder, each named
  from its row's run and ordinal. For a binned result they are the rows of the query it
  bins. In a clone each movie is played in the game and checked ("Getting a row's
  movie"). So exporting needs the game's DLL and `bitfs-turn` on the reader's machine,
  and the app says so when they are missing. The app's release writes its movies without
  the game (ROADMAP 4.52).

### Growth: how much data, and what it costs

| | squish cancels | their rows with inputs, 40 bytes each | with the pushes too, 52 bytes |
|---|---|---|---|
| one run of the ending | 68,000 | 3 MB | 4 MB |
| one machine for a day, the whole pipeline over and over | 6 to 7 million | 0.3 GB | 0.3 GB |
| one sweep: 16 setups, 30 cells, 5 seeds | 160 million | 6 GB | 8 GB |
| one machine for a year | 2.5 billion | 100 GB | 130 GB |
| the planning size | 10 billion | 400 GB | 520 GB |

A run of the pipeline takes about a quarter of an hour and gives 60,000 to 70,000 squish
cancels on the committed setup. Other hand-overs have given a tenth to a third of that.
`maxSolutions` caps a run at 100,000. The bytes are those of an ending that kept 100,000
squish cancels, published to a folder (2026-12-04): 51.3 bytes a row in its file, and 0.9
for its input tree. A row without stored inputs is 9.5 bytes less. The pushes, the list of
rows in the table of pushes with its summary columns, took 11.9 bytes a row, with 31.4
pushes a squish cancel. The design had planned 20 bytes for them, from made-up pushes,
about 20 a squish cancel. Other hand-overs have given more pushes a squish cancel: 74 and
79 on the two small runs of the determinism check and the tests. There the column takes
more room.

Kept on R2, a machine's year of rows costs $1.80 a month and the planning size $7.65;
the first 10 GB are free.

Nothing in the design has to change between a million rows and 10 billion. What grows is
the number of large files in a folder of the squish cancels: about 33 of 1 GB each for a
setup at the planning size, shared among its folders by the answers on the track platform.

### What changes in the repository

- `tasfw-bruteforcers/bitfs-turnaround/`: the run manifest, `--export-row` and
  `--export-solution`, and the publish after each ending stage that the config's
  `publish` turns on ("Publishing"). A test in `bitfs-turn --test` exports a row both ways and checks
  the replay. Its `CMakeLists.txt` builds the commit and the branch into the binary when
  CI passes them (`TASFW_COMMIT`, `TASFW_BRANCH`), and `determinism-check.json` is the run
  the determinism check makes.
- `cmake/` and `CMakePresets.json`: an option that fixes the instruction set
  (`TASFW_ARCH_FLAGS`), and the official build's preset (`msvc-official`), which sets it
  to `/arch:AVX2`.
- `.github/workflows/official-build.yml`: the job that builds and releases the official
  build, and the determinism check after it. `scripts/determinism_check.py` compares the
  check's runs.
- `scripts/sc_db.py` with its requirements file: `publish`, `m64`, `sql`, `mirror`,
  `merge`, `retract`, and `migrate`, which moves a store or a mirror to the folders of
  2026-12-12 ("The store"). `publish` also removes a published run's solutions file ("No
  second copy of a published run").
- `analysis/db_viewer.py`, the database viewer, and `analysis/viewer_shared.py`, the filter
  panel and the arrows, moved out of `analysis/visualizer.py` for the two to share.
- Nothing under `tasfw-core`, `tasfw-scattershot` or `tasfw-resources`. The search does
  no more work per frame. Once a run it hashes its own file and writes the manifest.
- The pushes (ROADMAP 4.31): after the search and the replay check, the pipeline plays
  every placement for each solution, on the stage's own resources, and the solutions file
  carries the list: for
  each push that cancels the squish, its row in the table of pushes, from its distance's
  step and its angle's HAU. That is the pipeline and the ending's scripts, not the
  framework. The search does not change, and the stage's CSV does not get the pushes.

Two things the pipeline does today are worth changing for published runs, and neither is
needed first. The solutions file is indented JSON, 1.37 GB for the run above; without the
indentation it would be about a quarter of that. Since 2026-12-08 `publish` removes a
published run's file once the store has it, so its size counts only until then ("No
second copy of a published run"). And a published run has no use for the
stage's movie export, which wrote a file for every solution. That export is gone since
2026-12-07 (the maintainer): no stage writes a movie, and a squish cancel's movie is made
from its row ("Getting a row's movie").

### What the design does not do

- It stores squish cancels and their pushes only. The CSV's sampled states are not rows.
  Hand-overs are kept as files, not as a table to filter.
- It does not keep a second copy of a squish cancel, whether two runs found it or one run
  found it twice (the maintainer, 2026-12-05; "Duplicates").
- The viewer does not read it. The database viewer does ("The database viewer").
- It does not run the sweep. The pipeline publishes each ending stage's run itself
  ("Publishing"), so a sweep only runs the pipeline: `bitfs-turn` with the config's
  `sweep` enabled, a process for each run (README.md, "Sweeps"; built 2026-12-08). Each
  run's manifest names the sweep and the run, which the `runs` table keeps. When another
  publish to the same setup ran at the same time and a run's publish was refused, that
  publish is to be run again ("Duplicates"). The sweep does not do that yet: its table
  shows the run as not published, and the run's log has the command (ROADMAP 4.6).

### Build order

The account on R2 and the week's test come first. The account is set up ("Setting up the
store on R2"; the bucket `sm64-bitfs-squish-cancels`, 2026-12-03), and the test needs none
of the steps below.

1. The pipeline: the run manifest and `--export-row`, with the test.
2. `sc_db.py` on a local folder as the store: `publish` without the checksum check,
   `sql`, `m64` from stored inputs. The whole round trip works with no account anywhere.
3. The official build in CI, and the checksum check in `publish`. Then the rerun:
   `--export-solution`, `m64` by a rerun, and one deterministic run made on two machines
   and compared.
4. The cloud store on R2: the readers' keys, the first published runs, `mirror`.
5. `merge`, once there are enough runs for it to matter, and `retract`.
6. The pushes: the export step that works them out (ROADMAP 4.31), then the `pushes`
   column and the table of pushes.
7. The database viewer. It needs only step 2, since it works on a local folder, so it can
   come at any point after that.

The building comes in five pull requests, each of which ends at a check of its own (the
maintainer, 2026-12-03). The whole is too large to review as one, and the first steps
decide what the later ones build on: what the run manifest records, how the input tree is
built, what `--export-row` checks. A mistake found there costs one pull request, not all
of them.

1. **The round trip on a local folder**: steps 1 and 2. It ends with a real run published
   to a folder, filtered with SQL, and a row's movie made, played in the game and checked.
2. **The database viewer**: step 7, on the folder of the first.
3. **The official build and the rerun**: step 3. It ends with one deterministic run made
   on two machines and compared.
4. **The store on R2**: steps 4 and 5. It ends with the first runs published to R2 and
   read through a mirror. Reading them through a reader's key was to end it too; that
   check comes last instead, after the fifth, and until then everything uses the
   publisher's key (the maintainer, 2026-12-04).
5. **The pushes**: step 6. It touches the ending's scripts and the probe that hard rule 1
   allows the export, so it stands alone.

None of them is meant to change `tasfw-core` or `tasfw-scattershot`. If one turns out to
need that, its design goes to the maintainer first (AGENTS.md, hard rule 10).

### Built

**The round trip on a local folder**, the first pull request (2026-12-03):

- Every stage of `bitfs-turn` writes its run manifest beside its solutions,
  `solutions/<stage>.run.json` (README.md, "Running the pipeline"). An ending's solutions
  file names its setup.
- `bitfs-turn --export-row` makes a row's movie and checks it bit for bit. Its test in
  `bitfs-turn --test` takes a squish cancel that the stage's rules find from the southwest
  example's last crossing, writes its movie, and plays the movie alone to its end. Then it
  changes one value at a time and checks that each change is named and no movie is
  written: Mario's x by one float, the frame by one, the normal's y left out, and the
  speed by a millionth of a millionth.
- `scripts/sc_db.py` has `publish`, `sql` and `m64` on a store in a folder (README.md, "The
  solutions database"). On a folder, the statements `sql` prints are the views and
  `parquet_metadata_cache` only. The key, the certificate setting, the network caches and
  `async_threads` come with the store on R2.
- The input tree is built as the design says. Tried on 20,000 sets of made-up rows, with
  rows that are the beginning of others, rows that are the same and empty rows, every row
  came back the same, and every node was needed.

The round trip was run on runs of the ending on the committed config, from the 64
hand-overs of a `dr-final` run. The game was bitfs-sbb's build, its copies in a folder of
their own that the run's config named as its `dllDirectory`.

- A run of the committed 500,000 shots stopped at its cap of 100,000 squish cancels, at
  shot 497,345, after 18 minutes. Every one of them was replayed on the game and matched.
  Computing the SHA-256 of its 2.0 GB solutions file for the manifest took 6.0 s more.
- `publish` read, checked and wrote that run in 21 s: 44.5 bytes a row, 12.6 of them the
  inputs, with a tree of 16,308 nodes in 190 KB. The design's measurement had 45.1 and
  11.2, on a run of 68,264.
- A run of 20,000 shots, 6,602 squish cancels, took 46.1 bytes a row, 15.3 of them the
  inputs. The tree's file costs more a row in a small run, as "One run's squish cancels"
  expected.
- A filter or a join over the 100,000 rows took 0.23 s, of which the query was under
  0.02 s. The rest was the start of Python, DuckDB and the store's views. `m64` made a
  movie in under half a second.
- Ten rows' movies were made on bitfs-sbb's build and on the pinned wafel v0.8.1 build.
  The ten cover all five approaches, with a ceiling stop and without. Each movie matched
  its row bit for bit on both builds, and both builds wrote the same file. Two of them,
  played alone to their end, reached their rows' state again.
- A deterministic run of 3,000 shots was published with `--inputs none`, and `m64` said
  that its rows have no stored inputs. The same option was refused for a run that is not
  deterministic.

**The database viewer**, the second pull request (2026-12-04):

- `analysis/db_viewer.py` is built as "The database viewer" says, on a store in a folder:
  `python analysis/db_viewer.py [--store <folder>] [--exe <bitfs-turn>] [--config <file>]`
  (README.md, "The database viewer"). It takes the store as `sc_db.py` does, from
  `--store` or `SC_DB_STORE`. R2 as the store came with the fourth pull request, and with
  it a mirror opened through `--store` like any folder, in the place of the design's
  `--mirror` (below). It runs in `sc_db.py`'s environment, whose requirements now include
  matplotlib.
- The viewer's filter panel and its arrows are in `analysis/viewer_shared.py`, with the
  filter's text. The move changed nothing in the viewer: its seven test images were the
  same files byte for byte before the move and after (CI's four, the headless follow's,
  and two of a 274,487-row ending CSV, whole and under a filter), and a full read of that
  CSV took as long as before (docs/performance-changelog.md). The equal scale, added
  later, changes the images of a plot without a fixed view: a unit is now as long across
  the plot as up it.
- The panel lists 47 of the 51 columns of `squish_cancels`. It leaves out the list of
  pushes and the inputs' bytes, which neither a range nor a checkbox can filter. It also
  leaves out `approachName` and `leaveActionName`. Their names stand beside the numbers in
  `approach` and `leaveAction` instead: `1 (DIVE_RECOVER)`, and `0x04000440
  (ACT_WALKING)`, Mario's action in hex as the stages' CSVs write it. The setup's columns,
  `pyramid`, `corner` and `edge`, have checkboxes, as the columns `schema.json` marks
  categorical do. A text column, such as `run`, takes text in its boxes.
- A Run of the panel's own query counts the panel's values and ranges after the rows. It
  makes a query for each categorical column, one for the ranges of the columns no filter
  names, and one for each filtered column's range. A single query with a `FILTER` clause
  for each column's range took 1.1 s on 100,000 rows, 25 times as long as the same query
  without the clauses, even with every clause `FILTER (WHERE true)`. Since 2026-12-09 the
  categorical columns counted under the same filter share one query, a count grouped by
  each of them in turn (docs/viewers.md, "The filter panel and the query it writes").
- The binning is in the query, and only when a result has more rows than the plot draws
  (the maintainer, 2026-12-04). A grouping on the screen, by cells that follow the zoom,
  is not what is wanted. Under the cap every row is an arrow: the full run's 100,000
  squish cancels lie over about 30 by 140 units, on one another until the plot is zoomed,
  and a zoom shows them apart.
- A Run over the cap reads the result twice. The first pass counts its rows and estimates
  how many bins 21 doublings of the sizes would make, with DuckDB's
  `approx_count_distinct`. The second fetches every bin of the least doubling whose
  estimate is at most a quarter over the cap. When those bins are still more than 200,000,
  it doubles again and fetches again, so the doubling it ends on is the least that fits.
  The estimates were 5% low to 8% high. The arrows and the table both come from the last
  fetch. A click on a bin's arrow queries its rows with the binning's own expression for
  the centre, so they are the rows counted for it.
- A bin's centre is worked out in 64-bit arithmetic (`marioZ::DOUBLE`), as the viewer's
  bins are in Python. In the columns' own 32-bit arithmetic a centre of 1.2 came out as
  1.20000005.
- The comment the app writes above a binning says only what stays true when the query is
  edited: what the query does and where its sizes are. How many rows it binned, and how
  far the sizes were doubled, are in the window instead: the three lines above the plot
  give the base query's rows, the bins and their size, and the status line says why the
  rows were binned (docs/viewers.md, "The sizes above the plot"). The pass that estimates
  the bins also counts the base query's rows, those that lack one of the plotted columns
  included, which made a Run 6 to 13% longer.
- The plot is square to its units: a unit is as long across it as up it. Unticking the
  Equal scale box stretches each axis to fill the plot. A resize redraws the plot once,
  when it has ended. Both come from `analysis/viewer_shared.py`, so the viewer has them
  too (docs/viewers.md).
- `bitfs-turn --export-row` names the game's DLL when it is missing; the loader's own
  error, "the specified module could not be found", names no file. The viewer shows the
  message when a movie fails, and makes no more.

Measured and checked on the store of the first pull request's full run, 100,000 squish
cancels on a local disk. The checks ran from scripts that are not in the repository.

- A Run of the panel's query, its 100,000 rows drawn one arrow each, took 0.15 s with the
  panel's counts and 0.07 s without them. Over the cap, a query of 300,000 rows took
  0.21 s and one of a million 0.41 s (medians of five Runs in one process); in the window,
  whose drawing runs in the same process, the status line said 0.24 to 0.28 s for the
  300,000. A binning run at sizes of the reader's took 0.14 to 0.23 s.
- The panel's counts and ranges matched plain SQL under a filter on a range and on two
  approaches. Under the cap, the arrows were the result's rows, every one, value for value,
  and a click on each of six arrows listed the rows with its values.
- Over the cap, on 300,000 rows (the store three times, two of the copies moved by 0.37
  and 0.53 units): 98,037 bins of 0.8 units, 128 of facing and 0.8 of speed, three
  doublings. A plain `GROUP BY` of those sizes makes as many, and one doubling fewer makes
  227,983, over the cap. The bins hold all 300,000 rows, and a click on each of eight bins
  listed as many rows as its count. A million rows made 197,624 bins of the same sizes.
  Sizes of half the viewer's smallest were doubled four times, to the same bins. Coarser
  sizes were run as written, `25.60` and `1e1` among them. A binning of the panel's query
  counted as the panel's. The query is read as a binning only in the form the app writes,
  with any sizes and any comment above it: an edit anywhere else, a size of 0, a negative
  one or an expression make it a query of the reader's own.
- A query written by hand with two of the four plotted columns named the two it lacks. One
  with all four, in other cases of letters and with a comment at its end, was drawn: an
  arrow a row under the cap, and in bins over it.
- The window was driven through each step, with a screenshot of each: Run, a filter set in
  the panel, an arrow clicked, a query written by hand, the movies of two selected rows and
  of a result's first three rows, and movies with the DLL missing. Each movie was played in
  the game and checked by `--export-row`, and one is the same file that `sc_db.py m64`
  makes from its row. With the binning it was driven again: a Run under the cap, a zoom, a
  row's arrow clicked, a Run over the cap, a bin's arrow clicked, movies asked of the bins'
  table (refused, with the reason), sizes edited and run, a binning of the panel's query, a
  filter, and the toolbar's Home. Of a binned result, Make made the movies of the first two
  rows of the query it bins, and a row selected among a bin's rows made its movie. Each was
  played in the game and checked.
- The three lines above the plot were checked by a script in every case: under the cap,
  over it, sizes of the reader's run as written and doubled, a binning of a small result,
  a query without the plotted columns, an empty result, and a result with a third of its
  rows lacking `marioZ`, whose base query line says so. The window was driven through
  them again, at 1,500 by 1,000 pixels and at 1,100 by 750, and through the Equal scale
  box: ticked, a unit was the same length across as up after a Run, a zoom box and Home;
  unticked, each axis filled the plot. A scripted resize is measured in
  docs/performance-changelog.md ("2026-12-04: both viewers redraw once a resize has
  ended").

**The official build and the rerun**, the third pull request (2026-12-04):

- `.github/workflows/official-build.yml` builds `bitfs-turn` on every push to `master`,
  and by hand for a branch, with the `msvc-official` preset: MSVC, Release, `/arch:AVX2`
  through `TASFW_ARCH_FLAGS`, and the commit and the branch built in. It releases the
  binary as `bitfs-turn-<commit>` with its SHA-256 (README.md, "The official build"). A
  commit's release is made once and never replaced: published runs name its hash, and a
  second build of the commit would be another file. A later run of the workflow for the
  same commit checks the release that is there instead. Then the determinism check runs
  the release's binary on two runners of different Windows images and compares the two
  runs. It runs with every official build and is not part of PR CI (the maintainer,
  2026-12-04). Its runners first install the latest Visual C++ runtime, as the release's
  notes ask a reader to: `windows-2022` has the runtime of Visual Studio 2022, older than
  the Visual Studio 2026 the build is made with.
- `bitfs-turn` prints at its start which build it is: the official build of a commit on a
  branch, or a local build. CI checks that line before it releases the binary. A local
  build writes `null` for the commit and the branch in its run manifests. CMake takes the
  commit only as a full 40-digit hash, the branch only in letters, digits and `. _ / -`,
  and neither without the other.
- `sc_db.py publish` checks the build. It downloads the commit's release into
  `build/releases/<commit>/` and compares the SHA-256s. It refuses a local build's run, a
  commit with no release, and a run of another file than the release's. It checks the
  source movie at the run's commit, which has to be in the reader's clone, instead of at
  `HEAD`.
- `bitfs-turn --stage <name> --export-solution <n> --out <m64>` runs an ending stage and
  makes the movie of its solution `n`, checked as `--export-row` checks a row. It refuses,
  before the search starts, a stage that is not an ending or not deterministic. Its test
  in `bitfs-turn --test` runs the ending from the southwest example's last crossing twice,
  300 shots on one thread in the deterministic mode, in 8 s. Both runs kept the same 12
  squish cancels. The last one's movie was the same file whether `--export-solution` made
  it or `--export-row` made it from a row of its state. A solution past the last wrote
  nothing. Since 2026-12-09 the test's runs end at 10 squish cancels or 3,000 shots, which
  takes 18 s a run: in 300 shots the seed found none once the ending's C-up move changed
  (ROADMAP 4.11, "The C-up move never put Mario in first person").
- `sc_db.py m64` makes the movie of a run without stored inputs by a rerun, as "Getting a
  row's movie" says. The run's config is rewritten for the reader's machine: its copies of
  the game, an output folder of the rerun's own, `analysis/reruns/<run>/`, and neither the
  viewer nor the stage's movie export. (Builds since 2026-12-07 have no such export and
  refuse a config that names it, so the rewrite sets `"export"` to false only where the
  run's own config has the key.) Nothing the search reads changes. The folder is
  kept. A later movie of the same run is made from it with `--export-row` when the folder
  holds the whole rerun: a manifest that names the run's binary and as many squish
  cancels as the run kept.
- The database viewer's movies go through `m64`, which makes a rerun's too. The viewer
  passes `--exe` on only when the reader named one, since a rerun refuses any file but the
  run's official build. Its status line says when a movie makes its run again, and how
  long the run took (docs/viewers.md, "Movies"). This was checked through the viewer's own
  export code, which starts one `m64` process for each movie, as the window does. It made
  two movies of a run that stores no inputs, the first by a rerun and the second from the
  kept rerun, and one of a run that stores them. Each was the same file as the one `m64`
  made from stored inputs.

`publish` and `m64` were checked with a script that is not in the repository, against a
release served from this machine instead of GitHub. The run was the determinism check's
(below), made by a build with a commit and a branch passed to CMake by hand, as CI passes
them.

- `publish` refused the run of a local build, then the run while its commit had no
  release, then the run while the release held another build.
- With the right file released, the run was published twice, with its inputs and with
  `--inputs none`.
- The movies of rows 0 and 5 were made from stored inputs, by a rerun (row 0, 24 s), and
  from the kept rerun (row 5, under a second). Each row's movies were the same file, and
  row 0's was the same file as the movie the run's own `--export-solution 0` wrote.
- With Mario's x one float higher in solution 7 of the kept rerun, `m64` refused that row
  and wrote nothing. With the file put back, it made the movie.

The determinism check's run, `determinism-check.json`, is the ending from the southwest
example's last crossing: 5,000 shots on 4 threads, deterministic, the cost model off. On
the maintainer's machine it takes 23 s and keeps 46 squish cancels, every one replayed on
the game and matched. The same binary made it twice, and every value
`scripts/determinism_check.py` compares was the same: the solutions file's SHA-256, the
9,683,285 frame advances, 5,185 saves and 1,431,982 loads, and the movie of the first
squish cancel. The local Release build made the same run again. It is another binary of
the same code, and the instruction set it detects on this machine is AVX2 too. Only the
binary's hash and the commit and branch it names differed.

The workflow first ran on 2026-12-04, from this pull request's branch,
`sc-db-official-build`. GitHub offers the start by hand only for a workflow that is
already on `master`. So for that run the workflow was set to run on pushes to the branch
too, and it was set back before the merge. The run
([47445386597](https://github.com/TylerKehne/sm64-tas-scripting/actions/runs/47445386597))
took four and a half minutes:

- The build job built `bitfs-turn` with MSVC 19.52 in 134 s and released it as
  `bitfs-turn-7fa4d3f0e563d2fae317247f30b2f1a8052adb36`, SHA-256 `786a4bf7…`. The release
  stays, as every release does. It names the branch, `sc-db-official-build`.
- On each runner the check downloaded the release, checked its SHA-256 and installed the
  latest Visual C++ runtime, 14.52 on both. The run took 50 s on `windows-2022` and 55 s on
  `windows-2025`, each with 4 processors, AMD EPYC 7763.
- The two runs were the same in every value `scripts/determinism_check.py` compares: the
  solutions file's SHA-256 and its 46 squish cancels, the 9,683,285 frame advances, 5,185
  saves and 1,431,982 loads, the binary, its commit and branch, the game, the source
  movie, and the movie of the first squish cancel.

The same run was made a third time on the maintainer's desktop, Windows 11 on an Intel
Core i9-13900K with 32 processors, in 23 s. The release's binary was downloaded by
`sc_db.py`'s own code, the code a rerun uses, and its SHA-256 matched. On bitfs-sbb's
game, which CI unlocks, the run was the same as the runners' in every value. On wafel
v0.8.1's game, the other build `publish` takes, it was the same too, except for the
game's own hash. The solutions file is also the one the local builds made (above), which
MSVC 19.51 compiled. So two compiler versions gave the same squish cancels on this run. A
rerun still asks for the run's own binary: one run that is the same under two compilers
does not show that every run will be.

**The store on R2**, the fourth pull request (2026-12-04):

- `sc_db.py` works on the store on R2 as on a folder, and the store on R2 is its default:
  `r2://sm64-bitfs-squish-cancels`, unless `--store` or `SC_DB_STORE` names another,
  `r2://<bucket>[/<folder>]` or a folder. The key came from three environment variables
  until 2026-12-12, and since then from the key file ("The key in a file of the user's",
  below). The tool prints none of its values: every message, a traceback among them,
  shows a name where a value would be, and `sql` prints the statements with placeholders
  in the key's place. boto3 reads and
  writes the store's files, and DuckDB reads its tables. On Windows DuckDB is given
  certifi's certificate bundle, for duckdb-httpfs issue #470.
- The writes are conditional, as "The store" says. A data file is written only where the
  store has no file of its name. The manifest and the schema are written only if they are
  still the version that was read; a write that loses that race reads the file again and
  makes its change on that. A store in a folder checks the same way, by the file's
  SHA-256, and has one writer at a time.
- DuckDB writes the store's files now, in the store's order, with Parquet's newer
  encodings (its version 2): each float's four bytes stored apart, which compresses
  better, and the other columns as dictionaries of their values, all of it zstd at level
  9. On the first pull request's run, 100,000 squish cancels, that file is 3.90 MB where
  pyarrow's was about 4.45 MB, 12% smaller, with the same rows and types. The balanced
  order is worked out by a query in DuckDB now instead of in numpy, and on those rows it
  is the same order, row for row. Each file's notes name the runs it holds and the files
  it replaced.
- Before an upload, `publish` and `merge` show what the bucket will hold and its price a
  month. Over $20 a month the upload is asked about even with `--yes`, and refused when
  nobody is there to answer (the maintainer, 2026-12-04; `SC_DB_ASK_ABOVE` changes the
  figure). The size is the whole bucket's, files outside the store included, since R2
  bills the bucket.
- `mirror <folder>` copies the store into a folder, or one setup's squish cancels
  (`--setup`), or some tables (`--table`), and brings the copy up to date when run again.
  The copy's manifest names the store it copies. It is opened with `--store <folder>`, as
  any store in a folder is (the maintainer, 2026-12-04: there is no `--mirror`), and it is
  only read. Since 2026-12-09 a mirror holds the squish cancels that pass a filter instead
  ("Mirrors").
- `retract` withdraws runs, or every run of a commit, with who withdrew them, when and
  why. The views leave their rows out from then on, and `m64` gives the reason.
- `merge` merges each folder's small files into files of about 1 GB, in the store's order,
  and drops the retracted runs' rows on the way. It sorts in a database file of its own in
  a temporary folder, so a sort larger than the memory goes to the disk. The files it
  replaced stay for 24 hours, and a merge after that deletes them.
- The database viewer takes the store as `sc_db.py` does, R2 by default, and names it in
  its title.
- The viewer's panel was measured over R2, as the second pull request left for this one,
  and its queries were changed to skip what a filter cannot pass (docs/viewers.md,
  "The filter panel and the query it writes"). Its counts are taken under a `WHERE`, a
  column's values are listed once a session, and a range over every row comes from the
  files' statistics. On the week's test files, 68 million rows in four files of 1 GB, a
  first Run's counts and ranges fetched 25 MB with no filter where they had fetched
  1,939 MB, and 62 MB under the narrow filter of "Filtering 102 million rows" where they
  had fetched 561. The counts and ranges were the same, value for value. Under a filter
  that a fifth of the rows pass, the ranges of the columns no filter names still read
  693 MB, and whether that is worth changing is open (docs/viewers.md, "What it costs";
  ROADMAP 4.7).
- R2 refuses a key it does not know with HTTP's 401, and `sc_db.py` then says so in words
  instead of a traceback; that was seen with a made-up key. Two more answers are expected
  but not seen yet, since no reader's key has been made: the same 401 for the key of a
  deleted token, and a 403 when a key that may only read tries to write. On the 403
  `sc_db.py` says that the key may only read.

`sc_db.py` was checked with a script that is not in the repository, as the first three
pull requests' were. It ran on a store in a folder and on a test folder of the bucket,
`r2://sm64-bitfs-squish-cancels/scdb-test-20261205-part4`, which it deleted at the end.
All 35 checks passed:

- The third pull request's round trip again, on both. The local build's run was refused.
  The determinism check's runs, made by the release of commit 7fa4d3f, were published, the
  one on bitfs-sbb's game with its inputs and the one on wafel v0.8.1's without them. A
  second publish of a run was refused. The movies of rows 0 and 5 were made from stored
  inputs, by a rerun that read its config and hand-overs from the store (24 to 26 s), and
  from the kept rerun; each row's movies were the same file.
- The conditional writes, on both. A write of the manifest based on a version that was no
  longer there was refused. When another write came in between a change's read and its
  write, the change read the manifest again and was made on that, and both changes were
  kept.
- On R2, the two full runs below were published at once by two processes, and both were
  in the manifest after. The second was retracted, and its 86,319 rows were left out at
  once: 81,999 were left. `merge` then made one file of the folder's four, 6.56 MB into
  3.18 MB in 4.2 s, without the retracted run's rows or its input tree; the run's own row
  stayed, marked. The merged file's rows were in the balanced order, the order `ordered`
  gives them again, and its notes named its three runs, as the manifest did.
- A mirror of that store answered a question as R2 did, and made the same movie.

The first runs (2026-12-04):

- Two full runs of the pipeline on the committed config, by master's official build,
  commit 1a74e7b, with only the viewer and the stages' movie export turned off. Each ran
  the four stages on the corner resource, the ending's 500,000 shots on 16 threads, and
  every squish cancel was replayed on the game and matched. The first kept 81,907
  squish cancels in 1,129 s, the second 86,319 in 1,175 s. The ending took 937 and 985 s
  of that, its replay on the game about 550 s.
- Both are published to the store on R2, at the bucket's top: `20261205-000501-4ee1feb5`
  and `20261205-002348-a1405940`, with their inputs. A row takes 38.7 and 39.0 bytes,
  9.5 to 9.6 of them its inputs, where the first pull request's run took 44.5. Each
  publish took 20 s. The bucket holds 3.95 GB with the week's test files, inside R2's
  free 10 GB.
- The configs the store keeps for them name two folders of the maintainer's machine: the
  output folder the runs were given, and the base folder, which `publish` strips only
  where the build puts it, at the file's start. A rerun replaces both.
- A mirror of the store fetched its 10 files, 8.5 MB, in 3.2 s. It answered a question
  over both runs as R2 did. The movies of a row of each run were the same files from the
  mirror as from R2, and each was checked on the game.
- The viewer's panel queries gave the same counts and ranges as the old ones on this
  store and on its mirror, with no filter, one filter and two.
- No reader's key has been checked. That check comes last, after the fifth pull request,
  and until then everything uses the publisher's key (the maintainer, 2026-12-04; ROADMAP
  4.7). It needs a token that only the maintainer can make.

**The bully pushes**, the fifth pull request (2026-12-04):

- After an ending's search, and after a corner stage's replay check on the game,
  `bitfs-turn` works out the pushes (`WorkOutPushes` in `Stages.cpp`). It replays the
  solutions on the stage's own resources: the corners of a stage on the corner, the
  copies of the game of a stage on the game. It splits the solutions among them, taking
  them in turn, with a thread for each. Then it puts what they find back in the
  solutions' order, so the result does not depend on how many threads there are. Each
  solution is replayed from the stage's start frame. On its last frame, the frame before
  the squish, the export's metric script, `BitfsScEndingPushes`, plays every placement
  `CatchPlacements` offers, each through `ProbeOnce`, and records which ones cancel the
  squish (`Cancels`, the ending probe's own test). It was first built on the game for
  every stage, with a copy of the game for each thread, about 7 MB of memory each
  (ROADMAP 4.23). The maintainer had the pushes played on the stage's own resources
  instead (2026-12-04), so an all-corner run loads one copy of the game, as before.
- Each squish is checked against the search's record before its pushes are kept: the
  frame is the one the search found it on, the pyramid is not Mario's platform there, the
  first push that cancels it is the search's (`probeIndex`), and Mario's speed and height
  after that push are the search's, bit for bit. The replay runs on the kind of resource
  the search ran on, so a squish that fails is a desync, and the run stops with an error
  (AGENTS.md, hard rule 1). None has failed.
- A corner stage's replay check on the game can be turned off, `"replayOnGame": false`
  (the maintainer, 2026-12-04). The run manifest's `replayedOnGame` says whether it ran.
  `publish` no longer refuses a corner run without it. It writes `checkedOnGame` into the
  run's row and into each squish cancel's: true when the squish cancels were played on
  the game before they were kept, by a stage on the game or by a corner stage's replay
  check.
- Each solution gets `pushes`, the numbers of the pushes that cancel its squish, in
  ascending order and each once, and the metrics `pushCount`, `pushShortest`,
  `pushLongest` and `placementsPlayed`.
- The ending's code changed in the two ways the design said, and in two more. Nothing
  the probe does changed. As the design said, `ProbeOnce` is reachable from a derived
  class, and each placement carries its step among the 26 distances. The probe's test of
  a push moved into a function of its own, `Cancels`, also reachable, so that the export
  judges a push as the probe does. And `ProbeOnce` reads Mario's facing after the push,
  for the test below. In the pipeline, one function works the ending's arguments out for
  the search and for the pushes (`ScEndingArgs`).
- `bitfs-turn --export-row ... --stage <ending> --push <n>` plays a row's pushes once its
  movie is made, and prints push `n`: its distance and angle, where the bully was written,
  and Mario after it. The stage's settings are the run's own. Where they name the stage's
  input, the input's solutions are read from the output directory, as for `--stage`.
- `sc_db.py publish` checks each solution's list and stores it in the row's `pushes`
  column, with its summary columns beside it (README.md, "The solutions database"). The
  first publish to a store also writes the table of pushes, `bully_pushes.parquet`:
  106,496 rows, 49 kB. `sql` has a view of it, `mirror` always copies it, and `merge`
  leaves it as it is. `m64 --push` runs `bitfs-turn --export-row --push` with the run's
  own config and hand-overs.
- `scripts/ending_coverage.py` counts a run's squish cancels by their pushes (ROADMAP
  4.31).
- Two tests in `bitfs-turn --test` check it against the game:
  - On the maintainer's example movie the export's probe plays 109 placements on the frame
    before the squish, as many as the ending's catch counts there, and plays none sooner.
    Its first push that cancels is the ending probe's, with Mario's action, speed and
    height the same bit for bit. The frames after it, advanced to and loaded back to, are
    a plain replay's, and a second run reads the same: the test hard rule 1 asks of a
    probe. Each push's distance is the table's for its step. For each of the 63 pushes
    that cancel, the knockback rebuilt from the decomp's code, from the stored angle,
    gives Mario's facing and speed as the game leaves them, bit for bit.
  - An ending run from the fourth example's last crossing keeps its 12 squish cancels
    through the replay on the game and the pushes. The pushes worked out on the corner
    are the same as on three copies of the game. Each list is in order and agrees with
    its summary columns. A row of each plays the same pushes through `--push`'s code,
    also when the stage's start frame is named from its input. For each of the 943
    pushes the rebuilt knockback gives the game's facing and speed.
- A deterministic ending of 25,000 shots on one thread, the determinism check's with its
  shots raised, wrote the same solutions file, byte for byte, with its pushes worked out
  on the game and on the corner, and again with its replay check off: 920 squish
  cancels, 111,114 placements played. The pushes took 7.3 s on the game and 0.4 s on the
  corner.
- Measured on an ending of the committed config from the `dr-final` hand-overs of
  2026-12-02, 500,000 shots on 16 threads, which reached the cap of 100,000 squish
  cancels at shot 365,272. The search took 377 s. The replay on the game and the writing
  of the 2.06 GB solutions file took about 11 minutes together, on one thread (ROADMAP
  4.23). The pushes took 101.5 s on 16 copies of the game: 55.4 placements played a
  squish cancel, 31.4 pushes that cancel it, and every squish cancel kept. The same
  ending was made again with the pushes on the corner. It is not deterministic, so it
  found other squish cancels, and it reached the cap at shot 343,312. Its search took
  352 s, its replay check 668.4 s on one copy of the game and one corner, and its
  pushes 11.3 s on 16 corners, for 5.84 million placements. Published to a folder, a row
  took 51.3 bytes and the input tree 0.9 more; the pushes and their summary columns were
  11.9 of the 51.3. The summary columns agreed with the join on the table of pushes for
  all 100,000 rows. `m64 --push` played a push of a row: 54.612 units, the angle of
  collision -16649, and Mario idle after it at 413.2 of speed, 120.5 above the lava.

`sc_db.py`'s part was checked with a script that is not in the repository, as the earlier
pull requests' were: that run and the determinism check's published to a store in a
folder, the views and the join read back, and `m64 --push` on a push the row lists and on
one it does not, which was refused. `checkedOnGame` was checked the same way: two runs of
920 squish cancels published into a copy of that store, one with the replay check and
one without. They read true and false, by run and by row, the older run's rows read
empty, and the database viewer offers the column as a filter. The movie of a row of the
run without the check was made and matched the game bit for bit.

A store can have no file with a column of its table. The store on R2 was one after the
fifth pull request: all of its files were published before `checkedOnGame` existed. The
copy of the store above had a newer file, so the case did not show there. DuckDB gives a
view only the columns its files have, so a query that named such a column would fail.
`sc_db.py` therefore adds the missing columns itself (`Store.connect`). It makes the
views, asks DuckDB for their columns, and makes the views again with each column of the
table that none of its files has, NULL in every row. Over R2, making them again fetches
nothing, since DuckDB keeps the footers it read (the part of each file that says what
its row groups hold), and takes 0.09 s; asking for the columns takes 0.01 s. `sql` with
no query opens the store the same way before it prints the statements, so the printed
views have the added columns too. A store whose files have every column gets the views
it had before, byte for byte. On a store with a column missing, nine queries were
compared with the views that lack it: DuckDB read the same columns of the files, with
the same filters, and took as long. Among them was a plain count, which DuckDB still
answers from the footers. The columns are not
added by combining each view's files with an empty table that has every column: through
that, a plain count reads a column of every row group instead of the footers. The
database viewer offers such a column as `sc_db.py` describes it. So `checkedOnGame` has
a checkbox for each value on the store on R2 too, though the store's `schema.json` does
not list the column yet.

**The database viewer's start, and the mirrors after a publish** (2026-12-05):

- The database viewer starts with a double click and no argument (the maintainer,
  2026-12-05). `analysis/db_viewer.cmd` starts it on Windows with the environment's
  `pythonw`, so that no console window opens, and `analysis/db_viewer.sh` starts it on
  Linux. The store is chosen in a window of the app, which lists this machine's mirrors
  and the store on R2 and takes any store. It is the app's first window, and it waits for
  the reader, with the store chosen last in its box. `--store` opens another at once, for
  one start (docs/viewers.md, "Starting it"). The store line at the top of the main
  window names the store, and for a mirror the store it copies and when it was last
  brought up to date.
- `sc_db.py` and the app keep this machine's settings in a file of the user's
  (`settings_path()`): the list of mirrors, and the store last chosen in the app.
- A publish goes to the store and to its mirrors (the maintainer, 2026-12-05). `mirror`
  puts its folder on the list, and `publish` brings every mirror on the list of the store
  it published to up to date. Each is brought up to date with the setups and tables it
  was made with, which its manifest keeps (`mirrorSetups`, `mirrorTables`). A mirror that
  is not there, as when its disk is not connected, stays on the list, and the next
  publish that finds it brings it up to date; one gone for good is taken off the list by
  hand, in the settings file. A folder on the list that holds a store of its own is taken
  off it. A mirror that cannot be brought up to date is named, with how to bring it up to
  date, and the publish is not undone. `retract` and `merge` leave the mirrors as they
  are, until the next publish or `mirror`. Updating a mirror from the app is not built:
  the maintainer is thinking about how partial updates will work. All of this gave way on
  2026-12-09 to mirrors made by a filter and brought up to date only when the reader asks,
  from the app among other ways ("Mirrors").

It was checked with scripts that are not in the repository. On stores in folders, with the
two runs that the release of commit 7fa4d3f made: a publish followed by a full mirror and
a partial one; a mirror moved away, which was skipped and stayed on the list; the same
mirror back in its place, which the step a publish ends with brought up to date (that step
was run on its own, since there was no third run to publish); a store of its own on the
list, which came off it; a mirror with a broken manifest, which was named without undoing
the publish; a retract and a merge, which left the mirrors as they were, and `mirror`
after them; and the full mirror answering a query as the store did (27 checks). The app
was driven through three starts: with a kept store that opens, where the first window
waited and Enter in its box opened the store; with a kept store that is not there, then a
store chosen in the first window, a change to another store and a Run in the new window;
and with `--store`, which opened its store at once and did not keep it (16 checks).
Started by its Windows launcher, it opened no console window, and its first window was
still waiting 7 seconds later; with a broken settings file it showed the error in a
message box. Nothing of it ran on Linux: the `.sh` was checked under Git Bash only.

**One copy of each squish cancel** (2026-12-05):

- `publish` leaves out duplicates and lets a copy with values in more columns replace a stored
  row, as "Duplicates" says (the maintainer, 2026-12-05). The views leave replaced rows
  out, `merge` deletes them and removes repeats published before among the files it
  merges, and `m64` and `retract`
  say what became of a squish cancel's other copies.

It was checked with a script that is not in the repository, on stores in folders, with
the two runs that the release of commit 7fa4d3f made (the same deterministic run on both
game builds) and copies of them changed for each case (43 checks):

- the second run refused, every squish cancel a duplicate, and the first run's rows kept;
- a copy with 8 new states, 2 repeats inside the run and 36 states in the store: the 8
  added under their own numbers, each with its own inputs back from the input tree, and
  of two copies inside the run the later one kept, since it had a value the first lacked;
- a copy with its pushes worked out: it replaced the 46 stored rows. The views and a
  mirror left them out, and while the files still held them the database viewer would not
  take a column's range from the files' statistics. `merge` then deleted them. In the
  other order, the copy without pushes came second and was refused;
- a copy with stored inputs replacing rows published without them, and the other order
  refused;
- a column added since the stored rows were published, `checkedOnGame`, left out of the
  first run's file by a version without it: the second run's copies replaced those rows;
- a retracted run, whose squish cancels were then published from the other run, and
  `merge` dropping the retracted rows;
- 46 repeats published by the version committed before this one, which `merge` removed,
  keeping the earlier run's rows;
- a publish that another publish to the setup overtook, refused, and published again.

Read only, on the store on R2: the check found the 81,907 squish cancels of the store's
first run among its rows, and one repeat inside that run. All of them would have replaced
their rows, since that run's files have no `checkedOnGame`. Nothing of it ran on Linux.
Not measured: how much a long list of replaced rows slows a query, and what a merge costs
when a few replaced rows make it rewrite many files of 1 GB (ROADMAP 4.7).

**Publishing from the pipeline** (2026-12-05):

- The official build publishes each ending stage's run as the stage ends, when the config
  names `publish`, as the committed one does ("Publishing"; the maintainer, 2026-12-05).
  `publish` exits 1 when it adds nothing, so the pipeline can tell.

It was checked on the determinism check's ending (5,000 shots, 46 squish cancels, 24 s),
in folders whose names hold a space:

- a local build ran the stage and said it does not publish;
- a build made as the official build is, with a made-up commit built in. With a stand-in
  for `sc_db.py` that exits 0, the run said the stage's run is in the database; with one
  that exits 1, it said it was not, and printed the command to publish it by hand. The
  stand-in got the run manifest's path whole, and nothing on its input. The run exited 0
  both times;
- the same build with the real `sc_db.py`, publishing to an empty folder: `publish`
  refused the made-up commit, which has no release, and the folder stayed empty;
- `--export-solution` on that build: the stage ran again and wrote the movie, and nothing
  was published;
- `publish` with nobody to answer its question: it printed "nothing added" and exited 1.

A case in `tasfw-tests` (`test_pipeline.cpp`) checks that the config's `publish` is read and
resolved as every path is. Not run: a real official build, which comes with the first
release that has this change, and Linux.

**The track platform's columns** (2026-12-06):

- Two columns at the end of a row, `trackPlatformContact` and `trackPlatformIndex` ("A
  row"; the maintainer, 2026-12-06; ROADMAP 4.28). `bitfs-turn` writes them as two
  metrics of an ending's solution, each left out where the run could not know it, and
  `publish` stores a metric a solution lacks as an empty value. The database viewer
  offers both as it offers any column. The contact has a checkbox for each value:
  `true`, `false`, and `NULL` for a row with no value. The index has a range. This is
  from the viewer's code (`sc_db.py` marks the contact categorical and the index not);
  its window was not opened on a store with the two columns.

It was checked with a script that is not in the repository, on a store in a scratch
folder, with the check for the official build stepped over, since no official build has
the change yet. Two runs of the determinism check's config were made by a local build:
the first on a corner without the platform, the second with it. The first published
with both columns empty in its 61 rows. The second published them as a boolean and an
integer, false and 1,321 in every row, and its copies replaced the first run's 61 rows
("Duplicates"). `schema.json` then listed both columns. Not run: a publish by a real
official build, the store on R2, the database viewer's window on such a store, and
Linux.

**The velocity over the ground, and no movies from the pipeline** (2026-12-07):

- Four columns at the end of a row, `xSpeed`, `zSpeed`, `xzSpeed` and `xzYaw` ("A row";
  the maintainer, 2026-12-07). `bitfs-turn` writes them as four metrics of an ending's
  solution. The stages' CSVs have the same four values on every row, as `MarioXVel`,
  `MarioZVel`, `MarioXzSpd` and `MarioXzYaw`.
- The database viewer draws its arrows from `xzYaw` and `xzSpeed`, and its panel's
  ranges are over the rows the whole filter passes (docs/viewers.md).
- The pipeline's movie export is removed: the `export` stage type, a stage's `"export"`
  key and the class that wrote the movies. A squish cancel's movie comes from its row,
  through the database viewer or `sc_db.py m64`. A rerun of a run published before still
  gets its own config with `"export"` set to false.

A case of `bitfs-turn --test` checks the four values against the game: it plays the
southwest example's squish cancel to its last frame and compares the solution's values
with the game's `vel[0]` and `vel[2]`, bit for bit, and with the size and the direction
worked out from those.

The rest was checked with scripts that are not in the repository, on stores in a scratch
folder, with the check for the official build stepped over. A local build ran the ending
on the committed config's corner for 4,000 shots and found 517 squish cancels. Published
from a copy of its solutions file without the four values, the 517 rows had the four
columns empty; the database viewer's queries, run with no window, drew none of them and
said that 517 rows are not drawn. Published again with the values, the run's 517 copies
replaced those rows. The store then had the columns as two 32-bit floats, a third and a
16-bit integer, `schema.json` listed them, the viewer's queries drew 517 arrows from
them, and its panel offered each as a range. `xzSpeed` was the square root of the two
parts' squares to within 0.0000016. Not run: a publish by a real official build, the
store on R2, the database viewer's window, a rerun of a run published before, and Linux.

**A sweep's runs** (2026-12-08):

- `bitfs-turn` makes sweeps: the whole pipeline once for each tilt in a list, a process
  for each run (README.md, "Sweeps"; ROADMAP 4.6). Each run publishes its ending as any
  run does, so nothing in `publish` changed for it.
- A run manifest names the sweep and the run, `sweep` and `sweepRun`: `null` in a run
  that is not a sweep's. `publish` copies both into the `runs` table ("A run"). `sweep`
  was there, always empty; `sweepRun` is a new column at the table's end.
- The config stored for a sweep's run is the run's own: the sweep's config with the
  run's tilt in it and no `sweep` block. So a rerun (`sc_db.py m64`) makes that one run
  again, not the sweep. The run's config names no output folder, and its
  `baseDirectory` is left out as any config's is, so the stored text names no folder of
  the publisher's machine.

Checked with a script that is not in the repository, on stores in scratch folders, with
the check for the official build stepped over. A local build made two sweeps, each
ending cut to 30,000 shots. The first was the committed window at a spacing of 0.005,
four runs. The second was four windows at their window targets, and two of its runs
gave squish cancels. Two runs of the first sweep were published, and both of the
second's that had squish cancels: 575 rows and 4,944, one duplicate left out. The first
sweep's other two runs were refused, rightly: the binary had been built again after
they were made, so it was no longer the one their manifests name. Each published run
had `sweep` and `sweepRun` in its row of `runs`, with its own target normal, and a
query that joins `squish_cancels` to `runs` on the sweep counted each run's squish
cancels. The two configs stored for the second sweep's runs were read: neither has an
`outputDirectory` or a `baseDirectory`, and neither names a folder of the machine. Not
run: a publish of a sweep's run by a real official build, the store on R2, and a rerun
of a sweep's run.

**The store emptied** (2026-12-08):

- The maintainer had the store on R2 emptied before the first sweep: its rows removed,
  its tables kept. It held the two runs of 2026-12-04, `20261205-000501-4ee1feb5` and
  `20261205-002348-a1405940`: 168,226 squish cancels, their input trees, two configs and
  two hand-over files, ten files and 8.5 MB.
- Those ten files were deleted. `manifest.json` stayed, with each table's list of files
  empty and nothing retracted or replaced. `schema.json` stayed as it was, so the next
  publish adds only the columns that came after those runs. The week's test files under
  `weektest/` are another store in the same bucket and were not touched.
- `sc_db.py` has no command for this. It was done with a script that is not in the
  repository, in this order: every file copied to a folder first, the manifest written
  with its lists empty, on the condition that nobody had changed it meanwhile, and then
  the files deleted. A reader goes by the manifest, so no reader was given a file that
  was gone.
- The tools read the emptied store as one with no runs: `sc_db.py sql` answers "has no
  runs yet", as on a new store. A publish into a store in that state was checked in a
  scratch folder, with the emptied manifest and the store's `schema.json`: a local
  build's run of one squish cancel went in, with the table of pushes and the new columns
  added to the schema. No run has been published to the emptied store on R2 itself yet.
- What this document says of "the two runs on R2" describes the store before that day.
  A store in a folder that was mirrored or copied from it earlier still holds them.

**The first runs of a sweep published** (2026-12-08):

- The maintainer started the first sweep with the official build of commit `e58305c`: 36
  runs, the windows from 0.58 to 0.74 at a spacing of 0.005. The pipeline's own publish
  was refused at the end of each of its first seven runs: "commit e58305c... is not in
  this repository, so the run's movie cannot be checked against it: fetch it first".
- The commit was there. Git refused the whole repository: the clone's folder belongs to
  Administrators, since it was made from an elevated console, and the sweep was started
  without elevation. Git then answers every command with "detected dubious ownership".
  `publish` asks git whether the commit exists and takes any failure of git for a
  missing commit, so its message named the wrong cause. Shown by running the same git
  command without elevation, which printed git's own message.
- The seven runs were then published by hand from an elevated console, with the command
  each run's log gives: 1, 9, 180, 1,750, 1,132, 3,588 and 9,605 rows, 33 duplicates
  within runs left out. They are the first runs of a real official build in the store on R2
  since it was emptied, and the first of a sweep. A query that joins `squish_cancels`
  to `runs` on the sweep's name gave each run's rows, with its `sweepRun` and its
  target normal. The first of them added the table of pushes and the newer columns.
- The maintainer then told git to accept the clone (`safe.directory`). From run 8 on
  each run published its own ending as the stage ended: the first publishes from the
  pipeline by a real official build.
- Still open: `publish`'s message for a git that fails (ROADMAP 4.7). AGENTS.md has the
  symptom and its cure under "Known problems you will run into".

**No second copy of a published run** (2026-12-08):

- The maintainer's rule, given while that sweep ran: once a run's data is published, the
  repository keeps no second copy of it of comparable size, except a mirror of the store
  ("What is decided", "No second copy of a published run").
- Measured first, on the sweep's finished runs. The copy was the ending's solutions file:
  792 MB of run 9's 1,450 MB, for 37,884 squish cancels. The run's CSVs were 557 MB, the
  ending's 396 MB of that. The ending's CSV has a row for each squish cancel, 12 MB among
  its 1,356,379 rows; the other rows are sampled states, which the store does not hold.
  The hand-overs were 1.8 MB.
- Built in `scripts/sc_db.py` (`remove_solutions`): `publish` removes the solutions file
  as its last step, and removes the file of a run that is in the store already before it
  refuses that run. It is in the script and not in `bitfs-turn`, so a released official
  build follows the rule too: the pipeline starts the script of the working tree.
- Checked with scripts outside the repository. On copies of the sweep's run 3 (180
  squish cancels) and stores in scratch folders, 15 checks: a publish removes the file
  and keeps the run manifest and the hand-overs; the store's data files are the same,
  byte for byte, as those the script before the change wrote; a second publish is
  refused as before; a run published by the script before the change loses its file at
  a second publish; a changed file stays; the file of a run published with `--inputs
  none` stays (on a copy whose manifest was changed to say deterministic, since the
  sweep's runs are not); a retracted run's file stays; a run whose file is gone and that
  is not in the store is refused with that cause; the run's folder given in the
  manifest's place; and the command line the pipeline runs. Then the function alone on
  made-up files, 8 checks, a file held open by another program among them: it stays,
  and `publish` says it can be deleted by hand.
- The nine runs of the sweep that were in the store had their files removed that way,
  `publish` run on each again: 1,398 MB.
- Run 10 of the sweep was the first to publish with the change, from the pipeline: 77,554
  rows of its 77,611 squish cancels. `publish` then removed its solutions file, 1.64 GB,
  and the run's output says the run is in the database, as before.
- Not done: `scripts/ending_coverage.py` reads solutions files only, so it cannot read a
  published run (ROADMAP 4.7). No test in CI, as for the rest of `sc_db.py`. `bitfs-turn`
  was not rebuilt: its change is one comment, and the sweep was using the machine.

**Mario's action at the squish, and the actions in hex** (2026-12-08):

- The maintainer's two requests, made on a screenshot of the database viewer's table:
  Mario's actions stored in hex, with the name kept for display, and his action on the
  squish frame added to the row.
- The actions were stored as numbers already: `leaveAction` is a 4-byte unsigned number
  in the Parquet files, and its name is not in any row. The view adds the name from
  `schema.json`, in `leaveActionName` ("A row", the rules for growth). What showed them
  in decimal was the database viewer's table and `sc_db.py sql`'s printout. Both now show
  every action column in hex (`ACTION_COLUMNS` in `sc_db.py`), as the panel did already.
  A query that renames such a column gets its numbers in decimal.
- The row's new column is `squishAction`, at the end of the row: Mario's action on the
  frame before the squish. That is the frame `squishFrame` names, and the frame of the
  row's other values of Mario. "The squish frame" in the request is taken to mean that
  frame. On the frame after it, Mario's action depends on which bully push hits him, and
  a row lists many pushes. `bitfs-turn` writes
  it as a metric of an ending's solution, read from the game in `GetSolutionState`.
  `schema.json` gets its names, and the view adds `squishActionName`.
- Checked: both compilers build without warnings; the case of `bitfs-turn --test` on a
  leave along the edge and a dive in the fall now checks that every squish cancel it
  finds carries `ACT_DIVE` as its `squishAction`, and its 139 do; `sc_db.py sql` on the
  store on R2 shows `leaveAction` in hex and `squishAction` empty in the rows already
  there; the viewer's table text and the names `publish` writes into `schema.json` were
  checked in Python on made-up values. Not run: a publish with the column, which needs
  an official build that has it, and the database viewer's window.

**The axis difference in the runs table** (2026-12-08):

- The maintainer's request, made with the sweep over the axis difference (README.md,
  "Sweeps"; ROADMAP 4.6): the difference a run was made at is to be in the `runs` table.
- Every run manifest now has `minCrossingAxisDiff`: an oscillation stage's own setting,
  the input's for a stage whose input is an oscillation stage, as the ending's is, 0 for
  none, and null for the other stages and for a setting the stage reads from its input
  (`CrossingAxisDiff` in `main.cpp`). `publish` copies the ending's into the new column
  of the same name, at the end of `runs` ("A run"). It is the setting, not the
  hand-overs' own difference: those are the first difference a crossing can have at or
  above it, or higher ones, since the committed `dr-final` has `oneCell` off.
- A sweep's run over the axis difference also has its difference in its name,
  `sweepRun`, as `-d0.39`. The store on R2 keeps the description of `sweepRun` that its
  first publish wrote into `schema.json`, which does not mention the difference:
  `publish` writes a column's description only when the column is new.
- Checked with a local build: an ending of 300 shots, run in a scratch folder on a copy
  of the first official sweep's run 12, wrote 0.39 into its manifest, `dr-final`'s
  setting. Published into a store in a scratch folder by a script that is not in the
  repository, with the check for the official build stepped over and a made-up commit,
  it gave a row of `runs` with `minCrossingAxisDiff` 0.39, and `schema.json` got the
  column with its description. Not run: a publish by an official build that writes the
  field, and a test in CI, which `sc_db.py` has none of.

**The config in the runs table** (2026-12-08):

- The maintainer's request: the run's config as a column of `runs`, without its
  comments, so that a query can filter on its settings. No new filter in the database
  viewer for now (the maintainer): its query box takes SQL, and the example under
  "Filtering" runs there too. The panel got that filter on 2026-12-12 ("The runs'
  settings in the database viewer's panel", below).
- The column `config`, at the end of `runs` ("A run"). `publish` makes it from the config
  it keeps under `configs/`: without the comments, `//` and `/* */`, and without the keys
  that start with `_`, the stages' `_comment` text, which `bitfs-turn` ignores too. It
  is written as JSON with no spaces or line breaks, with Parquet's JSON type, so DuckDB
  reads it as JSON. The committed config went from 53,505 characters to 4,058 that day.
  Since 2026-12-15 its comments are a short line each and it has no `_comment` key, and
  it goes from 16,784 characters to 4,064. The file
  under `configs/` is unchanged, comments and all.
- The runs published before the column get it from `merge` (`with_configs` in
  `sc_db.py`): when `merge` rewrites a run's row, it fills in the config from the run's
  file under `configs/`. On 2026-12-08 the store on R2 had 14 runs, each in a file of
  its own, so one `merge` rewrites all of them.
- Checked on a copy of the store on R2 in a scratch folder: 14 runs, 440,980 squish
  cancels. Its views showed the column empty in every run. A `merge` filled it in for all
  14, and wrote the runs' 14 files, 106,578 bytes, as one file of 15,091 bytes. A run's
  row written as `publish` writes it had the column with Parquet's JSON type. A second
  `merge` wrote that row and the 14 into one file and kept every config. The queries
  under "Filtering" gave each run's settings and its squish cancels.
- Then `merge` was run on the store on R2, on the maintainer's go (2026-12-08). It
  filled in the config of all 14 runs and wrote each table's 14 files as one: the
  squish cancels' 27,845,559 bytes as 27,120,359, the runs' 106,578 as 15,091 and the
  inputs' 957,912 as 896,431. It dropped no row: 440,980 squish cancels before and
  after. The 42 files it replaced stay in the store for 24 hours, until a `merge` after
  that deletes them. The query under "Filtering" gave the same counts on R2 as on the
  copy.
- Not run: a whole `publish` with the column, which needs no new `bitfs-turn`, since
  every run manifest has the config's text, but no official run was left unpublished to
  try it on; and the database viewer's window.

**The official build, ready to run** (2026-12-09):

- The maintainer's question: could the official build's workflow commit the binary to
  `master`, into `build/releases/<commit>/`, where the runs take it from? Measured first.
  Four official binaries, committed one after another in a scratch repository, take 2.1 MB
  in git's storage, and a build one merge after the one before adds about 0.5 MB. `master`
  had 18 merges in the 30 days before, so that is about 9 MB a month, as much as the whole
  repository held then, with all its history. There were three more reasons against it.
  The rules GitHub keeps for `master` ask every commit to have passed the six CI checks,
  which a commit made by the workflow has not run, so GitHub refuses its push. A commit
  cannot hold its own build, since the build names its commit, so each build would come in
  a second commit after the merge. And the release keeps the file already, the copy
  `publish` checks runs against. Hard rule 6 keeps `build/` out of git as well. The
  maintainer chose a download instead.
- Built in `scripts/sc_db.py`: `fetch [<commit>]`, for the commit checked out unless
  another is named. It downloads `bitfs-turn.exe` from the commit's release into
  `build/releases/<commit>/` and checks it against the SHA-256 in the release's
  `bitfs-turn.exe.sha256`. Beside it, it writes the config committed at that commit,
  with `baseDirectory` set to the config's folder in the clone. The key goes in as text
  after the opening brace, as `cmake/StampConfig.cmake` puts it, so the comments stay. A
  config already there is kept, since it may have been edited for a run. A binary
  already there is checked and never replaced, since it may be running. The download
  that `publish` and `m64` make is the same code, now in `release_file`.
- Checked in a worktree of `master` at b7c2171. The first `fetch` downloaded the binary:
  its SHA-256 is the release's, and that of the binary already in the maintainer's
  clone. The config it wrote differs from the committed one by the `baseDirectory` line
  alone. Started from another folder with no `--config`, the binary said it was the
  official build of b7c2171 and listed the stages, and `--dry-run` looked for the game
  in the worktree's `res\`. A second `fetch` kept both files. A commit with no release,
  a name that is no commit, and another file where the binary goes were each refused,
  and that file was left as it was. `fetch e58305c` wrote that commit's own config and
  said the clone was at another commit. A download that is not the release's file, made
  up offline, was not kept.
- The maintainer's second question: should `fetch` copy the config from the previous
  build's folder into the new one? Not as a copy. 10 of the 18 merges of those 30 days
  changed the config. #128 changed 8 settings, `maxSolutions` from 100,000 to 1,000,000
  among them, and removed the sweep's `axis`, so the build of #128 refuses a copy of the
  config from #127's folder when it starts. A merge of the two texts line by line (`git
  merge-file`) conflicted on the whole sweep block, where #128 rewrote the comments on the
  same lines. So the changes are carried over setting by setting. The maintainer agreed,
  as long as the new folder gets a config with the correct settings.
- Built, `carry_settings`: the earlier build is the latest one before the commit, in the
  commit's history, whose folder has a config. That config is compared with the config
  committed at its own commit, setting by setting, without the comments. Stages are
  matched by their names. What it changed, added or removed, a single setting or a whole
  stage, is changed, added or removed the same way in the text of the new commit's config,
  whose comments stay. An added setting goes first in its object, and an added stage goes
  after the stage it follows in the earlier config. Where the new commit changed the same
  setting, the earlier config's value is kept, and `fetch` prints both. A setting the new
  commit's config no longer has is not carried, since the build would refuse an unknown
  key. `fetch` lists what it carried over and what it did not. It then has the binary read
  the config (`bitfs-turn --list`). If the build refuses it, `fetch` stops with the
  build's message, and the config stays as written, to be fixed there. If anything was not
  carried, `fetch` still writes the config, and ends with an error that says so.
- Checked: the config from the maintainer's folder of e58305c, carried over to b7c2171,
  gave 4 settings (the sweep's `enabled`, `minWindow`, `maxWindow` and the fixer's offset
  in `windows`) and nothing left out. The text differs from b7c2171's committed config on
  those 4 lines alone, and their comments are kept. The values are the ones expected, and
  the build read the config. The maintainer's b7c2171 folder, carried over to its own
  commit, gave 9 settings and that folder's own text back, less the `baseDirectory` line.
  44 made-up cases passed: a clash, removals with their commas and comments, settings and
  stages added in each place, the last stage removed, a stage named like one the new
  commit added. So did 33,000 random trials: random configs in random layouts, changed at
  random once as an earlier build's config and once as a new commit's, with each result
  compared with a model of the carry-over that works on the values alone. The first 3,000
  found a fault: a removed setting whose comma was on the next line left the comma behind.
  With that fixed, none failed. End to end in the worktree: an unknown key carried over
  stopped `fetch` with the build's own message, and a changed `axis` was listed as not
  carried, with the config written and read.
- Not run: a `fetch` in the maintainer's clone, whose folder for b7c2171 holds the config
  edited there for a sweep, which `fetch` would keep. A `fetch` on Linux, where it does
  not ask the binary to read the config (the official build is a Windows binary), and a
  run of the pipeline on a config carried over. No test in CI, as for the rest of
  `sc_db.py`.

**First person in the place of C-up** (2026-12-09):

- The maintainer's report, on a squish cancel in the store with `leaveCUp` true: the
  ending's C-up move pressed C-up with the camera zoomed out, which only zooms it back in.
  First person, which is what changes Mario, never came, so the column said nothing. The
  maintainer asked for it to be dropped, from the data on R2 as well, and for first person
  to be recorded instead.
- In `bitfs-turn`, the ending's solutions carry `leaveFirstPerson` in the place of
  `leaveCUp`, and the C-up move now zooms the camera in first (ROADMAP 4.11). In `sc_db.py`,
  `leaveFirstPerson` is at the end of a row ("A row"), and `leaveCUp` is dropped ("A
  dropped column").
- Checked on a mirror of the store on R2 in a scratch folder: its 41 runs, in 28 files in
  each of `squish_cancels`, `runs` and `inputs`. `merge` rewrote the 28 files of
  `squish_cancels`, all of which have the column, into one without it, with all 1,597,525
  rows, and took the column out of `schema.json`. It merged the small files of `runs` and
  `inputs` as it would have anyway. Every value of the three tables but the dropped column
  was the same before and after. The `sc_db.py` of the commit before opened the merged
  store and showed the column as empty.
- Merged on R2 itself the same day, at the maintainer's go. The 28 files of each of
  `squish_cancels`, `runs` and `inputs` became one file each, and `schema.json` lost the
  column. The old files stay until a merge 24 hours later deletes them. The old files and
  the new one hold the same 1,597,525 squish cancels: the same rows in the 53 columns they
  share, and no column changed its type. The new file also has `leaveFirstPerson`, with
  no value in it. Every value the views show is what it was before the merge. Only the
  place of `leaveFirstPerson` among the view's columns moved: it now comes before the
  setup's columns `corner`, `edge` and `pyramid`, where the view used to add it after
  them.
- Not run: a publish with the new column, which needs an official build that has it; the
  database viewer's window.

**Mirrors by a filter, the merge's two kinds of work, and a store read as it is**
(2026-12-09):

- The maintainer's report: a run of a sweep had just been published to R2, and the
  database viewer did not show it. The viewer had opened the store 7 minutes before the
  publish, and it made its views once, when it opened the store: a store open in it showed
  what it had then, as docs/viewers.md said. He then set out the workflow "Mirrors"
  describes: a query on R2 always reads the store as it is; a reader works on mirrors of
  filters, brought up to date from the app, never by themselves; several of them, each
  deletable; a publish to R2 alone. His concern was that a mirror might download the
  whole store, and he asked whether a sync scans the store again.
- Built in `scripts/sc_db.py`. `mirror <folder>` takes `--where` and `--setup` for the
  filter, keeps it, and syncs by it; `--table` is gone, as is a mirror of whole files.
  `mirror <folder> --delete` deletes one. A publish no longer brings any mirror up to
  date. A sync reads only the store's files that hold runs it has not checked, writes the
  new rows that pass the filter into a file of its own, and finds the rows the new runs
  replaced by their state. Its input trees are cut to the nodes its rows need. It takes
  the runs' configs, and their hand-overs only when a push or a rerun first needs them
  (`run_file`): with them, a mirror of R2 by `fSpd >= 25` was 40 MB, 39 MB of it
  hand-overs, and without them 0.56 MB. `merge` combines only the files under half its
  size, and writes a file that holds rows to drop on its own, so that a sync does not
  read it ("The store"). `Store.refresh` makes a connection's views again when the
  manifest has changed.
- Built in `analysis/db_viewer.py`: the refresh at the start of every Run, New mirror…,
  Sync and Delete mirror ("The database viewer"; docs/viewers.md, "The store").
  `analysis/mirrors/`, where New mirror… puts a mirror unless told another folder, is
  ignored by git.
- Checked with scripts that are not in the repository, on stores in folders: the scenario
  of "Mirrors", "Measured", with four mirrors through publishes, two replacements, a
  retraction and two merges, then a stopped sync, a delete, and six refusals (another
  filter, a filter on no column, a folder that is not empty, a mirror made before that day,
  a store of its own, a mirror given another store). The app was driven through the same
  operations: a mirror made from the panel's filter and opened; a Sync after a publish; a
  sync from the command line, after which the next Run made the views again and said so;
  a Sync stopped at once, which left the manifest as it was; a filter on no column, which
  made nothing; a mirror deleted from the store window, and the open one refused. From R2,
  read only, the mirror of "Mirrors", "Measured".
- Put to the maintainer the same day, as the agent's choices: he kept the half-size rule
  of `merge`, the refusal of a mirror made before that day, and `--table` gone. On the
  hand-overs fetched on first use he answered that making movies is a common workflow and
  has to be fast. A movie needs no hand-overs: on a row of the mirror of R2, 0.50 s from
  the mirror and 2.9 s from R2, the same movie byte for byte. The first push played for
  any row of a run fetches them: it took 1.04 s, and later ones 0.60 s. So they stay
  fetched on first use ("Mirrors").
- Not run: a merge on R2 with the new plan; a sync on Linux; the app's windows by hand. No
  test in CI, as for the rest of `sc_db.py`.

**The runs' settings in the database viewer's panel** (2026-12-12):

- The maintainer's request: to filter the squish cancels by the settings in the runs
  table's `config`, in the database viewer only.
- Built in `analysis/db_viewer.py`: a last group in the panel, Run config, with a section
  for each setting whose value differs between the runs that have squish cancels
  (docs/viewers.md, "The filter panel and the query it writes"). With a setting filtered,
  the query joins each squish cancel to its run's config, `JOIN (SELECT run, config FROM
  runs) USING (run)`, and has the settings' conditions in its `WHERE`: plain DuckDB SQL
  that `sc_db.py sql` runs as written. The panel's counts and New mirror… take the same
  filter as a condition, `run IN (SELECT run FROM runs WHERE ...)`. In
  `analysis/viewer_shared.py` a section's name wraps when it is wider than the panel.
- The first build gave every setting a checkbox for each value. The maintainer, the same
  day: most of them should not be checkboxes, and the titles should have a search for text
  they contain. Asked which text settings get the search, the maintainer chose the titles
  and the run names. So a setting whose values are numbers has a min and a max, the stages'
  titles and the sweep's run names have a box for text, case ignored, and the rest keep
  their checkboxes. The shared panel has the box as a third kind of section, for the
  columns its data names as searched; the scattershot viewer names none.
- The maintainer also asked whether a join would be faster than the condition. DuckDB
  already runs the condition as a join, and a `JOIN` written into the query took as long,
  over R2 (docs/viewers.md, "What it costs"). The maintainer found a join easier to read
  all the same, and chose it for the query box. Joined whole, the runs table makes six of
  the squish cancels' column names ambiguous in the query's `WHERE`, `deterministic` among
  them, so the box joins only its `run` and `config`. A mirror's filter has to be a
  condition, so New mirror… keeps the condition. Over R2 the box's join found the same
  rows as the condition under five filters, as fast.
- A filtered setting is a column of the result (2026-12-15). The maintainer asked whether
  it could be. The query selects each filtered setting after the store's columns, under
  its name in the panel, so the table shows the value each squish cancel's run was made
  with. A mirror's filter is the same condition as before. It was checked on a copy of
  the test store with a second run added, not on R2 (docs/viewers.md, "The filter panel
  and the query it writes" and "How the viewers are checked").
- A mirror takes that filter (the maintainer, 2026-12-12). Until then `sc_db.py mirror`
  refused a filter that named `runs`: it checked and applied the filter with the squish
  cancels' view alone, so New mirror… refused the panel's filter on the settings. Asked
  whether to keep that refusal, the maintainer chose that `mirror` read the runs table. Its check
  now has an empty runs view beside the squish cancels' (`runs_view`, which makes the
  store's view too), and its sync has one over the copy of the runs table it makes
  ("Mirrors").
- On the store on R2 that day, 124 runs and 2.16 million squish cancels, a config has 178
  settings, and 26 of them differ between the runs: the sweep's tilt, window and axis
  difference, the target normal, the tilt settings of `are-fix`, `dr` and `dr-final`, and
  a few that change nothing in the search, such as the stages' titles and CSV periods.
  Every value's count matched a count made directly in SQL, and the panel's counts took
  as long with the settings as without them, over R2 (docs/viewers.md, "What it costs"
  and "How the viewers are checked"). Of the 26, 19 have a range, 4 a box for text and 3
  checkboxes. A range and a box at once counted the same squish cancels as a count made
  apart, and the window showed the three forms.
- The mirror was checked by a script outside the repository, read only on R2. It copied
  the files of twelve small runs of R2 into a store of its own in a scratch folder, six of
  them at first. It made a mirror of that store by the panel's own filter: `fSpd >= 2` and
  `dr-final`'s `minCrossingAxisDiff` at 0.2 or 0.24. The mirror held exactly the rows the
  store's view passed, 232 of 427, of the three runs with those settings. The script then
  added the other six runs to the store, as a publish does, and a sync took in the 198
  rows of the three of them that pass: 430 rows, the same rows as the store's view. A
  second sync checked no run and changed nothing, a filter on a column `runs` has not got
  was refused with no folder made, and the store's views came out as the same text as
  before the change, on R2 and on a store with retracted runs. Made again by a range on
  that axis difference, 0.2 to 0.24, and `T0.71` in `dr-final`'s title, the mirror held
  215 rows of 3 runs, and 901 of 8 after the sync, the same rows as the store's view.
- Not run: the window by hand; Linux; a mirror of the whole store on R2 by such a filter.

**A folder for each answer on the track platform** (2026-12-12):

- The maintainer's request: the squish cancels divide at the corner, the edge and whether
  Mario touched the track platform, and a mirror of one combination should not have to
  read the rest of the store ("A folder for each answer on the track platform"). Asked
  about duplicates, the maintainer decided that two copies whose answers differ are not
  duplicates ("One copy of each squish cancel"). Asked about copies of `sc_db.py` from
  before that day, the maintainer decided that they are not stopped from writing to a
  store in the new layout, and that `migrate` repairs a store one of them has broken ("The
  two layouts" under "The store").
- Built in `scripts/sc_db.py`. `publish` writes a file for each answer its run's squish
  cancels have, in that answer's folder, and applies the new rule for duplicates. `mirror
  --setup` takes an answer as a fourth part. A sync looks for replaced rows among all of a
  setup's new rows. `merge` and `retract` work as before, a folder at a time. `migrate`
  moves a store or a mirror to the second layout, and moves the files of the first that an
  older `sc_db.py` adds to a store in the second. In `analysis/db_viewer.py`, the store
  window names a mirror in the first layout with the command that moves it, and the panel
  takes the bounds of `trackPlatformContact` from a query, as it does for the setup's
  columns.
- Checked with scripts outside the repository, on stores in a scratch folder made from the
  live files of R2: 124 runs, 2,157,106 squish cancels, 148 MB in 84 files. `migrate` took
  5.3 s, and every view gave the same rows before, read by the `sc_db.py` of the commit
  before, and after: the same count and the same hash over every column of each of the
  four tables. A store of six rows with all three answers, published by the commit
  before, was moved through a stand-in with the calls of a store on R2: each file was
  downloaded once, and the values were the same. An older `sc_db.py`'s write, simulated
  during a move, made `migrate` refuse, delete its new files and leave the store as it
  was, still read by the commit before.
- The `sc_db.py` of the commit before, on a moved copy: `sql` read it, with
  `trackPlatformContact` as text, from the folders' names. Its publish of a test run put
  the run's file in the setup's folder, beside the answers' folders, and removed the run's
  solutions file. Every query then failed with "Hive partition mismatch", in both
  versions. `migrate` repaired the copy: the run's three squish cancels went to the
  folders of their answers, and a second `migrate` found nothing to move. Its merge, on
  another copy, combined the files of the `false` folder into one that also holds the
  column, and its retraction left the run out. That copy read the same rows as before,
  but for the retracted run.
- Two runs made from rows of the store, published with the checks of the build skipped,
  went through the cases of "Duplicates": a copy kept for another answer, one left out
  for the same answer, one without an answer left out beside a row with one, a repeat
  without an answer left out beside the run's copies with answers, and a copy with an
  answer that replaced a row without one, in another folder. Three mirrors were brought up
  to date through them: one made by the commit before, by a setup and a frame, then moved
  by `migrate`, and two made by `--setup 84/3/x/null` and `--setup 84/3/x/TRUE`. After
  each step each held the rows of the store's view under its filter. The mirror of the
  rows without an answer lost its one row to the copy in the `true` folder. The query a
  sync runs on a folder its filter rules out read none of the folder's 85 files. Then a
  `merge`, which combined each folder's files and dropped the folder whose one row had
  been replaced, with the same rows in every view. The database viewer's functions that
  read a folder's manifest were called on a store and a mirror of each layout.
- Then `migrate` moved the store on R2 itself, the same day, at the maintainer's go, with
  nothing publishing to it. It took 46 s and wrote the 84 files again, all of them into
  the folder `trackPlatformContact=false`. Every view gave the same rows after as before:
  the same count and the same hash, as on the copies. The `sc_db.py` of the commit before
  still read the store, with the answer as text. A mirror made from it by `--setup
  84/3/x/false` and a frame held the 213 squish cancels that the same filter gave on a
  copy, and a second sync found no new run.
- Not run: a publish to R2 since the move, which waits for the next run of an official
  build; the viewer's window; Linux. No test in CI, as for the rest of `sc_db.py`.
- The agent's choices, not yet reviewed: `migrate` for mirrors as well as stores, a
  mirror's old files deleted at once; `--setup` with a fourth part; a copy with an answer
  replacing a row without one, which the agent proposed and the maintainer did not object
  to; and the footers of the files in the folders a filter rules out, which DuckDB still
  reads (ROADMAP 4.7).

**The database viewer's partition section** (2026-12-12):

- The maintainer's request, the same day: a small section at the top left of the database
  viewer, never closed, for the filters on the columns the store's folders are divided by.
  The corner as checkboxes in a grid, the axis (along x and along z) and the track
  platform (unassisted and assisted), all checkboxes and none exclusive, with what is
  being worked on checked by default.
- Built in `analysis/db_viewer.py`: the section, titled Partitions, over the filter panel
  (docs/viewers.md, "The partition section"). The corners are laid out as the plot shows
  the level, X- and X+ over the columns and Z- and Z+ beside the rows. The panel no longer
  lists `corner`, `edge` and `trackPlatformContact`. Its Setup group kept `pyramid` until
  the Platform line of 2026-12-14 (below).
  At every start corner 3, along x and unassisted are checked. A line with some of its
  boxes checked, but not all, writes a condition: `corner = 3` for one box, `corner IN (1,
  3)` for two. The conditions come first in the panel's query, and the panel's counts, its
  ranges and New mirror… take them. When the section's conditions are the only filter, as
  at the first Run, a range is still read from the files' statistics: now from the files
  in the folders the section passes.
- Checked with scripts outside the repository, on a store in a scratch folder: a copy of
  the store on R2 with its files merged, and small runs added in four other setups, with
  all three answers among them. It held 2,157,123 squish cancels in 11 folders. Through
  the viewer's own `StoreData` and `Queries`, ten choices of the boxes, two of them with a
  filter in the panel as well, each gave the rows, every count of every categorical column
  and every range that plain SQL gave. Under five of the choices the counts and ranges of
  the runs' settings matched a join written apart as well. The window, driven by a script,
  started with the three boxes checked and their conditions in the query box. Clicks, a
  filter in the panel, Clear all, Reset, a query of the reader's own and New mirror… each
  did what the spec says.
- Over R2 the first Run of a session took as long as before the section: 2.97 to 3.25 s,
  against 2.99 to 3.24 s with no filter. A second Run took 1.08 to 1.22 s, against 0.96 to
  1.16 s. Each was run three times, the two in turn (docs/viewers.md, "What it costs").
- Not run: the window by hand; Linux. No test in CI, as for the rest of the viewer.
- The agent's choices, not yet reviewed: the title Partitions; a line with all its boxes
  checked, or none, writes no condition, so a row with no answer on the track platform
  shows only while both Track platform boxes are checked, or neither is; the section's
  filters left out of the list of filters and of Clear all, since the section shows them;
  the same defaults for every store, a mirror of other corners among them, and none kept
  for the next start; and no counts beside the section's boxes (ROADMAP 4.7). The
  section had no line for the pyramid at first, and `pyramid` stayed in the panel; the
  maintainer asked for the line on 2026-12-14 (below).
- The corner boxes changed on 2026-12-13. The maintainer found the box checked at start
  in the wrong place: it was X-, Z-, and the plot drew its squish cancels at X-, Z+. The
  boxes had been the store's `corner`, the corner the oscillations ran in. They are now
  the corner the squish cancels are at, and the section works out the store's corner from
  the box and the axis (docs/viewers.md, "The partition section"). Under both axes a box
  is a different corner of the store on each axis, so its condition names both: `((edge =
  'x' AND corner = 3) OR (edge = 'z' AND corner = 1))`. The section starts with the box
  X-, Z+ checked, which writes the same query as before. It was checked by scripts
  outside the repository (docs/viewers.md, "How the viewers are checked"); the whole
  window was not started.
- The Platform line came on 2026-12-14, at the maintainer's request for "a partition
  filter for the platform (X- and X+)": the pyramid the squish cancels are on, the
  store's `pyramid`, the first level of its folders. X- is the pyramid at slot 83, home x
  -2866, and X+ the one at slot 84, home x -1945. The line is first in the section, and
  X+ is checked at start, so the query begins `WHERE pyramid = 84`. The panel no longer
  lists `pyramid`, and its Setup group, which held only that column, is gone. Checked by a
  script outside the repository, on a copy of the test store with its squish cancels in
  a folder of each pyramid (docs/viewers.md, "How the viewers are checked"). The agent's
  choices, not yet reviewed: the line's place, X+ checked at start, and a gap between the
  line and the corners' own X- and X+.

**The key in a file of the user's** (2026-12-12):

- The maintainer's request, the same day: the key's three environment variables had names
  too generic, which could clash with other projects', and the maintainer asked whether
  variables were the right place for the key at all, on every system. Three places were
  put to the maintainer: the variables under names of the tool's own, the operating
  system's store of passwords, and a file. The maintainer chose the file ("Where the key
  is kept", under "Setting up the store on R2").
  Until then the key was in `R2_ACCOUNT_ID`, `R2_ACCESS_KEY_ID` and
  `R2_SECRET_ACCESS_KEY`.
- Built in `scripts/sc_db.py`: the key file, `sc_db_keys.json` in the folder of the
  settings file, or the file `SC_DB_KEY_FILE` names, with a key for each bucket
  (`r2_key`). The tool reads no environment variable for the key. A missing file, or a
  file with no key for the store's bucket, is refused with the file's path and the text to
  put in it. A file that is not JSON, or a key without its three values, is refused with no
  value of the file in the message. On Linux and macOS a file that other users can read is
  refused, with the `chmod 600` that mends it. The file may begin with a byte order mark,
  which PowerShell writes. Every message shows each value of any key in the file as its
  field's name, `<secretAccessKey>` and the like, and `sql` prints the key as those names.
- Checked with a script outside the repository, on made-up keys: 42 checks of the file's
  place, its refusals, the check on Linux and macOS of who may read the file (simulated on
  Windows), the names in place of the values, and the messages for R2's refusals. From the
  command line, with the three old variables still set, the tool refused because there
  was no key file. A made-up key's error from R2 showed none of its values. The database
  viewer's store window, opened on R2 with no key file, showed the file's path and the
  text to put in it. The maintainer's key then went from the variables into the key file,
  checked value for value, and the store on R2 was read with it alone: 124 runs and
  2,157,106 squish cancels. At the maintainer's go the three variables were deleted the
  same day.
- Not run: Linux and macOS, where the tool checks who may read the file; the database
  viewer opening the store on R2 with the key, which it does as `sql` does.
- Open (ROADMAP 4.7): a wrong `accountId` gives a traceback of a failed TLS handshake, not
  a plain message, since R2 has no certificate for an account that does not exist. It did
  so with the variables as well. The database viewer's key window says it plainly since
  the same day (the next entry); the commands still give the traceback.

**The key saved from the database viewer** (2026-12-12)

- The maintainer's request, the same day: a way to choose and change the key in the
  viewer. Asked which key Key… would work on, the maintainer chose the key for the bucket
  of the store in the store window's box. Asked whether to check a key, the maintainer
  chose a check with R2 before the key is saved.
- Built: Key… in the store window opens the key window (docs/viewers.md, "The key
  window"). It has three boxes, the secret's showing dots. They start empty, and no saved
  key is shown. Save checks the key with `R2Store.check` in `sc_db.py`: a read of one byte
  of the store's manifest, tried once. A manifest that is not there is no refusal.
- R2's answers were measured that day, with the maintainer's key and one of its values at
  a time made up. An Access Key ID that R2 does not know gets 401 Unauthorized, and a
  Secret Access Key that is not the token's gets 403 SignatureDoesNotMatch. A bucket that
  is not there gets 403 AccessDenied, and a file that is not there 404 NoSuchKey. An
  Account ID that is no account's fails the TLS handshake. Each has its own message in the
  window.
- When R2 takes the key, `save_r2_key` writes it into the key file. The file's other keys
  stay, the file is written whole and at once, and on Linux and macOS it is set to 0600
  before the key is in it. A key file that cannot be read is not written over. The line
  under the store window's box says whether the file has a key for the bucket, and never
  shows a value.
- The commands' messages for R2's refusals now go by R2's error code as well as its
  status. Until then a wrong secret was called a key that is not of the bucket, and the
  message for 401 named a wrong secret as one of its causes.
- Checked with scripts outside the repository, on made-up keys in scratch key files:
  45 checks of the save, the line under the box, the names in place of typed values, and
  the check's answer to each kind of refusal from a stand-in for R2. The 42 checks of the
  key file are 45 now, with the refusals by error code. On R2 itself the check took the
  maintainer's key in 0.52 s, and a folder of the bucket with no manifest in 0.25 s. It
  answered each made-up value in 0.17 to 0.36 s, with the message for that value. A
  script drove the two windows and took pictures: a refusal shown and nothing saved, then
  a key saved and the line under the box changed. Opened from a window standing in for
  the viewer, the store window took the clicks and keys again once the key window had
  closed, after Cancel and after a save. The maintainer's key file was not touched, and
  `sql` read the store on R2 with it as before: 124 runs, 2,157,106 squish cancels.
- Not run: Linux and macOS. The mode a save gives the file there was simulated on Windows:
  set to 0600 while the file is still empty.

**The pyramid on a frame** (2026-12-13)

- The maintainer's request that day: filters on the pyramid's normal on a frame near the
  squish, the frame chosen and limited to the frames that make sense, and on the height
  of its top at a point; DuckDB functions for both, for other software. The answers are
  to be the game's to the bit, and nothing more is to be installed for them. The
  decisions are in "The pyramid on a frame".
- Built: the macros (`pyramid_macros`, made with `push_macros` by `query_macros` in
  every session), the database viewer's Pyramid on a frame group (docs/viewers.md, "The
  filter panel and the query it writes"), the `PyramidTrace` script with `dllcheck
  --pyramid` (docs/libsm64.md), and `scripts/sc_db_pyramid_test.py`, which CI runs on
  Windows with the game.
- Checked: the test on the game ("The pyramid on a frame"). Before it, scripts outside the
  repository checked the macros against a model of the game's arithmetic in numpy's 32-bit
  floats: 5,250 chains of steps, the triangles and the flat frame of 20,001 normals,
  440,000 heights, and the normals at frames -9 to 40, every value alike. The game then
  showed one thing the model had wrong, the order of the top's triangles, which came from
  the air model in `BitfsScEndingMetrics.cpp` (ROADMAP 4.27 has the note). The viewer's
  queries were checked by scripts on the test store and on 2.16 million rows made from
  it. Its panel was checked in a window that was not shown, and then in the viewer's own
  window on the test store, driven by a script: the frame, the point and a height filter
  typed in, a Run, and a frame out of range refused (docs/viewers.md, "How the viewers
  are checked").
- The maintainer's second request that day, after seeing the group: the group open at
  every start; Enter in any box applying every box, so that a frame, a point and the
  filters that use them go in together; `frameNormX`, `frameNormY` and `frameNormZ` named
  `normX`, `normY` and `normZ`, and `topHeight` named `floorHeight`; filters on the
  ceiling's height and its normal's y at the point; no line of help under the point's two
  boxes, and the two side by side.
- Built for it: `pyramid_ceil_height`, `pyramid_ceil_normal_y` and
  `pyramid_ceil_triangles`; the filter panel's groups open at the start, its columns side
  by side and its Enter (docs/viewers.md, "The filter panel and the query it writes"); the
  sides and Mario's ceiling in `dllcheck --pyramid`, and their checks in the test.
- The agent's choices in it, not yet reviewed: the names `ceilHeight` and `ceilNormY`,
  after the game's `ceilHeight` and the store's `pyraNormY`; the ceiling at a point taken
  as the side over it, which, like the floor's height, ignores the height the game's
  search starts from and any other ceiling there; and Enter applying every box in the
  scattershot viewer as well, since its panel is the same. The macro
  `pyramid_top_height` kept its name, which the third request changed.
- Checked: the test on the game again, with the sides and Mario's ceiling ("The pyramid
  on a frame"). The panel in a window that was not shown, on the test store: the group
  open at the start, the point's boxes on one row with no line under them, one Enter
  applying the frame, the point and four filters, a bound that was not a number and a
  frame out of range each named while the rest went in, the point emptied with its
  filters in one Enter, and the point refused while a filter used it. Then in the
  viewer's own window, driven by a script, with Enter pressed in a box.
- The maintainer's third request that day: the group named Pyramid on a frame offset and
  its box `frameOffset`; a frame named by its values at its start, so that the pyramid
  the squish cancel uses is at offset 1; the macros named after the columns, as
  `pyramid_floor_height` for `floorHeight`; and the six values in the result whenever
  the point is given, with or without a filter on them. The frames in the bullets above
  are counted as they were then, with that pyramid at 0: each is one less than its
  offset now.
- Built for it: the macros renamed (`pyramid_floor_height`, `pyramid_floor_triangles`,
  `pyramid_flat_frame_offset`, and `frameOffset` for the last argument of
  `pyramid_normal`); the offsets counted from `squishFrame`, the earliest at
  `departureFrame - squishFrame`; the group and its box renamed in the panel; and the
  six columns selected by the panel's query when the point is given (docs/viewers.md,
  "The filter panel and the query it writes").
- The agent's choices in it, not yet reviewed: the name `frameOffset`, written as the
  other columns are; the box starting at 1, on the pyramid the old box started on;
  `pyramid_flat_frame_offset`; the word normal kept in `pyramid_normal` and
  `pyramid_ceil_normal_y`; and the six columns only with the point, though the normal
  needs none.
- Checked: the test on the game again, with the new names and offsets, every value the
  game's on the same frames as before. The panel in a window that was not shown, on the
  test store: the group's name, its box at 1, the offsets -7 to 33 after a Run, the
  ranges of `normX` to `normZ` at offset 0 those of `pyraNormX` to `pyraNormZ` and at
  offset 1 those of `probeNormX` and `probeNormZ`, and the six columns last in the table
  with the point given, also in the query's form that joins the runs. And the time of a
  Run with them (docs/viewers.md, "What it costs"). The test first ran in CI on
  2026-12-14, in pull request #137, and passed in both Windows jobs, whose `dllcheck` was
  built with MSVC and with clang-cl.
- Not run: the store on R2, and Linux.

**A corrected flag: `leaveFirstPerson` is the C-up NUT spot trick** (2026-12-16)

- The maintainer's report that day: `leaveFirstPerson` is not worked out correctly. It is
  meant to say the C-up NUT spot trick, and for that Mario has to come onto the NUT spot
  at 1 of speed or under. The move that searches the trick, the check of the value and the
  existing rows were all to be corrected. "A corrected flag" has what was built for the
  rows.
- In `bitfs-turn`: the ending's metric script tells the trick by the game's state, and the
  ending's C-up move searches it (ROADMAP 4.11, "The C-up NUT spot trick"). A solution's
  `leaveFirstPerson` is true only for a leave by the trick. The proof that the trick
  worked on a frame is Mario's vertical speed at its end, -4 (the maintainer, 2026-12-16).
  The script goes by that, and not by whether the frame ended in the air, so a fall whose
  first frame lands him back on a NUT spot counts as well.
- In `scripts/sc_db.py`: the rule (`CORRECTED_FLAGS`), written once. The views give the
  corrected value (`squish_cancels_view`), a `publish` corrects a run's rows
  (`correct_flags`), and a `merge` writes again every file that holds a row the rule
  changes (`holding_uncorrected`, `merge_select`). `schema.json` gets the column's meaning
  as the script has it (`with_corrected_meanings`). The database viewer needed no change:
  it reads the store through those views.
- `scripts/sc_db_corrected_test.py` is the check ("A corrected flag"), in CI on Windows
  after the pyramid check. Eight faults were put into `sc_db.py` in memory, one at a
  time, and the check failed for each: a limit that leaves out a speed of exactly 1, a
  view without the rule, a merge that does not look for the rows to correct, a rule
  without the leaves from the air, a rule without the leave from a landing, a rule that
  takes other actions on the ground for that landing, the rule's condition in the place of
  the corrected value, which marks rows, and a corrected value that turns an empty flag
  into false.
- Checked on a copy of the store on R2 in a scratch folder: its live files, 441 of 196 MB,
  100 in each of `squish_cancels`, `runs` and `inputs`. `merge` wrote one file for each
  table and said it had corrected `leaveFirstPerson` in 7,489 rows. Before and after, the
  three tables held 2,762,116 squish cancels, 140 runs and 1,278,560 nodes of input, with
  the same columns of the same types. Every value was the same but the flag's, which
  went from true to false in 7,489 rows and stayed as it was in the others. `schema.json`
  changed in the column's meaning and in nothing else. A second merge found nothing to
  merge. The `sc_db.py` of the commit before read the merged copy with no row marked.
- Read only, on R2 itself: the counts of "A corrected flag", the same through the new
  views as in the merged copy, and that section's timings. The plans were looked at on
  the test store: a filter on the flag is in the scan of the files with the form built,
  and was above the scan with a CASE.
- The store's other checks, run again with the changed `sc_db.py`, pass: the pyramid
  macros against the game (`scripts/sc_db_pyramid_test.py`), and a row's movie written
  both ways (`scripts/sc_db_movie_test.py`). A pack of the database viewer's release was
  made on Windows from the changed files (`analysis/release/build.py`), and its check
  passed (`analysis/release/smoke_test.py`), the mirror and the update among its steps.
- Decided by the maintainer (2026-12-16): the column is corrected under its own name, and
  "Rules for growth" has a line for a corrected flag. Until then the store's rule asked
  for a new column whenever a meaning changed.
- The merge on R2, run that day at the maintainer's go: one file for each table in the
  place of 100, 7,489 rows corrected, and 210 files that earlier merges had replaced
  deleted. Read back afterwards through the new `sc_db.py` and through the one of the
  commit before: the same 2,762,116 squish cancels, 140 runs and 1,278,560 nodes of input,
  and no true value of the flag left in any file ("A corrected flag" has the counts).
- The agent's choices, not yet reviewed: a marked
  row with no leave action or no leave speed made empty; a mark kept on a leave from the
  landing `ACT_FREEFALL_LAND`, for a NUT spot chained from the trick, which no marked row
  has yet; `publish` correcting the run of an older build and not refusing it; `merge`
  writing a file that holds such a row whatever its size; the test store left as it was
  published; and the check's place in CI, in the step that has the game, though it needs
  none, since that step has the packages.
- Not run: a publish of a run made by an official build with the new value, since none
  exists yet; the database viewer's window on a store with marked rows; and Linux.
