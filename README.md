# sm64-tas-scripting
A C++23 framework for scripting and brute-forcing Super Mario 64 TAS inputs. The game runs
inside a native x64 DLL (wafel's libsm64); scripts drive it with savestates and frame
advances, and a multithreaded "scattershot" search explores input space on top of that.
The current driver is a squish-cancel setup brute forcer for the BitFS tilting pyramid.

Still very much a work in progress. Start with:

- [AGENTS.md](AGENTS.md): rules and conventions for anyone (human or AI) changing the code.
- [ARCHITECTURE.md](ARCHITECTURE.md): how scripts, savestates and scattershot fit together.
- [ROADMAP.md](ROADMAP.md): what is planned and in what order. Each long item's detail (what was measured, found and tried) is in a file of its own under [docs/roadmap/](docs/roadmap/).
- [docs/libsm64.md](docs/libsm64.md): where the game DLL comes from and what depends on it.
- [docs/decomp.md](docs/decomp.md): what was copied from the decompilation, at which revision, and how the copies and the DLL are checked against each other.
- [docs/performance.md](docs/performance.md): performance is a correctness requirement; how it is measured and gated.
- [docs/performance-changelog.md](docs/performance-changelog.md): the measured history, one delta table per hot-path change.
- [docs/tasing.md](docs/tasing.md): how to TAS with the framework: which tool to reach for, how a goal becomes a script and a run, how a result is checked.

These files are kept current by design: a Claude Code hook in [.claude/](.claude/) reviews
them after every change (see AGENTS.md, "Documentation must match the repository").

# Building instructions
CMake 3.22+ and a C++23 compiler with OpenMP (MSVC 2022, GCC 14 or Clang 18 and newer). The dependencies (nlohmann/json; doctest and
Google Benchmark for the tests and benchmarks) are downloaded by CMake, verified by hash and
cached in `build\downloads`, so later builds work offline; no vcpkg needed.
`python scripts\fetch_deps.py` fills that directory with retries, reading the names, URLs
and hashes from the CMake files; CI restores the directory from its cache and runs it
before configuring, so a run does not fail on the 504 GitHub's downloads return now and
then, and it is how to prepare an offline build.

**Windows (supported path)**

```powershell
powershell -ExecutionPolicy Bypass -File scripts\build.ps1            # Debug
powershell -ExecutionPolicy Bypass -File scripts\build.ps1 -Config Release
```

The script finds the latest Visual Studio (2026 or 2022) with vswhere, imports the x64
developer environment,
uses the cmake/ninja bundled with Visual Studio if none are on PATH, and configures from the
`CMakePresets.json` preset for the compiler and config (`msvc-release`, or `clang-cl-release`
with `-Compiler clang`). Output goes to `build\<Config>\out\bitfs-turn.exe`
(`build\<Config>-clang` for clang-cl). Visual Studio and VS Code pick up the same presets
when you open the folder, and `-CMakeArgs '-DTASFW_WARNINGS_AS_ERRORS=ON'` reproduces the
CI build. `-Config Official` builds with the official build's preset, `msvc-official`:
Release, MSVC only, with the instruction set fixed at AVX2 instead of the one detected for
this machine (the CMake option `TASFW_ARCH_FLAGS`), into `build\Official`. Built on your
machine it names no commit, so it is still a local build ("The official build").

Tests: `powershell -ExecutionPolicy Bypass -File scripts\test.ps1`. Benchmarks:
`scripts\perf.ps1`. Both accept `-Compiler clang` for the clang-cl build.

**Linux** (builds and passes the DLL-free tests in CI with GCC 14 and Clang 18; the game
path passes the smoke test against a Linux libsm64 `.so` on Ubuntu 26.04, which the `.so`
needs for its glibc, see [docs/libsm64.md](docs/libsm64.md); there is no macOS preset)

```bash
cmake --preset gcc-release          # or clang-release; build/Release-gcc, build/Release-clang
cmake --build --preset gcc-release
ctest --preset gcc-release
```

# Runtime inputs
The executable needs files that are not in git (see [docs/libsm64.md](docs/libsm64.md)):

- `res/sm64_jp_0.dll` through `res/sm64_jp_23.dll`, one copy of the libsm64 DLL per thread
  (on Linux `.so` copies and `"dllPattern": "sm64_{version}_{}.so"`). One command makes them from
  a ROM: `python scripts\unlock_libsm64.py --rom <sm64 jp>.z64 --out res --copies 24`
  (docs/libsm64.md); never commit a ROM or an unlocked binary.
- The source movies are committed under `movies/`. `config.json` names
  `bitfs-pyramid-track-jp.m64`, the track movie: the pyramid movie with the BitFS track
  platform started, 29 frames longer ("On the track movie" below). The pyramid movie,
  `bitfs-pyramid-jp.m64`, is what CI, the tests and the perf suite use. Beside them are
  `bitfs-osc-final-jp.m64`, the
  oscillations done by hand to frame 3604, which nothing runs today (it was the source of a
  final-oscillation experiment), and two US movies: `1keyU.m64`, a whole 1-key run,
  and `bitfs-pyramid-us.m64`, the JP movie's BitFS part on the US way there, which the tests
  run on the US game (`unlock_libsm64.py --version us` makes `res/sm64_us_0.dll`) when it is
  there (docs/libsm64.md, "A movie for the US game").

# Running the pipeline

```
bitfs-turn [--config <file>] [--stage <name>] [--start <stage[:n]>] [--list] [--dry-run]
bitfs-turn [--config <file>] --export-row <solutions file> --out <out.m64> [--movie <source.m64>] [--stage <name> --push <n>]
bitfs-turn [--config <file>] --stage <name> --export-solution <n> --out <out.m64>
```

`bitfs-turn.exe` runs the BitFS squish-cancel pipeline described by its config: every
stage in order, from a chosen stage on with `start` or `--start` (below), or one stage
with `--stage <name>`. With the config's `sweep` enabled it makes a sweep instead: the
whole pipeline once for each tilt in a list ("Sweeps" below). Without `--config` it reads the
`config.json` next to the executable, which the build writes from
[tasfw-bruteforcers/bitfs-turnaround/config.json](tasfw-bruteforcers/bitfs-turnaround/config.json)
whenever the executable target builds, so a Visual Studio play button, which builds only
that target, keeps the copy current too. Run it from a Release build: the corner
resource's frame is this repository's own code, which a Debug build compiles without
optimization, while the game's DLL is optimized whatever the build, so in Debug the corner
is slower than the game and its gain is invisible (the maintainer found this on
2026-10-12 with the toolbar on clang-cl-debug).
`--list` prints the stage types and the configured stages; `--dry-run` resolves every path,
checks the files exist, loads one DLL, runs the `VerifyLayout` script to the first stage's
start frame and prints its report (struct layout, the hardcoded object slots), exiting 1 on
any `FAIL`; a real run makes the same check before its first stage. Both are safe. `--test`
runs the executable's own optional tests on the config's game (the `are-fix` stage solving
within its tolerance without an A press, twice and the same, with the fixer's float model
reproducing the game's resting normal; the regime the fixer works in, every corner, the
tolerances, the tilt floors and the start frames, each case a line of the output, about
nine minutes, `-tce="*regime*"` skips it; what the fixer refuses before any frame; the
least errors a target admits, no game needed; the `dr` stage's leg from its hand-over; the
first oscillation coming full from the fixer's hand-over in every corner, one thread,
deterministic; the first oscillation from each of five hand-overs on the config's own
settings, the fixer's tilt floor varied from 0.48 to 0.56, about six minutes ("The first
oscillation's deadline"); the three oscillation moves of 2026-11-21 from the southwest example's
fifth crossing; the rule that a turnaround is uphill on every frame, from its seventh
crossing; the window rule on every frame of an oscillation, from the same crossing,
with the window floor under its tilt and over it; the running loop's frames, from the
same crossing: a turnaround broken off into a walk, and every loop the stage's move
finishes from the run out; the dive recover turn's frames, from the example's sixth
crossing: the dive, the pause, the rollout, the stop, the quickturn and the leave of
every turn the stage's move finishes; those turns again under the ending's metric
script, which has to read the run's phase once Mario runs again after one; and the ending's cases: the squish probe, the mechanics at the edge and on
a landing stop, the air model against the game on the dive recover's frames and on the
frames of a fall, sticks that take Mario in under the pyramid's face among them, the
southwest example through the
stage's rules, the band asked of every dive (`landingBand` at 1, where the committed
config has 0), from that example's last crossing, the rule that a landing after the departure ends
the lineage unless it is on a NUT spot, from that example's leave, the slow leave and
the hover after it, from that example's landing stop, with the air model played beside
the game on those falls' frames, the C-up NUT spot trick, replayed from two movies of
its own, a searched landing on a NUT spot after the departure and a landing on one
chained to the trick, each replayed from a movie of its own with the air model played
beside the game on the fall's frames, the slide to the edge, a dive
held on its slide until it carries Mario off the squish edge, from that example's final
run, the searched run off along the edge from the same run, whose squish cancels leave
at over 16 of speed and are caught after five air frames,
the snake from that example's last crossing, a climb and the turn back onto the downhill
run, which leaves Mario higher above the lava than the plain downhill run after as many
frames,
the crouch slide beside a turnaround, a frame each, from that run, and what a stick,
a stick with Z, a stick held back and a stick with B make of a landing stop's first frame.
Two cases check the movies of the solutions database, from the same example's last
crossing: a squish cancel's movie made from its row by `--export-row`, ending with five
seconds of no input, with a value changed in the row named and no movie written, and
with the solution's velocity over the ground the game's own on the row's last frame; and
the ending run twice in the deterministic mode, both runs keeping the same squish
cancels, with a solution's movie made by `--export-solution` the same file as the one
`--export-row` makes from its row.
The regime, the refusals and the first oscillation in every corner run on
the uscz setup they were measured on, its target normal mirrored into each corner,
whatever setup the config carries) and hands everything after it
to doctest; neither CI nor the framework's suite runs them. A full
run is not a smoke test: 16 threads, hours, and the viewer's window with a tab per stage
and per `dr` pass ("The viewer").

Each stage writes its solutions to `<outputDirectory>/solutions/<stage>.json` (input diffs
plus named metrics). A stage run alone reads its input from the file its input stage wrote
last time, so a long pipeline can be advanced one stage at a time, and a search that needs
more shots continues as a new stage entry of the same type with `input` set to the earlier
one: its solutions become the new run's root blocks. The blocks themselves are never saved
(ROADMAP 4.2), and solutions are written when a stage finishes, so an interrupted stage
writes nothing (a cancellation that exports what was found is a Phase 5 item).

No stage writes a movie (the maintainer, 2026-12-07). Until then a stage with
`"export": true` wrote one for every solution under `<outputDirectory>/m64/<stage>/`. A
config that still names `export` is refused for an unknown key. A squish cancel's movie
is made from the solutions database instead: in the database viewer, or with
`sc_db.py m64` ("The database viewer", "The solutions database"). Both make it from the
squish cancel's row and write it only if the game reaches the row's state. The database
holds the official build's runs only. For a squish cancel of any other run, a local
build's among them, write a solutions file that holds that one solution and give it to
`--export-row` below. No command cuts that file out of a stage's solutions file yet
(ROADMAP 4.44). To find the solution of a squish cancel picked in the viewer, look in the
ending's solutions file for the solution whose `squishFrame`, `marioX`, `marioY` and
`marioZ` are the row's `Frame` and position. Each of the 778 squish-cancel rows of a run
on 2026-11-25 matched one this way. Two solutions can share a frame and a position, and
then both reach that squish cancel.


Scattershot CSVs, the viewer's files for each run and the `error.m64` dump go to
`<outputDirectory>/runs/`, and a stage with a `visualize` block opens the viewer on its CSV
as it is written ("The viewer"). A stage
on the corner (`"resource": "corner"`) first prints which objects its corners were imported
with and at which frame. The committed config puts every stage on the corner, each with
every object, since 2026-10-12. After the search a corner stage checks its solutions: it
replays them on the game, and prints how many the game reproduces, how long that took and
what the game played for it (`replayed on the game: n of m solution(s) match, in t s (the
game played f frames, with s saves and l loads)`). The others are dropped, each with a
line saying how it differed. The solutions share most of their inputs, so the check plays
them as a tree: a frame that several solutions play alike is played once, and the check
goes back, by a load, only to where they part (since 2026-12-08). Played one solution
after another, the check took 668.4 s on an ending that kept 100,000 squish cancels, where
the search took 352 s; as a tree it took 6.6 s on 37,928 squish cancels where it had
taken 290 s (ROADMAP 4.23). A stage can turn it off: with `"replayOnGame": false` it prints
`not replayed on the game` instead (the maintainer, 2026-12-04). The check is on unless a
stage turns it off, and the committed config leaves it on. Without it nothing in the run plays the solutions on the game. The
corner is exact against the game (ROADMAP 4.13), and the solutions database records which
squish cancels were played on the game (`checkedOnGame`, "The solutions database").
An ending stage then works out the bully pushes that cancel each squish (`bully pushes:
...`; ROADMAP 4.31). It replays the solutions on the stage's own resources, a thread for
each: the corners of a stage on the corner, the copies of the game of a stage on the game.
On the frame before the squish it plays every push the squish's geometry admits, and each
solution gets the list of those that cancel the squish, `pushes`, and among its metrics
`pushCount`, `pushShortest` and `pushLongest` (the distances, in units) and
`placementsPlayed`. Each squish is first checked against the search's record. One that
plays another way is a desync, and the run stops with an error (AGENTS.md, hard rule 1).
On the ending above the pushes took 11.3 s on 16 corners. A stage on a corner with the
track platform then prints how many of its squish cancels touch the platform (`track
platform: ...`; "On the track movie"). The stage
summary prints wall time and the frame advances, saves and loads summed over threads, which
are the fixed-workload numbers a performance change has to report (AGENTS.md, hard rule 8).
They count the stage's own resources only: for a corner stage, the corners' work (the
search, the replay check's run on a corner and the pushes), not the replay check's run
on the game, which its own line counts. Then come the slot manager's line: the most savestates and bytes any thread held at once, and the
evictions and pool reuses (what the per-thread memory cap is up against; ROADMAP 3.5), and
where the threads' CPU time went: the resource's own advance, save and load as shares of
the process CPU time over the stage, with the cost of each, and the share outside the
resource, which is the framework, the scripts and the search (docs/performance.md, "Tier D").

Beside its solutions every stage writes its run manifest,
`<outputDirectory>/solutions/<stage>.run.json`. It holds what `scripts/sc_db.py publish`
needs to check the run and make its row in the solutions database ("The solutions
database"). It names the files the run used and wrote, each by its path and its SHA-256:
the executable, the game's DLL (the first copy), the source movie, the config (its whole
text too), the hand-overs the stage read and the solutions it wrote. With them come when
the stage started (UTC) and how long it took, the compiler, the platform and the game's
version, the stage's name, type, start frame and resource, the search's seed, threads and
deterministic mode, its `maxShots` and `maxSolutions`, the setup and the config's target
normal, the least axis difference the crossings behind its solutions were held to
(`minCrossingAxisDiff`: an oscillation stage's own, the input's for a stage whose input is
an oscillation stage, as the ending's is, 0 for none, and `null` for the other stages
and for a setting read from the input),
whether the solutions were replayed on the game (`replayedOnGame`, false for a
stage on the game and for a corner stage with `"replayOnGame": false`) and how many the
replay dropped, whether the pushes were worked out (`pushesStored`), and the frame
advances, saves and loads. Computing the SHA-256s adds a few seconds to a
stage: 6 s for the 2.0 GB solutions file of an 18-minute ending that kept 100,000 squish
cancels (2026-12-03). The official build writes its commit and branch there too, and a
local build `null` for both ("The official build"). A run of a sweep names its sweep and
itself there, `sweep` and `sweepRun`; in any other run both are `null` ("Sweeps"). An ending's
solutions file names its setup too: `setup`, the pyramid's slot, the corner and the squish
edge (`x` or `z`).

**Publishing from the pipeline.** When the config names `scripts/sc_db.py` as `publish`,
as the committed one does, the official build publishes each ending stage's run as soon
as the stage ends (the maintainer, 2026-12-05). It runs `sc_db.py publish <the stage's
run manifest> --yes` and waits for it, so what `publish` prints is in the run's output.
Nothing is sent to that command's input, so it never waits for an answer. `publish` asks
before an upload that would take R2's price over $20 a month, even with `--yes` ("The
solutions database"). From the pipeline nobody answers, so such an upload is not added.
`publish` exits 0 only when the run is in the store, and the run then says so. Otherwise
the run says the stage was not published, and prints the command that publishes it by
hand. When `publish` refused because another publish to the same setup ran at the same
time, running that command is all it takes. The run goes on either way. Once the run is
in the store, `publish` removes the stage's solutions file, `solutions/<stage>.json`:
the store has all of it by then, and no second copy of that size is kept (the maintainer,
2026-12-08; "The solutions database"). The run manifest stays. A stage that was not
published keeps its solutions file, which the command by hand needs. A local build
skips the step and says why: `publish` takes only the official build's runs ("The
official build"). A stage run again only to make a movie (`--export-solution`, as
`sc_db.py m64` runs it) publishes nothing, nor do `--test`, `--dry-run` and
`--export-row`. On Windows the step starts the first `python` on the `PATH`, on Linux the
first `python3`. `sc_db.py` then runs in its own environment. Where that environment does
not exist yet, the first publish makes it, and that needs Python 3.11 or later ("The
solutions database"). It publishes to the store `SC_DB_STORE` names, else to the store on
R2, with the key from your key file ("The solutions database").

`--export-row <file> --out <out.m64>` makes one squish cancel's movie and checks it. The
file is a solutions file with one solution, which `sc_db.py m64` writes from a row of the
database. It plays the source movie to the file's start frame on the config's game,
applies the solution's inputs, and compares the game's state with the solution's metrics,
bit for bit: `squishFrame` with the frame the inputs end on; `marioX`, `marioY`, `marioZ`,
`fSpd`, `ySpeed` and `faceYaw`; and `pyraNormX`, `pyraNormY` and `pyraNormZ` of the pyramid
the file's `setup` names (slot 84 without one). It writes the movie only when every one
of them is the same: the source movie up to the solution's end, with the solution's inputs
in it, then five seconds with no input (150 frames). Without those an emulator that closes
when a movie ends closes on the frame before the squish (the maintainer, 2026-12-12). They
are played on the game too, after the comparison. Otherwise it names each value that
differs, writes nothing and exits 1. `--movie` plays another source movie than the
config's, on the game version its header names. Like `--dry-run` it loads one DLL and runs
the layout check first.

With `--stage <name> --push <n>`, `--export-row` then plays the row's bully pushes and
prints push `n`: its distance and angle of collision, where the bully was written, and
Mario after the push, which the row does not hold. `n` is the push's number in the table
of pushes, as the solution's `pushes` lists it. The stage is the ending the row comes from:
its probe plays the push, with the stage's own settings. Where those name the stage's
input (`input:<metric>`), the input's solutions have to be in the output directory, as for
`--stage`. A push that does not cancel the row's squish exits 1, and the message lists the
pushes that do. `sc_db.py m64 --push` runs it with the run's own config and hand-overs
("The solutions database").

`--stage <name> --export-solution <n> --out <out.m64>` runs the stage as `--stage` does,
then makes the movie of its solution `n` and checks it as `--export-row` checks a row.
Solutions are counted from 0, in the order of the solutions file the stage wrote. It is
how a row's movie is made when its run stored no inputs: the run is made again with the
same build, config and seed, and a deterministic run finds the same squish cancels in the
same order ("The solutions database"). So the stage has to be an ending in the
deterministic mode, and `--export-solution` refuses any other before the search starts. A
solution past the last one writes nothing and exits 1.

What an ending's squish cancels cover is read from its solutions file (ROADMAP 4.27):

```
python scripts/ending_coverage.py analysis/solutions/ending.json
```

That works for a run that was not published, a local build's among them. A published
run's solutions file is removed ("Publishing from the pipeline"), and what such a run
covers is read from the database, with `sc_db.py sql` or in the database viewer.

It prints, for Mario on the frame before the squish, the range of his facing (from straight
off the squish edge), his speed, his place along and outside the edge and his height above
the lava, the normals at the squish, and how many frames of tilt each squish cancel had to
spare: the frames after the squish on which the side under the edge would still have been
steep. Nearly every squish cancel has none: it came on the last frame the tilt allowed, so
nothing in its leave or its fall could have taken a frame longer. It
also counts cells, one for each combination of those in coarse steps, and given several
files of one setup it says what share of all their cells each run has. It counts the
squish cancels and their lineages by approach, and beside each count those that had a
frame of tilt to spare and those that ended in a ceiling stop, with no speed at the
squish (`ceilingStop` in the solution; ROADMAP 4.34). An approach that came after a boost
has "boosted" before its name (`boosted` in the solution; ROADMAP 4.33). From the bully
pushes each solution lists (ROADMAP 4.31) it counts how many pushes each squish cancel has,
how many units lie between its shortest push and its longest, which is the room it leaves
the bully, the squish cancels whose pushes all lie within a unit, and how wide the angles
of collision are at the shortest push and at the longest; and by approach, the pushes
each and the room on average. The stage writes what the script reads with every solution
(`edgeFacing`, `edgeAlong`, `edgeOutside`, `heightAboveLava`, `framesToSpare`,
`ceilingStop`, `pushes`, `pushShortest`, `pushLongest`, and Mario's position, facing and
vertical speed as the game has them); `--help` says how files from before 2026-11-23 are
read.

A debugging loop need not start from scratch (the maintainer, 2026-10-06): `"start"` at
the config's top level, or `--start` on the command line, names the stage a full run
begins at; the stages before it are skipped and the first one run reads its input from
the solutions file its input stage wrote, an error when that file is missing. As
`<stage>:<n>` it begins the oscillation stage at its oscillation `n`, from the roots that
stage's pass `n - 1` carried, which every pass writes to
`<outputDirectory>/solutions/<stage>.oscillation<n>.json` as it ends (the leg is
oscillation 0, and a pass file holds the yields of the passes before it). Beside it every
pass writes `<stage>.oscillation<n>.pool.json`, its whole pool before the hand-over
trims it, from which the rewind below takes the solutions that meet the last pass's exit
rules (the tilt `minXzSum`, the step parity) when a later pass finds nothing. The rewind
reads only the passes of its own stage. A stage that continues another's oscillations
(`dr-final`) begins after the input's latest, so it has no earlier pass to take solutions
from, and a pool file under its name that an earlier run left is not read. `--stage` still
runs one stage alone; a pass in `start` applies to that stage when it is the one run.

**Sweeps.** A sweep runs the whole pipeline once for each tilt in a list, one run after
another (ROADMAP 4.6). With a list of axis differences as well, it runs each tilt once
for each difference. It is for finding out which tilts and differences give squish
cancels. Without it, each of them is a config edited by hand. The config's `"sweep"`
block describes it ("Configuration"), and its `"enabled"` chooses between the two modes:
`false`, as in the committed config, makes the single run the rest of the config
describes, and `true` makes the sweep. Nothing else in the config changes between the
two.

```json
"sweep": {
	"enabled": true,
	"name": "tilt",
	"minTilt": 0.61, "maxTilt": 0.69,
	"spacing": 0.005,
	"windows": { "dr": -0.02, "dr-final": 0 },
	"minAxisDiff": 0.35, "maxAxisDiff": 0.39,
	"axisDiffs": { "dr-final": 0 },
	"skipUnderLava": 20
}
```

That block makes 48 runs: the 16 tilts from 0.613 to 0.688, 0.005 apart, and at each
tilt the axis differences 0.35, 0.37 and 0.39.

What a run of a sweep changes is the tilt, and with a list of differences the axis
difference. Everything else stays the config's:

- The sweep's **tilts** are those from `minTilt` to `maxTilt`, both included, that a run
  can test (the maintainer, 2026-12-15). A crossing's tilt is the target normal's own tilt
  plus a multiple of 0.02. So under the config's target normal a crossing can have only
  those tilts: the **target tilts**. The committed target has a tilt of 0.558174578, so
  0.618174578, 0.638174578 and 0.658174578 are target tilts. Without a `spacing` the
  sweep makes a run at each target tilt in the range.
- With a `spacing` the sweep also runs the tilts that are a multiple of the spacing away
  from a target tilt, up to halfway to the next target tilt. A spacing of 0.005 gives
  0.633, 0.638, 0.643 and 0.648 for the target tilt 0.638: the tilt 0.005 below it, the
  target tilt itself, and the tilts 0.005 and 0.01 above it. The last is halfway to the
  next target tilt, 0.658: its run is made from 0.638 with the tilt raised, not from
  0.658 with the tilt lowered. Such a tilt needs another target normal, so the run moves
  both of the config's `targetNx` and `targetNz` by half the difference, away from 0 for
  a higher tilt (the maintainer, 2026-12-08). The
  difference between the two axes stays as it is, and with it the axis differences a
  crossing can have (the item on axis differences below), so a difference setting asks
  for the same crossings at every tilt. A stage with a target normal of its own in its
  `args` is refused, since it would not follow the moved one.
- **One tilt alone** is a range that holds that tilt and no other, such as 0.635 to 0.64
  for 0.638174578. The tilt itself as both `minTilt` and `maxTilt` does the same, written
  with its nine decimals. A range that holds no tilt a run can test is refused, and the
  message names the nearest such tilt below it and above it: with a spacing of 0.005,
  0.63 to 0.63 is refused with 0.628174578 and 0.633174578. So no run is made at a tilt
  that was not asked for. `bitfs-turn --list` prints a range's tilts and runs nothing.
- A run's **window** is 0.02 of tilt wide, with the run's tilt in its middle: from 0.01
  under the tilt to 0.01 over it. It holds the run's tilt and no other tilt that a
  crossing of the run can have. In a run, each oscillation stage that the block's
  `windows` names gets the run's window: `startXzSum` and `minXzSum` at the window's
  floor plus the stage's offset, and `maxExitXzSum` 0.02 above that. With
  `"windows": { "dr": -0.02, "dr-final": 0 }` and the tilt 0.638174578, `dr-final` has
  0.628174578 to 0.648174578 and `dr` 0.608174578 to 0.628174578. A fixer named there
  gets its `minXzSum` the same way. A stage that is not named keeps its own settings in
  every run. An offset of 0.01, or of 0.01 plus a multiple of 0.02, is refused. It would
  put an end of the stage's window on a tilt a crossing can have. A stage compares the
  tilt with the window's ends, and right at an end that comparison could go either way.
- With `minAxisDiff`, `maxAxisDiff` and `axisDiffs` the sweep runs each tilt at several
  **axis differences**, from `minAxisDiff` to `maxAxisDiff` in steps of 0.02, the lowest
  first. A crossing's axis difference is how far apart |nX| and |nZ| are, and an
  oscillation stage keeps only the crossings whose difference is at least its
  `minCrossingAxisDiff`. Each stage that `axisDiffs` names gets the run's difference plus
  its offset there. The steps are 0.02 because each axis of the normal steps 0.01 on every
  frame, so the difference at a crossing moves 0.02 at a time, as the tilt does. Under the
  committed target normal a crossing can have 0.008246256 plus a multiple of 0.02 where
  |nZ| is the larger axis, and 0.011753744 plus a multiple of 0.02 where |nX| is. A
  setting asks for the first of these at or above it: 0.39 asks 0.408246256 of
  `dr-final`, whose crossings have |nZ| the larger. A setting that is one of these values
  is refused, for the reason an offset that puts a window's end on a tilt is. The sweep
  does not touch a stage's `oneCell`: with it off, as in the committed `dr-final`, a
  run's hand-overs have the run's difference or a higher one.
- With `skipUnderLava` the sweep **skips the runs that cannot hand over above the lava**.
  A crossing happens near the equilibrium point of its normal: the spot where the pyramid
  would stop tilting if Mario stood there (the glossary in AGENTS.md). A stage's window
  fixes the tilt of its crossings, and its `minCrossingAxisDiff` their least difference.
  Together they give the normal's x and z, so the height of the pyramid's top at that
  point is known before the run: 346 + 307 / ny - 500 / ny² above the lava, where ny is
  the normal's y.
  It is lower for a higher tilt and for a higher difference, so the least difference gives
  the highest crossing the stage could make. The check takes the least difference a
  crossing can have at or above the setting, either way round. For `dr-final`'s 0.39 that
  is 0.391753744, where its crossings have 0.408246256, so its height is about 5 units
  above that of the stage's own crossings. When the height is more than `skipUnderLava`
  units under the lava, the run is skipped. Mario is not exactly at the point's height
  when he crosses: in the sweep of 2026-12-08 he was from 47 units below it to 16.5 above
  it on the frames just after a crossing. So the committed 20 skips only runs whose
  crossings would all be under the lava, and 0 skips every run whose point is under the
  lava at all. In that sweep `dr-final` handed over crossings only where the point was
  6.6 or more above the lava, and none where it was 2.7 or less. Only an oscillation stage
  that the block's `windows` names and that continues another oscillation stage is
  checked: `dr-final` in the committed config. A stage that starts from the fixer, as
  `dr` does, can hand over its first crossing when a later pass finds nothing, and the
  first crossing has no difference rule. A stage that reads its difference or its pyramid
  from its input when it starts is not checked either. A skipped run keeps its number,
  and its folder has its config, so it can still be made by hand.

`bitfs-turn --list` and `--dry-run` print the sweep's runs, a line each, and run none.
They print them for a sweep that is not enabled too, so the runs can be looked at before
the sweep is turned on:

```
sweep "tilt" (not enabled: bitfs-turn makes the single run of the stages above): 4 run(s) of the pipeline, at the tilts from 0.63 to 0.65 that a run can test: the target tilts, 0.02 apart, and the tilts 0.005 apart from each, both axes of the target normal moved by half the difference for those; a stage's window is 0.02 of tilt wide, around the run's tilt for an offset of 0; at each tilt, the axis differences 0.39 to 0.39, 0.02 apart (a crossing can have 0.0082 plus a multiple of 0.02 where |nZ| is the larger axis, 0.0118 plus one where |nX| is); a run is skipped where the equilibrium point of a stage's highest hand-over is more than 20 under the lava: 0 run(s) here
  01-t0.6332-d0.39: tilt 0.633174578, the target tilt 0.638174578 -0.005; target normal (-0.362464161, -0.190710417); dr 0.603174578 to 0.623174578; dr-final 0.623174578 to 0.643174578; dr-final axis difference 0.39; dr-final's highest hand-over (tilt 0.633174578, difference 0.391753744) 15.4 above the lava
  02-t0.6382-d0.39: tilt 0.638174578, a target tilt; target normal (-0.364964161, -0.193210417); dr 0.608174578 to 0.628174578; dr-final 0.628174578 to 0.648174578; dr-final axis difference 0.39; dr-final's highest hand-over (tilt 0.638174578, difference 0.391753744) 13.1 above the lava
  03-t0.6432-d0.39: tilt 0.643174578, the target tilt 0.638174578 +0.005; target normal (-0.367464161, -0.195710417); dr 0.613174578 to 0.633174578; dr-final 0.633174578 to 0.653174578; dr-final axis difference 0.39; dr-final's highest hand-over (tilt 0.643174578, difference 0.391753744) 10.8 above the lava
  04-t0.6482-d0.39: tilt 0.648174578, the target tilt 0.638174578 +0.01; target normal (-0.369964161, -0.198210417); dr 0.618174578 to 0.638174578; dr-final 0.638174578 to 0.658174578; dr-final axis difference 0.39; dr-final's highest hand-over (tilt 0.648174578, difference 0.391753744) 8.5 above the lava
```

That is the committed config's sweep. A run's name is its number and its tilt, and with
a list of differences its difference. A stage's two numbers are its window in that run.
A run the lava check skips has `: skipped` at the end of its line, as in this line of a
sweep over the tilts from 0.58 to 0.76:

```
  25-t0.7032-d0.39: tilt 0.703174578, the target tilt 0.698174578 +0.005; target normal (-0.367464161, -0.195710417); dr 0.673174578 to 0.693174578; dr-final 0.693174578 to 0.713174578; dr-final axis difference 0.39; dr-final's highest hand-over (tilt 0.703174578, difference 0.391753744) 20.2 under the lava: skipped
```

Each run is a process of its own: `bitfs-turn` starts itself again on a config written
for that run. So a run is exactly what `bitfs-turn --config <run>/config.json` makes by
hand, a run that crashes does not take the sweep with it, and a run that finds nothing
does not stop the sweep. The sweep's files are in one folder,
`<outputDirectory>/sweeps/<name>-<the time it started, UTC>/`:

- `sweep.json`: the sweep's settings and a row for each run: its tilt, the target tilt
  nearest to it (`targetTilt`), its target normal, each named stage's floor
  (`floors`), its axis difference and each named stage's
  (`axisDiff`, `axisDiffs`), the highest hand-over of each stage the lava check measured
  (`highestHandOvers`: its tilt, its difference and its height above the lava), its
  status (`pending`, `running`, `done`, `stopped` by Ctrl+C, or `skipped` by the lava
  check), its exit code, its seconds, the solutions each stage kept, whether its ending
  was published, and the paths of its config and log. A stopped run has its seconds up
  to the stop and no exit code. The file is written again after every run, so it is
  there for a sweep that is still running or was cut short.
- `<run>/config.json`: the run's config. It is the sweep's config with the run's tilt
  and difference written into it, no `sweep` block, and a `sweepRun` block that names
  the sweep and the run. It has no `outputDirectory`: a config with `sweepRun` writes
  into the folder its file is in, so a run's folder can be moved or copied whole and
  still works. A skipped run's folder has its config and nothing else. Its
  `baseDirectory` is the only folder of the machine it names, and the solutions database
  leaves that one out of the config it stores. Every run's config is written before the
  first run starts.
- `<run>/log.txt`: everything the run printed, errors included. The sweep prints the same
  lines as they come.
- `<run>/solutions/` and `<run>/runs/`: what any run writes ("Running the pipeline"
  above): each stage's solutions, pass files and run manifest, and the CSVs. A run whose
  ending was published has no `solutions/ending.json`: `publish` removes it once the
  store has it ("Publishing from the pipeline"). Its `ending.run.json` stays, with the
  count.

After each run the sweep prints one line, and at its end a table: a row for each run, a
column for each stage's solutions, whether the ending was published, the exit code and
the seconds. A `-` under a stage means the run did not get that far:

```
sweep e2e-20261216-011720: 2 run(s) in 502 s
  run                are-fix        dr  dr-final    ending  published  exit code  seconds
  01-t0.6382-d0.39         1       184        30      5690          -          0      267
  02-t0.6432-d0.39         1       204         1         0          -          1      235
1 of 2 run(s) came through every stage with solutions. ...
```

That table is from a local build, on a copy of the committed config with a range of two
tilts and each ending cut to 30,000 shots (2026-12-15). The copy had no `publish` line,
so no run said whether it was published, and that column has `-`. With the line, a
local build's runs have `no` there. A run in which a stage finds nothing has `0` under
that stage, `-` under the stages after it and under `published`, and the exit code 1.
Run 02 is one: its ending found nothing.

A run the lava check skipped has `-` under every stage, under `published` and under
`seconds`, and `skipped` under `exit code`. The line under the table counts the skipped
runs apart from the others.

A run that Ctrl+C stopped has `stopped` under `exit code`, and its seconds up to the
stop. It has the counts of the stages it finished, and `-` under the stage it was on and
the stages after it. The runs after it were not started: they have `pending` under
`exit code` and `-` everywhere else. A line under the table says that Ctrl+C stopped the
sweep, and how many runs were not started.

The exit code is the run's own: 0 when every stage gave solutions, 1 when a stage gave
none, anything else an error. The sweep itself exits 0 when at least one run exited 0.

To look into one run, read its `log.txt` first. Then work on it with its own config:
`bitfs-turn --config <run>/config.json --stage dr-final` runs one of its stages again
from the solutions in its folder, and `--start` begins it at a stage or a pass. With the
sweep enabled, `--stage`, `--start` and `--export-solution` are refused on the sweep's
config, since each asks for one run. A config with a `start` is refused for a sweep too.

Every run publishes its ending as a single run does ("Publishing from the pipeline"):
the official build runs `sc_db.py publish` as the run's ending stage ends, and a local
build skips it. The run's manifests name the sweep and the run (`sweep`, `sweepRun`),
and the database's `runs` table has both, so the squish cancels of one sweep, or of one
tilt of it, can be queried together. The table also has the axis difference of the
stage that made the ending's hand-overs (`minCrossingAxisDiff`), in a sweep's runs and
in any other. In DuckDB, or in the database viewer's query box:

```sql
SELECT r.sweepRun, r.targetNx, r.targetNz, r.minCrossingAxisDiff, count(*) AS squishCancels
FROM squish_cancels s JOIN runs r USING (run)
WHERE r.sweep = 'tilt-20261208-201500'
GROUP BY ALL ORDER BY 1;
```

A run that was not published has `no` in the sweep's table, and its log has the command
that publishes it by hand. The sweep does not try a refused publish again.

Four things to know:

- A stage saves its solutions and writes its run manifest only when it ends, and an
  ending is published only then. So when a run is stopped, the stages it finished keep
  everything they wrote. The stage it was on writes no solutions file and no run
  manifest: its solutions are lost, however many it had found, and an ending stage that
  is stopped is not published. Its CSV under `runs/` stays, and an oscillation stage
  keeps the files of the passes it finished, from which `--start` can go on ("Running
  the pipeline"). To end a stage sooner, give it fewer shots in the config: the ending's
  `maxShots`, or an oscillation stage's `firstShots`, `shots` and `lastShots`. Stopping
  a search and keeping what it found is planned (ROADMAP Phase 5, "A cancellation
  handler that exports solutions").
- A stage with a `visualize` block opens its tab in the viewer in every run, with the
  run's name before the tab's title. A long sweep makes many tabs: close them as it goes,
  or take the `visualize` blocks out of the sweep's config.
- A run's ordinary output reaches `log.txt` when a stage ends and when the run's output
  buffer fills. Errors are written at once. So the log of a run that was killed can lack
  the last lines the run printed.
- A sweep that is stopped is not picked up again: a new start makes every run again, in
  a new folder. The runs that finished keep their folders, and those that were published
  stay in the database. Ctrl+C in the sweep's console stops the run it is on and the
  sweep. The sweep waits for that run to end, records it as `stopped` in `sweep.json`,
  starts no other run, and prints its table. Ctrl+Break does the same. If the run does
  not end after the first Ctrl+C, a second one ends the sweep at once. Closing the
  console window also ends the sweep and the run at once. In both cases `sweep.json`
  still calls the run `running`. Ending only the sweep's own process another way, as the
  Task Manager does, leaves that run going on Windows: it finishes by itself, and the
  official build publishes it. Its `log.txt` stops where the sweep ended, since the sweep
  writes the log, and `sweep.json` still calls the run `running`.

# Configuration

One JSON file. Relative paths resolve against the file's own directory, unless the file has
`"baseDirectory"` (the build sets it in the copy next to the executable). Keys starting with
`_` are comments; any other unknown key is an error, with the location in the message.

```json
{
	"resources": { "dllDirectory": "../../res", "dllPattern": "sm64_{version}_{}.dll", "threads": 16, "saveMode": "fixed" },
	"m64": "../../res/source.m64",
	"outputDirectory": "../../analysis",
	"visualizer": "../../analysis/visualizer.py",
	"publish": "../../scripts/sc_db.py",
	"visualize": { "view": { "x": -715, "y": -1945, "width": 900, "height": 900 } },
	"scattershot": { "maxShots": 3000, "maxSolutions": 100, "seed": 6, "deterministic": false, "...": "any Configuration field" },
	"targetNx": -0.1792, "targetNz": 0.3929998875,
	"stages": [
		{
			"name": "are-fix", "type": "are-fixer", "startFrame": 3250,
			"args": { "tolerance": 0, "quadrant": 4, "minXzSum": 0.5 }
		},
		{
			"name": "dr", "type": "dr-oscillations", "startFrame": 3250, "input": "are-fix",
			"scattershot": { "maxSolutions": 100, "csvSamplePeriod": 10 },
			"args": { "equilibriumFrame": "input:handoverFrame", "quadrant": 4, "platform": 84,
			          "maxOscillations": 5,
			          "normalSpecs": { "startXzSum": 0.6, "minXzSum": 0.69, "minAxis": 0.05, "...": "see config.json" } },
			"select": { "sortBy": ["fSpd"], "take": 10 },
			"visualize": { "filters": [{ "column": "MarioFSpd", "max": 8 }] }
		}
	]
}
```

- `resources`: the DLL directory and file pattern (`{version}` becomes the game the movie's
  header names, `jp` or `us`, so the DLLs follow the movie; `{}` the thread index, one copy
  per thread), the thread count, the save mode (`saveMode`: `full`, `fixed` or `dirty`;
  `dirty` when absent, `fixed` in the committed config because it measures faster for this
  search; docs/libsm64.md, "Savestates"), `costModel` (default
  true; false disables the replay-versus-load cost model so a run is timing-independent,
  for diagnosis), and `savestateBudgetMB` (default 8192), the process budget for savestate
  memory: a resource subtracts its limit from the balance when it is created, whether it
  ever uses it or not, or fails if the balance is too low. The pipeline gives each thread's
  game resource an equal share of the budget, less what the corners of a corner stage
  take. The default is what one thread alone was allowed before the budget
  existed; the BitFS stages hold at most 27 savestates per thread (38 MB of `fixed`
  slices), and the stage summary's slot line shows the high-water mark and any eviction.
- `scattershot`: defaults for every stage, in the field names of `Configuration`
  (`pelletMaxScripts`, `pelletMaxFrameDistance`, `maxBlocks`, `maxShots`, `pelletsPerShot`,
  `shotsPerUpdate`, `startFromRootEveryNShots`, `maxConsecutiveFailedPellets`,
  `maxSolutions`, `seed`, `fitnessTieGoesToNewBlock`, `deterministic`, `csvSamplePeriod`).
  A stage's own `scattershot` object overrides them. `csvSamplePeriod` decides the stage's
  CSV (the maintainer, 2026-12-09): a period n writes every nth new block of the search and
  every row the stage forces into it, 0 the forced rows alone, and a period below 0, the
  default, no CSV.
- `objects`: the corner resource's objects, for every stage that runs on the corner
  (`"resource": "corner"`, below): any of `pyramid`, `otherPyramid`, `trackPlatform` and
  `bully`, `[]` for Mario alone. They are stated once here because the stages of one
  pipeline want the same ones (the maintainer, 2026-11-24), so a change of them is one
  line. A stage that names its own `objects` has that list instead of this one, whole. A
  corner stage with no list, here or its own, is an error. With `trackPlatform` in the
  list the corner has the track platform and moves it as the game does once Mario has
  started it. It also records Mario's contacts with the platform, which an ending's
  squish cancels then carry ("On the track movie").
- `targetEdge`: the squish edge the setup targets, `"x"` or `"z"`: the axis the edge runs
  along (uscx, uscz). It is stated once here (the maintainer, 2026-11-24) and is the only
  setting that differs between the two ("Targeting the other edge"). The oscillation
  stages name a crossing's direction by it: `"far"` is the crossing that runs toward the
  corner the squish edge is at. The ending takes its edge from it, and its corner from the
  corner its input's oscillations ran in. A config with no `targetEdge` has `"far"` toward
  the next corner in the order 1, 2, 3, 4, 1, and its ending names its own `targetEdge`
  and `targetQuadrant`.
- `targetNx`, `targetNz`: the setup's target normal, the pyramid's normal the squish
  cancel needs. It is stated once here (the maintainer, 2026-12-01) for the fixer and the
  oscillation stages: the fixer sets the adjusted remainder error against it, and the
  oscillations conserve that error. The two keys come together. A stage that names its
  own `targetNx` and `targetNz` in its `args` has those instead; a stage with a target in
  neither place is an error. The ending does not read these. Its own `targetNx` and
  `targetNz` are optional and pin the normal on the squish frame; without them a squish
  cancel at any normal on the hand-over's lattice counts.
- `start`: optional, the stage a full run begins at, or `<stage>:<n>` for an oscillation
  pass of the `dr` stage, from the cached solutions, which must exist ("Running the
  pipeline"); `--start` on the command line overrides it.
- `sweep`: optional, a sweep of whole runs over a list of tilts, and optionally of axis
  differences ("Sweeps"). `enabled` (required) chooses the mode: `true` runs the sweep,
  `false` the single run, and the block is checked either way. `name` is the start of the
  sweep's folder name, so it has no space and none of the characters a file name cannot
  have. `minTilt` and `maxTilt` are the lowest and the highest tilt a run tests, both
  included; the same value twice asks for that one tilt. The runs are made at the target
  tilts in that range, which are the target normal's own tilt plus a multiple of 0.02.
  `spacing` adds the tilts that far apart from each target tilt, up to halfway to the
  next; 0 or absent runs the target tilts alone. A run at a tilt other than a target tilt
  moves both axes of the target normal by half the difference. A range with no such tilt
  in it is refused. `windows` lists the stages whose tilt settings follow a run's window,
  which goes from 0.01 under the run's tilt to 0.01 over it, each with its offset from
  the window's floor: `dr-oscillations` stages and `are-fixer` stages, at least one. An
  offset of 0.01 plus a multiple of 0.02 is refused. `minAxisDiff` and `maxAxisDiff` are
  the lowest and the highest axis difference, 0.02 apart, from 0 to under 1, and
  `axisDiffs` lists the stages whose `minCrossingAxisDiff` follows a run's difference,
  each with its offset from it: `dr-oscillations` stages, at least one. The three come
  together or not at all; without them every run keeps the stages' own differences.
  `skipUnderLava`, optional, is the number of units under the lava at which the lava
  check skips a run; without it every run is made. A sweep needs the top level's
  `targetNx` and `targetNz`, and no `start`. A block that still names `axis`, the setting
  that chose the one axis a run moved until 2026-12-08, is refused for an unknown key. A
  block that names `minWindow` or `maxWindow` is refused with what to write. Until
  2026-12-15 those two were the floors of the lowest and the highest of a row of windows
  0.02 wide. The tilts that `minWindow` w and `maxWindow` W gave are those of `minTilt` w
  and `maxTilt` W + 0.02.
- `sweepRun`: written by a sweep into each run's config, never by hand: `sweep` and
  `run`, the names the run's manifests carry, and `tilt` and, in a sweep with axis
  differences, `axisDiff` for the reader. A run's config written before 2026-12-15 also
  has `window`, the floor of its window then, which is still allowed. A config has
  `sweepRun` or an enabled `sweep`, not both. A config with `sweepRun` and no
  `outputDirectory` writes into the folder the config file is in.
- `visualizer`: the viewer's path (`analysis/visualizer.py`), which a stage's `visualize`
  needs ("The viewer"). `visualize` at the top level holds defaults for every stage's
  block, overridden key by key by the stage's own; it enables nothing on its own. The
  committed one fixes a 900-by-900 window on the pyramid and names `MarioAction`
  categorical; the `dr` stage's own list adds `Oscillation`, `Crossing` and `Phase`.
- `publish`: optional, the path of `scripts/sc_db.py`. With it, the official build
  publishes each ending stage's run to the solutions database as soon as the stage ends
  ("Publishing from the pipeline"). The committed config has it; a local build skips it.
- A stage has a unique `name`, a `type` (`bitfs-turn --list`), a `startFrame`, optionally its
  own `m64`, an `input` (the name of an earlier stage), `args` for the stage type, a `select`
  applied to its output, a `resource` (`game`, the default: the DLL, one copy per
  thread; or `corner`: the BitFS corner of ROADMAP 4.13, one per thread, each imported from
  the game `lead` frames before the stage's start frame (default 16: the stage's scripts
  look a few frames back, the tilt target 12, and a corner cannot go before the frame it
  was imported at), with the top level's `objects`, or with its own list where it names
  one; a corner stage's solutions are
  replayed on the game afterwards, and only those that match are kept, the stage's
  summary saying how many), `replayOnGame` (a corner stage's, like `objects` and `lead`:
  `false` skips that replay; `true` unless set), and a `visualize` block that opens the
  viewer on the
  stage's CSV: `title` (the stage's name unless given), `interpreter` (`pythonw` on Windows,
  `python3` elsewhere), the plot's columns `x`, `y`, `angle` and `speed` (`MarioZ`,
  `MarioX`, `MarioFYaw` and `MarioFSpd` unless named, as the committed config leaves
  them; the viewer draws `y` across and `x` down, "The viewer"; `angle` and `speed` are
  what the viewer's Facing button draws, and its Velocity
  button draws Mario's velocity over the ground in their place, "The viewer"), its bin
  sizes `binX`, `binY`, `binAngle` and
  `binSpeed` (0.1, 0.1, 16, 0.1), `filters` (`[{ "column", "min", "max" }]`, either bound
  optional), `categorical` (a list of column names: the columns the viewer's filter panel
  offers by value, a checkbox each; every other column is a range; a name the CSV lacks is
  an error in the viewer, as a filter's is, so a stage whose CSV lacks a column named at
  the top level names its own list), `view` (`{ "x", "y", "width", "height" }`: a fixed window of the plot's units
  centered on x, y, `width` units along the `x` column and `height` along the `y` column,
  drawn square to its units. A tab shows it when it opens, and again at
  every redraw while the viewer's Autoscale box is ticked; without a `view` the plot
  follows its data in the same way). An empty block takes every default; only a
  stage with a `csvSamplePeriod` of 0 or more has a CSV to show (`scattershot` above).
- Numeric `args` accept a number or `"input:<metric>"`, which takes that metric from the
  first solution of the input stage (for example the equilibrium frame the tilt search found).
  The argument names of each type are checked in `Stages.cpp`; an unknown one is an error.
  Comments are allowed anywhere in the file (`//` to the end of the line, or `/* */`;
  the loader ignores them, and the build's copy keeps them), and a key starting with `_`
  is ignored too. The committed config's comments are short (the maintainer,
  2026-12-15): each is one line, on its setting's line, and says what the setting is and
  the values it takes. The limit is 100 characters, the number chosen when the comments
  were cut down that day. A stage's comment is on the line that opens the stage. The
  committed config has no `_comment` key since that day. The measurements and the
  reasons are not in the config. This section has them for the fixer and the
  oscillation stages. The comments on `BitfsScEndingArgs`
  (`tasfw-scripts/inc/Scattershot_BitfsScEnding.hpp`) have them for the ending's
  settings and moves. The roadmap items a comment names have the rest. A move's weight
  that a config does not name has the default its comment there gives: 1 for most, and
  0, off, for three. Those are `moves.boost` (ROADMAP 4.33), `moves.snake` (ROADMAP
  4.53) and `moves.airNutSpot`, the landing on a NUT spot searched in the fall (ROADMAP
  4.56). The committed config names every weight: the boost at 0, the other two at 1.
- The `dr-oscillations` stage names the setup it works toward (ROADMAP 4.6): `platform`,
  the tilting pyramid's object slot (84, the one the movie's dive lands on, or 83;
  `BitFsObjects.hpp`, verified at start-up), `quadrant`, the corner as the signs of the
  normal's x and z there (1: +x +z, 2: +x -z, 3: -x -z, 4: -x +z), and in `normalSpecs`
  the tilt (`|nX| + |nZ|`) from which the oscillation's regime holds, `startXzSum`
  (`minXzSum`, the low end of the exit window, by default; it may be lower, never
  higher). The stage's rule for the tilt is three floors, judged on every frame after the
  leg. Once the tilt has been at `startXzSum` it may not fall below it. It may never fall
  more than `maxDropBelowRest` below the rest's own, 0.05 when absent; where `startXzSum`
  is lower than the rest's tilt less that, the tilt may fall as far as `startXzSum`, so
  the floor is the lower of the two, and since the tilt moves in steps of 0.02 from the
  rest's, 0.05 allows two steps down and 0.07 three. And below `startXzSum`, once it has
  begun to climb, it may be at most one shift, 0.02, under its highest yet. With
  `tiltRule` at `"window"` (`"floors"` when absent) the stage has the window rule in the
  floors' place, as the committed `dr-final` does (the maintainer, 2026-12-01; ROADMAP
  4.35). `startXzSum` is then the window floor: on every frame a tilt below it may not go
  down, and a tilt at or above it may not go below it. The floors compare a state with
  the tilt its lineage had earlier, and from roots that `dr` had brought down from the
  fixer's hand-over they refused every state of `dr-final` on its first frame. The
  window rule compares a frame only with the frame before it and with the floor, so it
  holds whether the stage's roots are below its window, in it or above it. It does not
  read `maxDropBelowRest`. (The first pass runs the swing's first leg from the rest,
  which keeps the rest's own tilt, and the swings' ends build it up.) Also in
  `normalSpecs`: the
  old lineup's handover, `handoverXzSum` (0, none; above the rest's own tilt the first pass
  is the old lineup instead, random sticks with the leg and the corner run mixed in,
  running the tilt up to it and handing over there with speed and leads, which is rare, 3
  in 10,000 shots from the 0.573 rest at 0.69, but whose oscillation then comes easily;
  from a low rest, the fixer's `minXzSum` 0.3, the lineup to 0.5 or 0.6 is quick, 100 in
  about 40 shots, and the oscillation follows it under a 0.67 floor when the stage's
  `maxSolutions` lets the lineup pass keep hundreds of lineups rather than the first
  hundred, whose roots are alike; ROADMAP 4.6), the tilt the last pass's
  solutions must have at their crossing, `minXzSum`, the tilt they may not exceed there,
  `maxExitXzSum` (0.63 in the committed `dr` stage and 0.67 in its `dr-final`; 2 asks
  none; it bounds a stage's hand-overs, so that the next stage starts from hand-overs
  alike in tilt), and how far
  into the corner's
  quadrant each axis of the normal must stay, `minAxis` (0.05 in the committed config: the
  fixer's lattice steps reversibly down to its `farNormal` past the origin, and a floor at
  its `minNormal`, 0.13, leaves the first swing too few frames; without a floor the search
  roams the platform instead of swinging; lowering it to 0.02 or 0 changes nothing, since
  what ends the first swing's slow populations is the lava under the sinking +z end, a
  race the search wins about one time in two, which is where the stage's runs still part,
  ROADMAP 4.6); the ceiling the tilt of a solution carried into a next pass may not
  exceed, `maxXzSum` (2 in the committed config, none: past the lava's limit a root
  cannot be continued, a solution that is not one by the maintainer's rule, and roots at
  0.753 gave the next pass nothing where 0.71 gave 100 to 583, but a ceiling of 0.733
  starved the fourth and fifth passes instead, since the sum climbs about 0.02 an
  oscillation, 1 run in 3 through against about 17 in 20 without; the last pass's
  solutions are exempt either way, being the next stage's to judge, and have their own
  ceiling, `maxExitXzSum`); the least height
  above the lava a turnaround begun from a solution's frame would end at,
  `minEndClearance` (20 in the committed config: the ceiling's precise form, since what
  fails at a sinking end is the floor under the turnaround, not the sum; the run of
  2026-10-06 lost its third pass to roots at -20 to +3 here, where the pass before it
  turned 23 to 75 above); and the least height
  of Mario over the lava a state may have, `minLavaClearance` (0 in the committed config,
  none: lower, on a sinking end, the surface is under him before the swing can leave it,
  which is how the first swing's slow populations die, but at 20 the first oscillation
  came 7 runs in 14, no more often than without, so the rule prunes drowning states
  without steering the search to the lineage that leaves); and how far the first swing
  may fall back from the leg's end along the way to its target before the state is
  refused, `maxRetreat` (absent in the committed config, no limit): the leg ends on the
  sinking end, downhill is toward it, and the search shoots every block alike, so a
  population that runs on there fills the table, drowns, and starves the lineage that
  turned, and the rule refuses those states from their first frame; measured on 16
  sequential runs a setting it does not move the first oscillation (8 full and 3 thin
  of 16 without, 8 and 1 at 90; 60 cuts the turnaround's own overshoot of up to 90
  units, 3 of 16), so the table it starves the search of is not what the lineage that
  leaves was missing; the forward speed at which the leg from the rest ends and the first
  swing begins, `legExitSpeed` (22.5 in the committed config since 2026-12-03, 17.5 before; 16, the game's turnaround threshold, by
  default; it is the least speed the first oscillation may turn around at, and a higher
  value leaves the first oscillation fewer frames, too few from most hand-overs at 27.5, "The first
  oscillation's deadline" below): the census of 2026-10-04 inside the first-oscillation pass found
  that the swing crosses only when it reverses within a frame or two of the leg's end, an
  uphill frame that costs about a unit of speed and then the turnaround the game refuses
  under 16, before the lead-steered run carries Mario out to the +x side where no crossing
  comes before the sinking end is under him, so a leg handed over at 16 cannot, and the
  first swing draws the uphill turn and the turnaround as often as the run, where the
  later swings keep the run's weight (three times in four was measured no better); the
  first oscillation may begin its turnaround from any frame, where every later oscillation's
  turnaround is uphill throughout: it begins after a frame the slope took speed on, and
  the slope takes speed on every frame Mario slows on, so that he loses the game's full
  4.9 a frame (on a frame he faces downhill he loses 3.1, and his facing is fixed while
  the pyramid keeps tilting under him, so a turnaround that begins uphill can come to face
  downhill; the stage's metric script carries that from frame to frame and the stage
  refuses such a turnaround; ROADMAP 4.26). The first oscillation is free of the rule
  since from the rest's equilibrium the chord
  ahead is downhill and no such frame comes on it (with the rule, the lineages left the
  chord to find one and drowned; free of it, 16 plain runs of 16 found the first
  oscillation full against 6, 2026-10-04); and
  below the regime the search's block bin holds the swing's two leads, its speed and the
  tilt's progress beside Mario's cell, so lineages whose crossing differs by a frame are
  kept apart instead of the fastest owning the cell (2026-10-04: with it 16 plain runs of
  16 found the first oscillation, 13 full, against 15 and 9).
  `legMinClearance`, the least height of Mario over the lava at the leg's end for the leg
  to count as a solution (0, none, in the committed config), is a diagnostic: at 60 three
  deterministic seeds of four found no first oscillation at all where all four do without
  it, so the leg's height is not the lever (a return after the turnaround that ran straight at
  the chord's far end instead of the downhill angle was tried on top and is worse, five
  seeds of six finding no first oscillation, so the return keeps the downhill run;
  ROADMAP 4.6); `minFirstCrossingSpeed` asks a forward speed of
  Mario at the first crossing (the "gain speed each crossing" rule ratchets up from
  whatever it is; 0 asks none): 17 in the committed config, since under the turnaround's
  16 the swing cannot reverse for the next oscillation, and of 58 logged runs every
  hand-over whose fastest root was under 16.1 died and every one over 17.5 continued; the
  later hand-overs part on the tilt sum instead, with a ceiling near 0.73 (ROADMAP 4.6).
  The speed rule compares a crossing with the one two before it, the same direction's
  last: it must be faster, and the run the probe measures from it must beat the peak that
  earlier swing actually reached, whatever the tilt did between. Where it compares is the
  stage's `speedRule` (the maintainer, 2026-10-19): `"regime"`, the committed setting,
  compares two crossings both in the regime (the maintainer, 2026-10-18), so the
  oscillations before the regime run at any speed and the regime's first is free of the
  rule; `"everywhere"`, the rule's first form (2026-10-10), compares two crossings both
  below the regime as well, and gave fewer squish cancels when tried again on 2026-10-19;
  `"off"` compares none. Neither setting compares a crossing in the regime with one below
  it. Which of the two comparisons apply is the stage's `speedGates` (the maintainer,
  2026-10-19): `"both"`, the committed setting; `"run"`, the downhill run's peak only; or
  `"crossing"`, the crossing's speed only. ROADMAP 4.6 and 4.12 have the measurements
  behind the form. The
  speed rule and the axis difference judge the crossings a stage makes, from its first
  oscillation on: an input's crossings passed their own stage's rules, which may differ
  (the maintainer, 2026-10-18: the main oscillations' axis difference is low to build
  speed, the final one's high so that the lag gives Mario the time to cross the platform).
  Every swing, until its turnaround, is steered by the leads rather than
  the downhill angle (`LeadRun_1f`: of a fan of sticks around the face yaw, a quarter turn
  either side, the one that leaves the thinner lead largest among those that keep both
  axes stepping; the first swing is free to reverse at any speed, without the turnaround
  action's 16), since the downhill-angle moves run the axis a swing steps outward dry and
  the swing dies at its turn, from the rest and in every oscillation after (ROADMAP 4.6);
  after a crossing the probe's own run is a move beside it (`ProbeRun_1f`: one frame
  downhill at the minimum angle from the facing; the maintainer, 2026-10-19), so that the
  search can make the run the roots are ranked by. The weights of the moves of an oscillation
  after its crossing, while the run is downhill, are the stage's `moves` (`leadRun`,
  `probeRun`, `turnUphill`, `turnAround`; 6, 0, 0 and 2 in the config, and 9, 4, 1 and 1
  where a config names none; and
  `targetCrossing`, the oscillation aimed at the crossing point the window asks for: uphill
  along the minor axis until Mario is near the center on it, the turnaround with the stick
  at the equilibrium point the window's normal would have, a run toward the corner while
  the tilt is under the window's and the top is clear of the lava, and the run back at
  where that point will stand and then at the chord end, to the crossing, the third
  example's oscillation as one move; 0 in the config,
  since at 4 the `dr-final` stage handed over fewer crossings, at the tilt the oscillation turned
  at rather than the window's; the maintainer's idea, 2026-10-21, ROADMAP 4.12); the first
  oscillation from the leg and the uphill-turn phase keep their own, measured in ROADMAP 4.6.
  Three more weights are choices the example movies make, as one-frame moves the search
  draws (the maintainer, 2026-11-21; ROADMAP 4.12). The run out is what Mario does from a
  crossing to his turnaround, the way back from the turnaround to the next crossing. The
  speed at a crossing comes only from the way back, about 1.5 for each frame Mario faces
  downhill, and the tilt sets the frame the crossing must come on. So the examples run
  out up the slope, end the turnaround facing down the slope, and keep that facing a few
  frames before they turn toward the equilibrium point; the moves above run out along the
  level and turn toward the chord's far end at once, which brings the crossing early.
  `runUpAxis` (12 in the config) is a frame of the run out with the stick along the axis
  whose tilt has to flatten, toward the pyramid's center line; over 0, the uphill-turn phase
  draws by the config's weights too (the lead run, this frame, the turnaround and the
  targeted oscillation). Whatever the weights, a later oscillation's turnaround is drawn
  only after a frame that ran uphill, the rule above. `faceDownSlope` (0.67) is the frame
  the turnaround stops on, with the stick just past the angle the game counts as held
  back, 100 degrees from the facing, on the downhill side; its weight is beside the way
  back's two moves, which weigh 1 each, so 0.67 is one turnaround in four. `keepFacing`
  (0.4, one frame in six) is a frame of the way back that does not turn. With all three at
  0, their default, none of them is in a later oscillation's draw. The first oscillation
  has two moves that no weight changes (2026-12-07; ROADMAP 4.45). On its run out it draws
  the run up the axis as often as the lead run. And its way back ends on the planned
  crossing (`PlanCrossing`): the sticks of up to four frames are tried in the game, nine a
  frame, and the first run of frames that ends on a crossing the pass counts is kept. A
  crossing needs Mario a full step of the normal short of the equilibrium point on both
  axes on one frame and a full step past it on the next, so one frame's stick decides
  whether the next can cross. Moves that choose each frame by itself reached a crossing
  from 2 turnarounds in 100, and from the committed hand-over the pass found 0 to 10
  crossings; with the two moves it finds 21 to 66. What the three weights change on
  the corner 3 setup is in docs/performance-changelog.md (2026-11-21). They go with the
  tilt the last oscillation is asked for: their fastest crossings come at a tilt of 0.63
  to 0.69, so a `dr-final` window there suits them (the committed one is 0.65 to 0.67).
  In a window of 0.71 to 0.73, the earlier uscz setup's, they make about a tenth of the
  crossings the weights before them (9, 4, 1 and 1) make, since nothing asks an
  oscillation to hold its tilt and the search ranks by speed (the same changelog entry;
  ROADMAP 4.12).
  `runningLoop` (0 in the config) is the running loop (the maintainer, 2026-12-02): Mario
  reverses at the end of the run out by running a loop, in the turnaround's place. He
  slows on one to three frames of a turnaround, breaks it off into a walk, and turns
  2048 a frame, round through the downhill until he faces the way he has to run back.
  He may climb a few frames up the slope first, for room. The way back's moves go on
  from there. The weight is beside the turnaround's in the uphill-turn phase. On this
  setup the move gives no hand-over. A loop fits on the platform only early in the
  oscillation, and then ends seven or more frames before the crossing is due. And
  after a brake of three frames it is no faster than a turnaround. The config leaves
  it at 0 (ROADMAP 4.38).
  `diveRecover` (0 in the config) is the dive recover turn (the maintainer, 2026-12-02):
  Mario reverses with a pause-buffered dive recover up the slope and a quickturn, in
  the turnaround's place. He turns uphill, dives from 29 of speed or more, rolls out to
  the platform's far side, stops on the landing, may stand there for some frames, and
  leaves facing any way. The weight is beside the run out's moves. A stage needs three
  more things for it. While the rollout is above the pyramid's band the tilt falls 0.02
  a frame, which both tilt rules refuse, so `startXzSum` has to be under that dip (0.5
  and 0.6 were measured, with the exit window left alone). Its crossings have less tilt
  across the squish edge than a turnaround's, so `oneCell` has to name a cell it
  reaches, or be off. And a dive needs 29 of speed after the turn uphill, which the
  run out's other moves take away: a weight on `probeRun` lets Mario gain speed first.
  Then its crossings are at 36 to 39, where a turnaround's are at 33 to 36. But they
  come 5 to 9 frames later. An exit cell fewer than three tilt steps under the
  stage's roots is reached late and from one root: with roots at 0.697 and the cell
  at 0.657, a run of 500,000 shots found its first crossing after 56,700 shots or
  more, and 29 to 39 in all. The ending finds squish cancels from the turn's
  hand-overs in the thousands (its metric script took the turn for the ending's own
  dive recover approach until 2026-12-02, and found next to nothing).
  The config leaves it at 0 (ROADMAP 4.39).
  The stage conserves the
  fixer's adjusted remainder error exactly from the hand-over frame on, which needs set
  values whose 0.01 steps round back exactly across the tilts the oscillations use: the
  `are-fixer` stage sets only such, its `minNormal` and `maxNormal` (0.13 and 0.61)
  naming that range in magnitude on each axis and `farNormal` (0.02) how far past the
  origin into the adjacent corner the final oscillation takes an axis; when a target lies
  past the origin the walk reaches it whatever `farNormal` says (every value that survives
  the oscillation's side crosses the origin intact; the far side's own binades stop x at
  0.24 and z at 0.02 for the config's targets). Not every error survives those crossings,
  and which do is the target float's own residue: from the setup's former x target, -0.17944f,
  only the errors 1, -3, 5, ... ULPs step reversibly (every fourth), from its z target the
  even ones, so `tolerance` 0, an exact match, cannot be held on x there (one ULP more
  negative it could). The fixer's validation settles this before any frame, in the game's
  own arithmetic: the least error each axis admits (`LeastError`); none within the
  tolerance, and the stage prints why with the least errors. The target is never replaced by
  a neighbouring float that would hold: a target the arithmetic cannot hold, or one the
  search does not set within the tolerance, is a refusal (the maintainer, 2026-10-06), and
  the choice of target stays the config's. The fixer then sets the two
  axes one at a time, since an axis's error is the goal's float on the last frame the
  pyramid's normal snapped to it and the goal is a function of Mario's position alone: x
  by a rest, the rollout's landing swept for one whose rest puts the x goal on the right
  float (a curve of positions near the rest asked for; the settle after a landing rounds
  rests onto a staircase coarser than the floats and about one rest in five near the curve
  lies on it, a landing left idle failing being tried again with a walk after it, a frame
  or two of stick before the settle, `Walks`), the constant stick aimed at the rest asked
  for by a Newton on the rollout and its settle with the stick whose effect is nearest the
  aim among the distinct sticks (the yaw lookups return one ray's few magnitudes); then z
  by the turn out of a short run from that rest along x, x stepping and z snapping until
  Mario turns toward the chord the oscillation's first leg runs, the frame z last snaps on
  setting it from his position the frame before, which the run's last frames' sticks
  place: each stick's effect measured end to end, every combination's error predicted by
  the goal's slope and computed exactly on the predicted floats, the nearest played and
  re-ranked by the median offset of the plays' actual errors (the carry's float noise,
  some hundred ULPs) until one sets z, one more run frame flipping x's step parity when
  the parities differ. The hand-over, the last frame z snapped on, is where the
  oscillation stage starts (`handoverFrame`), Mario running with both axes stepping in
  the leg's directions (z the steeper axis, so the leg runs x toward the corner and z
  away): the committed config's targets hand over at frame 3370 of the track movie in
  about 71,000 frame advances (2026-12-07), and of the 24 survivor pairs nearest the
  targets of the setup of 2026-10-06, 24 handed over (ROADMAP 4.8, which also records
  what was measured and dropped on the way: the lattice of positions a rest had to hit
  exactly, and the dive slide to a stop, chaotic at the float scale). The hand-over is within 20
  units of the rest asked for, the corner's diagonal unless `restX`/`restZ` name a point,
  since the swings after the first do not cross from further off (measured 2026-10-05:
  through at its usual rate to about 20 units, slipping near 30, mostly failing at 40).
  The hand-over's normal is in the corner `quadrant` names (the signs of its x and z
  there, as the oscillation stage counts them; the target's own corner when absent, and
  the error matched is the target's wherever the hand-over lies), and its tilt at least
  the fixer's `minXzSum` (stated, never derived: 0.63 in the committed config since
  2026-12-01, 0.5 before; the hand-over is 0.02 to 0.05 above it), so the oscillation
  starts near its regime; from idle a stick
  gives 8 speed and the first frame must step both axes toward the chord's end, which the
  slope's own push allows only on the downhill side of the chord's perpendicular and for
  a few degrees past it, so a rest off the corner's diagonal has a first frame toward one
  end only; and from a tilt of 0.65 or more the first oscillation is hard to find, since
  a crossing has to come before the normal's steepness reaches the lava's limit: from a
  rest at that tilt none was found (ROADMAP 4.6 has the numbers), and from the committed
  config's hand-over at 0.678 a pass of 20,000 shots found 0 to 10. Since 2026-12-07 the
  first oscillation has two moves of its own for such a hand-over, and the pass finds 21
  to 66 (ROADMAP 4.45). With the floor at 0.65 or more it still finds next to nothing
  (ROADMAP 4.47; the table under "The first oscillation's deadline"). The way to
  the rest is the fixer's own (the maintainer, 2026-09-23: the dive is never a limit, and
  the movement is not the config's to spell out): it asks for the corner's diagonal at the
  radius the tilt floor needs (`restX`, `restZ` override that), plays every way onto the
  platform once with a straight rollout to its rest (from the run before the movie's dive:
  the run's length, the dive's yaw, the movie's or up to four steps of 1024 to either
  side, and its air stick, back, neutral or at the yaw, about 280, 340 and 500 units of
  dive; from the dive, its remaining air frames' stick and the slide frames; from a dive
  slide, the slide frames only, 0 to 3), and runs the landing search and the turn search
  from the eight ways resting nearest the rest asked for, each with the walks after its
  landing, keeping the first that hands over. The rest asked for is near the diagonal
  because that is what the oscillation wants: at tilt 0.6 a rest on the diagonal crosses
  (100 first oscillations in 3,000 shots) and one 20 units to either side does not
  (ROADMAP 4.6). From the movie's own dive slide (frame 3269) the rollout reaches tilts up
  to about 0.6 only; from the run before the dive (3250, the stages' start on the pyramid
  movie; 3279 on the track movie) 0.67 and beyond. The regime the fixer works in is locked by `bitfs-turn
  --test` (one line per case; the case runs on the target it was measured with, the uscz
  setup's (-0.1792, 0.393), whatever target the config carries, and so do the first
  oscillation's case and the refusals'): every corner at the tilt floors 0.4, 0.5 and 0.6,
  exact and within 100 ULPs. That holds on the pyramid movie and on the track movie, and
  from start frames two before the stage's to three after it (measured 2026-12-07, 168
  runs of the fixer a movie: four corners, three floors, two tolerances and seven start
  frames; ROADMAP 4.43). From a start three frames before the stage's, corners 1 and 4
  are out of reach: no way onto the platform from that frame rests within 300 units of
  the rest asked for there.
  How the landing search gets there. The rests that set x lie on a curve across the
  platform, and any rest on it sets x. The fine frames move a landing only a unit or
  two, so the search asks for the landing on the curve nearest the one it has, at most
  three units off. Where along the curve the rest lies is chosen for the turn. The turn
  can set z only where x and z then need step counts of the same parity, and whether
  they do changes about every six units along the curve. So the plain turn from the
  rest is played first (the run straight along x, then the turn), and the rest is moved
  along z until that turn leaves z within a quarter of a 0.01 step of a value with the
  right parity (`AimForTurn`). The search solves 156 of the 168 runs on either movie
  (docs/performance-changelog.md has the search before it: 116 and 128, in twice the
  frame advances). The start on the run before the
  dive reaches every corner, the fixer choosing the dive's yaw; in the dive (3262) the yaw
  is the movie's and the fixer chooses the remaining air frames' stick, which reaches the
  dive's own corner, 3, and not 4; on the dive slide (3269) the slide frames alone reach
  corner 4, where the movie's dive lands. A hand-over named lands within 20 units of it.
  Three fine frames for an exact match. With two, every corner hands over within 100
  ULPs. At an exact match the landing still sets x with two, but the turn's two frames
  leave z 1 to 26 ULPs off in corners 1 and 2 (none of 12 runs solved there, 9 of 12 in
  corners 3 and 4; 2026-12-07). The
  final oscillation runs from the oscillation's corner along an
  edge to the adjacent corner, where the squish cancel is: `uscz` along a z edge, so the
  normal's x crosses the origin, `uscx` along an x edge, so z does; the committed setup
  is an `uscx` one, the maintainer's southwest example's (2026-11-21): it oscillates in
  corner 3 and runs toward corner 4 along the -x edge, the squish over the +z edge, with
  no target normal in the ending. The two kinds are not alike (the maintainer,
  2026-10-06): `uscz` is much more lenient, where `uscx` generally needs the movement to the
  squish spot optimized, Mario having to reach it before the normal's y gets too low.
  Measured on 2026-11-23 and 24 (ROADMAP 4.27): the `uscx` ending found 19 to 199 squish
  cancels a run, and the same stages aimed at the other edge, the run along the -z edge
  with the squish over the +x edge (`uscz`), reached the ending's cap of 1,000 in a
  quarter of its shots. Both are served by the same scripts and the same four stages
  (the maintainer, 2026-11-23 and 24): the corner and the edge are settings, and a config
  targets one edge, the committed one uscx from corner 3 ("Targeting the other edge"
  below). The
  `uscz` setup the config had before (corner 4 toward corner 1 along the +z edge, the
  target (-0.1792, 0.393)) is `config.json` at git 065470c, and what the new move weights
  need of it is in ROADMAP 4.12. A pass's solution is the crossing that reached its
  oscillation, the frame on which the oscillation count rose to the pass's target,
  persisted as it is (the maintainer's design, 2026-10-17 and 19; the leg's rule is its
  own). Its `roughTargetAngle` is the chord end the normal steps toward after that
  crossing, and Mario runs toward the other end; the pass parity below and the ending's
  check read it as his heading at the hand-over, which the crossing frame has (a later
  frame of the lineage can be past the next turnaround, running the other way; ROADMAP
  4.12 has the day that showed it). The speed peaks three or four frames after the
  crossing, so the run the crossing can make is probed there: the metric script plays
  the minimum-downhill run from it in a sandbox and rolls it back, and that run's peak
  (`downhillPeak` in the solutions file) is the speed the roots and hand-overs are ranked
  by, where the crossing's own speed ranked them before; persisting the run-out's frames
  instead was tried for a day and showed in the viewer as blocks past the crossing
  (ROADMAP 4.12).
  The tilt regime begins at the oscillation `minOscillations` names (0 in the committed
  config, none: from the rest on; in a stage that continues another's it counts the
  oscillations this stage adds, as `maxOscillations` does): the oscillations before it
  are outside the regime whatever the tilt, under the climb rule and the sub-regime bins
  and free of the speed rule under its `"regime"` setting, and from it the tilt over
  `startXzSum` is the regime, with its floor and the speed rule (the maintainer,
  2026-10-17). The window rule does not go by this setting: it holds on every
  oscillation.
  The direction is fixed at the stage's start (the maintainer, 2026-10-17): the first
  crossing's is the leg's reversed, which the rest's normal decides (the leg runs along
  the rest's steeper axis, away from the lower edge; `Scattershot_BitfsDr::FirstCrossingAngle`),
  the crossings alternate from it, and the stage prints it and settles the last pass's
  from it. `firstCrossingDirection` (`"far"` or `"near"`, optional) states it in the
  config and is refused when the leg cannot give it. Every pass holds to its direction:
  the script ends a lineage at a crossing the other way, at a crossing within
  `minOscillationFrames` of the one before (which would turn every crossing after it),
  and at any frame past the crossing that reached the pass's oscillation, so a pass
  explores one swing up to its crossing and the swing back is the next pass's. The first
  crossing counts whatever its distance from the leg's end, which is not a crossing.
  A pass ends when it has `maxSolutions` (1,000) solutions or has fired its shots. The leg hands its whole pool to the first oscillation (the maintainer's choice,
  2026-10-12: held to its ten fastest, which are all at one end of the chord, it gives the
  first oscillation nothing, on master's code as on this branch;
  docs/performance-changelog.md); from the first oscillation on, each pass carries its
  `keepTop` (100) fastest solutions into the next, and the last pass hands on all of its
  solutions, or its `lastKeepTop` fastest when that is set (the committed `dr-final`
  hands the ending its 100 fastest; the rewind's hand-over is trimmed the same way; the
  fastest of each 0.01 cell of the normal was tried on 2026-10-06 and carried
  every tilt without a faster crossing, ROADMAP 4.6). A pass that yields fewer than `keepTop` solutions (the last pass,
  none) runs again from the same roots under a seed derived from the run's, up to
  `passRetries` times (0 in the committed config, none), its solutions pooled: with 3,
  the first oscillation, which comes about one run in two, ended no run in 16 (13 through
  against 11 without; the three failures were the last pass at the tilt ceiling), but a
  retry re-rolls that lottery rather than removing it, so the committed config asks none
  and the knob is a diagnostic; the cause is ROADMAP 4.6's open item. From the second
  crossing on, a crossing's normal must sit at least `minCrossingAxisDiff` (0.3 in the
  committed `dr` stage, 0.39 in its `dr-final`) further along one axis than the other, the lag the example movies'
  crossings carry (ROADMAP 4.12). The ending needs that lag at the hand-over, for the
  frames its final run takes: each of the 659 squish cancels looked at came from a
  crossing with 0.488 or more of tilt across the squish edge, which at a tilt T is a
  difference of 0.976 - T, and all but two from one whose probed downhill run reached 37
  (with 0.498 at the crossing a slower run has been enough now and then, with 0.488
  never; ROADMAP 4.11, 2026-11-23). From the second crossing on, too, one axis of a
  crossing's normal must be at least `minMajor` (0.3). With `oneCell` set, the stage's
  hand-overs all cross at one normal, and nothing picks it by hand (the maintainer,
  2026-11-23). Every crossing lies on the fixer's lattice, whole 0.01 steps from the
  target normal on each axis, so the normals a crossing can have are cells 0.01 apart.
  The tilt window (`minXzSum` to `maxExitXzSum`) holds the sum of the two axes, 0.638 in
  the committed `dr-final`. Along one tilt the cells' differences lie 0.02 apart, and
  the hand-over's cell is the first whose difference is `minCrossingAxisDiff` or more:
  (-0.115, -0.523), at a difference of 0.408, for the committed 0.39, and
  (-0.105, -0.533) for 0.41. A solution of the last pass must be in that cell, as it
  must have the window's tilt. Without `oneCell` the stage hands on its fastest
  crossings of every cell from that difference up: 64, 34 and 2 of 100 over three cells
  in one run. The committed `dr-final` has it off since 2026-12-03; with it on, a run of
  it found 200 crossings in the cell and handed on the 100 fastest. Aimed at the other
  edge, its cell is the same one with the two axes swapped. The
  committed `dr` has it off: its crossings are what `dr-final` starts from, whatever
  their cell (ROADMAP 4.6). A pass that
  yields nothing does not end the run: the
  stage hands on every earlier solution that meets the last pass's rules (the tilt
  `minXzSum`, the step parity) from the passes whose crossing heads toward the
  squish-cancel quadrant (the final pass's parity, since the passes alternate), each
  pass's whole pool and not only the roots it carried, oscillations 5, 3 and 1 when 7
  fails (`handOverFallback`, true in the committed config; false ends the stage with
  nothing). Eligibility is the solution's and the direction the pass's (the maintainer,
  2026-10-12), so a carried set that mixes regime and sub-regime tilts, the usual case
  while the tilt climbs, hands on its regime part, and a pass that fails right after its
  lineage reached the regime has the earlier passes' eligible solutions behind it; a run
  ends with nothing only when no earlier pass of the right direction found a solution at
  the exit tilt. The earlier passes are the stage's own. A stage that continues another's
  oscillations, `dr-final`, has none before its first pass, so when that pass finds
  nothing the stage ends with nothing (ROADMAP 4.35). The last pass's solutions leave their crossing running toward the far
  end of the chord, the end toward the corner the squish edge is at, unless
  `lastCrossingDirection` is `"near"`, the other way (the stage adds an oscillation where
  the count would end the wrong way). Which end the squish edge's corner is at follows
  from the top level's `targetEdge` ("Targeting the other edge" below). The stage prints
  the first and the last crossing's direction, and the corner each runs toward, at its
  start.
  A second oscillation stage whose `input` is an oscillation stage continues its lineages
  (the maintainer's two-stage lineup, 2026-10-13, ROADMAP 4.12: the committed `dr` stage
  oscillates at a lower tilt, where the swings keep their speed, and ends near; `dr-final`
  adds one oscillation that raises the tilt to the ending's and ends far): it begins at
  the oscillation after the input's latest, and its roots are every input solution at that
  oscillation and, when those are fewer than its `keepTop`, the fastest of the input's pool
  two oscillations before, then four before, until `keepTop` is reached (the maintainer,
  2026-10-20; a rewind hands on several pools of one parity). A root from an earlier pool
  crosses once in the pass like the rest, to its own next oscillation, so no lineage
  swings through the oscillations between (the maintainer, 2026-10-18: a pass that let
  them did, both ways), and the stage's hand-over then holds solutions at more than one
  oscillation, all heading the same way. Its `maxOscillations` counts the oscillations it
  adds. After each pass the stage prints what it found and the
  roots it carries, their speed, tilt and oscillation, and each retry, which is what to
  read when a run stalls.
- No stage keeps clear of the BitFS track platform (the maintainer, 2026-12-06). The
  platform rides a track along x at z = 0, past both pyramids, and its box reaches 306
  units to the pyramids' side, so its wall on that side is at z = -306 wherever it is.
  Until that day a rule kept the fixer and the oscillation stages 50 units in z from
  that wall (`trackPlatformClearance` in their `args`), because the corner could not
  move the platform. The corner moves it now and the rule is gone: a config that still
  names the key is refused for an unknown key. A stage may touch the platform. An
  ending's squish cancels say whether Mario did, and where along its track the platform
  was ("On the track movie" below).

The committed config is the pipeline as it stands: the ARE fixer (ROADMAP 4.8), which
sets the adjusted remainder errors the setup needs on the pyramid's normal, one axis at a
time, in two seconds and without a search, from the run before the movie's dive onto the
platform (frame 3279 of the track movie), and hands Mario over running; then
the oscillations, and the ending (ROADMAP 4.11: the final run, the approach, the leave and
the squish probe, one search whose solutions say which way through they took), every stage
from 3279, with
a CSV and the viewer on every search stage (every tenth novel block). The config targets
one squish edge, uscx from corner 3: `ending` starts from `dr-final`'s crossings, runs
along the -x edge into corner 4 and squishes off the x-aligned +z edge. It found 19 to
199 squish cancels a run on 2026-11-23 and 24. The stage stops at 100,000 squish cancels
(its `maxSolutions`).

**Targeting the other edge.** The same four stages serve either squish edge, and one
setting chooses it: the top level's `targetEdge`. No script and no stage is specific to
an edge (the maintainer, 2026-11-23 and 24: the same scripts for uscx and uscz, and an
oscillation pipeline that works whichever edge is targeted). From one oscillation corner
the two edges lie toward the chord's two ends. From corner 3:

| `targetEdge` | The final run | The squish edge |
|---|---|---|
| `"x"`, as committed (uscx) | along the -x edge into corner 4 | +z |
| `"z"` (uscz) | along the -z edge into corner 2 | +x |

Nothing else changes between the two, because the stages take what they need from it:

- The oscillation stages call a crossing that runs toward the squish edge's corner
  `"far"`. `dr` ends its last pass near, and `dr-final` adds one oscillation that ends
  far, for either edge. The crossings alternate direction, so for uscz `dr` ends at its
  sixth oscillation where it ends at its fifth for uscx, and `dr-final` adds the seventh.
  Each oscillation stage prints its first and its last crossing's direction and the
  corner each runs toward.
- The ending takes its edge from the setting and its corner from the corner its input's
  oscillations ran in, and prints both: "the final run goes from corner 3 toward corner
  4, the squish edge +z (the x-aligned edge)".

Run both ways on 2026-11-24, two configs alike but for that line (seed 6, the track
movie, `dr-final` at 50,000 shots), every solution replayed on the game:

| | `"x"` (uscx) | `"z"` (uscz) |
|---|---|---|
| `dr`'s last pass | the fifth oscillation, toward corner 2: 1,000 | the sixth, toward corner 4: 1,000 |
| `dr-final`'s crossings in its cell | 159 in (-0.18, -0.49) | 137 in (-0.49, -0.18) |
| The ending's squish cancels | 56 in its 500,000 shots | 1,000, its cap, in 169,000 shots |
| The whole run | seven minutes | five minutes |

**The first oscillation's deadline.** The first oscillation has a fixed number of frames
to reach its crossing, and the fixer's hand-over sets that number. When a first
oscillation finds nothing ("no solutions at target oscillation 1"), check this first.

The leg runs against the steeper axis of the hand-over's normal, z on the committed
setup. While Mario is on the leg's side of the equilibrium point on that axis, the axis
steps toward flat by 0.01 a frame. That goes on through the leg, the turnaround and the
way back, until he is past the point again. The stage refuses a normal under `minAxis`
(0.05) on an axis. So a hand-over with 0.3278 on z leaves the first oscillation 27
frames, and three things have to fit into them:

- the leg, up to the speed at which it ends (`legExitSpeed`): about a frame for every
  1.25 of speed Mario still has to gain;
- the turnaround: a frame for every 3.3 of speed, because on the first oscillation he
  faces downhill while he slows;
- the way back from the stop: six frames at the least, for the 17 of speed the first
  crossing must have (`minFirstCrossingSpeed`), and about ten after a turnaround at 24 or
  more, which stops him 120 to 180 units past the point.

`legExitSpeed` is the least speed the first oscillation may turn around at. From that
speed on the search picks the turnaround's frame itself, so a value just over the game's
own 16 leaves it every choice, and a higher value takes the earlier turnarounds away.
Measured 2026-11-24 from the committed hand-over, on three to five seeds a row, the
committed settings otherwise (ROADMAP 4.28):

| `legExitSpeed` | Frames left when the leg ends | The turnaround | Left for the way back | First oscillation's solutions |
|---|---|---|---|---|
| 16 | 24 | 6 | 18 | 1,000 in 6,760 to 10,764 shots |
| 17.5 | 24 | 6 | 18 | 1,000 in 2,534 to 5,019 shots |
| 20 | 22 | 7 | 15 | 1,000 in 3,821 to 7,667 shots |
| 22 | 21 | 7 | 14 | 1,000 in 5,476 to 9,864 shots |
| 24 | 19 | 8 | 11 | 321 to 364 in the pass's 20,000 shots |
| 25 | 18 | 8 | 10 | 123 to 237 |
| 27.5 | 16 | 9 | 7 | none |

At 16 the leg is over on its first frame, because the hand-over already runs at about
16. The first oscillation then starts from two states, where a leg of a frame or two
gives it 1,000 to start from.

The config had 27.5 from 2026-11-20 to 2026-11-24. The fixer's hand-overs differ by a
frame or two: its search is exact to the float, so a start 0.6 units off gives another
rest. At 27.5 that frame decided everything. A leg that ends at 27.5 needs about 19
frames after it, 9 for the turnaround and 10 for the way back, and eleven hand-overs
left 14 to 20. The six that left 18 or fewer gave no first oscillation. Three that left
19 or 20 gave 1 to 50 solutions in 20,000 shots. At 17.5 all eleven give one, 180 to
1,000 solutions.

The committed config has had 22.5 since 2026-12-03 (the maintainer's setting). Every
hand-over still gives a first oscillation there, but fewer than at a lower value.
Measured 2026-12-07 from five hand-overs, the fixer's tilt floor at 0.48, 0.50, 0.52,
0.54 and 0.56, first oscillations within 4,000 shots on one thread (the five hand-overs
case of `bitfs-turn --test`; ROADMAP 4.43):

| `legExitSpeed` | First oscillations within 4,000 shots, from the five hand-overs |
|---|---|
| 17.5 | 1,000 (the pass's cap), 892, 598, 326, 188 |
| 20 | 956, 793, 469, 304, 133 |
| 22.5 | 175, 151, 139, 166, 88 |

The case asks each hand-over for the share of `keepTop` that its 4,000 shots are of the
config's pass: 20, at 100 roots and 20,000 shots.

Both tables are from before the first oscillation's moves were changed later that day
(below). With the change the five hand-overs give 603, 672, 548, 228 and 308 at 22.5.
The other rows have not been measured again.

The stage prints the number with the leg's result: "the first oscillation has 24 frames
left where the leg ends soonest (the normal's z above minAxis 0.05)".

The hand-over's tilt sets a second limit. The leg's other axis, x here, grows on every
frame until the crossing, and the platform's low end is under the lava once the normal's
x and z have a combined length of about 0.53 (ROADMAP 4.6). So a hand-over at a higher
tilt gives fewer first oscillations whatever the leg does. In 20,000 shots at 17.5: the
pass's full 1,000 at a tilt of 0.525 or 0.545, 912 to 981 at 0.565, 378 to 765 at 0.585,
180 to 358 at 0.605 and 0.625. At 27.5 the two hand-overs over 0.6 gave nothing with 19
frames left. The committed config's own hand-over is higher still, 0.678, since its
fixer's floor is 0.63. At its `legExitSpeed` of 22.5 the first oscillation's pass found 2
to 4 crossings in 20,000 shots, 6 to 10 at 20 and 8 to 21 at 17.5 (three or four runs
each, 2026-12-07). The stage went on from those, but a pass that finds none stops the
run.

That hand-over had the frames. What it showed were two faults in the first
oscillation's moves (ROADMAP 4.45). The first: a crossing needs Mario a full step of the
normal short of the equilibrium point on both axes on one frame, and a full step past it
on the next. The way back's moves chose each frame by itself, and 2 turnarounds in 100
reached a crossing. The second: in nearly every crossing they reached, the axis the leg
flattens reversed a frame or two before the other one. On those frames the tilt rises,
and the platform's low corner sinks under the 20 units above the lava that
`minEndClearance` asks.

Since 2026-12-07 the first oscillation has two moves for this. Its run out draws the run
up the axis as often as the lead run, which makes the other axis reverse first. And its
way back ends on the planned crossing: the sticks of the last frames, up to four, are
tried in the game together, and the first run of frames that ends on a crossing is kept.
On the committed config the pass now finds 21 to 66 crossings, over 55 runs. Before, 57
runs found 0 to 10, and one of them found nothing, which stopped the run. At a `legExitSpeed` of 20 it finds 33 to 50 and at 17.5 35 to
64 (five runs each). The count rises slowly with the shots, because it counts different
states and the pass finds the same ones again: 22 to 39 at 5,000 shots, 46 to 50 at
20,000, 67 to 69 at 60,000.

The two moves help from every hand-over tried, but not enough from one above the
committed one. The fixer's floor decides the hand-over. Five runs each, with everything
else the committed config; the committed floor's row is from the runs above:

| Fixer's floor | Hand-over's normal (x, z) | Its tilt | Before | Now |
|---|---|---|---|---|
| 0.59 | (-0.285, -0.333) | 0.618 | 100 to 116 | 162 to 248 |
| 0.61 | (-0.285, -0.353) | 0.638 | 44 to 72 | 132 to 187 |
| 0.63 (the config's) | (-0.285, -0.393) | 0.678 | 0 to 10 | 21 to 66 |
| 0.65 | (-0.305, -0.373) | 0.678 | none | 0 to 14 |
| 0.67 | (-0.315, -0.383) | 0.698 | none | 1 to 4 |
| 0.69 | (-0.325, -0.393) | 0.718 | none | none |

So with the floor above 0.63 a run can still stop at its first oscillation: at 0.65 one
run in five found nothing. The pass reaches thousands of crossings there, and the
stage's rules refuse them. A crossing that keeps the hand-over's tilt, or raises it, is
too low over the lava for `minEndClearance`. A crossing that lowers the tilt is high
enough, but slower than the 17 that `minFirstCrossingSpeed` asks, because the frames
that reverse the growing axis run uphill. A lower `legExitSpeed` does not help there.
ROADMAP 4.47 has the counts and what was tried.

**On the track movie.** The pyramid movie crosses the BitFS track platform on its way to
the pyramids without starting it. `movies/bitfs-pyramid-track-jp.m64` is the same movie
with the platform started (docs/libsm64.md, "A movie with the track platform started"):
Mario walks one circle on the platform, which then moves along its track for good, and
takes the pyramid movie's route again 29 frames behind it. At the stages' start frame,
3279 where the pyramid movie has 3250, he is 0.6 units from the pyramid movie's Mario,
with the same speed, facing and action. `config.json` names the track movie since
2026-11-24 (the maintainer). Three things have to hold in a config that runs on it, and
the committed one has them:

- `"m64"` is `../../movies/bitfs-pyramid-track-jp.m64`;
- every stage's `"startFrame"` is 3279, where the pyramid movie has 3250;
- the top level's `"objects"` are `["pyramid", "otherPyramid", "trackPlatform",
  "bully"]`. The corner moves the platform as the game does (since 2026-12-06; until
  then it refused a moving platform, and the list left the platform out).

To go back to the pyramid movie, name it and set every `"startFrame"` to 3250. Solutions
saved from one movie do not fit the other: their inputs are 29 frames apart. Start from
the first stage, with another `outputDirectory` if the old results are to be kept.

**The track platform in a squish cancel.** Once started, the platform passes the
pyramids again and again, and Mario can meet it there. No rule forbids that (the
maintainer, 2026-12-06). An ending's solution carries two values about it instead
(ROADMAP 4.28):

- `trackPlatformIndex` is the platform's index on the frame before the squish, the
  solution's last frame. The index is how many times the platform has updated since its
  last frame at rest. It is 0 while the platform waits for Mario, as it does all through
  the pyramid movie. It is 1 on the frame the platform starts and one more on every
  frame after that. A frame the pause froze does not count. So the index says where
  along its track the platform is: it moves 10 units a frame, and a lap takes 1,081
  frames. It is taken to be the frame number of STROOP's track platform table, which
  counts the same thing (ROADMAP 4.28). On the track movie the platform starts at frame
  3116, and its index is 164 at the stages' start.
- `trackPlatformContact` is 1 when Mario touched the platform after he started it, and 0
  when he did not. A touch is one of his collision checks finding a triangle of the
  platform: a wall that pushes him, or the floor or the ceiling a check finds under or
  over him. A frame makes several such checks: before his action runs, where the game
  pushes him out of walls and finds his floor and his ceiling, and then in each quarter
  step of his movement. A punch and a bully's push make a wall check each as well. The
  game keeps only what he touches when the frame ends. So the corner records each one as
  it happens, whichever check it is, which the game cannot. The value covers every frame
  the stage's corner played: from its import (frame 3263 on the committed config), through
  the fixer's and the oscillations' inputs, to the frame before the squish. It also covers
  the squish's own frame, under every bully push the solution lists. A touch at an index
  under 100 does not count.
  Mario starts the platform by standing on it, and in the track movie he last touches
  it at index 18.

A value is left out where the run cannot know it. The contact is left out by a stage on
the game, and by a stage on a corner without `trackPlatform` among its objects. The
index is left out on such a corner. After the bully pushes the stage prints how many
squish cancels touch the platform (`track platform: Mario touches it in n of the m
squish cancel(s), ...`). The solutions database stores both values, in columns of the
same names ("The solutions database").

Three things to expect on the track movie (ROADMAP 4.28):

- The fixer finds another hand-over than on the pyramid movie, since its search is
  exact to the float and Mario starts 0.6 units off. On the committed setup both are
  taken five frames after the rest (2026-12-07): at frame 3370 on the track movie, with
  the normal (-0.285, -0.393), and at frame 3339 on the pyramid movie, with (-0.295,
  -0.363). On the setup of 2026-11-24 the track movie's was taken a frame sooner after
  the rest, at frame 3365, with a normal a step flatter on z. Until that day the
  first oscillation found nothing from it, and the run stopped there; the cause was the
  `legExitSpeed` setting ("The first oscillation's deadline" above). The committed
  config then ran whole on the track movie (seed 6, measured 2026-11-24): 1,000
  oscillation solutions; 100 final hand-overs in the usual cell, (-0.18, -0.49); and 19
  squish cancels off the +z edge, with 84 and 148 in two more runs of that stage from
  the same hand-overs.
- On the committed setup no squish cancel touches the platform. An ending of 100,000
  shots on 2026-12-06 kept 13,060 squish cancels. The game reproduced every one, and
  none had a contact. The squish is off the pyramid's +z edge there, and on the frame
  before it Mario was 177 to 204 units in z from the platform's wall, which reaches him
  from 50. The platform's index on that frame was 496 to 523.
- Without the platform among its objects the corner has no platform, and nothing keeps
  Mario from where the game has it. A solution that meets the platform on the game is
  then dropped by the replay on the game. With the replay turned off
  (`"replayOnGame": false`) nothing drops such a solution: its movie fails the check on
  the game when it is made.

# The viewer

`analysis/visualizer.py` plots a run's CSV live: an arrow per state bin at Mario's position,
pointing the way he faces, its length set by his forward speed, colored from orange
for the oldest shot to green for the newest (the CSV's `Shot` is each thread's own count,
so the first minute of a run is one shot and all green) and fading with the frame. The
Arrows buttons in the window's bar switch every tab between that, Facing, and Velocity:
the way Mario moves over the ground and how fast, `MarioXzYaw` and `MarioXzSpd` (the
maintainer, 2026-12-08). Facing is the choice at every start. Under it the arrow's
direction and length are the two columns the `visualize` block names as `angle` and
`speed`, `MarioFYaw` and `MarioFSpd` unless it names others. The two choices differ in
the air: a stick held across his facing moves him 10 units a frame sideways, which his
forward speed does not show. Under Velocity a Mario who does not move has no direction of
his own (the game gives him 0), so his head points the way he faces (the maintainer,
2026-12-08). A switch reads every tab's CSV again from its start, as a
filter change reads its tab's, since the bins are by direction and speed: about 4 seconds
for a CSV of 100 MB, while the window does not answer. A CSV from before 2026-12-07 has
no velocity columns, and its tab says so under Velocity. The plot shows the level from
above: Mario's x across, -x on the left and +x on the right, and his z down, -z at the
top and +z at the bottom (the maintainer, 2026-12-09; until then z ran across and x up).
That is a change of the viewer alone (the maintainer, 2026-12-10). A run still names
`MarioZ` as its plot's `x` and `MarioX` as its `y`, and the viewer draws `y` across and
`x` down, so it draws a run of any build the same way. A stage with a
`visualize` block
starts it when the run's CSV opens: the search writes the plot's parameters and the CSV's
path to `<csv>.visualizer.json` beside the CSV and launches the viewer detached, so nothing
is run by hand. One window holds a tab per run: the first viewer owns a localhost port, a
later launch hands its run to it and exits, and a viewer left open collects the next
pipeline's runs too. A tab closes with the "Close tab" button, Ctrl+W or a middle click on
its header, and the window stays for the next run. A tab whose run configured a `view`
shows that window when it opens, square to its units; a tab without one is fitted to its
arrows. While the Autoscale box is ticked, as it is at every start, every redraw sets the
plot's scale that way again. Unticked, a redraw leaves the scale alone: a zoom or a pan
stays through new rows, a filter change and a resize (the maintainer, 2026-12-07; until
then a tab with a `view` went back to it at every redraw, whatever the box said). Ticking
the box again sets the scale at once. A tab without a `view` is square to its units too
while the Equal scale box beside Autoscale is ticked, as it is at every start: a unit is
as long across the plot as up it. Unticked, each axis stretches to fill the plot. The
Arrow length box beside them sets how far behind Mario's position every tab's arrows
begin, as a share of his speed. Every arrow ends in an arrowhead whose tip is exactly on
his position, and the head shows which way the arrow points (the maintainer, 2026-12-08; until
then it went on one unit past it and ended in a dot). A head is a third as long as its
arrow, so it never hides the arrow's length, and 6 points long at the most at every zoom.
No head is shorter than 3 points, so a state that moves slowly or not at all can still be
seen: it has no shaft, only that head. A
negative speed, a Mario moving backward under Facing, begins the arrow ahead of him: the
head still points the way he faces, and the shaft comes out of its tip (the maintainer,
2026-12-12). The length is 0.5 at
every start, where the arrows always began. At 1 an arrow is as long as the speed (under
Velocity, the distance he moves in a frame), and at 0 only the heads are drawn. Its up and down buttons
step it by 0.1, and a number typed in, 0 or more, is applied with Enter. A plot is
redrawn once a resize of the window or of a pane has ended, not at every step of it. Beside each tab's plot is its filter panel, in
the manner of a shop's facets: a section per CSV column (`Shot` and `Frame` included).
The sections are in groups of related columns: Search, Mario, Pyramid, Oscillation,
Approach, leave and fall, Squish probe, and Other columns for any column none of them
names. A click on a group's header opens or closes it. Every group starts closed, and its
header counts its columns and the ones filtered (docs/viewers.md, "The filter panel").
Every column
is a range, a min and a max box, either one empty for an open bound, under the least and
greatest value seen, except the columns the run names as categorical
(the `visualize` block's `categorical`, written into the parameters file with the rest; a
column written as text must be one of them, since the viewer reads a text only there, and
it shows every value as the CSV writes it, hex included). `Sampled` is such a column in
every tab without being named (the maintainer, 2026-10-13): 1 for a row the sample period
chose, 0 for a row the search forced. The ending forces a row for every departure, catch
and squish cancel, and for the dive recover's slide, rollout and landing stop. These
columns have a checkbox per value with the number of rows
holding it: checked values pass, and none checked passes every row. Enter in any box
applies every box as it is typed, so boxes typed in one after another go in together; a
checkbox applies itself when it is clicked. The maintainer asked for that in the database
viewer on 2026-12-13, and the two viewers have the same panel. A count follows the
filter on every other column, as a shop's facets do (the maintainer, 2026-10-13). With
`Phase == SWING` checked, every other column counts only the SWING rows. Phase's own
values keep their counts, so each still shows how many of its rows the rest of the filter
passes. A value stays listed at 0 when the rest of the filter passes none of its rows. A
range column's "seen" is the least and greatest value among the rows the whole filter
passes, the column's own bounds included (the maintainer, 2026-12-07): it says what is
left to filter. With `MarioFSpd >= 10` set, the "seen" under `MarioFSpd` begins at 10 or
above. From 2026-10-17 until then it followed the counts' rule, so a column's own bounds
left its "seen" alone. When the filter passes no row, every "seen" is empty. Counts and
ranges grow as the
run does; a
categorical column that passes 256 distinct values becomes a range, and its section says
so. The filters in force are listed at the top of the panel, as the grammar reads them (a
hex column's values in hex), each with a button that drops it, above a rule that separates
them from the sections; the list takes only the room its lines need, and Clear all drops
them all. The panel starts as the run's own
`filters`; every change re-reads the tab's CSV from the start under the new filter, at the
configured bin sizes, since the raw rows are not kept, the same cost an opening tab pays,
and a row that fails the filter is neither binned nor drawn. The filter is the tab's own
for the session and is written nowhere; the parameters file stays the search's. A min
above its max, or an entry that is not a number, is reported in the panel and changes
nothing; the plot's title names the filter in force. The Filters box in the window's bar
shows or hides the panel on every tab (kept in the settings file), and the sash between
panel and plot sets its width. Every cell of the CSV is a number (hex included, a name
after the hex in parentheses allowed) or, in a column the stage names categorical, a text;
a row with a cell that is neither counts as unreadable. The refresh rate is set in the
window and kept in
`analysis/visualizer/visualizer_settings.json` with the port, the segment cap and whether
the panels show, and next to it the
window shows what the viewer costs: its own CPU time over the last 30 seconds as a share
of one core and of the machine, from the process clock, which resolves to about 0.05% of
one core over that window. The viewer reads
only what the CSV gained since its last look, redraws only the selected tab and only when
rows came in, runs at below-normal priority so the brute forcer's threads win any
contested core, stops polling a run that finished (the search rewrites the parameters
file with `finished` and the row count), doubles a tab's bins past the cap, and stretches
its interval so that a redraw is never more than 5% of the wait before it: a big tab
redraws less often, not more expensively. The database viewer has the same filter panel,
the same arrows and the same scale, with its own way past the cap: a query that bins the
rows ("The database viewer" below; the code they share is `analysis/viewer_shared.py`,
and [docs/viewers.md](docs/viewers.md) is the spec of both).

Setup is none beyond `python` on PATH (3.9 or newer; the unlock script and the doc hook
need it already): on first start the viewer creates `analysis/.venv`, installs
`analysis/requirements.txt` (numpy, matplotlib) into it and re-executes itself from there;
later starts skip the install until the requirements file changes.
A small window says so while it installs, and `analysis/visualizer/visualizer.log` has the details
when nothing appears (on Windows the viewer is two `pythonw` processes, the venv's launcher
and the interpreter it runs). `TASFW_VISUALIZER_NO_BOOTSTRAP=1` disables the install,
which is how CI runs it. On Linux the window needs `python3-tk`. Headless,
`python analysis/visualizer.py --once --csv <file> [--out <png>] [--rows N] [--filter TERMS]`
renders one PNG, which CI does on `tasfw-tests/data/scattershot_sample.csv`, plain and
under a `--filter` whose drawn and filtered counts it pins; `--filter`
takes a filter as text in place of the parameters file's `filters`: terms such as
`MarioFSpd <= 8`, `3300 <= Frame <= 3400`, `Phase == SWING`, `Phase in SWING AIR`,
`Departed == true` or `MarioAction == 0x04000440`, ranges inclusive, separated by commas
or `and`, numbers decimal or hex, a text value after its column; `--categorical` names
the columns filtered by value when there is no parameters file. With
`TASFW_VISUALIZER_HEADLESS=1` in the environment the viewer tails a run with no window
instead, on the window's schedule with fixed defaults, and writes what it cost beside the
parameters file (`*.visualizer.summary.json`), which the perf suite gates
(docs/performance.md, "Tier D"); CI runs that mode too, on the sample with a finished
parameters file, and checks the summary and the image.

The CSV's columns are `Shot`, `Frame`, `Sampled` (1 for a row the sample period chose, 0 for
one the search forced; a checkbox column in every tab of the viewer) and then the stage
type's own:

| Stage type | Columns after the first three |
|---|---|
| every type | `MarioX`, `MarioY`, `MarioZ`, `MarioFYaw`, `MarioFSpd`, `MarioXVel`, `MarioZVel`, `MarioXzSpd`, `MarioXzYaw` (Mario's velocity over the ground: its x and z, its size, and its direction as a game angle like `MarioFYaw`, 0 toward +z and 16384 toward +x, 0 when he does not move; the viewer's Velocity button draws the arrows from the last two, and its Facing button, the choice at start, from `MarioFYaw` and `MarioFSpd`), `MarioAction` (in hex with the action's name after it, `0x04000440 (ACT_WALKING)` for walking; a filter on it reads the hex), `PlatNormX`, `PlatNormY`, `PlatNormZ` |
| `tilt-target` | plus `MarioYVel` |
| `dr-oscillations` | plus `Oscillation`, `Crossing`, `Phase` (the metric script's phase by name: `INITIAL`, `RUN_DOWNHILL`, `TURN_UPHILL`, `TURN_AROUND`, `RUN_DOWNHILL_PRE_CROSSING`, and two the search no longer reaches), `XzSum` (the tilt: the magnitudes of `PlatNormX` and `PlatNormZ` added) |
| `sc-ending` | plus `Phase` (`SWING` the run, `DIVE`, `BRAKE`, `EDGE` stopped on the platform, and `SWING` again with no approach once he walks at over 16 of speed and is still gaining, as he does after an oscillation's dive recover turn, `AIR` after the departure; the dive recover is three moves, the dive, the rollout and the landing, and a row is written where a move ends in a new block, so a dive recover the search had not seen before has a `DIVE` row on the dive's slide, one in the rollout and an `EDGE` row at its landing stop, `ACT_DIVE_SLIDE`, `ACT_FORWARD_ROLLOUT` and `ACT_FREEFALL_LAND_STOP`, all forced and with `Approach` `DIVE_RECOVER`; the slide to the edge is two moves, the dive and the slide to the departure, with a `DIVE` row on the slide and `Approach` `DIVE_SLIDE`), `Approach` (`NONE`, `DIVE_RECOVER`, `BRAKE`, `DIVE_SLIDE`, `CROUCH_SLIDE`, `RUN_OFF`: a dive with the pause buffer's START on its frame, or with a rollout after it, is the dive recover's; a dive with neither is the slide to the edge's; a crouch slide, Z on a run, is a `BRAKE` phase with its own approach, and its first frame's row is forced; a run off is a leave from a run at over 16 of speed, named on the departure's row and from there on, whatever the approach was until then; after a boost the value has `BOOST_` before it, `BOOST_BRAKE`, `BOOST_CROUCH_SLIDE`, `BOOST_DIVE_RECOVER`, which is the second dive recover, `BOOST_DIVE_SLIDE` and `BOOST_RUN_OFF`, and it is `BOOST` alone while the boosted run has no approach yet; the approach is carried to every later row of the lineage, the squish cancel's included, so rows filtered on `SquishCancel` still say which way Mario came, where `Move` says only which move ended on that row), `StepsX`, `StepsZ` (the 0.01 steps from the normal to the target on each axis, signed; without a target, to the hand-over's normal), `Departed` and `SquishCancel` (`true` or `false`; the stage's solution is the squish cancel, so `SquishCancel` true marks exactly the solutions, and the search forces every such row; the row is the frame before the squish, so its `MarioAction` is `ACT_DIVE` where the fall dived, the dive in the fall of the glossary in AGENTS.md, and `ACT_FREEFALL` where it did not), `MarioYVel`, and on a probed frame what the probe's recorded placement made of Mario a frame on, `ProbeAction` (hex and name, `0x00000000 (-)` where the probe did not run), `ProbeSpeed`, `ProbeHeight`, `SquishEdgeDist` (Mario's distance inside the squish edge by the face as the game places it, negative outside it), `Catch` (whether the next frame's face squishes him where he is: -2 not looked at, -1 no, 0 a squish no push of the probe cancels, else how many of its pushes the geometry admits, of 130: 26 distances from the shortest push the game allows, just over 52 units, to the longest, 115, each in five directions; the probe plays them in the game, the shortest first, until one cancels the squish), `LeaveAction` (on a departed row, the action Mario left the platform from, hex and name; `0x00000000 (-)` before the departure), `Boosted` (`true` or `false`: the run carries a dive recover's speed, a stick on the recover's landing stop's first frame having turned the stop into a run, a crouch slide, a turnaround or a dive at the landing's speed; every such row is forced; with the boost off every row has `false`), `CeilingStop` (`true` or `false`: in the air after the departure, a side face of the pyramid has stopped Mario's fall at the squish edge and he has no speed, on this frame or since an earlier one; on a squish cancel's row it tells the squish cancels with no speed from those that kept theirs; the glossary in AGENTS.md, "Ceiling stop"), `Move` (the move that made the row, by its name in the stage, `BOOST_DIVE`, `SECOND_DIVE`, `CROUCH_SLIDE`, `RUN_OFF`, `SNAKE` and the rest of `Scattershot_BitfsScEnding::CustomMoves`; `NO_SCRIPT` is the random frame and `-` the first row, which no move made; a move of several frames has one row, on its last frame; `Boosted`, `CeilingStop` and `Move` hold text, so the stage's `visualize.categorical` has to list them, as the committed config does, or the viewer reads no row) |

A categorical column is written as text where text makes sense (the maintainer,
2026-10-06): an enumeration by its names, a flag as `true` or `false`, the action in hex
with its name from the decomp in parentheses (`Sm64ActionNames.hpp`, generated from the
copied `Sm64.hpp` by `scripts/action_names.py`); counts stay numbers. The viewer reads a
text only in a column the stage names categorical; the name after a hex cell it shows and
leaves out of the comparison, so `MarioAction == 0x04000440` filters the cell above.

A `visualize` column or filter the stage does not emit is reported in the tab's title and the
log, and that tab stays empty.

# The official build

The official build is `bitfs-turn.exe` as CI builds it from a pushed commit. Only its runs
can be published to the solutions database, and a reader who makes a published run again
needs the very file that made it ("The solutions database"). A build made on your own
machine cannot be that file. The build picks its instruction set from the machine, and
MSVC writes the time of the build into the binary. Two more things differ even with the
official build's preset (`-Config Official`). A different version of the compiler
generates different code; each release's notes name the version CI used. And the binary
holds the paths of its source files, which begin with the folder it was built in: the
test cases built in for `--test` record their file names. So the official build is made
once for each commit, by CI, and kept.

`.github/workflows/official-build.yml` makes it on every push to `master`, and by hand for
any branch (on GitHub: Actions, "official build", "Run workflow"). It builds with the
`msvc-official` preset: MSVC, Release, the instruction set fixed at AVX2, and the commit
and the branch built into the binary. It releases the binary on GitHub as
`bitfs-turn-<commit>`, with its SHA-256 beside it in `bitfs-turn.exe.sha256`. A commit's
release is never replaced. The runs published from it name its SHA-256, and the same
commit built again would be another file. A later run of the workflow for the same commit
builds nothing and checks the release that is there.

Every build of `bitfs-turn` prints, when it starts, which build it is. Its run manifests
name the commit and the branch, or `null` for a local build:

```
build: the official build of commit <40 hex digits> on master
build: a local build; scripts/sc_db.py publish refuses its runs and takes the official build's (README.md, "The official build")
```

When its config names `publish`, as the committed one does, the official build says on
the next line that it will publish each ending stage's run as the stage ends ("Publishing
from the pipeline").

The official build runs on 64-bit Windows, on a processor with AVX2. It needs the latest
Visual C++ v14 Redistributable (x64), from https://aka.ms/vc14/vc_redist.x64.exe. A
program needs a Visual C++ runtime at least as new as the Visual Studio that built it. The
official build is made with Visual Studio 2026, so a machine whose runtime came with
Visual Studio 2022 needs the update.

Run it in a clone of this repository at its commit, with the copies of the game that
"Runtime inputs" describes. `python scripts/sc_db.py fetch` gets it ready to run. It
downloads the official build of the commit the clone is at into `build/releases/<commit>/`
and checks it against the SHA-256 the release lists. Beside the binary, `fetch` writes the
config committed at that commit, with `baseDirectory` set to the config's folder in your
clone. The binary reads that config when no `--config` is given, so it runs as
`build\releases\<commit>\bitfs-turn.exe`. A config already there is kept, since you may
have edited it for a run. A binary already there is checked, never replaced.
`fetch <commit>` gets another commit's build. If the commit has no release yet, `fetch`
says so: the workflow makes it a few minutes after the push.

`fetch` also carries over the changes you made to the previous build's config. It takes
the latest earlier build, in the commit's history, whose folder has a config. It compares
that config with the config committed at that build's commit, and makes the same changes
in the new config, setting by setting and stage by stage. The new config keeps its
comments and the new commit's own changes. Where both changed a setting, yours is kept,
and `fetch` shows both values. It lists what it carried over and what it could not: a
setting the new commit removed, which the build would refuse. Then it has the binary read
the config (`bitfs-turn --list`), and says so if the build refuses it.

Without `fetch`, name the config, since none comes with the binary: `bitfs-turn.exe
--config tasfw-bruteforcers/bitfs-turnaround/config.json`. A config's relative paths are
read from the config's own folder, unless it sets `baseDirectory`. So a config copied
beside the binary, which is read when no `--config` is given, needs
`"baseDirectory": "<the clone>/tasfw-bruteforcers/bitfs-turnaround"` as its first key.
Without it the paths point into `build\`, and the run stops at once with `error: config:
movie not found`. Start the binary from a terminal: started by a double click, its window
closes before the error can be read. What counts is the
file, not the machine: the runs it makes on your machine are the official build's, and
`publish` takes them. `publish` and `m64` also download the official build into
`build/releases/<commit>/` when they need it.

The binary is not committed to the repository (the maintainer, 2026-12-09). The release
keeps it, and a commit cannot hold its own build: the build names its commit, so only a
later commit could add it (docs/solutions-database.md, "The official build, ready to
run").

**The determinism check.** A run that stores no inputs is made again on the reader's
machine to get a row's movie. That works only if a deterministic run finds the same squish
cancels on every machine. So with every official build the workflow makes one
deterministic run on two machines and compares the two. On two runners of different
Windows images, `windows-2022` and `windows-2025`, the release's binary runs
`tasfw-bruteforcers/bitfs-turnaround/determinism-check.json`: the ending from the
southwest example's last crossing, 5,000 shots on 4 threads, deterministic, with the cost
model off so that the work counts are exact. That config names no `publish`, so the check
publishes nothing ("Publishing from the pipeline"). It then writes the movie of the run's first
squish cancel (`--export-solution 0`). `scripts/determinism_check.py` compares the two runs:
the solutions file by its SHA-256 and its count; the frame advances, saves and loads; the
binary, the game and the source movie; and the movie written. Any difference fails the
workflow. The check needs the game, so it runs only where the `LIBSM64_KEY` secret is, as
PR CI's game steps do. It is not part of PR CI, since the framework does not depend on the
official build (the maintainer, 2026-12-04).

The same run on your machine, with the release's binary and copies of the game in `res\`:

```
bitfs-turn.exe --config tasfw-bruteforcers/bitfs-turnaround/determinism-check.json --stage ending --export-solution 0 --out check.m64
```

It writes its manifest to `build\determinism-check\solutions\ending.run.json`. Copy it as
`run.json` into a folder with `check.m64`, and compare that folder with another machine's:
`python scripts/determinism_check.py <folder> <folder>`. The workflow keeps its two runs'
folders as artifacts, `determinism-windows-2022` and `determinism-windows-2025`, each with a
`machine.txt` that says what the machine was. The game has to be the same build on both
machines: CI's is bitfs-sbb's, which `scripts/unlock_libsm64.py` makes. Wafel v0.8.1's
game, the build docs/libsm64.md calls pinned, gave the same run too when it was tried, but
the script then reports the game's hash as different. The run keeps 46 squish cancels. It
takes 23 s on the maintainer's machine, and 50 to 55 s on GitHub's runners, which have 4
processors. When the workflow first ran, its two runners and the maintainer's machine
made the same run, the same in every value (docs/solutions-database.md, "Built").

`scripts\build.ps1 -Config Official` builds with the same preset on your machine. It names
no commit, so it is still a local build: it shows that the preset builds, and its runs
cannot be published.

# The solutions database

`scripts/sc_db.py` keeps the squish cancels of published runs in a store of Parquet files,
which DuckDB reads in place, with nothing loaded into a database first (ROADMAP 4.7; the
design is
[docs/solutions-database.md](docs/solutions-database.md)). The store is on Cloudflare R2,
in the bucket `sm64-bitfs-squish-cancels`. A mirror, a folder that holds the squish cancels
of the store that pass a filter, is read the same way, and so is a store of your own in a
folder.

```
python scripts/sc_db.py publish <output directory or run manifest> [--inputs stored|none] [--by <name>] [--yes]
python scripts/sc_db.py sql [<query>] [--rows <n>]
python scripts/sc_db.py m64 <run> <ordinal> -o <out.m64> [--push <n>] [--exe <bitfs-turn>] [--config <file>]
python scripts/sc_db.py mirror <folder> [--where <condition>] [--setup <pyramid>/<corner>/<edge>[/<answer>]]...
python scripts/sc_db.py mirror <folder> --delete [--yes]
python scripts/sc_db.py retract [<run>...] [--commit <sha>] [--reason <text>] [--by <name>] [--yes]
python scripts/sc_db.py merge [--yes] [--keep-hours <hours>] [--file-mb <MB>]
python scripts/sc_db.py migrate [--yes]
python scripts/sc_db.py fetch [<commit>]
```

Each but `fetch`, and `mirror` with `--delete`, takes `--store`: `r2://<bucket>`, or
`r2://<bucket>/<folder>` for a store in a folder of a bucket, or a folder on a disk.
Without `--store` the store is the one the environment variable `SC_DB_STORE` names, and
without that the store on R2, `r2://sm64-bitfs-squish-cancels`.

The store on R2 needs a key, in a file of yours, the key file: `sc_db_keys.json` in the
folder of the settings file below, `%APPDATA%\tasfw\` on Windows, `~/.config/tasfw/` on
Linux and `~/Library/Application Support/tasfw/` on macOS. The environment variable
`SC_DB_KEY_FILE` names another file. It holds a key for each bucket: the account's id, and
the two values Cloudflare shows when the bucket's token is made, its Access Key ID and its
Secret Access Key:

```json
{
  "sm64-bitfs-squish-cancels": {
    "accountId": "<the account's id>",
    "accessKeyId": "<the token's Access Key ID>",
    "secretAccessKey": "<the token's Secret Access Key>"
  }
}
```

You make the file in either of two ways. Key… in the database viewer's store window takes
the three values in boxes and saves them for the bucket of the store in its box ("The
database viewer"). It first reads the bucket with the key, and saves the key only if R2
takes it: a wrong value is said in the window, and nothing is saved. Or write the file in
any editor. No command of `sc_db.py` writes it, and a command that needs the key and finds
none prints where the file goes and this text. On Linux and macOS the file has to be
yours alone. Key… saves it that way; a file you write yourself needs `chmod 600`. The tool
refuses the file while other users can read it. On Windows the folder is yours alone
already. Each reader is to get a key of their own from the maintainer, a key that only
reads; the publisher's key also writes
(docs/solutions-database.md, "Setting up the store on R2"). The readers' keys come last,
and until then the publisher's key is used for everything (the maintainer, 2026-12-04).
Keep the key as you would a password: in the key file and a password manager, never in the
repository, the pipeline's config, an environment variable or a chat (the maintainer,
2026-12-12). `sc_db.py` never prints it: where a message would show one of its values, it
shows the field's name, such as `<secretAccessKey>`.

The tool runs in its own environment, `scripts/.sc_db-venv`, which it makes on its first
start from `scripts/sc_db_requirements.txt`. It makes it with the Python it was started
with, and DuckDB 2 needs 3.11 or later, so start it once with such a Python (on Windows,
`py -3.12 scripts/sc_db.py ...`). After that it runs in its environment whichever Python
starts it.

`sc_db.py` and the database viewer keep this machine's settings in a file of yours:
`tasfw\sc_db.json` in `%APPDATA%` on Windows, `~/.config/tasfw/sc_db.json` on Linux (in
`$XDG_CONFIG_HOME` when that is set) and `~/Library/Application Support/tasfw/sc_db.json`
on macOS. The environment variable `SC_DB_SETTINGS` names another file. It holds the list
of the mirrors made on this machine (below) and the store last chosen in the database viewer.

`publish` reads an ending stage's run manifest: the one it is given, or the one in the
output directory's `solutions/`. The pipeline runs it after each ending stage of the
official build when its config names `publish` ("Publishing from the pipeline"). It exits
0 only when the run is in the store. It exits 1 when it refuses the run, or when its
question is answered no. It refuses the run unless all of these hold:

- the stage is an ending, and its manifest names its setup;
- the run was made by the official build of a commit ("The official build"). `publish`
  downloads that build from the commit's release into `build/releases/<commit>/` and
  compares its SHA-256 with the one the manifest names. A run is refused if a local build
  made it, if its commit has no release, or if the file that made it is not the
  release's;
- the solutions file and the hand-overs beside the manifest are the ones the run wrote and
  read (by their SHA-256), so a run's `solutions/` folder can be moved or copied before it
  is published. A solutions file that is gone was most likely removed by an earlier
  `publish` of the run, to another store (below);
- the game's DLL is one of two builds: bitfs-sbb's, which `scripts/unlock_libsm64.py`
  unlocks, or wafel v0.8.1, the build docs/libsm64.md calls pinned
  (docs/solutions-database.md, "Which game builds a run may be made on");
- the source movie is the file committed under its path at the run's commit, which has to
  be in your clone (`git fetch` it when it is not);
- there is a way back to the movies: the inputs are stored (the default), or the run was
  deterministic (`--inputs none`);
- the run found a squish cancel and is not in the store already, and at least one of its
  squish cancels is not a duplicate (below);
- every solution's inputs run without a gap from the start frame to the frame before its
  squish, every metric has a column, and every float is a 32-bit float;
- in a run that worked out its pushes, every solution lists them as `bitfs-turn` writes
  them: numbers in the table of pushes, in ascending order and each once, as many as its
  `pushCount`, with its `pushShortest` and `pushLongest` the distances of the first and the
  last, bit for bit. In a run that did not, no solution lists any.

A run whose squish cancels were not played on the game is published too: a stage on the
corner with its replay check turned off (`"replayOnGame": false`). Its rows say so, in
the column `checkedOnGame` (the maintainer, 2026-12-04). It is true where the squish
cancel was played on the game before it was kept: by a stage on the game, or by a corner
stage's replay check. It is false where it was not. Rows published before the column
existed read it as empty; every one of them was checked, since `publish` refused the
others then. A movie is checked on the game when `m64` makes it, whatever the column says.

Two columns are about the track platform (the maintainer, 2026-12-06; "On the track
movie"). `trackPlatformContact` is true where Mario touched the platform after he
started it: on a frame the stage played up to the squish, or on the squish's frame under
one of the row's pushes. `trackPlatformIndex` is the platform's index on the frame
before the squish, 0 for a platform that never started. Each is empty where the run
could not know it, and in every row published before the columns existed. A run that
has the values replaces the rows of the same squish cancels that lack them, by the rule
for duplicates below. Since 2026-12-12 the store keeps the squish cancels of each answer
in `trackPlatformContact` in a folder of their own, inside the setup's folder: `true`,
`false`, and `NULL` for the rows that could not know it (the maintainer;
docs/solutions-database.md, "The store"). So a filter or a mirror that names the setup
and the answer reads only that folder.

Four columns are Mario's velocity over the ground on the frame before the squish (the
maintainer, 2026-12-07): `xSpeed` and `zSpeed`, its x and z; `xzSpeed`, its size; and
`xzYaw`, its direction as a game angle like `faceYaw`, 0 toward +z and 16384 toward +x.
In a fall they are not `fSpd` along `faceYaw`: the strain moves Mario sideways as well.
The database viewer draws its arrows from the last two. They are empty in every row
published before the columns existed, and the database viewer does not draw such a row
("The database viewer"). A run that finds one of those squish cancels again replaces its
row, by the same rule for duplicates.

`squishAction` is Mario's action on the frame before the squish (the maintainer,
2026-12-08), as `leaveAction` is his action on the frame before the departure. A squish
cancel that ends in a dive has `ACT_DIVE` there, one that ends in a plain fall
`ACT_FREEFALL`. It is empty in every row published before the column existed, and a run
that finds one of those squish cancels again replaces its row.

`leaveFirstPerson` says whether Mario left the platform by the C-up NUT spot trick (the
maintainer, 2026-12-16; the glossary in AGENTS.md). In first person he began a frame on a
NUT spot, walking or slowing down at 1 of speed or under. The slowdown stopped him, and he
fell on that same frame with no step of his own on the ground. The frame ends with his
vertical speed at -4, which is the proof that the trick worked. Where that frame is a
hover, he departs a frame or more later, from the air, and the column is true as well. It
is also true where a frame of the trick's fall lands him back on a NUT spot, which drops
him again a frame later, and that drop is the departure. A run with `moves.airNutSpot`
above 0 makes such leaves: the trick's frame is a hover and the next frame is the
landing (ROADMAP 4.56). The row's `nutLandings` does not count that landing, since it
comes before the departure. A C-up press turns the camera's C-up mode on, and
Mario is in first person from the next frame. With the camera zoomed out, as the source
movies have it, a press only zooms it back in.

The column was added on 2026-12-09, and until 2026-12-16 the builds set it for every
departure in first person. Nearly all of those are a plain step off the edge at over 1 of
speed, which is not the trick. So the column is a corrected flag: `sc_db.py` keeps a true
value only where the row's leave is the trick's, wherever it reads a row, and a `merge`
writes the files again with the corrected values (docs/solutions-database.md, "A
corrected flag"). None of the 7,489 rows the store had marked on 2026-12-16 is the trick,
and the merge on R2 that day unmarked them in the files.

The column took the place of `leaveCUp`, which said whether C-up was held on the frame
Mario left on, and so said nothing about him. That column is dropped: the views leave it
out, and the next `merge` rewrites the files that still have it
(docs/solutions-database.md, "A dropped column"). `leaveFirstPerson` is empty in every row
published before it existed, and a run that finds one of those squish cancels again
replaces its row.

The store keeps one copy of each squish cancel (the maintainer, 2026-12-05). Two squish
cancels of one setup are duplicates when their state is the same: the squish frame,
Mario's x, y and z, his forward and vertical speed, his facing, and the pyramid's normal,
the values `--export-row` checks against the game. Their inputs, how Mario left the
platform, and the run and its seed may differ. Two copies that both say whether Mario
touched the track platform, and say it differently, are not duplicates: the store keeps
both (the maintainer, 2026-12-12). A copy that says nothing of it is a duplicate of one
that does. `publish` leaves out a squish cancel whose
state comes earlier in the run or is in a row of the store, and before it asks whether to go ahead it says how
many it leaves out and which runs hold their copies. The rows it adds keep their numbers
from the solutions file, so the numbers have gaps, and `m64` of a number left out says so.
The run's row keeps the run's own count in `solutions`. A copy that has a value in every
column where the stored row has one, and in at least one more, replaces that row instead:
as when a column was added after the row was published, or when the run worked out its
pushes or stored its inputs and the row's run did not. The views leave a replaced row out
at once, the manifest lists it (`replacedRows`), and the next `merge` deletes it. The rows
of retracted runs do not count. A publish that another publish to the same setup
overtakes is refused, and has to be run again. The check reads the state's columns for
every row of the setup, about 10 bytes a row. On the store on R2 as it was on 2026-12-05,
a run of 6,602 squish cancels was checked in 1.3 to 1.5 s, about 1 s of it opening the
store (docs/solutions-database.md, "Duplicates").

Then it builds the run's input tree: the inputs its squish cancels share, each stretch
stored once (docs/solutions-database.md, "The input tree's table"). It puts every row's
inputs back together from the tree and compares them with the solutions file. It writes
the rows, the tree and the run's row as Parquet, in a temporary folder, and the table of
pushes when the store has none yet. It shows the rows, the bytes, and the bytes a row of
the inputs and of the pushes. It also shows the size after the publish, and the
price a month that size costs on R2: the bucket's for the store on R2, and for a folder
what the folder would cost there. Then it asks before it adds them; `--yes` does not ask.
A run is named by its start time, UTC, and 8 digits of its manifest's SHA-256:
`20261204-042952-4a982fdf`.

Once the run is in the store, `publish` removes the run's solutions file (the maintainer,
2026-12-08). The store then has its squish cancels and their inputs, and the file is the
largest a run writes: 792 MB for 37,884 squish cancels. No second copy of that size is
kept in the repository; a mirror of the store may be there. `publish` says what it
removed. The run manifest, the hand-overs and the run's other files stay. The file stays
in three cases, and `publish` says which: with `--inputs none`, where the file is the
only copy of the inputs; for a retracted run; and when the file has changed since the run
wrote it. To remove the file of a run that is in the store already, give `publish` the
run again: it removes the file, and then refuses the run as already in the store. Two
things follow. A run is published to one store, and a mirror copies from a store what
passes its filter. And
`scripts/ending_coverage.py`, which reads solutions files, cannot read a published run
(docs/solutions-database.md, "No second copy of a published run").

R2 puts no cap on the bill, so `publish` watches it. When the price after an upload to R2
would be over $20 a month, it asks even with `--yes`, and refuses when nobody is there to
answer. $20 is the maintainer's figure (2026-12-04); the environment variable
`SC_DB_ASK_ABOVE` changes it. It is not a limit: a yes goes past it.

The files go in first, each written only where the store has no file of its name. Then
`schema.json` and `manifest.json` are written, each only if nobody changed it since it was
read; if somebody did, `publish` reads it again and adds to that. So two publishes at once
both get their runs in when they go to different setups. Of two to the same setup, the
second is refused and has to be run again, since its check for duplicates did not see the
other run's rows (above). A reader goes by the manifest, so no reader sees a run until all
its files are there.

`sql` prints the statements that open the store in DuckDB: a view over each table,
`squish_cancels`, `runs`, `inputs` and `bully_pushes`, and the macros. `bully_pushes` is
the table of every push the probe can make, by its number: a row's `pushes` lists the
numbers of those that cancel its squish. Two macros give a push's distance and angle from
its number, the values of its row in that table: `push_distance(push)` and
`push_angle(push)`. A filter on a row's pushes is fastest written with them, as in
`len(list_filter(pushes, lambda push: push_distance(push) >= 100)) > 0`
(docs/solutions-database.md, "The table of pushes, and a squish cancel's pushes"). The
others give the pyramid as it is on a frame near the squish, worked out as the game works
it out, to the bit, with no interaction with Mario on any frame:
`pyramid_normal(pyraNormX, pyraNormY, pyraNormZ, squishFrame, departureFrame, frameOffset)`,
its normal at the start of the frame `frameOffset` frames after `squishFrame`, 1 being the
pyramid the squish cancel uses, `pyramid_floor_height(pyramid, normal, x, z)`, the height
of its top at a point, and
`pyramid_ceil_height` and `pyramid_ceil_normal_y`, with the same arguments, the height of
the side over the point and the y of that side's normal (docs/solutions-database.md, "The
pyramid on a frame", has them all, with an example). The
`squish_cancels` view adds `approachName`,
`leaveActionName` and `squishActionName`, the names behind the numbers in `approach`,
`leaveAction` and `squishAction`, and `pyramid`, `corner`, `edge` and
`trackPlatformContact`, taken from the names of its folders. A row stores the numbers
only. Mario's actions, `leaveAction` and
`squishAction`, are printed in hex, as the game's header writes them: `0x0C400201` is
`ACT_IDLE`. The `runs` view has each run's settings in `config`: its config as JSON,
without the comments and the keys that start with `_`, for queries that filter on them
(docs/solutions-database.md, "Filtering", has an example). The views leave out
the rows of retracted runs (below), and the rows that a copy with values in more columns replaced
(above). A view has every column of its table, even one that
none of the store's files has yet, such as a column added to `sc_db.py` since the
store's last publish: that column is empty in every row. For the store on R2 the
statements begin with the key and the settings of docs/solutions-database.md,
"Filtering". The key is printed as three
placeholders, `'<accessKeyId>'` and the like: put your key's values in their place to
paste the statements into DuckDB yourself. Given a query, `sql` runs it after them, with
your key, and prints the first rows of the result:

```
python scripts/sc_db.py sql "SELECT run, ordinal, fSpd, edgeAlong, approachName FROM squish_cancels WHERE framesToSpare > 0"
```

`m64` makes a row's movie in one of two ways, whichever its run has. From a run that
stores its inputs, it puts the row's inputs back together from the run's input tree and
hands them to `bitfs-turn --export-row` with the run's source movie. Any build does that:
`--exe`, else the one in `build\Release\out`. The game is the config's (`--config`, else
the `config.json` beside the executable). The movie is written only if the game reaches
the row's state bit for bit.

From a deterministic run that stores no inputs, `m64` makes the run again. It needs the
run's own build: it downloads the official build of the run's commit from its release, or
takes `--exe`, which has to be that same file. It writes the run's config into
`analysis/reruns/<run>/` with three changes: this machine's copies of the game (where
`--config` has them, else the config beside `build\Release\out`'s `bitfs-turn`, else the
committed one), that folder for the output, and the viewer turned off. A build from
before 2026-12-07 could also write a movie for every solution, and that is turned off
too where the run's config asks for it. Nothing the search reads changes. The run's config and hand-overs come from
the store, and the hand-overs go into the same folder. Then it runs `bitfs-turn --stage
<stage> --export-solution <ordinal>` there.
That takes as long as the run took, and as many copies of the game as the run had
threads. The movie is written only if the rerun kept as many squish cancels as the run,
and its squish cancel with the row's number matches the row bit for bit. The rerun's
files stay in `analysis/reruns/<run>/`, so the run's other movies take seconds: they come
from its solutions file through `--export-row`. The run's own build makes them, so a build
from before 2026-12-12 writes them without the five seconds of no input at their end.

`--push <n>` plays one of the row's bully pushes once the movie is made, `n` a number from
the row's `pushes`. It runs `bitfs-turn --export-row --push` with the run's own config and
hand-overs, made to run on this machine as for a rerun, and prints what the row does not
hold: where the bully stands for that push and Mario after it. A run that did not work out
its pushes, or a push the row does not list, is refused before anything is played.

`mirror <folder>` makes a mirror: a folder that holds the squish cancels of a store that
pass a filter, with what their movies need (the maintainer, 2026-12-09). The filter is
`--where`, a condition on the `squish_cancels` view as a query of `sql` writes one, and
`--setup 84/3/x` for a setup, which can be given more than once. A fourth part keeps one
answer on the track platform: `--setup 84/3/x/true`, `84/3/x/false`, or `84/3/x/null` for
the rows of runs that kept no record of it. Give either, both, or neither for every
squish cancel. The condition may ask the runs table about a row's run,
as the database viewer's New mirror… writes a filter on the runs' settings:
`run IN (SELECT run FROM runs WHERE (config->>'$.sweepRun.tilt')::DOUBLE >= 0.65)`. A
sync applies the filter to a run once, when it first reads the run
(docs/solutions-database.md, "Mirrors"). `--store` names the store to copy, as for the other
commands. The folder has to be new or empty.

Making a mirror reads the store's rows once, as the store's views give them, and the folder
keeps only those the filter passes. DuckDB writes them to the disk as it reads, with its
memory held to 1 GB, so the disk never holds more than the mirror. It reads only the
columns and the parts of the files that the filter needs. A filter on the setup and on the
answer on the track platform reads no row of the other folders, only the small footers
of their files. A mirror of R2 by `fSpd >= 25`,
706 squish cancels from 25 of the store's 41 runs, took 5 s. It downloaded 27 MB of the
store's 99 MB file of squish cancels and 4 MB of input trees, and it is 0.56 MB on the
disk (2026-12-09). R2 charges nothing for downloads. A mirror also holds its rows' input
trees, cut to the nodes
those rows need, the runs table, the table of pushes, the configs of its runs and their
source movies. The store has kept each run's source movie since 2026-12-12, for the
database viewer's release, which has no clone to take it from ("The database viewer as a
download"). A sync
fetches any source movie of its runs that the mirror lacks, and says when the store has
no copy of one yet: the first publish of a run made from that movie uploads it. A run's
hand-overs, which a push (`m64 --push`) and a rerun need, are read from the store the first
time one of them needs them, and then kept in the mirror. A movie of a row whose run stores
its inputs needs neither: it took 0.5 s from that mirror, where the same movie took 2.9 s
from R2 (2026-12-09). The first push played for any row of a run fetches the run's
hand-overs, about 1.6 MB: it took 1.0 s, and later ones 0.6 s. A mirror that took every
run's hand-overs would be mostly hand-overs: that small mirror would have been 40 MB.

A mirror is read with `--store <folder>`, by `sql`, `m64` and the database viewer, and
then nothing is fetched over the network: a filter that the rows' order cannot speed up
runs at the disk's speed (docs/solutions-database.md, "Filtering"). Keep it on an SSD:
from a hard disk, a query that reads a few columns took 22 to 35 times as long as from an
SSD, about as long as over a home connection. A mirror is only read: `publish`, `merge`
and `retract` refuse it and name the store it copies.

A mirror is brought up to date only when you ask (the maintainer, 2026-12-09): by
`mirror <folder>` again, or by Sync in the database viewer. Nothing else changes it, a
publish included. It keeps the filter it was made with: given another, `mirror` refuses,
since another filter is another mirror. A sync reads only the store's files that hold a run
the mirror has not checked yet, and of those only the new runs' rows. It adds the rows
that pass the filter, and leaves out the rows of the store's retracted runs, as the
store's views do. Where a new run's row has the state of a row the mirror holds, the new
row replaced the old one in the store (the store keeps one copy of each squish cancel), so
the mirror leaves the old one out too, unless the two give different answers on whether
Mario touched the track platform. A sync that is stopped leaves the mirror as it was,
and the next one removes what it left behind.

`mirror` puts the folder on this machine's list of mirrors, which the database viewer
lists. `mirror <folder> --delete` deletes a mirror, after asking unless `--yes`: its files,
its folder unless that holds files of yours, and its place on the list. The store it
copies is not touched. A mirror made by an `sc_db.py` from before 2026-12-09 copied whole
files of the store, and it has no list of the runs it checked, so it cannot be brought up
to date by a filter: delete it and make it again. A mirror made before 2026-12-12 is in the
first layout of the folders: `migrate --store <its folder>` moves it to the second (below).

`retract <run>...` withdraws runs found to be wrong, with a `--reason`. `--commit <sha>`
withdraws every run of that commit's official build. The store's manifest lists the
retracted runs, with who withdrew them and when. From then on the views leave their rows
out, the `runs` view says `retracted` for them, and `m64` gives the reason. The rows stay
in the files until the next `merge` drops them; a run's own row stays, marked. A squish
cancel that another run found too goes with the retracted run, since the store has no
other copy of it (the maintainer, 2026-12-05).

`merge` does two kinds of work on the store's files, kept apart (the maintainer,
2026-12-09). First, in each folder of a table, it combines the small files into files of
about 1 GB (`--file-mb`), when there are two or more. A file is small when it is under
half that size. Small files that add up to more than half that size become files of at
least about half of it, which later merges leave alone. Small files that add up to less
become one small file, which the next merge combines again with what was published since.
The squish
cancels are written in the order filters skip by (docs/solutions-database.md, "Filtering
102 million rows"). Second, a file that is not among those and holds rows to drop is
written again on its own, without them: the rows of a retracted run, and replaced rows. So
is a file that still has a column dropped from its table, and `merge` then takes that
column out of `schema.json` (docs/solutions-database.md, "A dropped column"). Written on
its own, such a file holds only runs it held before, which a mirror has checked already,
so a sync does not read it; combined with other files, it would be read whole for their
new runs. `merge` also drops repeats of a squish cancel published before `publish` looked
for them, among the rows of each file it writes, and keeps the earliest run's row. For a run published
before the `runs` table had its `config` column, `merge` fills that column in when it
rewrites the run's row, from the run's config under `configs/`. It shows what it made
and the price after, and asks as `publish` does. The new files go in first; then one write
of the manifest puts them in the old ones' place. The old files stay in the store for 24
hours (`--keep-hours`). A reader whose session opened the store before, or a sync of a
mirror that read the manifest before, still finds them. A `merge` run after that time
deletes them.

`migrate` moves a store, or a mirror given as `--store <its folder>`, to the folders of
2026-12-12 (docs/solutions-database.md, "The store"). Until then each setup had one
folder, and the files held `trackPlatformContact` as a column: the first layout. The store
on R2 was moved on 2026-12-12. `migrate`
writes each file of the squish cancels again, a file for each answer its rows have, in
that answer's folder, and checks that no row is lost. It shows what it will write and
asks, as `publish` does, unless `--yes`. In a store the old files stay for 24 hours, as
after a `merge`; in a mirror they are deleted at once. Every other command refuses a store
or a mirror in the first layout, and names `migrate`. Run it on a store while nothing
publishes to it. A publish during the move can be refused, and then has to be run again
with the command its log gives. Or it can make `migrate` refuse, and then `migrate` has to
be run again.

An `sc_db.py` from before 2026-12-12 is not stopped from writing to a store in the new
layout (the maintainer, 2026-12-12). Its publish puts the run's file where the first
layout had it, and every query on the store then fails with "Hive partition mismatch",
whichever `sc_db.py` makes it. The official build of an earlier commit does this when it
publishes from the pipeline in a clone at its commit, since the pipeline runs that
commit's `sc_db.py`. `migrate` repairs such a store: run again, it moves those files into
the answers' folders, and the run's squish cancels are kept. A merge or a retraction by an
older `sc_db.py` leaves the store readable.

Every command, `migrate` among them, refuses a store or a mirror in a layout newer than
the one it reads, and says that a newer `sc_db.py` reads it: `git pull` first (ROADMAP
4.52). Such a command would not know the newer layout's folders, and one that writes the
manifest would put the older layout's number back. `mirror --delete` still deletes such a
mirror.

`fetch` reads no store. It gets the official build of a commit ready to run: the binary
from the commit's release in `build/releases/<commit>/`, and a config beside it whose
paths point into your clone ("The official build").

# The database viewer

`analysis/db_viewer.py` shows the squish cancels in the solutions database as arrows of
Mario's position and of his velocity over the ground, as the viewer shows a run's CSV,
beside the same filter panel. A result of more than 200,000 rows is binned, by a query you can read and change.
It also makes movies of the squish cancels you pick (ROADMAP 4.7; the design is
docs/solutions-database.md, "The database viewer", and the spec
[docs/viewers.md](docs/viewers.md)).

On Windows, double-click `analysis\db_viewer.cmd`. On Linux, run `analysis/db_viewer.sh`,
or double-click it where your file manager runs scripts. Both start it with no argument,
as does

```
python analysis/db_viewer.py [--store <store>] [--exe <bitfs-turn>] [--config <file>]
```

The viewer starts with the store window. It lists this machine's mirrors and the store on
R2, and its box takes any store: a folder, or `r2://<bucket>[/<folder>]`. Folder… picks a
folder. Under the box it says what a folder in it holds: a mirror, with the store it
copies, its filter and when it was last brought up to date, or a store of its own. The box
starts with the store you chose last; until you have chosen one, with the
store `SC_DB_STORE` names, else the store on R2 with your key ("The solutions database").
Press Enter or Open to open it, or choose another first. When the store opens, the main
window takes the store window's place. When it cannot be opened, the store window stays,
with the reason in red: choose another store, or Cancel to quit. `--store` opens a store at
once, for one start; the store window then shows only if that store cannot be opened.
Delete mirror deletes the mirror in the box, after asking, as `sc_db.py mirror --delete`
does. It refuses the mirror the viewer has open, whose files the viewer reads.

For a store on R2, the line under the box says whether your key file has a key for its
bucket, and Key… beside Folder… saves one (the maintainer, 2026-12-12). Its window has a
box for each of the key's three values: the Account ID, the Access Key ID and the Secret
Access Key, which shows as dots. The boxes start empty, and a key saved before is never
shown. Save reads one byte of the bucket with the key, which takes about a second. Only if
R2 takes the key does it save it in the key file, beside the keys the file holds for
other buckets. Otherwise it saves nothing and says why, as far as R2's answer tells:

- R2 made no secure connection to the address of the Account ID. The Account ID is then
  most likely wrong.
- R2 knows no token with the Access Key ID in the account of the Account ID. One of the
  two is wrong, or the token was deleted.
- The Secret Access Key is not that token's secret.
- The token may not read the bucket.

A store the viewer has open keeps the key it was opened with until it is opened again.

The store line at the top of the main window names the store it reads, and for a mirror
the store it copies, its filter and when it was last brought up to date. Change… beside it
opens the store window again, and a store opened there replaces the main window with one
on that store.

Each Run reads the store as it is when the Run starts (the maintainer, 2026-12-09). The
Run reads the store's manifest first. When the store has changed since the last query, by
a publish, a merge or a retraction, or for a mirror a sync, the viewer makes its views
again before the query, and the status line says so. When nothing has changed, that costs
one small request to R2, or a read of a file on the disk for a store in a folder.

New mirror… beside Change… makes a mirror ("The solutions database"). Its window offers
the store open, or for a mirror the store that mirror copies, and the panel's filter,
which you can edit; a filter on the Run config's settings is taken too. The folder is a new one under `analysis/mirrors/`, or any new or empty
folder you name. Make makes the mirror and shows what `sc_db.py mirror` prints as it
works; Stop ends it, and Open it opens the mirror made in place of the store open. The
main window goes on with its queries meanwhile. Sync, while a mirror is open, brings it up
to date with its store by its own filter, as `sc_db.py mirror <folder>` does. The status
line shows how it goes, the button reads Stop meanwhile, and Run, the movies and Change…
wait until it has ended.

The database viewer runs in `sc_db.py`'s environment, `scripts/.sc_db-venv`, and makes it
on its first start as `sc_db.py` does, so that start needs Python 3.11 or later. The
Windows launcher makes that start with the newest Python you have, in a console that shows
the environment being made; after that it opens no console window. From a console, start
it once with such a Python (on Windows, `py -3.12 analysis/db_viewer.py`). The
environment's requirements include matplotlib for the database viewer. An environment made
before that gets it on its first start.

The window has the store line at the top, the partition section over the filter panel on
the left, the plot, the query box under the plot and a table of rows at the bottom.
Nothing is queried until Run.

The partition section has the four things the squish cancels divide by first, which are
also the store's folders (the maintainer, 2026-12-12; the pyramid 2026-12-14). It is
always shown, with a checkbox for each value:

```text
Partitions
Platform         [ ] X-   [x] X+
                 X-   X+
Corner           [ ]  [ ]  Z-
                 [x]  [ ]  Z+
Axis             [x] along x   [ ] along z
Track platform   [x] unassisted   [ ] assisted
```

Platform is the pyramid the squish cancels are on, the store's `pyramid`: X- is the one
toward -x, at object slot 83, and X+ the other, at slot 84, the committed setup's. Corner
is the corner of the pyramid the squish cancels are at, with the four corners laid
out as the plot shows the level, -x on the left and -z at the top. So the box you check
is where the plot shows the squish cancels. The store's `corner` is another corner: the
one the oscillations ran in, a neighbour of the squish's. The section works it out from
the box and the axis: the box at the bottom left, X- and Z+, is the store's corner 3 along
x, and the box at the top right, X+ and Z-, is the store's corner 3 along z. Axis is the
axis the squish edge runs along: along x is uscx, along z is uscz. Track platform says
whether Mario touched the track platform: unassisted where he did not, assisted where he
did. Any boxes may be checked together. A line with some of its boxes checked passes the
rows whose value is checked. A line with all of its boxes checked, or none, passes every
row. So a row of a run that kept no record of the track platform passes only while both
of the Track platform boxes are checked, or neither is. At every start X+, the box X- and
Z+, along x and unassisted are checked, whatever the store: the pyramid at slot 84, the
store's corner 3 along x, the work in hand. The section's conditions come first in the
panel's query, as in `WHERE pyramid = 84 AND corner = 3 AND edge = 'x' AND
trackPlatformContact = false`, and DuckDB then reads only
those folders. The panel's counts
and ranges are made under them, and New mirror… takes them. The list of filters at the
top of the panel does not show them, since the section does, and Clear all leaves them as
they are. docs/viewers.md, "The partition section", has the rest.

The panel works as the viewer's ("The viewer" above). It has a section for each column of
`squish_cancels` but nine, in groups that open and close as the viewer's do: Mario
at the squish, Place at the squish edge, Pyramid, Pyramid on a frame offset (below),
Approach, leave and fall, Bully pushes, Track platform and Run, then a last group, Run
config, for the runs' settings (below).
Four of the nine are the partition section's: `pyramid`, `corner`, `edge` and
`trackPlatformContact`.
Two are `pushes`, the list of bully pushes that cancel the
squish, and `inputsTail`, the row's last frames of input as bytes: neither a range nor a
checkbox can filter those. The other three are `approachName`, `leaveActionName` and
`squishActionName`: the panel shows their names beside the numbers of `approach`,
`leaveAction` and `squishAction` instead, as in `1 (DIVE_RECOVER)` and, for an action in
hex, `0x04000440 (ACT_WALKING)`. The table of rows shows the actions in hex too. The columns `schema.json` marks
categorical have a checkbox for each value. Every other column has a
box for its least value and one for its greatest; in a text column, such as `run`, they
take text. Each change rewrites the query in the box: `SELECT * FROM squish_cancels` with a
`WHERE` for the filters. A Run of that query also counts the panel's values and ranges,
the way the viewer counts them: a checkbox column's values over the rows that pass every
filter but its own, and a range column's least and greatest over the rows that pass the
whole filter.

In the Bully pushes group, after `pushLongest`, the panel has two sections for the pushes themselves:
`push_distance`, how far a push moves Mario, and `push_angle`, its angle of collision in
the game's angle units, the direction from the bully to Mario. They are the values of the
table of pushes, `bully_pushes` ("The solutions database"), which the store's two macros
of those names give from a push's number. A squish cancel passes them when one of the
pushes that cancel its squish is within both ranges, and it is in the result once. For
them the query keeps the pushes of each squish cancel's list that are in the ranges, with
`len(list_filter(pushes, lambda push: push_distance(push) >= ... AND push_angle(push)
BETWEEN ...)) > 0`. Their least and greatest are those of the pushes that pass, in the
rows that pass. A squish cancel of a run that did not work out its pushes lists none, and
passes no filter on them.

The Pyramid on a frame offset group filters on the pyramid as it is on a frame near the
squish (the maintainer, 2026-12-13). It is open at the start. Its columns are the normal
on that frame, `normX`, `normY` and `normZ`, and three values at a point: `floorHeight`,
the height of the top there, and `ceilHeight` and `ceilNormY`, the height of the side over
the point and the y of that side's normal. They are worked out as the game works them out,
to the bit, with no interaction with Mario on any frame. The box `frameOffset` says which
frame: the one that many frames after the row's `squishFrame`. A frame's values are the
ones at its start, so at offset 0 they are the row's own. In every frame the game moves
the pyramid first, before Mario and the bully, so at offset 0 the pyramid does not yet
have the collision data the squish cancel uses. That data is at the start of the next
frame, offset 1, where the box starts. Each Run finds the offsets at which some row has a
normal, from the earliest departure among the rows to the frame by which every pyramid is
flat, and the box takes only those. The boxes `pointX` and `pointZ`, side by side, are
the point in the level's units, and a filter on a value at the point is refused until both
are given. Type the frame offset, the point and the filters,
and press Enter in any box: one Enter applies them all. The frame offset and the point are
values, not filters: the list of filters at the top names them only with a filter of the
group, as in `floorHeight >= -2950, on frame offset -3 at x -1900, z -700`, and Clear all
leaves them as they are. A filter on the group names the store's macros at the frame
offset and the point, as in `pyramid_floor_height(pyramid, pyramid_normal(pyraNormX,
pyraNormY, pyraNormZ, squishFrame, departureFrame, -3), -1900, -700) >= -2950`. With the
point given, the result has the six values as columns after the store's, whether or not
a filter names them (the maintainer, the same day). Each filter at the point is worked out
on every row the filters before it pass, so on two million rows a Run takes seconds
(docs/viewers.md, "What it costs"). docs/viewers.md, "The filter panel and the query it
writes", has the rest.

The Run config group filters on the settings of the config each squish cancel's run was
made with, the `config` column of `runs` (the maintainer, 2026-12-12). It lists the
settings whose value differs between the runs, 26 of 178 on the store on R2 on
2026-12-12, and finds them at the first Run. A setting outside the stages is named by its
keys, `sweepRun.tilt`, and a stage's by the stage's name first,
`dr-final: args.normalSpecs.minCrossingAxisDiff`. A setting whose values are numbers has a
min and a max. The stages' titles and the sweep's run names have a box: type part of the
text, such as `-d0.3`, and press Enter, and the runs whose text contains it pass, case
ignored. Any other setting, such as the sweep's name, has a checkbox for each value, with
the number of squish cancels whose run had it. With a setting filtered, the query joins
each squish cancel to its run's config, `JOIN (SELECT run, config FROM runs) USING (run)`,
and has the settings' conditions in its `WHERE`:
`(config->>'$.sweepRun.tilt')::DOUBLE BETWEEN 0.66 AND 0.68`. Each filtered setting is
then also a column of the result, after the store's columns, so the table shows the value
each squish cancel's run was made with (the maintainer, 2026-12-15). The column has the
setting's name in the panel; a query of your own writes that name in double quotes,
`"sweepRun.tilt"`. New mirror… gets the same
filter as a condition, `run IN (SELECT run FROM runs WHERE ...)`, since a mirror's filter
has to be one. docs/viewers.md, "The filter panel and the query it writes", has the rest.

The query box can be edited, or a query written in it from scratch: any DuckDB query over
the views that `sc_db.py sql` opens (`squish_cancels`, `runs`, `inputs` and
`bully_pushes`), with its macros. Run, or
Ctrl+Enter, sends it. While the box holds a query the panel did not write, the panel says
so, and Run does not count the panel's values. A binning of the panel's query
(below) counts as the panel's, whatever its sizes. Apply, at the top of the panel beside
Clear all, puts the panel's query back and keeps the filters; it is grey until you edit
the query by hand. Reset, beside Run, puts everything back as it is at start: no filter,
the partition section's boxes checked as at start, frame offset 1 and no point, and the query
those write.

The plot draws an arrow for each row of the result, as the viewer draws a run's states:
from behind Mario's position to his position, where the tip of its head is, with `marioX`
across and `marioZ` down: -x on the left and -z at the top (the maintainer, 2026-12-09;
until then `marioZ` was across and `marioX` up). Until 2026-12-08 the arrows went on one
unit past his position and ended in a dot. The Arrows
buttons choose its direction and speed, as in the viewer (the maintainer, 2026-12-08):
Facing, the choice at every start, draws his facing and forward speed, `faceYaw` and
`fSpd`; Velocity draws his velocity over the ground, `xzYaw` and `xzSpeed`, and for a row
with no velocity it takes the direction from `faceYaw`, so that his head points the way he
faces. A switch draws the last Run's result again, by running its query again, without the panel's
counts; a binning is made again by the new columns, from its sizes, and goes into the box.
The buttons are greyed while a query runs. How far behind is set by the Arrow length box,
as a share of the speed (the maintainer, 2026-12-08): half of it at every start, where the
arrows always began, all of it at 1, and at 0 only the heads are drawn. Its up and down
buttons step it by 0.1, and a number typed in, 0 or more, is applied with Enter. A change
of the length fits the plot to the arrows again while Autoscale is ticked. Every arrow has
the same colour. A row published before 2026-12-07 has no velocity, and is not drawn under
Velocity: the status line says how many rows of a result are not drawn, and that Facing
draws them.
With Autoscale ticked, a Run fits the plot to its result; without it, a Run keeps the view.
With Equal scale ticked, as it is at every start, a unit is as long across the plot as up
it; unticked, each axis stretches to fill the plot. A zoom or a pan only magnifies or
moves the plot: it queries nothing. A head is a third as long as its arrow, so it never
hides the arrow's length, and 6 points long at the most at every zoom. No head is shorter
than 3 points, so a row with a low speed or none can still be seen. A resize of the window or of a pane redraws the plot
once, when it has ended. A query of your own is drawn when its result has those four
columns; otherwise the plot names the ones it lacks.

The plot draws 200,000 arrows at the most, as the viewer does. A result with more rows
than that is binned by a query (the maintainer, 2026-12-04). The database viewer writes
that query into the box and runs it. The query you ran is inside it, as `result`. It
groups the rows by place, direction and speed, as the viewer bins a run's states, and each
row it gives is a bin: the bin's centre, and `n`, how many rows are in it, the fullest
bins first. The bins start from the viewer's smallest, 0.1 units of place, 16 of direction
and 0.1 of speed, and are doubled until there are 200,000 or fewer. Their sizes are on
one line of the query, the one that begins with `size`. Change them and Run to bin the
rows another way. If the sizes you give make more than 200,000 bins, the database viewer
doubles them until they fit and says so.

Three lines above the plot say what it shows:

- **Base query**: the rows of the query you ran; for a binning in the box, of the query
  inside it. When some rows lack one of the four columns, it says how many, and that they
  are not drawn.
- **Binned result**: how many bins the plot draws, or that it draws an arrow for each row.
- **Bin size**: the bins' size along each of the four columns, and where it came from:
  `(the smallest)`, `(the smallest, doubled 3 times)`, `(as asked)` for sizes you gave,
  or `(as asked, doubled 2 times)`. It is `-` when nothing is binned.

The status line at the bottom of the window says why a Run binned and how far the sizes
were doubled.

A click on an arrow, on its shaft or its head, shows its rows in the table: the row it is
drawn for, or the rows of its bin. "Back to the result" shows the result again. While the
toolbar's zoom or pan is on, a click picks nothing.

The table shows the result's first 1,000 rows: of a binned result, its 1,000 fullest bins.
A bin's rows are shown 1,000 at the most too.

To paste the table's values elsewhere, right-click a cell. The menu copies that cell, or
the rows selected, with or without the column names. Ctrl+C copies the rows selected,
without the names. The values are copied as the table shows them, except that a long text
the table cuts short is copied whole. A row's values are separated by tabs, a line for each
row, so a spreadsheet puts each value in a cell of its own.

To copy one cell with Ctrl+C, double-click it. It turns amber, and its row stays selected
for the movies. A click on a cell ends the highlight, and Ctrl+C then copies the rows
selected again. On Windows a copy stays on the clipboard after the database viewer is
closed.

The bar under the table makes movies. "Of the selected rows" makes one for each row
selected in the table. A bin has no movie, so for the rows of a bin, click its arrow and
select among the rows it lists. The Make button makes one for each of the result's first
rows, as many as the box beside it says (100 to start with); for a binned result, the
first rows of the query it bins. The database viewer asks for a folder and names each
movie `<run>_<ordinal>.m64`, so the rows need the columns `run` and `ordinal`. Each movie
is made by `sc_db.py m64`: it is played in the game and written only if the game reaches
the row's state bit for bit. So it needs `bitfs-turn` (`--exe`, else
`build/Release/out`'s) and the game's DLL that its config names (`--config`, else the
`config.json` beside the executable). The database viewer says so when either is missing.
The movie of a row whose run stores no inputs is made by making the run again, with the
run's official build ("The solutions database"). `m64` downloads that build unless you
name a `--exe`, and a named one has to be that build. The first such movie of a run takes as long as
the run took, and the status line says so. The run's other movies then take seconds.
The first movie that fails stops the rest, and the database viewer shows why it failed.
Stop ends the movies once the one being made is done. The database viewer's release writes
its movies without the game ("The database viewer as a download").

# The database viewer as a download

The database viewer also comes ready to run, for a reader who has no clone of the
repository (ROADMAP 4.52). It is the same program, packed with its own Python and the
packages it needs, so nothing has to be installed. A merge to master that changes the
viewer makes a release of it on GitHub, `db-viewer-<commit>`, with a pack for Windows and
a pack for Linux, each with its SHA-256 in `<pack>.sha256`. There is no pack for macOS (the maintainer,
2026-12-13). These links always download the newest packs:

- Windows, 64-bit Windows 10 or 11:
  https://github.com/TylerKehne/sm64-tas-scripting/releases/latest/download/db-viewer-windows.zip
- Linux, 64-bit on Intel or AMD processors, with the C library of Ubuntu 22.04 or a newer
  one (glibc 2.35 or later):
  https://github.com/TylerKehne/sm64-tas-scripting/releases/latest/download/db-viewer-linux.tar.gz

The small file beside each pack, `<pack>.sha256`, is a text file of one line, not a
pack. It holds the pack's SHA-256, a fingerprint of the pack's bytes, which changes if
even one byte does, and the pack's name. A pack you
downloaded is the one the workflow made and checked when its SHA-256 is the same as the
one in the file. GitHub shows the same number beside the pack on the release's page. The
viewer does not need the file. To see a pack's SHA-256 on Windows, run this in the
folder that holds it:

```
certutil -hashfile db-viewer-windows.zip SHA256
```

On Linux, run this in the folder that holds both files. It compares the pack's SHA-256
with the one in the file:

```
sha256sum -c db-viewer-linux.tar.gz.sha256
```

**Starting it.** Unpack the pack into a folder you can write to, such as your Documents or
Downloads folder. It holds one folder, `db-viewer`. Start `db_viewer.exe` in it on
Windows, or `./db_viewer` on Linux, where it opens its window through X11, which Linux
desktops have (Wayland ones through XWayland). In a folder you cannot write to, such as
Program Files, it says so and stops, since it keeps the files it writes beside itself.

The program is not signed (the maintainer, 2026-12-13), so the first time it starts
Windows warns that it protected your PC. Click "More info", then "Run anyway". Windows
does not ask again for that copy. Windows 11 can also have Smart App Control turned on
(Windows Security, App & browser control). It blocks an unsigned program that it does
not know, with no button to run it anyway, so there the release runs only once Smart App
Control is turned off.

**What it writes.** Every file it writes goes into the `data` folder beside the program,
and it writes nothing anywhere else (the maintainer, 2026-12-12): its settings, the key
file, the mirrors that New mirror… makes unless you name another folder, matplotlib's font
cache and its temporary files. The movies go into the folder you choose for them. To
remove it, delete its folder.

**Updating it.** The line at the bottom of the store window says which release this is.
Each time the viewer starts, it asks GitHub for one small file, the latest release's
version file, and the line then says whether a newer release is out. When one is, an
Update button appears beside the line. Update downloads the newer pack into `data/update`,
checks its SHA-256 and unpacks it there. Then the viewer closes, a small window says what
is being done while the new release takes the old one's place, and the viewer starts
again. The `data` folder stays as it was, with your settings, your key and your mirrors,
and so do files of your own in the release's folder. The old release's files are removed.
If one of them cannot be replaced, for instance because another window of the viewer is
still open, the old release is put back as it was, and the small window says why. While
it runs, an update needs room on the disk for two more copies of the release: about 430
MB on Windows and 540 MB on Linux, which the viewer frees as it starts again. `db_viewer update` does the
same from a command line, and `db_viewer update --check` only says whether a newer release
is out. Only a release from GitHub looks for a newer one: a pack you make yourself does
not, since an update would replace it.

A newer release may read the store in a newer layout of its folders. It then refuses a
mirror that an older release made, and the store window's Move to the new layout button
moves the mirror into the new layout.

The first release, `db-viewer-e94f349…`, has no Update button, and is updated by hand,
once. Close the viewer and delete everything in its `db-viewer` folder except `data`.
Then unpack the new pack into the folder that holds `db-viewer`, so that the new files go
into that same `db-viewer` folder: on Windows, choose that folder in Extract All, in place
of the new folder it offers. Keep the `data` folder where it is: the settings name the
mirrors by their place on the disk. From then on the release updates itself.

**The store on R2.** The store window starts with the store on R2, which needs a key.
Ask the maintainer for a read-only key of your own (the maintainer, 2026-12-12). Then
click Key… and type in its three values: the Account ID, the Access Key ID and the Secret
Access Key. The release saves the key in its own key file, `data/sc_db_keys.json`, and
only once R2 has taken it. On Windows a folder inside your user folder, such as Documents
or Downloads, can be read only by you and the machine's administrators. In a folder
elsewhere, other accounts on the machine may be able to read the key. On Linux the release
refuses a key file that other users can read, as `sc_db.py` does. A mirror needs no key:
make one with New mirror…, and the release reads it from the disk.

**What it does not do.** It has no `bitfs-turn` and no game (the maintainer,
2026-12-12). So it writes a row's movie itself, as `bitfs-turn --export-row` writes it:
the run's source movie up to the run's start frame, which it reads from the store, then
the row's inputs, then five seconds of no input. No game checks these movies. A test in
CI makes movies both ways and finds them the same, byte for byte
(`scripts/sc_db_movie_test.py`). It writes the movie of every row, a row whose squish
cancel was never played on the game (`checkedOnGame` false) among them, and such a movie
might not end in the squish cancel. A row of a run that stored no inputs gets no movie
from it, and it plays no bully push: both need the game, so a clone of the repository.
Its window does everything the database viewer's does, and it runs `sc_db.py`'s commands
for it as programs of its own, `db_viewer sc-db <command>`.

**How it is made.** `.github/workflows/db-viewer-release.yml` packs and checks the
release on every push to master. One job for each system packs it on a runner of that
system: `analysis/release/build.py` runs PyInstaller in its one-folder mode, with the
packages `analysis/release/requirements.txt` pins, and packs DuckDB's extension for
`r2://` beside the program. Then the job checks the pack
(`analysis/release/smoke_test.py`). The pack, unpacked, opens a small store,
`tasfw-tests/data/sc_db_store`, makes a mirror of it and makes three of its rows' movies,
which must be the files `bitfs-turn --export-row` wrote for them and checked on the game.
It refuses a push, asks R2 with a key of made-up values, and opens its window. It asks
GitHub for the latest release's version file. Then the check makes it look older and
updates it, from the pack itself served as the latest release on the runner, and opens
the updated viewer's window. All the while the temporary folder, the home folder and the
user's settings folders are empty folders of the check's own, and they must still be
empty at the end.

Once both packs have passed, the last job compares them with the latest release's packs,
and publishes a release only when they differ (the maintainer, 2026-12-14). A pack made
from the same files is the same, byte for byte: the same viewer, packages, Python and
PyInstaller, and on Linux the same system libraries, which PyInstaller packs for Python
and Tk. So a merge that changes none of them, such as one to the C++ alone, makes no
release, and no reader is offered an update that changes nothing. The packages are pinned
for that: with version ranges, the new versions of boto3 and botocore alone, 20 of each in
the 30 days to 2026-12-14, would change almost every pack. A newer Python 3.12 on the
runners, or newer libraries on the Linux one, changes the packs too, and makes a release
that brings them to the readers. The comparison leaves out one kind of file, the packages'
install records: pip's lists of the files it installed. On Windows a record changes with
every installation: it holds the SHA-256s of the small programs pip writes for a
package's commands, and pip writes the time into those programs. The viewer never reads a
record. Only the run of master's newest commit publishes, so two runs that end out of
order never make an older commit the latest. The release is marked as the repository's
latest. The official build's releases are not marked so, which keeps the links above on
the viewer. Started by hand, the workflow packs and checks, and publishes nothing. To make
a pack on your own machine, use a new virtual environment of Python 3.11 or later (the
workflow's is 3.12): PyInstaller packs any other package it finds there that the viewer's
code can import.

```
python -m pip install --no-deps -r analysis/release/requirements.txt
python analysis/release/build.py
python analysis/release/smoke_test.py build/db-viewer-release/db-viewer-windows.zip
```

On Linux the pack is `db-viewer-linux.tar.gz`, and the check needs `xvfb-run -a` before
`python` and xdotool, to find the window. The update has a quicker test of its own, on
small folders and with no pack, which CI runs on every pull request:
`python analysis/release/update_test.py`.
