# AGENTS.md

Working instructions for AI coding agents and new contributors. Keep this file short and
operational. Long-form material lives in [ARCHITECTURE.md](ARCHITECTURE.md),
[ROADMAP.md](ROADMAP.md) and [docs/](docs/).

## What this project is

sm64-tas-scripting ("TASFW") is a C++23 framework for scripting and brute-forcing
Super Mario 64 TAS inputs. The game itself runs inside a native x64 DLL (wafel's libsm64,
built from the SM64 decompilation). Scripts drive it with savestates and frame advances,
and a multithreaded "scattershot" search explores input space on top of that. The purpose
is to make TASing a game easier and more organized, without managing the overhead of state
more than necessary; every design choice serves that.

The concrete goal driving the code today is a brute forcer for the squish-cancel setup on
the BitFS tilting pyramid. That setup is for an A-button-challenge run: the source movie
presses A on its way to the level, and nothing after the BitFS entry may (the maintainer,
2026-09-21), so no BitFS script or stage presses A. The brute forcer is to explore the full
range of states a squish cancel is possible from, not to optimize for any one kind of
solution (the maintainer, 2026-11-23). A setting is judged by the kinds of squish cancel a
run reaches, not by its count alone: the ending's filter on the dive recover is off for
that reason, although a run finds more squish cancels with it on (ROADMAP 4.11).

The mission is coverage: to cover as much of the space of squish cancels as we can (the
maintainer, 2026-12-14, as a rule for this brute forcer in general). Coverage means,
first, squish cancels in areas of the state space that none has reached yet. Squish
cancels that lie between ones we have count too, but less. A move that is the cause of
reaching a new area is always worth building, however small the area, and even when a
run with that move weighted up finds fewer squish cancels. Runs need not cover the same
ground: the solutions database keeps every published run, so move weights can differ
from run to run. So a move is never advised against because what it reaches is small,
rare or comes from few hand-overs. The question to answer is whether the move is the
cause of states the other moves do not reach (ROADMAP 4.53 has a worked example). The
framework is intended to become game- and console-agnostic later.

## Who it is for

The end user is a person, or an agent, who writes scripts and resources and runs them:
reasonably comfortable with coding, not necessarily a C++ expert. The domain is
complex on its own, and the framework exists to hide as much of that complexity as it can
in its internals, so that creating a script or a resource and running it is smooth and
intuitive. This drives design decisions (the maintainer, 2026-09-14): between a base class
that is harder to write and a script that is harder to write, take the harder base class.
A design that puts a template argument, a wrapper, a new call or a new concept in front of
the script author to buy something internal is the wrong design, even when it is the
easier one to implement; hard rules 9 and 10 below are this principle applied to the
resource and to the framework's surface, and the `BasicMoves` discussion in
ROADMAP.md (Phase 5) is a worked example.

## Plain language

Write so that someone who is comfortable with code but new to this project can follow
without help (the maintainer, 2026-10-11). This applies to everything an agent writes: the
documentation, the roadmap, code comments, commit messages and replies in chat.

- Use words in their everyday meaning. Do not give an ordinary word a private meaning
  ("owed" for planned work, "reads" for what a row shows, "lands" or "sits" for where a
  number ends up). Where the project needs a term of its own, define it once in the
  glossary and use that term.
- Say what happens instead of using a figure of speech: the thing, what it does, the
  number.
- Explain the idea before the mechanism: what something is for and what goes wrong
  without it, then how it works. Give the reader an intuition, not only the facts.
- One idea per sentence, and short sentences. If a sentence has to be read twice, split
  it.
- Terms from the game or the framework are fine when the glossary or the surrounding text
  defines them. Any other jargon is replaced or explained.

The Stop hook's documentation review ends with a pass for this
(`.claude/hooks/doc-review-prompt.md`, step 5).

## Performance is a correctness requirement

This project is in C++ because it has to push millions of game frames through a search.
A change that is cleaner but slower is a regression and is treated like a bug. Every change
to a hot path ships with before/after numbers, and new hot-path features ship with a
benchmark. The measurement plan, the gated metrics and the regression policy are in
[docs/performance.md](docs/performance.md). Read it before touching `tasfw-core`,
`tasfw-scattershot` or `tasfw-resources`.

## Cross-platform compatibility is a requirement

The code must build clean with **MSVC, Clang and GCC** through Ninja, on Windows and Linux.
Compilers disagree about what the standard allows, and this project has hit
documented-but-unsupported features before. Rules:

- Build with every compiler you can reach before calling a change done. On Windows:
  `scripts\build.ps1 -Config Release` and `scripts\build.ps1 -Config Release -Compiler clang`;
  GCC via the Linux CI job or a container (docs/compilers.md). On Linux: GCC and Clang.
- When a compiler rejects valid code, write the form every compiler accepts, leave a one-line
  comment naming the compiler and version, and add the case to
  [docs/compilers.md](docs/compilers.md). Never add a `#if _MSC_VER` fork for a language
  feature; forks are for platform APIs only (`SharedLib`, `LibSm64`).
- Prefer explicit template parameter lists to abbreviated function templates, in-class
  definitions for constrained member templates, and forwarding functions over
  using-declarations of overloaded names. Each of these has bitten this codebase.
- Treat Clang-only warnings as signal; on first contact Clang pointed at two real bugs.

Design principle: **as close to zero-cost abstractions as we can get.** The framework is
templates and concepts on purpose, so that scripts, resources and metric scripts resolve at
compile time and `if constexpr` removes what is unused. In anything executed per frame,
prefer static dispatch over virtual calls, `std::function`, `dynamic_cast`, string-keyed
lookups or heap allocation. An abstraction that costs at runtime in a hot path has to earn
its place with numbers, and "it is cleaner" is not a number.

## Repo map

| Path | What it is |
|---|---|
| `tasfw-core/` | Engine: `Script`, `TopLevelScript`, `Resource`, savestate slots, m64 I/O, input math. Header-heavy templates, one header per concept under `inc/tasfw/`; `<tasfw/Script.hpp>` is a script's one include, it pulls in the root and the builders at its bottom. |
| `tasfw-core/inc/sm64/` | Hand-copied decomp structs, enums and trig tables. Must match the DLL's x64 layout. |
| `tasfw-resources/` | `Sm64Resource`, the SM64 game as a script sees it (`Script<Sm64Resource>`): an abstract resource over the one shared state type `Sm64Mem`, which holds either kind's savestate; its two kinds are `LibSm64` (drives the game DLL; state `LibSm64Mem`) and `BitfsCorner` (ROADMAP 4.13: the pyramid corner of BitFS on the decomp's own structs, serving `LibSm64`'s symbols, so a script runs on either; state `BitfsCornerMem`, with its level and objects in `BitfsCornerMem.hpp`; its level read once from the game and shared, its state convertible from the game's; its frame is the decomp's own text, 48 pinned copies under `src/bitfs-corner/decomp/` included into one class, exact against the game over a million fuzz frames of Mario on the pyramids with the lava, the camera's C-up (its 8-direction camera held at its constant yaw, the C-up mode run; the other C buttons, which turn or zoom it, refused) and the pause (ROADMAP 4.22: the play mode and the pause menu's state, so START freezes the level for the three frames the game does; the menu's exit from the course and its camera options refused); its four objects, the two pyramids, the track platform and the bully, are each optional and off unless a run asks for them (`BitfsCornerObjects`); the bully's push, knockback and chase are exact too; so is the track platform once Mario has started it (ROADMAP 4.28): it moves along its track as the game moves it, exact over a million fuzz frames each with Mario on it as it starts, on the pyramid as it passes, and with it put beside him; the corner also records Mario's contacts with the track platform, which the game's state does not keep (the symbol `trackPlatformContactIndex`: the platform's index on the last frame one of his collision checks found one of its triangles; the glossary has both terms); what it has not got is a refusal, never a guess, except the level's coins, which Mario never meets on it: on the game he may collect one on the way onto the pyramid, which changes his coin count and heals him, nothing the search reads). |
| `tasfw-scattershot/` | Header-only OpenMP brute-force search (blocks, segments, solutions, CSV export, and the launch of the CSV's viewer: `Visualization.hpp`). One header per concept under `inc/`; `<Scattershot.hpp>` is the one include, it pulls in the thread and the builders at its bottom. |
| `tasfw-scripts/` | Reusable BitFS scripts (pyramid oscillation, downhill angle search, dive-recover attempts, the ARE fixer of ROADMAP 4.8: `BitFsAreFixer`, the target's adjusted remainder error set on each axis of the pyramid's normal, x by a rest and z by the turn out of a run from it, from the run before the movie's dive onto the platform, handing Mario over running in the corner asked for; `BitFsStartTrackPlatform`, which made the track movie out of the pyramid movie, ROADMAP 4.28: one circle on the track platform, which starts under Mario, then the pyramid movie's route again), the scattershot searches (the oscillations, `Scattershot_BitfsDr`; the ending of ROADMAP 4.11, `Scattershot_BitfsScEnding`: the final run, the approach, the leave and the squish probe; and `BitfsScEndingPushes`, derived from the ending's metric script, which plays every placement of the bully on the frame before a squish for the pipeline's list of the pushes that cancel it, ROADMAP 4.31), and the scripts that look at the game rather than play it (`VerifyLayout`, `LevelTransitions`, `MarioTrace`, `PyramidTrace`, `SpliceMovie`), which the tools and tests run; `MarioXzVelocity.hpp` there works out the size and the direction of Mario's velocity over the ground, which every stage's CSV rows and an ending's solutions carry and both viewers can draw their arrows from (the glossary); `Sm64ActionNames.hpp` there is generated (`scripts/action_names.py`), never edited. |
| `tasfw-bruteforcers/bitfs-turnaround/` | The only executable (`bitfs-turn.exe`): the BitFS pipeline as config-selected stages (`config.json`, `Stages.cpp`, `PipelineConfig`), each on the game's DLL or on the corner resource (`"resource"`, the corner's objects named once at the config's top level, `"objects"`; a corner stage's solutions are replayed on the game before they count, unless the stage's `"replayOnGame"` is false), with the squish edge the setup targets named once at the top level too, `"targetEdge"`: the same four stages serve uscx and uscz. The setup's target normal is named once there as well, `"targetNx"` and `"targetNz"`, for the fixer and the oscillation stages; the ending keeps its own optional target. `--list`, `--dry-run`, `--stage`, `--start`, `--test`, its own optional doctest cases on the config's game (`Tests.cpp`), which neither CI nor `tasfw-tests` runs, and `--export-row`, one squish cancel's movie from a solutions file of one solution, written only when the game reaches the solution's state bit for bit, and ending with five seconds of no input, so that an emulator that closes when a movie ends shows the squish first (how the solutions database gets a row's movie), with `--stage <ending> --push <n>` one of the row's bully pushes played and printed, and `--export-solution <n>` with `--stage`, which runs an ending stage again and writes the movie of its solution `n`, checked the same way (how the database gets a row's movie from a run that stores no inputs). No stage writes a movie (the maintainer, 2026-12-07): the `export` stage type and a stage's `"export"` key are gone, and a config that names either is refused. An ending stage's solutions carry the bully pushes that cancel each squish, worked out after the search on the stage's own resources, the corners of a corner stage, a thread for each (ROADMAP 4.31). They also carry two values about the track platform (ROADMAP 4.28; the glossary): `trackPlatformIndex`, its index on the frame before the squish, and `trackPlatformContact`, whether Mario touched it after he started it. The contact is known only to a stage on a corner with the platform among its objects, as the committed config has it. Every stage writes its run manifest beside its solutions, `<stage>.run.json`: the files it used and wrote by their SHA-256, and the run's settings and counts, which `scripts/sc_db.py publish` reads. With `"publish"` in the config, as in the committed one, the official build runs that `publish` itself as each ending stage ends (README.md, "Publishing from the pipeline"). It says at its start which build it is: the official build of a commit, which CI releases (README.md, "The official build"), or a local build, whose runs `publish` refuses. `determinism-check.json` beside the config is the run the official build's determinism check makes on two machines. With `"sweep"` enabled in the config it makes a sweep and not a single run (ROADMAP 4.6; README.md, "Sweeps"): the whole pipeline once for each tilt in a list, and with a list of axis differences once for each difference at each tilt, one run after another. Each run is a process of its own, `bitfs-turn` started again on a config written for that run, with a folder of its own for its config, its log and its output, and it publishes its ending as any run does. `Sweep.cpp` works out the runs and their configs, and `RunSweep` in `main.cpp` runs them and keeps their table, `sweep.json`. The block names the lowest and the highest tilt, `minTilt` and `maxTilt`, and a run is made at each tilt from the one to the other that a run can test (the glossary, "Target tilt"). A run's tilt is a window 0.02 wide around it, set in the stages the block names, and for a tilt other than a target tilt both axes of the target normal moved by half the difference (the glossary); a run's axis difference is the `minCrossingAxisDiff` of the stages the block names. With `"skipUnderLava"` the sweep skips a run whose final oscillation could hand over only under the lava, which it works out before the run from the tilt and the difference (`BitfsDrMetrics::EquilibriumClearance`). The committed config has the block with `"enabled"` false, so it makes a single run. |
| `tasfw-perf/` | Performance suite: Tier A microbenchmarks on an in-memory mock resource, Tier B on the game DLL and on the corner resource beside it (the corner's frame also on the track movie, without the track platform among its objects and with it; ROADMAP 4.28), Tier C framework workloads through the frozen script copies under `workloads/` (docs/performance.md, "Tier C"; they do not follow `tasfw-scripts/`). Release only. |
| `tasfw-tools/` | `dllcheck`: runs the `VerifyLayout` script against a DLL, reports fixed-slice coverage and what a savestate holds of the sections (`bytes:`, docs/libsm64.md "The game's bytes"), measures frame-advance and savestate cost, and lists a movie's level transitions (`--levels`) or Mario and the camera around a frame (`--trace`), or the two tilting pyramids with Mario's floor and ceiling (`--pyramid`). `m64splice`: a movie for one game version out of two, the first up to the frame it enters a level, the second from its own, played and checked frame by frame (docs/libsm64.md, "A movie for the US game"). `trackstart`: the track movie out of the pyramid movie (the `BitFsStartTrackPlatform` script), then its Mario against the pyramid movie's, frame by frame (docs/libsm64.md, "A movie with the track platform started"). |
| `tasfw-tests/` | Correctness tests (doctest), one file per subject; `script_fixtures.hpp` and `libsm64_env.hpp` hold what the `test_script_*` and `test_libsm64_*` files share. `data/sc_db_store/` is a small store of the solutions database, one run of 199 squish cancels, for the check of the database viewer's release (`analysis/release/smoke_test.py`), which adds the run's source movie from `movies/`, for the check of the store's pyramid macros against the game (`scripts/sc_db_pyramid_test.py`), and for the check of the store's corrected flag (`scripts/sc_db_corrected_test.py`), which needs it as it is: published by a build from before 2026-12-16, with one row marked `leaveFirstPerson` in its file and the column's old meaning in its `schema.json`; `.gitattributes` keeps its files byte for byte. DLL-free tests always run; the libsm64 tests run when `res\` has the DLL and movie. `test_sm64_layout.cpp` compiles `sm64_layout.inc`, the pinned DLL's field offsets and struct sizes, against the copied headers, so the layout is checked without the game (docs/libsm64.md, "Struct layouts"). `test_libsm64_parity.cpp` is the parity harness of ROADMAP 4.13: two resources under one fuzz from the anchor frame, everything the search reads compared bit for bit after every frame (the game against a second copy of itself, then against the game with every object but the pyramid corner's unloaded, which need `sm64_jp_1.dll` beside the DLL; then `BitfsCorner` against the game, standing still and under the fuzz, with the pyramid alone against the game cut to it, with the bully placed on Mario at every segment's start as the ending's probe places it, and with the bully placed either side of the 63 units it knocks Mario back from, which the probe's shortest push rests on; then on the track movie, where the track platform moves: as it starts under Mario, as it passes the pyramid, put beside Mario at every segment's start, and put there with the bully on him; with Mario falling asleep on the level's own ground, where the game's versions differ (docs/decomp.md, "The game's versions"); then the corner with the track platform against the corner without it, no game played and so twenty times the frames, which checks the corner's record of Mario's contacts with the platform: on every frame with no contact recorded the two corners play alike, under a bully's push too; then a wall of the platform put 30 units from an idle Mario, who takes no step: the game's wall check before his action pushes him out to 50, the game's state shows nothing of the platform afterwards, and the corner moves him the same way and records the contact; then a wall of the platform put where a punching Mario's wall check looks for one, 50 units ahead of him and 80 above his feet: the game turns his punch into the moving punch, the corner does the same and records the contact; `TASFW_PARITY_FRAMES` for a long run; and the solution movies under `analysis/m64` (the pipeline wrote them there until 2026-12-07; movies made from the solutions database serve as well when they are put there), sorted by the source movie each was made from (the tests' movie, or the track movie beside it, on which the track platform moves, on the corner as on the game), every one played from the frame the movies leave their source, to its end or to the first frame on which Mario is dying (a movie made from the solutions database goes on five seconds past the squish, and he can die in the lava in that time), on the corner against the game cut to the corner's objects, and on the whole game less its yellow coins against that cut, so that the coin on the way onto the pyramid is shown to be all the whole game adds; 40 of them in a test run, `TASFW_PARITY_MOVIE_LIMIT` 0 for all). `test_bitfs_corner.cpp` checks the corner's level and state imports against the game's own counts and pointers, a save, a load and a move between resources, the two numbers the scripts hold of the track platform (its track's z and its box's reach), and the record of Mario's contacts with the track platform: it plays the track movie on the corner from before the platform starts, finds his last contact of the activation at the platform's index 18, on a frame that ends with nothing of the platform under him, and checks that a save, a load and a move to another corner keep the record; it also prints a one-off timing of its frame, save and load. `test_libsm64_track_movie.cpp` checks the track movie against the pyramid movie: the platform waits in the one and moves in the other, and at the stages' start frame Mario is within a unit with the same speed and facing; with `TASFW_TRACK_MOVIE_REBUILD` set it also runs the script that made the movie and compares the output input for input (about fifteen seconds). It checks the track platform's index as well (the glossary): against a count of the platform's updates kept frame by frame on the game, a pause among them. The platform starts at frame 3116 and its index is 148 at frame 3263, where the pipeline's corners are imported. `test_libsm64_downhill.cpp` checks `GetMinimumDownhillWalkingAngle`, the one-frame look-ahead that replaced the `PyramidUpdate` stand-in (ROADMAP 4.13), with Mario run from the anchor's rest until the pyramid's normal is moving: its child frame is reverted, the angle it reports is Mario's floor read after that frame (nearer the normal after the tilt than before it; a `Surface*` is good for one frame, docs/tasing.md "Pitfalls"), and the game and the corner answer alike; its frame takes a neutral input of its own, never the movie's, so it runs on a movie of junk C-button frames on the corner, which refuses those buttons. |
| `tasfw-testing/` | Header-only test support shared by tests and benchmarks: `MockResource`, and `PerfAccess`, the friend through which a test or benchmark whose subject is Scattershot's table or the resource's slot manager reaches their internals (everything else uses the public operations). |
| `perf/` | Committed benchmark baselines, one directory per machine and compiler (`tyler-desktop\`, `tyler-desktop-clang\`): a JSON file per benchmark family plus `context.json`, written by `scripts\perf.ps1 -SaveBaseline` (a whole run; with `-Filter`, just that family's file is added or replaced and the reference binaries stay) and read through `perf_compare.py compare`, not by hand (the one hand edit is a renamed benchmark's row key, numbers untouched, as when the metric-script rows were renamed); `tierd-ci.json` is CI's Tier D baseline. `perf/results/` is gitignored. |
| `analysis/` | `visualizer.py`, the scattershot viewer (a live plot of a run's CSV, one tab per run; the search launches it, README.md "The viewer") with `requirements.txt`, which it installs into its own `analysis/.venv` on first start; `db_viewer.py`, the database viewer (the solutions database's squish cancels filtered, first by pyramid, corner, squish edge and track platform in its partition section, and on the pyramid as it is on a frame near the squish among the rest, drawn as arrows as the viewer draws a run, a result of more than 200,000 rows binned by a query it writes into its query box, and made into movies; the store read as it is at every Run; mirrors made from its filter, brought up to date and deleted; the key for R2 checked with R2 and saved in the key file; README.md, "The database viewer"), which runs in `sc_db.py`'s environment and starts with a double click on `db_viewer.cmd` (Windows) or `db_viewer.sh`, with no argument: the store is chosen in it and kept for the next start; `viewer_shared.py`, what the two share: the filter panel, the arrows, the box that sets their length and the buttons that choose whether they show Mario's facing and forward speed or his velocity over the ground, the plot's equal scale and its redraw once a resize has ended, and the filter's text (docs/viewers.md is the spec of all three); `viewer_update.py`, how the database viewer's release updates itself: it looks for a newer release, downloads and checks it, and puts it in the old one's place, keeping the `data` folder; `release/`, the database viewer's release (ROADMAP 4.52; README.md, "The database viewer as a download"): `build.py` packs it with PyInstaller into `build/db-viewer-release/`, with the packages `requirements.txt` pins, the same bytes from the same files, `runtime_hook.py` is the first code the release runs, which sends its temporary folder into its `data` folder, `smoke_test.py` checks a pack, an update of it among the rest, `update_test.py` checks the update on small folders, and `release_version.py` writes a release's version file and says whether its packs changed; also the pipeline's default output directory (`runs/`, each run's CSV with the viewer's files for it and the `error.m64` dump; `solutions/*.json`, less the ending's solutions file of a published run, which `sc_db.py publish` removes; `m64/` holds the movies the pipeline wrote until 2026-12-07, which the parity harness still plays), the viewer's own settings and log (`visualizer/`), where `sc_db.py m64` keeps its reruns, a folder for each run (`reruns/<run>/`), where the database viewer's New mirror… puts a mirror unless told another folder (`mirrors/`), and where a sweep keeps its runs (`sweeps/<name>-<start time>/`: `sweep.json`, and a folder for each run with its `config.json`, `log.txt`, `solutions/` and `runs/`; README.md, "Sweeps"), all gitignored. Only the program files are directly in `analysis/`; everything the runs and the viewer write goes into these folders (the maintainer, 2026-12-08). |
| `res/` | Gitignored runtime inputs: 24 copies of the libsm64 DLL (made by `scripts/unlock_libsm64.py`), other source .m64 files, and thousands of exported solution .m64 files. |
| `movies/` | The committed source movies: `bitfs-pyramid-jp.m64` (JP, 3,804 frames; the tests, the perf suite and CI use it), `bitfs-pyramid-track-jp.m64` (JP, 3,833 frames; the same movie with the BitFS track platform started, made by `trackstart`: Mario walks a circle on the platform from frame 3095, it moves from 3117, and from the slide kick at 3165 the movie is the pyramid movie 29 frames later, so its frame 3279 is the pyramid movie's 3250; `config.json` names it since 2026-11-24, its stages at 3279, README.md "On the track movie"), `bitfs-osc-final-jp.m64` (JP, 3,726 frames; the oscillations done by hand to frame 3604, once the source of a final-oscillation experiment, unreferenced now), `1keyU.m64` (US, 7,628 frames; a whole 1-key run, the source of the US way into BitFS) and `bitfs-pyramid-us.m64` (US, 3,871 frames; `1keyU.m64` to its BitFS entry, then the JP movie from its own: its frame 3397 is the JP movie's 3330, the libsm64 tests run on it when `res\` has the US DLL). Also the maintainer's example movies the ending's tests replay (`bitfs-turn --test`): `pyramid_<home x>_<corner>.m64`, eight corners of the two pyramids, `uscx_5.m64`, `uscz_pyramid_-1945_southeast_-p15259_p82917_p41379.m64.m64` (the uscz example), `SingleBullyBlueprint2024.m64` (the third example, its squish cancel by a bully hacked at the level's first frame; ROADMAP 4.11) and `pyramid_-1945_southwest_-p35726_p87575_-p20781.m64` (the fourth example: the uscx example turned half a turn, oscillations in corner 3 and the squish off the +z edge, with a fall that moves sideways up the edge; the ending stage's own search is run on it, ROADMAP 4.11, and the dr stage's from its fifth crossing, ROADMAP 4.12, and from its seventh, ROADMAP 4.26). And the two movies the test of the ending's C-up move replays (`bitfs-turn --test`): `bitfs-cup-nut-spot-trick-jp.m64` and `bitfs-cup-nut-spot-trick-hover-jp.m64` (JP; each is the track movie to frame 3279, then one squish cancel by the C-up NUT spot trick, found by a run of 2026-12-16 and written by `bitfs-turn --export-row`, which checked it on the game. In the first Mario departs on the frame of the trick's fall. In the second that frame is a hover, and he departs on the frame after it; ROADMAP 4.11). And the two movies the tests of the searched landing on a NUT spot replay (`bitfs-turn --test`), each the track movie to frame 3279 and then one squish cancel, found by a run of 2026-12-16 with `moves.airNutSpot` at 1 and written by `bitfs-turn --export-row`, which checked it on the game: `bitfs-nut-spot-landing-jp.m64` (JP; the fall lands on a NUT spot after the departure and goes on, by a stick the fall's search aimed there; ROADMAP 4.56) and `bitfs-cup-nut-spot-trick-chain-jp.m64` (JP; the C-up NUT spot trick with a landing chained to it: the trick's frame is a hover, the next lands on a NUT spot, and the next drops Mario, which is the departure; ROADMAP 4.55 and 4.56). |
| `scripts/` | `build.ps1` (the supported build entry point on Windows), `test.ps1`, `perf.ps1` and its compare script, `unlock_libsm64.py` (the game from a ROM or the CI key), `perf_scaling_hang.ps1`, `dll_symbols.py`, `dll_layout.py` (the layout table from a DLL's DWARF), `dll_game_bytes.py` (a build's `LibSm64KnownGameBytes` entry from its COFF symbols: where the game's bytes of `.data` and `.bss` end and the C runtime's begin), `decomp_diff.py` with `decomp_pin.json` (the copied decomp files against their pinned upstream revision; docs/decomp.md), `action_names.py` (`tasfw-scripts/inc/Sm64ActionNames.hpp`, the Mario actions' names from the copied `Sm64.hpp`, which the stages' CSV rows carry beside the action's hex; `--check` in CI), `decode_cache_model.py` (a model of a scattershot run's block tree and what a per-thread savestate cache would save of its decoding; ROADMAP 4.3), `are_cell_model.py` (where Mario must rest on the pyramid for a wanted adjusted remainder error, in the game's float32 arithmetic: the width and spacing of the position bands per axis; ROADMAP 4.8), `ending_coverage.py` (what the squish cancels in an ending's solution files cover: Mario's facing, speed and place on the frame before the squish, the frames of tilt each had to spare, which ended in a ceiling stop, the bully pushes that cancel each squish and the room between the shortest and the longest, and the share of all the runs' cells each run has; ROADMAP 4.27 and 4.31), `fetch_deps.py` (the dependency tarballs into `build/downloads` with retries, from the CMake files' own names, URLs and hashes; CI runs it after restoring that directory from its cache), `sc_db.py` (the solutions database of ROADMAP 4.7, on Cloudflare R2 by default or in a folder: `publish` an ending run's squish cancels, made by the official build of its commit, leaving out any whose state the store or the run already has (one copy of each squish cancel), and removing the run's solutions file once the store has all of it (no second copy of a published run), `sql` over them in DuckDB, beside the table of every bully push the probe can make, `bully_pushes`, which each row's `pushes` lists by number, and with macros for a push's distance and angle and for the pyramid on a frame near the squish, its normal, the height of its top at a point and the height and the normal's y of the side over it, the game's to the bit (docs/solutions-database.md, "The pyramid on a frame"), `m64` a row's movie through `bitfs-turn --export-row`, or by a rerun of a run that stores no inputs, and with `--push` one of its pushes played, `mirror` the squish cancels a filter passes into a folder, a mirror, brought up to date by that filter only when asked (`mirror` again, or the database viewer's Sync) and deleted with `--delete`, `retract` runs, `merge` small files, and apart from them the files that hold rows to drop, `migrate` a store or a mirror to the folders of 2026-12-12, which have inside each setup's folder a folder for each answer on whether Mario touched the track platform, and repair a store that an older `sc_db.py` has published into the old folders, `fetch` the official build of a commit into `build/releases/<commit>/` with a config beside it, the changes made to the previous build's config carried over, ready to run; the key for R2 in the user's key file, `sc_db_keys.json` beside the tool's settings file, never printed; README.md, "The solutions database"), which runs in its own environment, `scripts/.sc_db-venv`, made on its first start from `sc_db_requirements.txt`; the database viewer (`analysis/db_viewer.py`) runs in it too. `determinism_check.py`: the official build's determinism check, two or more runs of `determinism-check.json` made on different machines compared value by value (README.md, "The official build"). `sc_db_movie_test.py`: the check that `sc_db.py` writes a row's movie as `bitfs-turn --export-row` does, for the database viewer's release, which has no game (ROADMAP 4.52): three rows of the store, kept with their inputs in `tasfw-tests/data/sc_db_rows.json`, each made into a movie both ways and the two compared byte for byte; CI runs it where it has the game. `sc_db_pyramid_test.py`: the check that the store's pyramid macros give the game's values bit for bit, through `dllcheck --pyramid`, on the test store's squish cancels and the last frames of three movies; CI runs it where it has the game. `sc_db_corrected_test.py`: the check of the store's corrected flag, `leaveFirstPerson` (docs/solutions-database.md, "A corrected flag"): the rule on made-up rows, and on the test store a read through the view, a mirror and a merge of a copy; it needs no game, and CI runs it after the pyramid check, where `sc_db.py`'s packages are installed. |
| `cmake/` | `AddOptimizationFlags` (arch flag, detected for the machine unless `TASFW_ARCH_FLAGS` fixes it, as the official build's preset `msvc-official` does at `/arch:AVX2`; FP determinism, LTO unless `TASFW_LTO=OFF`, OpenMP; applied to every first-party target), `Warnings` (`/W3`, `/W4`, `-Wall -Wextra` on every first-party target, and `TASFW_WARNINGS_AS_ERRORS`) and `SystemIncludes` (fetched dependencies as system headers, so their warnings never count). |
| `docs/` | Provenance of the DLL (libsm64.md), what was copied from the decomp and at which revision (decomp.md), compiler pitfalls, performance, how to TAS with the framework (tasing.md), the spec of the two viewers and of the code they share (viewers.md), and the design of the solutions database (solutions-database.md; ROADMAP 4.7, a design with the maintainer's decisions: Parquet files on Cloudflare R2, read by DuckDB on each reader's machine; built so far: the run manifest, `bitfs-turn --export-row` and `scripts/sc_db.py`, the first of its five pull requests, the database viewer, the second, the official build with the rerun, the third, the store on R2 with `mirror`, `retract` and `merge`, the fourth, and the bully pushes, the fifth; the readers' keys are checked last). `docs/roadmap/` holds the detail of the roadmap's long items, a file for each, named by the item's number (`4.27-squish-cancel-coverage.md` for ROADMAP 4.27): what was measured, found, tried and built ("Documentation must match the repository" below has the rule). |

## Build and run

- Primary platform is Windows; both MSVC and clang-cl must build clean. Linux code paths
  exist but have not been built recently.
- Build: `powershell -ExecutionPolicy Bypass -File scripts\build.ps1` (add `-Config Release`,
  `-Clean`, `-Compiler clang`, `-KeepGoing`, `-CMakeArgs '-D...'`). It finds Visual Studio via
  vswhere, so cmake and ninja do not need to be on PATH, and configures from the
  `CMakePresets.json` preset `<compiler>-<config>` (`msvc-release`, `clang-cl-debug`; on
  Linux `gcc-release`, `clang-release`), the same presets the IDEs and CI use. clang-cl
  comes from the VS "C++ Clang tools" component. `-Config Official` builds with the
  official build's preset, `msvc-official` (MSVC, Release, `/arch:AVX2`), into
  `build\Official`; built locally it names no commit, so it is still a local build.
- The official build of `bitfs-turn` is made by its own workflow,
  `.github/workflows/official-build.yml`, not by PR CI (the maintainer, 2026-12-04). It
  runs on every push to `master`, and by hand for a branch. It builds with that preset,
  with the commit and the branch built in, and releases the binary as
  `bitfs-turn-<commit>` with its SHA-256; a release is never replaced. Then it runs the
  determinism check: the release's binary makes the run of
  `tasfw-bruteforcers/bitfs-turnaround/determinism-check.json` on two runners of different
  Windows images, and `scripts/determinism_check.py` compares the two runs. The check
  needs the `LIBSM64_KEY` secret (README.md, "The official build"). The binary is never
  committed (the maintainer, 2026-12-09). `python scripts/sc_db.py fetch` downloads the
  official build of the checked-out commit into `build\releases\<commit>\`, checks its
  SHA-256 and writes the config beside it: the commit's own, with its `baseDirectory` in
  the clone and the changes made to the previous build's config carried over, setting by
  setting (README.md, "The official build"); a config already there is kept. Run it as
  `build\releases\<commit>\bitfs-turn.exe`.
- The database viewer's release (ROADMAP 4.52; README.md, "The database viewer as a
  download") is made by its own workflow, `.github/workflows/db-viewer-release.yml`, on
  every push to `master`. One job for each system, Windows and Linux, packs it on a runner
  of that system (`analysis/release/build.py`: PyInstaller in its one-folder mode, with
  DuckDB's extension for `r2://` packed in) and checks the pack
  (`analysis/release/smoke_test.py`). Then one release, `db-viewer-<commit>`, gets both
  packs, their SHA-256s and its version file, `db-viewer-version.json`, and is marked as
  the repository's latest, which the official build's releases are not. A release is made
  only when the packs differ from the latest release's (the maintainer, 2026-12-14), and
  only by the run of master's newest commit: a commit that leaves the packs as they were,
  such as one to the C++ alone, makes none. The packages are pinned for that, in
  `analysis/release/requirements.txt`. Started by hand, the workflow packs and checks, and
  publishes nothing. The release has no `bitfs-turn` and no game, writes a row's movie
  itself, unchecked, and writes every file into the `data` folder beside its program. Its
  store window looks for a newer release at each start, and its Update button puts the
  newer one in its place and keeps the `data` folder (`analysis/viewer_update.py`).
  `python analysis/release/build.py` packs one on this machine, in a new virtual
  environment with the packages that list pins and no others, installed with
  `--no-deps`: PyInstaller packs any other package there that the code can import.
- Output: `build\<Config>\out\bitfs-turn.exe` with `config.json` written next to it (the
  committed one plus a `baseDirectory`, so its relative paths resolve into the source tree).
- Dependencies (nlohmann/json; doctest and Google Benchmark for tests and perf) are fetched
  by CMake, hash-pinned and cached in `build\downloads` for offline builds;
  `python scripts\fetch_deps.py` fills that directory with retries, which CI does after
  restoring it from its cache, since GitHub's downloads fail now and then. OpenMP is required.
- The game is not in git. You need `res\sm64_jp_0.dll` .. `res\sm64_jp_23.dll` (on Linux,
  `.so` copies): `python scripts\unlock_libsm64.py --rom <sm64 jp>.z64 --out res --copies 24`
  fetches the pinned bitfs-sbb build, unlocks it and writes the copies
  ([docs/libsm64.md](docs/libsm64.md)); `--rom <sm64 us>.z64 --version us` writes
  `res\sm64_us_0.dll`, the US game, which the tests run on too when it is there. The source
  movies are committed under `movies\`.
  CI unlocks the same build from the maintainer-only
  `LIBSM64_KEY` secret and runs everything exact on it: the libsm64 tests, `dllcheck`'s
  layout checks and leak scan, the pipeline's dry run, the check that `sc_db.py` writes a
  row's movie as `bitfs-turn` does (`scripts/sc_db_movie_test.py`), the check that the
  store's pyramid macros give the game's values (`scripts/sc_db_pyramid_test.py`), the
  check of the store's corrected flag (`scripts/sc_db_corrected_test.py`, which needs no
  game and runs there because `sc_db.py`'s packages are installed there), and the
  Tier C and CI-sized Tier D count gates (docs/libsm64.md, "Continuous integration"); forks
  and outside pull requests skip those steps.
- `bitfs-turn.exe --list` and `--dry-run` are safe: no search runs (`--dry-run` loads one
  DLL, runs the `VerifyLayout` script to the first stage's frame and prints its report,
  hardcoded object slots included; it exits 1 on a `FAIL`. A real run makes the same check
  before its first stage). **Running it without
  arguments runs every configured stage**: 16 threads, every stage on the corner resource in
  the committed config (its solutions replayed on the game before they count), and the
  viewer's window, a tab per stage (README.md, "The viewer"). It writes no movies (the
  maintainer, 2026-12-07): a squish cancel's movie is made from the solutions database,
  in the database viewer or with `sc_db.py m64`. The official build also publishes the ending's squish cancels to the
  solutions database on R2 as the stage ends, since the committed config names `publish`;
  a local build skips that (README.md, "Publishing from the pipeline"). A published
  ending's `solutions/ending.json` is removed then, since the store has it.
  `--stage <name>` runs one stage from the previous stage's saved solutions; `start` in
  the config, or `--start <stage[:n]>`, begins a full run at a stage, or at an
  oscillation pass of the `dr` stage from the pass files every pass writes
  (README.md, "Running the pipeline").
- A sweep: set `"enabled"` to true in the config's `"sweep"` block and run `bitfs-turn`
  without arguments. It then makes every run of the sweep, one after another, each a
  whole run of the pipeline at one tilt and, with a list of them, one axis difference, so
  a sweep takes as long as all of them. With `"skipUnderLava"` it skips the runs whose
  final oscillation could hand over only under the lava. `--list` and `--dry-run` print
  the runs, the skipped ones marked, and run none. Each run's files are in
  `<outputDirectory>/sweeps/<name>-<start time>/<run>/`, its output in `log.txt` there,
  and the table of all runs is `sweep.json` beside the runs' folders. Ctrl+C stops the
  sweep. The run it is on ends, and the solutions of that run's current stage are lost.
  The sweep records the run as `stopped`, starts no other run and prints its table. To
  work on one run, give its own config: `bitfs-turn --config <run>/config.json --stage
  <name>` (README.md, "Sweeps").
- The solutions database: `python scripts/sc_db.py publish|sql|m64|mirror|retract|merge|migrate
  ... [--store <store>]` (README.md, "The solutions database"). The store is on Cloudflare
  R2, `r2://sm64-bitfs-squish-cancels`, unless `--store` or `SC_DB_STORE` names another:
  `r2://<bucket>[/<folder>]`, or a folder, a mirror among them. R2 takes the key from the
  user's key file, `sc_db_keys.json` in the folder of the tool's settings file
  (`%APPDATA%\tasfw\` on Windows, `~/.config/tasfw/` on Linux; `SC_DB_KEY_FILE` names
  another). The file holds a key for each bucket. The user makes it, in an editor or with
  Key… in the database viewer's store window, which saves a key only once R2 takes it. No
  command of `sc_db.py` writes it. The key's values never go into the repository, the
  pipeline's config, an environment variable or a chat (the maintainer, 2026-12-12;
  docs/solutions-database.md, "Setting up the store on R2"). An agent never opens a key
  file that holds a real key: `sc_db.py` reads it itself. A test points `SC_DB_KEY_FILE`
  at a file of made-up values, and so does a test of Key…. An upload that leaves
  R2's price over $20 a month (`SC_DB_ASK_ABOVE`) is asked about even with `--yes`. Its
  first start makes its environment and needs Python 3.11 or later (`py -3.12` on
  Windows). `publish` takes only a run made by the
  official build of its commit, checked against the commit's release by SHA-256, and made
  on either of two DLL builds: bitfs-sbb's, which `scripts/unlock_libsm64.py` unlocks, or
  wafel v0.8.1, the build docs/libsm64.md calls pinned (the maintainer, 2026-12-04). Once
  the run is in the store, `publish` removes the run's solutions file,
  `solutions/<stage>.json`: published data is not kept a second time in the repository at
  a comparable size, except in a mirror of the store (the maintainer, 2026-12-08). `publish`
  given a run that is in the store already removes its file too, then refuses the run. `m64`
  of a run that stores no inputs makes the run again with that build, as long as the run
  took, in `analysis/reruns/<run>/`. `mirror <folder> --where <condition>` (or `--setup`)
  makes a mirror, a folder with the squish cancels that filter passes, and run again on the
  folder brings it up to date by that filter, reading only the runs published since. Nothing
  else brings a mirror up to date, a publish included (the maintainer, 2026-12-09; until
  then a publish brought this machine's mirrors up to date). `--setup 84/3/x` keeps a
  setup, and `--setup 84/3/x/true` (`false`, `null`) one answer on the track platform: the
  store has a folder for each (the maintainer, 2026-12-12), so such a mirror reads only
  those folders. A store or a mirror made before that day is refused until `migrate`
  moves it (docs/solutions-database.md, "The store"). One in a layout newer than the
  `sc_db.py` that reads it is refused by every command but `mirror --delete`: `git pull`
  first. An `sc_db.py` from before that day is not stopped from writing to a moved store
  (the maintainer, 2026-12-12): its publish makes every query on the store fail until
  `migrate`, run again, repairs it. The official build of an earlier commit, publishing
  from a clone at its commit, does that. The
  folders `mirror` made are
  listed in a settings file of the user's (`SC_DB_SETTINGS` names another).
  Its window starts with a double click on `analysis\db_viewer.cmd` (`db_viewer.sh` on
  Linux), or `python analysis/db_viewer.py` with no argument (README.md, "The database
  viewer"), in the same environment: the store is chosen in it and kept in that settings
  file. Each Run there reads the store as it is, and New mirror…, Sync and Delete mirror do
  what `mirror` does. Its movies need `bitfs-turn` and the DLL, as `m64` does; the
  release writes them without the game.
- Tests: `powershell -ExecutionPolicy Bypass -File scripts\test.ps1` (add `-Config Release`,
  `-Compiler clang`, `-Filter '*Script*'`). Under a second without the DLL, a few seconds with it.
  It builds only the `tasfw-tests` target: a count check with `bitfs-turn.exe` after a source
  change needs `scripts\build.ps1` first, or it runs the previous build (ROADMAP 3.14).
- The DLL-level check is `build\Release\out\dllcheck.exe <dll> <m64> <frame>
  [--version jp|us] [--save-mode full|fixed|dirty] [--leak-scan [frames]] [--objects] [--dirty-scan [frames]]
  [--dirty-replay] [--levels] [--trace [frames]] [--pyramid [frames]] [--keep-objects <i,j,...>]`
  (docs/libsm64.md).
  It plays to a frame, verifies the struct layouts
  against the game, and prints frame-advance and save/load cost in the chosen save mode.
  Takes under a second. `--leak-scan` lists every byte range of `.data`/`.bss` that a load
  does not restore; `--objects` lists every active object in `gObjectPool` with its
  behavior, params, position and home; `--dirty-scan` and `--dirty-replay` count the 4 KB
  pages the game writes per frame (under pattern inputs from the frame, or while replaying
  the movie to it) and which of them the fixed slices miss; `--levels` lists every frame at
  which the movie changes level or area (how the frame a movie enters a level is found);
  `--trace` prints Mario, the camera and what a movie carries between levels for the frames
  before the frame; `--pyramid` prints the two tilting pyramids, their tops' triangles and
  their sides as the game made them, with the order the game tests them in, and Mario's
  floor and ceiling for the frames before the frame (what `scripts/sc_db_pyramid_test.py`
  checks the store's pyramid macros against);
  `--keep-objects` times a neutral-input frame and counts its written
  pages with every object alive and again with every object but the listed slots and
  Mario deactivated (the share of a frame that is the rest of the level, ROADMAP 4.13);
  `python scripts\dll_symbols.py
  <dll> -` names the offsets in any of these outputs from the DLL's exports.
- A movie for another game version is made with `build\Release\out\m64splice.exe <dll a>
  <a.m64> <dll b> <b.m64> <level> <out.m64> [--lead frames]`: movie a to the frame it enters
  the level, movie b from its own, played through the game and compared frame by frame with
  movie b on its own DLL (docs/libsm64.md, "A movie for the US game").
- The track movie is made with `build\Release\out\trackstart.exe <dll> <movie.m64> <out.m64>
  [--at <frame>]...`: the pyramid movie in, the same movie with the BitFS track platform
  started out. It then compares the two Marios from the slide kick on and prints both at
  each `--at` frame of the pyramid movie (docs/libsm64.md, "A movie with the track platform
  started").
- Performance numbers come from `Release` or `RelWithDebInfo` builds only. Debug uses `/Od`.
- Perf suite: `powershell -ExecutionPolicy Bypass -File scripts\perf.ps1` builds Release,
  runs `tasfw-perf.exe`, and compares against `perf\baselines\<computername>\`. Tier A
  needs nothing; the Tier B and C (libsm64) families run when `res\` has the DLL and movie,
  or pass `-Dll`/`-M64` (thread scaling also needs the copies `sm64_jp_1.dll` to
  `sm64_jp_16.dll`, and the corner's two rows on the track movie need `sm64_jp_17.dll`
  and the track movie beside the pyramid movie); Tier D runs `bitfs-turn` on `perf\tierd-*.json` when the 16 DLL
  copies exist, the two workloads plain and again with the viewer tailing them headless
  (about ten minutes with the reference; `-NoTierD` skips it). Anything missing
  is skipped. Time gates against the baseline commit's own binaries, which `-SaveBaseline`
  keeps under `perf\reference\` (gitignored) and every run launches interleaved with the
  current build, so the machine's drift cancels; without them the compare is absolute and
  says so. The runner refuses to start next to a VM or a busy CPU, keeps the single-thread
  rows and the deterministic Tier D run on performance cores (never 16 threads packed onto
  them: not the pipeline's shape, and the configuration that exposed the savestate race of
  ROADMAP 3.12), switches the power plan for the run, and asks for
  `-SetupDefender` once per machine (docs/performance.md, "Running the suite").

## Hard rules

1. **Game state must be a pure function of (start save, inputs).** Only change the game by
   advancing frames with inputs (`AdvanceFrameWrite`, `Apply`). Direct pokes into DLL memory
   (marked `//! UNSAFE` where they exist) cannot be replayed from a savestate and silently
   corrupt the search. Reads are fine. The one exception is a probe inside a metric
   script. There are two such probes: the ending's (the maintainer, 2026-10-05;
   `BitfsScEndingMetrics::Probe`), and the export's, which plays every placement of the
   bully on a squish cancel to list the pushes that cancel it (the maintainer,
   2026-12-03; `BitfsScEndingPushes`; docs/solutions-database.md, "The bully pushes are
   stored"). A probe may write game memory, then only advance frames with written inputs and
   read until its sandbox ends, never load, save or run a child, since a plain advance
   takes no savestate and the sandbox's revert replays from a clean one (a save it needs
   is made before the write); the write is marked `//! UNSAFE`, and a test checks that
   the state after the probe is identical to a replay without it, advanced to and loaded
   back to (`bitfs-turn --test`). Any
   desync (a replay of the same inputs from the same save reaching a different state, a
   decoded block not matching its recording) is a critical error: establish the root
   cause; never tolerate it as a rate.
2. **Do not edit struct layouts under `tasfw-core/inc/sm64/`** unless you are deliberately
   moving to a different DLL build. The DLL is ground truth; the headers mirror it.
   `test_sm64_layout.cpp` checks them against the pinned DLL's DWARF and
   `scripts/decomp_diff.py` against their upstream revision (docs/decomp.md); a deliberate
   move regenerates the table and moves the pin.
3. **Keep scattershot deterministic.** All randomness goes through `GetTempRng`/`GetRng`.
   `ApplyMovement` must be a deterministic function of game state plus that RNG, because
   blocks are re-created by replaying scripts from recorded seeds. Never use `rand`, time,
   thread ids, or mutable state that survives across pellets. The hash behind that RNG and
   the block table is the framework's own (`HashByte`), so a seed replays the same search
   on every platform; nothing that must reproduce goes through `std::hash` or the
   iteration order of an unordered container (docs/compilers.md).
4. **Respect the script lifecycle.** `validation()` and `assertion()` run in a reverted
   sandbox and must not rely on side effects; `execution()` is the only phase whose input
   diff can persist. Results leave a script through `CustomStatus`, not member side effects.
5. **No absolute paths in source.** Route paths through `config.json` (`PipelineConfig`) or
   `Configuration`. There are none left; keep it that way.
6. **Do not commit** anything under `res/`, `build/`, `out/`, or `analysis/runs/`, nor
   `analysis/*.csv` (where earlier builds wrote the CSVs), and never
   a ROM or an unlocked libsm64 binary (`.dll` or `.so`) anywhere; do not vendor the locked
   ones either, link to wafel or bitfs-sbb (docs/libsm64.md). If CI ever needs the game,
   the unlock key lives in a maintainer-only secret and the job skips without it, so forks
   and outside pull requests never see it.
7. Do not change what a `LibSm64` save mode copies, or when `dirty` takes a baseline, without
   the Tier B and D numbers; the `fixed` slices (`LibSm64FixedSlices` in `LibSm64.hpp`) are
   tuned to the pinned DLL build and are what the BitFS search runs on (docs/libsm64.md,
   "Savestates"). No mode copies or restores the C runtime's state at the sections' edges
   (`LibSm64KnownGameBytes`, derived per build by `scripts/dll_game_bytes.py`): the loader
   writes it from every thread of the process, and a savestate that carried it hung the
   16-thread runs (docs/libsm64.md, "The game's bytes").
8. **Performance regressions are bugs.** Changes under `tasfw-core`, `tasfw-scattershot` or
   `tasfw-resources` must include the perf suite delta table (docs/performance.md) and, for
   anything the DLL workload exercises, before/after wall time and the frame-advance/save/load
   counts `bitfs-turn` prints per stage, on a stated fixed workload in a Release build. No
   per-frame heap allocation, no I/O under a critical section, and nothing that adds a frame
   advance without a measured reason.
9. **Scripts do not touch the resource.** `Script` owns every interaction with it: frames
   advance through `AdvanceFrameRead`/`AdvanceFrameWrite`, saves and loads through `Save`,
   `Load`, `LongLoad` and the child-script and ad-hoc runners, the frame through
   `GetCurrentFrame`. Game memory is read with `ReadState("symbol")`, the one way a script
   sees it (its typed, const and guarded form, and the write side, `HackMemory`, are Phase
   5's, with the hacks; until then the only writes are the metric probes rule 1 allows),
   and a script's state reaches a run on another resource through `ExportSave` and the
   builder's `ImportSave`. Savestate management is
   automatic in the normal case; the
   manual methods are escape hatches, and a design that needs a script author to call or
   know something new is the wrong design. This holds for user scripts, stage scripts and
   the framework's own scripts (`ScattershotThread`) alike. A check on the game is a script
   (`VerifyLayout`, which reads through `ReadState` like any other); only a tool or test whose
   subject is the resource itself (savestate cost, the leak scan) drives it directly, outside
   any script, with its own loop. Anything a resource needs (a baseline, a mode) it decides
   for itself from what it already observes, in the framework's own terms, never through a
   hook a script has to call or vocabulary borrowed from one pipeline.
10. **Framework changes are designed first.** Anything that changes the shape of `tasfw-core`
    or `tasfw-scattershot` (a method or virtual on `Script`, `TopLevelScript` or `Resource`,
    a free function in their headers, a new concept or term) is proposed to the maintainer
    and agreed before it is written, however small, and even when it fixes a violation of
    another rule: say what the concept is in the framework's own terms, who calls it, what
    it costs, and which alternatives leave the framework unchanged. A class's public surface
    is its contract: each member it exposes is a decision about what information that
    component shares and with whom, so nothing is added for convenience alone, and a member
    that only repeats access the class already grants does not belong. Bug fixes and measured
    optimizations behind an unchanged interface do not need this. The Stop hook names any
    framework header a turn changed and asks where that discussion happened.

## Conventions

- Formatting target is `.clang-format` (tabs, Allman braces). `tasfw-scattershot/` and the
  newer bruteforcer headers use four spaces instead. Match the file you are in; do not
  reformat files wholesale in a functional change.
- Templates are header-only: declarations in `Foo.hpp`, definitions in `Foo.t.hpp` included at
  the bottom of the `.hpp`. Keep that split. One header per concept (`SlotManager.hpp`,
  `TopLevelScript.hpp`, `M64.hpp`), each with its own `.t.hpp` where it has definitions; a
  file that only completes another (`TopLevelScript.hpp`, `TopLevelScriptBuilder.hpp`,
  `Script.compare.hpp`, the compare family's entry points as a member include of `Script`)
  refuses to be included first. A class declares its members in one order: nested types,
  construction, the lifecycle the author implements, the runners, the cursor and the
  inputs, saves and loads, state; then friends, data, and the internals grouped by concern,
  a one-line comment naming each group; the `.t.hpp` defines in that order.
- A script is `class X : public Script<Sm64Resource>` with a nested `CustomScriptStatus` and the
  three lifecycle methods. One that reads metrics names its metric script once,
  `using MetricScript = T;`, and calls `GetMetrics(frame)`; a metric script and a root name
  nothing. Child scripts are run with `Execute<X>` (revert), `Modify<X>`
  (keep diff if asserted) or `Test<X>` (revert and drop the diff from the status).
- Ad-hoc lambdas use `ExecuteAdhoc` / `ModifyAdhoc` / `TestAdhoc` with the same semantics.
  Use them for one-off attempts; write a script class when the logic is heavy or reused.
  Both manage savestates and reverts for you.
- Naming: PascalCase types and methods, `_camelCase` private members, `CustomStatus` for the
  public result object.
- A script's shape (the maintainer, 2026-09-21): its helpers are private static members of
  the script class, never namespace-scope functions; a method does one step of the
  algorithm, split where it reads better, without obsessing; a compare call's lambdas
  carry their role as an inline comment (`//paramsGenerator`, `//script`, `//comparator`,
  `//terminator`, as `BitFsScApproach_AttemptDr.cpp` does); and a script's own `Load` or
  `Rollback` to undo a trial is a code smell, since an ad-hoc body that returns false is
  reverted to where it began (docs/tasing.md, "Saves and loads are automatic").
- A dying Mario fails the trial (the maintainer, 2026-10-12): a search's `ValidateState`
  and any loop that advances until a condition check `MarioDeath::IsDying`
  (`tasfw-scripts/inc/MarioDeath.hpp`: a lava boost, health below one segment, a death
  action, no floor) and fail at the first dying frame, so no script plays the death or
  reaches the level's reload. The corner resource refuses that reload; reaching its
  refusal is a script bug, not a reason to catch it in the framework or model the game
  past the death.
- Compiler workarounds exist (`using` directives in `ScattershotThread`, the named static in
  `Inputs.cpp`). Each is catalogued in docs/compilers.md; add yours there.
- A comment in the committed config is one short line, on its setting's line (the
  maintainer, 2026-12-15). It says what the setting is and the values it takes. The
  limit is 100 characters, the number chosen when the comments were cut down that day.
  A block's comment is on the line that opens it. Measurements, history and reasons do
  not go into the config. They go where the setting is explained: README.md,
  "Configuration", the item's file under `docs/roadmap/`, or the comment on the
  setting's field in the stage's header (`BitfsScEndingArgs` for the ending's).

## TASing with the framework

[docs/tasing.md](docs/tasing.md) is the how-to: which tool to reach for, how a goal becomes
a script and a run, how a result is checked, and the pitfalls. The maintainer's rules
(2026-09-15, clarified 2026-09-16):

- Use the framework's methods and idioms for TASing; do not hack around it.
- If something you want to do seems impossible, bring it up: it may be, with some direction.
- Use the existing scripts as a guideline, not a constraint; there may be better ways within
  the framework. Experiment.
- The compare methods may help even though they are not used much.
- Use the framework, the game's mechanics from the decompilation and general algorithmic
  knowledge to make TASes as fast as possible and scripts that perform well and are efficient.
  The two trade off and it is not always possible to improve one without hurting the other;
  which matters more depends on the context: usually, in a TASing context, saving movie
  frames; for the squish-cancel brute forcer, overall performance.
- Ad-hoc scripts for simple or one-off tasks; script classes for heavy or modular ones that
  other scripts may want to use.
- Metrics are a powerful feature for making informed decisions within a script, in a
  performant and organized way; also for raw variables a script wants to look at in the
  past without rewinding, and looking into the future can sometimes be worth it too.

## Verifying a change

Verification means:

1. `scripts\build.ps1` succeeds with **no warnings** on MSVC **and** with
   `-Compiler clang`. CI builds every compiler with `TASFW_WARNINGS_AS_ERRORS=ON`;
   `-CMakeArgs '-DTASFW_WARNINGS_AS_ERRORS=ON'` reproduces that locally.
2. `scripts\test.ps1` passes, on both compilers. With the DLL in `res\` it also runs the
   libsm64 tests (`test_libsm64_*.cpp`); the smoke test among them pins Mario's exact state
   at frame 3330 of the committed movie (CI runs the same group on the bitfs-sbb build when
   it has the key), and with `res\sm64_us_0.dll` there too the group runs again on the US
   game at frame 3397 of `movies\bitfs-pyramid-us.m64`, the same state. Anything touching
   `tasfw-core` needs a test in `tasfw-tests` for the behavior it changes.
3. Reason explicitly about determinism and savestate purity for anything touching
   `Script.t.hpp`, `ScattershotThread.t.hpp` or `LibSm64.cpp`; the `test_script_*.cpp`
   files encode those invariants on the mock resource (fixtures in `script_fixtures.hpp`),
   so extend them rather than arguing in prose.
4. For anything on a hot path, measure. Run `scripts\perf.ps1` and paste its delta table;
   it exits non-zero on a time regression over 10% against the reference (the baseline
   commit's binaries run in the same session), an allocation increase, or any increase
   in an exact work count (Tier C and D rows: frame advances, saves, loads, shots, scripts,
   blocks, solutions). With the DLL in `res\` that covers Tiers A to D; without it, run a
   fixed DLL workload before and after in Release and report wall time plus the frame
   advances, saves and loads `bitfs-turn` prints. Counts must not go up; time must not
   regress. See docs/performance.md for what counts as a hot path.
5. Say in your summary exactly what you could not run.

Work on a branch and open a PR against `master`; that is how the repo has always been merged.

## Documentation must match the repository

The documentation (this file, ARCHITECTURE.md, ROADMAP.md, README.md, docs/) describes the
repository as it is now, so that the next agent can pick up where the last one stopped
without re-discovering anything. After every change, reconcile it:

- **Extension**: the change does what the docs already ask for or plan, or adds something
  under an existing policy (a roadmap item progressed, a new test, benchmark, tool, script
  or flag of an established kind, a re-measured number, a new compiler pitfall). Update the
  docs yourself, in place, in the existing style.
- **Deviation**: the change contradicts, weakens or bypasses a documented rule, invariant,
  roadmap goal or claim, or introduces a rule, constraint or design decision the docs never
  anticipated. Do not edit the docs for it. Report it, propose the options (revert, or amend
  the docs with exact wording), and wait for the maintainer's approval.

Clarifications count as extensions: when a conversation settles what something is for or how
it behaves, write it into the doc that should have said so. Work you identify but leave for
later (a missing test, a cleanup, a measurement) becomes a ROADMAP.md item; it is not
offered in chat as a follow-up.

The roadmap stays short (the maintainer, 2026-12-07). An item in ROADMAP.md says what it
is, where it stands, what is left to do and its "Done when", in about twenty lines at
most. Everything longer goes into the item's own file under `docs/roadmap/`, named by the
item's number, and the item links to it: the measurements, the causes, what was tried and
the history. When work on an item goes on, write what was found into its file, and bring
the item's few lines up to date. A new item that needs more than those lines gets a file
from the start. A reference such as `ROADMAP 4.27, "The air model's carry"` names a
passage of the item's file.

Claude Code enforces this with a Stop hook in `.claude/settings.json`. At the prompt that
starts a turn, `.claude/hooks/doc-review.py` fingerprints every tracked or untracked
non-`.md` file outside `docs/`; when the turn ends with that fingerprint changed, the hook
blocks the stop once and hands the agent the procedure in
`.claude/hooks/doc-review-prompt.md`; when the changed files include framework headers
(`tasfw-core/inc/tasfw/`, `tasfw-scattershot/inc/`) it names them and asks where the design
discussion hard rule 10 requires took place. Claude Code calls the hook for a prompt that
arrives during a turn as well: a background task's notification, or a message sent while the
agent works. Such a prompt keeps the turn's fingerprint, since a new one would hide what the
turn had changed before it. A turn that ends without the check, because it was interrupted,
keeps its fingerprint too. Its changes, and a review it cut short, are then reviewed at the
end of the next turn. The hook is to fire after every turn that changed such a file (the
maintainer, 2026-12-04): a turn that ends without it is a bug in the hook, to be found and
fixed. `python .claude/hooks/doc-review-test.py` sends the hook the events Claude Code
sends, in throwaway git repositories, and checks what it does at each stop; CI runs it on
its Linux GCC job. State
lives in the OS temp directory under `tasfw-doc-review/`, never in the repo. The
hook needs `git` and `python` (or `python3`) on PATH and runs under bash (Git Bash on
Windows); `TASFW_DOC_REVIEW=0` disables it and `python .claude/hooks/doc-review.py check`
prints what a review would see. Run by the agent, `check` compares with its own session's
fingerprint, which it finds through `CLAUDE_CODE_SESSION_ID`. Give it an empty input,
`python .claude/hooks/doc-review.py check < /dev/null`: the hook reads its input whenever
that is not a terminal, and from a shell that leaves the input open `check` waits without
end (ROADMAP 4.59). Agents without hooks follow
the same procedure by hand at the end of every change.

## Known problems you will run into

- The pyramid object is `gObjectPool[84]`, the track platform `gObjectPool[85]` and the
  ending's bully `gObjectPool[27]`,
  level-specific indices that stay by decision (ROADMAP 2.4: two objects share the pyramid
  behavior). They are declared with their behavior and home in `BitFsObjects.hpp` and
  verified by the `VerifyLayout` script the pipeline runs before its first stage, so a
  spawn-order change fails at start-up. Any new hardcoded slot goes into that list. The
  track platform's home is not checked, only its behavior: once the platform has started,
  the game moves its home along the track with it.
- One DLL copy per thread is required on Windows and Linux (`LoadLibrary` and `dlopen` both
  hand back the already-loaded image for a path), so `Configuration::ResourcePaths` must have
  at least `TotalThreads` entries.
- The `dirty` save mode works by deliberate first-write page faults. A debugger stops on
  each unless told to ignore access violations; run with `"saveMode": "full"` when
  debugging, and expect test harnesses that install their own `SIGSEGV` handler to need
  the re-arming `LibSm64` already does (docs/libsm64.md, "Linux").
- `bitfs-turn --test` has failing checks in one of its 40 cases on the committed
  config. That is known, and a change is judged by whether it adds to it. The case
  is "the first oscillation comes from the fixer's hand-over in every corner". It asks
  each corner for 200 first-oscillation solutions within 2,000 shots, and has failed
  since #110. How many it finds follows the config, because the case takes the fixer's
  tilt floor from it (`minXzSum` of the `are-fix` stage). With the floor at 0.5 one
  corner was under 200: 149, 223, 284 and 264 in corners 1 to 4 on the track movie,
  253, 174, 292 and 265 on the pyramid movie (both 2026-11-24). The committed config
  has had the floor at 0.63 since 2026-12-01. The hand-overs are then at a tilt of
  0.65 to 0.67, where the first oscillation finds far fewer, and every corner is under
  200: 28, 37, 37 and 39 (2026-12-07, the track movie; 12, 28, 14 and 25 before that
  day's moves for the first oscillation, ROADMAP 4.45). With the floor put back to 0.5
  on a scratch config, corner 1 gave 261 that day; the other corners were not run.
  Until that day's fixer (ROADMAP 4.43) the case did not get that far on the committed
  config: it found 1 in corner 1 and stopped in corner 2, where the fixer did not hand
  over. The case takes 45 to 90 minutes, depending on what else runs. Two copies of
  the cases must not share a temp folder: they write their pass files into one folder
  under the temp directory, and each then reads the other's. A copy started with its
  own `TMP` and `TEMP` runs beside another. ROADMAP 4.20 has what is known.
  The other 39 cases pass (2026-12-16; `-tce="*hand-over in every corner*"` leaves the
  every-corner case out). They took 26.5 minutes that day, beside a few short checks,
  and 25.4 minutes on the clang-cl build with nothing else running.
  Two of them were added that day: a searched landing on a NUT spot, and a landing
  chained to the C-up NUT spot trick (ROADMAP 4.56). Those runs were made while the
  config had no `moves.airNutSpot`. With it at 1, as committed on 2026-12-17, the five
  cases that read the config's ending stage were run again on both builds, and pass.
  Earlier on 2026-12-16 the 37 cases before them passed, with the case of the C-up NUT
  spot trick in the place of the C-up move's earlier case: 25.5 minutes, beside other
  checks and a second copy of the cases. The 37 cases of 2026-12-14 took 47.0 minutes,
  beside three ending runs that used every thread. That run was made while the config
  had `moves.snake` at 0. With it at 1, as committed later that day, the five cases
  that read the config's ending stage were run again, and pass. The 36 cases of
  2026-12-09 took 26.4 minutes with nothing else running. On 2026-12-07 the cases took
  19.5 minutes before that
  day's moves for the first oscillation and 32.5 with them, the second measured
  beside other runs. Three of them failed
  until 2026-12-07 (ROADMAP 4.43). The refusals case named a frame of the
  pyramid movie. The regime case showed a fault in the fixer's landing search, which
  is fixed. The five hand-overs case asked for 100 first oscillations within 4,000
  shots from each, set when the config's `legExitSpeed` was 17.5. At the config's 22.5
  the five gave 175, 151, 139, 166 and 88, and the case now asks for 20: the share of
  the config's `keepTop` that its shots are of the config's pass. With the first
  oscillation's moves of later that day they give 603, 672, 548, 228 and 308 (ROADMAP
  4.45).
- `bitfs-turn --start dr-final` runs the final oscillation stage from a leg, as if the `dr`
  stage's crossings were rests, and finds nothing within seconds (ROADMAP 4.25). To rerun
  from that stage use `--stage dr-final` and then `--stage ending`, or `--start dr`.
- An ending that finds no squish cancel, with no catch in its CSV, is most likely given
  hand-overs it cannot use, not a bug in the ending. It needs two things of a crossing.
  One is tilt across the squish edge, the normal's z on the committed setup: 0.488 or
  more at the crossing, in every one of the 659 squish cancels looked at. The other is
  speed: a crossing at 30 or more, and a probed downhill run that reaches 37. From a
  crossing with z at 0.498 a slower run has been enough now and then; from 0.488, never.
  From a crossing with z at 0.518 the run's 37 is not needed at all: hand-overs whose
  probed run gains nothing gave squish cancels from crossings of 29.5 up, since the
  probed run only says how high above the lava the crossing was (ROADMAP 4.36).
  The final oscillation stage logs all three when it hands over (`n (x, z)`, `spd` and
  `run`). A sweep of the tilt windows or of `minCrossingAxisDiff` can leave either
  short: the runs of 2026-11-23 handed over z at 0.438 to 0.468 with a run of 35, and
  found nothing (ROADMAP 4.11).
- The ending has no frame to spare. From the hand-over's crossing the run to the squish
  edge takes about 18 frames, the leave 1 to 3 and the fall 6 to 8. The side under the
  squish edge stays steep for 28 to 31 frames from the crossing. So nearly every squish
  cancel comes on the last frame the tilt allows (6,967 of 7,008 on the +z edge, the
  others one frame sooner), and a leave or a fall that takes a frame or two longer finds
  nothing, however it is steered. Before building a move for a new kind of squish
  cancel, work out how many frames it takes and compare that with the kinds that
  exist. `scripts/ending_coverage.py` prints the frames to spare of a run's solutions
  (ROADMAP 4.27). A climb before the downhill run, a snake, is such a move: after a
  fast one every run off was caught a frame late, and it gave new squish cancels only
  where its speed made a later step shorter (ROADMAP 4.53).
- A rule that refuses a fall for lack of tilt has to allow for the hover frames the
  fall can still have. The ending's rule (`FallInTime`) allows three. A form of it
  that allowed none would have refused 23 of one run's 60 dive recover squish
  cancels, and one that tied the hovers to the fall's first two frames lost some too.
  Check any such rule the way that one was: judge every state without refusing it,
  carry the verdict along the lineage, and count the squish cancels it would have
  cost (ROADMAP 4.27).
- From one departure the squish cancels lie within 45 units of the edge, most often
  within 20. That is the game's, not the search's. A fall is six or seven frames, so
  Mario is only just deep enough under the top. From a brake's leave he has to move 30
  units or more up the edge to get there, and can move 40 to 70. From a dive recover's
  slow leave the squish itself is possible over only 20 to 45 units. No stick, weight
  or block setting spreads them further. The fall move searches that stretch and takes
  nearly all of it (`FALL_TO_CATCH`, since 2026-11-30). More spread comes from more
  departures, or from one more frame of tilt at the departure, which is the hand-over's
  (ROADMAP 4.27, "What one departure allows, and what stood in the way").
- The air model (`AirStep`) is known to be the game's only on the kinds of frame its
  tests play. Until 2026-11-30 it carried Mario with the pyramid on his first frame
  back on the platform, where the game does not. The dive recover found no squish
  cancel on the committed hand-overs because of it: no dive recover lineage in a run
  before the fix, 55 to 86 after. It also had no ceiling until that day: it let a
  falling Mario move in under the pyramid's edge, where the game stops him, so 71 of
  246 falls it predicted from one departure ended somewhere else in the game. Until
  2026-12-06 it had the speed after a bonk wrong: the game turns a dive's speed round
  where a side face stops it, and leaves a fall under 38 of speed at 8 backward. No
  search read that speed, so no result was wrong. The tests on the game found it once
  they played the model under the sticks a search plays, 32 on every frame of a fall,
  and not only under the sticks of the falls a search chose. When a move steered by
  the model finds nothing, or finds something else than the model said, play the model
  beside the game on that move's own frames, under every stick the move's search
  plays, before looking anywhere else (ROADMAP 4.27, "The air model's carry", "The
  searched fall, built" and "The dive in the fall, built").
- An ending that stops with exactly as many squish cancels as its `maxSolutions`
  (1,000,000 in the committed config since 2026-12-09; 100,000 from 2026-12-01) has hit
  that cap, not fired its shots. Since the run off is searched (2026-12-01) a run of
  500,000 shots finds 61,000 to 76,000 on that day's hand-overs. From the 64 hand-overs
  of a `dr-final` run of 2026-12-02, an ending reached the cap of that day, 100,000, at
  shot 497,345 (ROADMAP 4.7). With the dive in the fall searched (2026-12-06), two runs
  of 500,000 shots from 35 hand-overs found 93,461 and, with the cap raised for the run,
  100,377: that run passed 100,000 at shot 497,380, where the cap of that day ended a
  run. A third, also with the cap raised, found 82,053 (ROADMAP 4.27).
- A dive recover that lands and is never caught is most likely given hand-overs with
  too little tilt along the squish edge. The edge then stands too high where the
  recover lands: over the 150 above the lava that a squish cancel allows. The `dr`
  stage's crossings toward corner 2 have 0.098 to 0.138 along the +x edge, and the
  ending from them gave 16,060 landings and no catch. The final oscillation's hand-overs
  have 0.177, and give squish cancels (ROADMAP 4.27). This was measured before the air
  model's fix of 2026-11-30 and is to be measured again.
- The slide to the edge gives no squish cancel on the +x edge (uscz): `DIVE_SLIDE` rows
  that leave the platform, 6,022 in a run, and no catch among them. That is known, not
  a broken run. Its falls take seven frames, and there the brake's are caught after
  four or five, because the brake leaves facing up the edge and moves up the rising
  edge as it falls. On the committed +z edge the slide brings most of a run's squish
  cancels (ROADMAP 4.27, the open point on the +x edge).
- An ending's CSV with next to no `DIVE_SLIDE` row means the runs are too slow for the
  slide's dive, not that the move is off. The dive needs 29 of speed within about 130
  units of the squish edge, after the turn toward it. The dive recover's rows say
  nothing about that: its rollout carries over 200 units, so it dives from 150 to 250
  out, and a slide from those states stops short of the edge every time (1,137 of
  1,145 counted). Hand-overs that cross at 26 with a
  run that peaks at 31 are at 29.07 when the turn ends, 224 units out, and under 29
  before a slide can reach: none of 2,986 attempts dived. Hand-overs that cross at 33
  with a peak of 37 dive on 4 attempts in 10. Thousands of `DIVE_SLIDE` rows with
  almost no squish cancel from them is the other case: the slides leave a frame late,
  and their falls are caught at 0.228 across the edge, where about 1 catch in 100
  cancels. More running frames fix neither, measured both after the turn and before
  it; the speed and the tilt come from the hand-over (ROADMAP 4.27, the open point on
  the slide's speed and time).
- A move that is no faster than what the stage already has can still be worth building.
  Measured on what is possible, the slide to the edge leaves on the frame a brake can,
  at the same speed. Built, it brought about seven times a run's squish cancels on the
  +z edge, because the stage's own brakes seldom leave that soon. Before advising
  against a move, measure how often the search reaches the thing through the moves it
  has, not only whether those moves can reach it (ROADMAP 4.27).
- A run with the snake move on (`moves.snake`, 1 in the committed config since
  2026-12-14) that finds no second fall of four frames, and nothing far beyond the
  database, is the expected result, not a broken move. None of 32 local runs with the
  move found either (2026-12-14). What the move brings is lineages with a climb. Where
  the hand-overs have the frames for one, at a tilt of 0.6982, three times as many
  lineages have a climb of three frames or more.
  There the runs with the move reach one kind of squish cancel just beyond the
  database: a run off after a climb of six frames or more. At a middle tilt, 0.6682,
  a climb seldom ends in a squish cancel at all: in 64 lineages of 1,856. Keep the
  weight at 1. At 4 a run finds fewer: less than half the squish cancels at a tilt of
  0.7132, and a fifth fewer lineages at 0.6682. The dive recovers that keep the band
  do not come from the move. They come from a hand-over that is fast and high above
  the lava, and far more often with `landingBand` at 1 (ROADMAP 4.53).
- The boost finds no squish cancel on the committed setup and is off in the committed
  config (`moves.boost` 0). That is known, not a broken move. Turned on, a run of
  250,000 shots has about a third as many lineages: 31, 41 and 46 against 91, 86 and
  151. The platform is too small for it there. A crossing is about 390 units from the
  squish edge and 40 to 55 degrees off the line to it, so a boost lands only 40 to 120
  units from the edge. Most boosted runs then leave the platform over another edge
  than the squish edge, or too fast. Its flight also flattens the tilt along the squish
  edge, which the squish needs. The crouch slide is offered only after a boost. Offered
  from the plain run it found no squish cancel either, and a run took half as long
  again. A second dive recover after a boost is never taken there: no boost's landing
  is over 120 units from the squish edge, and a dive recover covers 125 toward it at
  the least. Its own frames have never been played in the game. Before turning the
  boost on for another setup, look for `Boosted` rows in the run's CSV that reach the
  `AIR` phase. Without them no boosted run has left the platform and passed the
  stage's rules (ROADMAP 4.33).
- Being at the squish edge sooner does not by itself give a squish cancel sooner. The
  squish needs the low end of the squish edge down to 150 above the lava. The tilt
  along the edge brings it there, and that tilt grows a step on every frame Mario is
  on the platform toward that end. A frame in the air above the band takes a step off
  it. A model of the tilt says the squish can first happen about four frames before
  the last frame it can, and every squish cancel found has no frame to spare, or one.
  So judge a faster approach by the tilt it arrives with, not by how few frames it
  takes (ROADMAP 4.33).
- Squish cancels that lie further in from the squish edge than the others at their
  place along it are of two kinds, and both come off a run off along the edge (see the
  glossary). One kind was squished a frame sooner. The edge sweeps outward every frame,
  so a squish a frame sooner is about 7 units further in, and it has a frame of tilt to
  spare. The other kind ended in a ceiling stop: a side face stopped Mario at the edge,
  and he has no speed (`CeilingStop` true in the CSV). Both need a leave with seven
  frames of tilt left, from the lowest 35 units of the edge; a leave 5 units off along
  the edge has no catch at all. With the searched run off (`RUN_OFF`) a run of 500,000
  shots has 450 to 480 squish cancels there, from 37 to 50 lineages. Before it a run
  had 2 to 55, from 2 to 5. Next to none is both kinds at once, 1 of 2,332 ceiling
  stops off a run: slowing down to 16 in the air costs the fall the reach up the edge
  that a squish a frame sooner needs. A run with next to none there has too few early
  run offs: look at the `RUN_OFF` rows of its CSV and at the tilt they leave with
  (ROADMAP 4.34).
- The searched run off fails 99 calls in 100, and that is known, not a broken move. It
  plays 18 leaves in the game and keeps one only where a fall after it has a catch
  ahead, which few states near the edge have: the run has to be low on the squish edge
  early. A failed move ends the pellet, so the move is drawn only as often as the
  random frame, and only from the run. Drawn from the brake as well, it took one of
  the brake's draws in six. When it was built (2026-12-01) a run with it took 18%
  longer for the same shots, most of that the fall searched after every run off. Since
  2026-12-06 the metric script searches the fall of every leave the move tries, and
  the fall's move after the kept leave searches nothing. Counted in one run of 100,000
  shots, those searches took 95 s of the run's 1,665 s of CPU time (ROADMAP 4.34 and
  4.27).
- Few of a run's squish cancels end in a dive, 1 to 6 in 100, and that is known, not a
  broken move. A run of 100,000 shots has 180 to 1,030 of them, from 47 to 101
  lineages. A run of 500,000 shots has 1,500 to 2,400, from 210 to 430 lineages. They
  are the rows with `SquishCancel` true and `MarioAction` `ACT_DIVE` in a run's CSV,
  and the rows with `squishAction` `ACT_DIVE` in the solutions database (rows published
  before 2026-12-08 have that column empty). Most come off a
  dive recover and a leave along the edge (see the glossary), both ways along the
  edge. The rest come off a brake's walk or a run off. Facing down the edge, the dive
  is on the fall's last frame, nearly always the seventh. An earlier dive that way
  moves Mario 15 units and more a frame toward the edge's low end, which is 25 to 65
  units from where the dive recover lands, and past it no push fits. Facing up the
  edge, the dive is on any frame of the fall, three to five in ten of the dive
  recover's on the fifth or later. None is at 26 of speed or more, where the bully
  does not knock a diving Mario back. A run with no such row has `moves.airDive` at
  0, or no leave that faces along the edge: look for `LEAVE_ALONG` rows in its CSV,
  which `moves.walkOff` at 0 leaves out (ROADMAP 4.27).
- An ending with few squish cancels marked `leaveFirstPerson`, or none, is the expected
  result, not a broken move. The flag is the C-up NUT spot trick (the glossary). The
  trick needs a NUT spot, and the C-up move (`CUP_DECEL`) a press whose walk ends on
  one at 1 of speed or under, with a catch ahead of the fall from it. Most calls find
  no such press: a NUT spot is within the move's reach in under four calls of ten, and
  a press ends on one in one call of 135. A run of 100,000 shots keeps 7 to 111
  presses. Fewer lead to a squish cancel, since a catch after one is often a pancake.
  Nine runs marked 180, 0, 5, 113, 8, 4, 210, 0 and 0 squish cancels, and twelve more
  0, 1, 0, 0, 8, 3, 21, 27, 1, 18, 73 and 6: the rows of one press differ only in the
  fall. All came off a dive recover and the quickturn. In runs with `moves.airNutSpot`
  above 0, 3 of 1,665 came without the quickturn. A fall from a
  NUT spot seldom has a catch where Mario faces straight off the squish edge: 2 of 313
  such NUT spots had one, and 17 of 70 that faced over 22.5 degrees along the edge.
  From a landing stop that facing takes the quickturn's two frames. Until 2026-12-16
  the flag was set for every departure in first person, 80 to 376 squish cancels a
  run, each a step off the edge at over 1 of speed and none the trick (ROADMAP 4.11).
- A query on the store's Parquet files that does not go through `sc_db.py`'s views can
  find rows marked `leaveFirstPerson` that the views show unmarked. That is the
  corrected flag, not a fault. Builds from before 2026-12-16 marked every departure in
  first person. `sc_db.py` corrects the value wherever it reads a row, and a file keeps
  the old value until a `merge` writes it again. An `sc_db.py` or a release of the
  database viewer from before that day shows the files' values. The files on R2 were
  written again on 2026-12-16 and hold no such row any more. A store in a folder, or a
  mirror, from before that day can (docs/solutions-database.md, "A corrected flag").
- The fourth example movie cannot show the C-up NUT spot trick. No press from its
  landing stop ends on a NUT spot. That was tried on the game 76,176 times: every stick
  up to 34, with up to seven frames stood first, from the stop and after the
  quickturn. Every fall in first person there is a step off the edge at over 1 of
  speed. So the test of the C-up move replays two movies of its own, each a squish
  cancel by the trick from a run (`movies/bitfs-cup-nut-spot-trick-jp.m64` and
  `movies/bitfs-cup-nut-spot-trick-hover-jp.m64`; ROADMAP 4.11).
- An ending whose `NUT_LAND` rows are all hovers, and one with no row by `NUT_STOP`,
  is the expected result, not a broken run. Neither move finds a NUT spot as built
  (2026-12-16). `NUT_LAND` is offered only on a frame on which the pyramid is not
  Mario's platform. A landing from such a frame is never on a NUT spot: a NUT spot
  exists through the pyramid's carry, and the pyramid carries Mario only when he was
  its platform at its update before as well. So a landing on a NUT spot needs a hover
  on the frame before it. None of the 2 million landings the move played in six runs
  was on one. `NUT_STOP` found no NUT spot in 40,000 calls: in three calls of four no
  stick it tries leaves Mario standing. Since 2026-12-16 it keeps two drops from a NUT
  spot that come on its own frames, which it took for a step off the edge until then.
  A call seldom has one: one call in four runs, where that was last counted. A landing
  on a NUT spot after the departure comes from the fall's search, with
  `moves.airNutSpot` above 0 (the next entry), as the committed config has it since
  2026-12-17. Without that setting a run has one by chance alone, off a hover: 34
  squish cancels in 26 runs, from six lineages (ROADMAP 4.56; 4.11, "The NUT spot
  moves, counted"). Whether `NUT_LAND` stays for its hover is to be discussed with the
  maintainer, who wants to understand the move further first (ROADMAP 4.60).
- A run with the landing on a NUT spot searched (`moves.airNutSpot` above 0; 1 in the
  committed config since 2026-12-17, the maintainer's decision) finds about as many
  squish cancels as a run without it, in about as much time: about 3% more by the
  search's own counters, too little for pairs of runs to show. That is the expected
  result, not a setting that does nothing. What it adds is a kind of fall: one that
  lands on a NUT spot and goes on (the glossary, "NUT spot" and "VSC"). At a weight of 1
  a run of 100,000 shots has 142 to 517 squish cancels through such a landing, from 57
  to 182 lineages of its 1,150 to 1,710 (eleven runs). They are the rows with
  `nutLandings` above 0, in an ending's solutions and in the database. Most land after
  two hovers, and are squished seven frames after the departure. None has two such
  landings. About 24 lineages a run have a squish cancel with a frame to spare only
  through such a landing. Of the 609 such lineages of seven of the runs, 21 lay beyond
  the database and beyond every other squish cancel of the same runs. A random draw of
  as many other dive recover lineages had 1.5. So judge the setting by where its squish
  cancels lie, not by a run's count. The weight itself changes little: it acts only at a
  departure that has catches with a landing and without, which few have. Three runs at 4
  found about as many squish cancels, 294 to 486 of them through a landing (ROADMAP
  4.56).
- A squish cancel whose fall lands on a NUT spot before the departure has `nutLandings`
  at 0. That is the count's rule, not a fault: it counts landings from the departure on,
  and stays so (the maintainer, 2026-12-17). Such a fall is the C-up NUT spot trick's,
  with a landing chained to it (the glossary). The trick starts the fall on the top, a
  hover and a landing on a NUT spot follow, and Mario departs when the landing drops
  him. Those rows have `leaveFirstPerson` true and `leaveAction` `ACT_FREEFALL_LAND`.
  Only a run with `moves.airNutSpot` above 0 makes them, and few do: 2 of 7 runs at a
  weight of 1 had 4 and 2, each a lineage of its own, and 26 runs without the setting
  had none. At the squish they have a tilt of 0.245 along the edge, where most of the
  trick's squish cancels have 0.225. The trick's falls with two hovers have 0.245 as
  well. Nearly all of them dive in the fall. None lies beyond what is known, and 37 of
  their 40 cells are in no other row (ROADMAP 4.56, "The trick with a landing chained to
  it").
- A dive recover cannot land straight on a NUT spot, and a Mario who is dropped from
  its landing stop does not fall any sooner. That is VSC (the glossary; the
  maintainer, 2026-12-16). The rollout lands while Mario still moves upward, in 98
  landings of 100, and standing does not set that speed to 0. So a Mario whom the tilt
  drops from the landing stop rises first, and on the frame after the landing he still
  has the rollout's 30 to 40 of forward speed. Do not build a move for either (ROADMAP
  4.11, "The NUT spot moves, counted").
- The fall's search plays one set of sticks from a departure, so a test or a
  measurement from one departure can find no catch where another set of sticks has
  some. That is known, not a broken search. The sticks are 16 directions at a full and
  a half magnitude, and no stick. All are turned by one angle, taken from the place
  the fall begins at (`FallTurn`), so one departure's fall is the same search every
  time, and the metric script makes it once for the pellets that begin there. Which
  catches a fall has depends on that turn, most of all after a slow leave, whose fall
  is decided by its first stick. From the fourth example's slowest leave the search
  has 1 to 22 catches at 15 of 32 turns and none at the other 17, the turn that
  departure's place gives it among them. In a run the departures are many, and what
  one loses another has.
  Before concluding that a kind of fall is never caught, search it from several
  departures, or at several turns in a scratch build (ROADMAP 4.27, "What a turn that
  never changes leaves out" and "One departure in numbers").
- The fall's search takes over half of an ending's CPU time, and the metric script
  makes most of it. That is known, and it is the price of hard rule 3. A stage's
  script keeps nothing from one pellet to the next. So the metric script holds the
  falls of a departure: it searches them on the departure's frame (`fallNext`,
  `fall`), and the pellets that begin there read one search. Since 2026-12-16 it
  searches on one more kind of frame, the last frame before the C-up NUT spot trick's
  fall, which few states reach: that fall's first frame takes a stick of its own, so
  it is searched with the rest (the maintainer's decision, 2026-12-16; ROADMAP 4.11).
  The first form kept the search's last result in the stage's script. It cost about
  what the build before the dive in the fall costs, and the maintainer ruled it out
  (2026-12-06): no rule 3 violations. The built form takes 24% more CPU time than that form, for the same
  shots and the same squish cancels. Against the build before the dive in the fall
  it takes 23% more CPU time at 100,000 shots, and 38% more search time at 500,000.
  What is left is the same departure made again by pellet after pellet of one shot.
  Each is a new frame of its own pellet, and the framework shares a frame among
  pellets only when the frame is the block's or one before it. Do not bring the
  kept result back, and do not search on more kinds of frame than these two. The
  framework runs the metric script on every frame a script advances, a move's trial
  frames among them, so the condition the search is made under is what keeps it
  affordable (ROADMAP 4.27, "The condition the metric script searches under" and
  "Still open").
- The DLL's `.data` and `.bss` are not all game: their edges hold the mingw-w64 runtime's
  own state, and the Windows loader runs the DLL's TLS callback on **every** thread of the
  process at its exit (a Windows thread-pool worker retiring counts), which takes a
  critical section in the last page of `.bss`. `LibSm64` leaves those bytes out of every
  savestate (`LibSm64KnownGameBytes`); a new DLL build needs its entry from
  `scripts/dll_game_bytes.py`, or it is saved whole and the race is back (docs/libsm64.md,
  "The game's bytes"; ROADMAP 3.12).
- A full perf run reports regressions on unchanged code, and exits non-zero. Two rows
  are flagged against the reference binaries of 2026-09-15 until the next whole
  `-SaveBaseline`: `BM_Framework_PyramidOscillation`, about +320%, and on MSVC
  `BM_Scattershot_UpsertBlock_Redundant`, about +14% (docs/performance.md, "Running the
  suite"; ROADMAP 4.42). A third is flagged in some runs and not in others:
  `BM_BitfsCorner_SaveErase` takes 0.68 us in one launch and 0.89 us in another, of the
  same binary. Every save allocates two small nodes, and the heap serves them fast or
  slowly, by how many such blocks the process has live. Even the size of the process's
  environment changes that. Check a flag on a save row by launching it with a padding
  environment variable of a few sizes before believing it (docs/performance.md, "Noise
  control"; ROADMAP 4.41). The two Tier D rows that run on the current build alone,
  `TierD_DeterministicViewer` and `TierD_DeterministicCorner`, can be flagged the same
  way, on their share of CPU time outside the resource, which the compare counts as a
  count regression. Four runs of one build of the corner row measured 68.9 to 72.0%, and
  the gate allows 2 points over the baseline. Run the row on the build before the change too
  before believing such a flag (docs/performance.md, "Tier D"; ROADMAP 4.49).
- What Mario touched within a frame cannot be read from the game's state. The game keeps
  his floor, his wall and his ceiling as they are when a frame ends, and his update makes
  collision checks from its start to its end. Before his action runs, the game pushes him
  out of the walls near him and finds his floor and his ceiling
  (`update_mario_geometry_inputs`), and it keeps none of those walls. Then the action
  moves him in up to four quarter steps, each with checks of its own. A punch looks for a
  wall ahead of him, and a bully's push ends with a wall check where it lands him. The
  corner records a contact in any of them. On the track movie his last contact with the
  track platform as he leaves it is on a frame that ends with nothing of the platform
  under him. So whether a squish cancel touched the platform comes from the corner's
  record (`trackPlatformContactIndex`), which only the corner has, never from the game's
  state. The record needs `trackPlatform` among the config's top-level `objects`, as the
  committed config has it. Without it the corner has no platform at all. An ending's
  solutions then carry neither `trackPlatformContact` nor `trackPlatformIndex`, and a
  solution of any stage that meets the platform on the game is dropped by the replay on
  the game. A stage with that replay turned off (`"replayOnGame": false`) keeps such a
  solution: its row in the solutions database has `checkedOnGame` false, and its movie
  fails the check on the game when it is made. A stage on the game carries the index and
  no contact. Rows published before 2026-12-06 have neither value (ROADMAP 4.28).
- A config whose `sweep` block names `minWindow` or `maxWindow` is refused, with what to
  write. The two settings are `minTilt` and `maxTilt` since 2026-12-15 (the maintainer):
  the lowest and the highest tilt a run tests, both included. The tilts that `minWindow`
  w and `maxWindow` W gave are those of `minTilt` w and `maxTilt` W + 0.02. A run's
  folder is named without its window's floor since then (`03-t0.6432-d0.39`, before
  `03-w0.63-t0.6432-d0.39`), and its config's `sweepRun` has no `window` (README.md,
  "Sweeps").
- A config that names `trackPlatformClearance` is refused for an unknown key. That was
  the rule that kept the fixer and the oscillation stages 50 units in z from the track
  platform's wall, when the corner could not move the platform. It was removed on
  2026-12-06 (the maintainer): the corner moves the platform now, a stage may touch it,
  and a squish cancel says whether Mario did (ROADMAP 4.28).
- An ending whose `track platform:` line counts no squish cancel that touches the
  platform is the expected result on the committed setup, not a record that is off. The
  squish is off the pyramid's +z edge there. On the frame before it Mario is 177 to 204
  units in z from the platform's wall, and a wall reaches him from 50 (the 13,060 squish
  cancels of a run of 100,000 shots, 2026-12-06). The tests show the record itself at
  work: on the track movie as Mario leaves the platform, with the platform put beside
  him on the pyramid, with a wall of it put 30 units from a standing Mario, whom
  the wall check before his action pushes away, and with a wall of it put where his
  punch looks for one (`test_bitfs_corner.cpp`, `test_libsm64_parity.cpp`). A case of
  `bitfs-turn --test` puts the platform beside the squish, where the bully's pushes
  land Mario. Its squish cancels then say he touched it: under the search's own push,
  or under another push the row lists.
- A change to the ending stage's settings in the committed config changes the searches
  of three `--test` cases, and one of them can then fail with nothing broken. The
  three take the config's ending stage as it is, its `moves` among the rest, and
  search from the fourth example's last crossing with one seed: `export-solution` and
  two of the `export-pushes` cases. The last of them needs a squish cancel that
  touches a wall under the search's own push, and not on Mario's own frames, among
  the ten its search finds first. With `moves.snake` at 1 all ten had touched the wall
  on Mario's own frames, so that case makes its searches without the snake move
  (2026-12-14). With `moves.airNutSpot` put at 1 (2026-12-17) the three pass as they
  are. After a change to the committed ending's settings, run
  `bitfs-turn --test -tc="export-*"`: five cases, two minutes (ROADMAP 4.54).
- A first oscillation that finds nothing ("no solutions at target oscillation 1") has
  most likely run out of frames. The axis of the normal that the leg runs against steps
  toward flat on every frame until Mario is back past the equilibrium point on it, and
  the stage refuses a normal under `minAxis`. The fixer's hand-overs leave 25 to 30
  frames for the leg, the turnaround and the way back. The stage prints what is left when
  the leg ends ("the first oscillation has 24 frames left where the leg ends soonest").
  A turnaround takes a frame for every 3.3 of speed and the way back 6 to 10 more, so a
  leg that ends at 17.5 of speed needs 12 frames after it and one that ends at 27.5
  needs 19. Keep `legExitSpeed` just over the game's 16: it is the least speed the first
  oscillation may turn around at, and the search picks the turnaround's frame from
  there. At 27.5 the first oscillation came from 3 hand-overs of 11, and the committed
  run stopped there; at 17.5 it comes from all of them (README.md, "The first
  oscillation's deadline"; ROADMAP 4.28). The committed config has 22.5 since
  2026-12-03 (the maintainer's setting). That gave a sixth to a half of what 17.5 gave,
  until the change in the next entry: from the committed hand-over the two now give
  about the same. The hand-over's tilt counts as well: the higher it is, the fewer
  first oscillations.
- A first oscillation that finds a handful of crossings where it has the frames is
  another fault, in its moves, and it is fixed (2026-12-07; ROADMAP 4.45). On the
  committed config the hand-over is at a tilt of 0.678 and leaves 27 frames, and the
  pass found 0 to 10 crossings in its 20,000 shots, over 57 runs. A pass that finds
  none stops the run, and one of the 57 did. The way back's moves chose each frame by itself, and 2
  turnarounds in 100 reached a crossing. Nearly every crossing they reached was too
  low over the lava for `minEndClearance`. The first oscillation now draws the run up
  the axis on its run out, and ends its way back on the planned crossing (the
  glossary). The pass finds 21 to 66 crossings, over 55 runs. A count near the old one
  on another setup means the crossings are refused by one of the stage's rules. Count
  them by the rule that refuses them before changing a move: 4.45 has how that was
  done.
- From a hand-over above the committed one the first oscillation is still close to
  finding nothing, and that is open (ROADMAP 4.47). The committed hand-over's normal is
  (-0.285, -0.393), from the fixer's floor at 0.63. With the floor at 0.65 the
  hand-over is at the same tilt with the normal at (-0.305, -0.373), and the pass
  finds 0 to 14 crossings: one run in five found nothing. At 0.67 it finds 1 to 4, at
  0.69 none. Before 2026-12-07 it found none at all three. The pass reaches thousands
  of crossings there, and two rules refuse them. A crossing in which z reverses first,
  or both axes on one frame, is too low over the lava for `minEndClearance`. A
  crossing in which x reverses first is high enough, and under the 17 of
  `minFirstCrossingSpeed`: the frames that reverse x run uphill. A lower
  `legExitSpeed` does not change this. So before a run with the fixer's floor above
  0.63, or with another target normal, look at the hand-over's normal in the fixer's
  log and at the first oscillation's count, and expect few.
- An oscillation stage whose last pass finds nothing, after passes that each filled
  their cap ("no solutions at target oscillation 11"), has most likely been asked for a
  tilt its crossings do not have. Only the last pass has a tilt window: there a crossing
  counts when its tilt is from `minXzSum` to `maxExitXzSum`. Every pass of the `dr`
  stage applies the tilt's floors, and none of them asks the tilt to reach `startXzSum`.
  The tilt may not fall more than `maxDropBelowRest` (0.05) below the rest's own, or
  below `startXzSum` where that is the lower of the two. Below the regime it may be at
  most 0.02 under the highest tilt it has had. The floor at `startXzSum` applies only to
  a lineage whose tilt has been over it. So a `startXzSum` that no crossing gets over
  applies to no crossing: the passes run below it for as long as the stage has passes.
  With `startXzSum` at 0.61 the first crossings are over it and every later one is kept
  at or above it, which is why the floor looks like a gate on every pass. A crossing's tilt
  differs from the rest's by a multiple of 0.02 (0.595, 0.615, 0.635 and 0.655 from the
  rest at 0.575 in the run below), so a window 0.02 wide holds one value. Look at
  `xzSum` in the pass pools (`analysis/solutions/<stage>.oscillation<n>.pool.json`). If
  the window's value is in none of them, the last pass has to reach it in one
  oscillation. `minCrossingAxisDiff` makes that harder: a higher tilt at the same
  difference needs the larger axis of the normal further out, so a later crossing, and
  few lineages cross that late. The run of 2026-12-01 had the window at 0.64 to 0.66 and
  the difference at 0.38. Its ten passes crossed at 0.595 to 0.635. Its last pass made
  about 2,450 crossings and none at 0.655, which needs the larger axis at 0.527; 16 in
  245 crossings had it there. The rewind applies the same window to the earlier pools,
  so it handed on nothing either.
  The run of 2026-12-02 shows why a pass seldom raises the tilt two steps. Its rest was
  at 0.657 and its window at 0.68 to 0.70, which holds 0.697 alone. A last pass on that
  config starts from roots at 0.657, 99 of 100 in the pass file of the run after it.
  This one made about 3,700 crossings: at 0.657 and 0.677, none at 0.697. The tilt rises only just before a crossing, on the frames on
  which both axes of the normal grow. On those frames the difference between the axes
  does not change, and the crossing takes 0.02 off it. About 9,000 states were at 0.697
  or more before the crossing, and none had the difference a crossing needs after that.
  They were also about 10 units above the lava, where the states at 0.657 were 43. The
  difference rule asks a little more than its number. The normal's cells are 0.01 apart
  from the target normal, not from round hundredths, so the differences were 0.297,
  0.317 and 0.337 on that pass: 0.3 asked 0.317. On the pass before, which crosses the
  other way, they were 0.303 and 0.323.
- A sweep whose `dr-final` finds nothing from some tilt up has most likely reached tilts
  whose crossings would be under the lava. That is not a fault. A tilt and an axis
  difference fix the crossing's normal, and with it the height of its equilibrium
  point, which Mario is near when he crosses (the glossary). In the first official sweep (2026-12-08: the windows 0.58 to
  0.74, `dr-final` at 0.39) the stage handed over crossings where that point was 6.6 or
  more above the lava, and none where it was 2.7 or less: nothing from the tilt 0.653
  up. A lower difference or a lower tilt raises the point. `bitfs-turn --list` prints
  each run's height before the sweep starts, and `skipUnderLava` skips the runs it rules
  out (README.md, "Sweeps", has how the height is measured; ROADMAP 4.6).
- What `dr`'s settings change about `dr-final`'s hand-overs, measured on the working
  config of 2026-12-01 (`dr-final` at 0.64 to 0.66, the cell (-0.137, -0.518)). What
  counts is how many tilt steps `dr` hands over below `dr-final`'s window. One step
  below, as the working config has it, gives the fastest crossings, 36.0, and the only
  ones at 35.5 or more; they are 0.2 to 3 units above the lava. At `dr-final`'s own
  tilt, or a step above it, the fastest is 34.2 to 35.1, with probed runs up to 40.
  Two steps below gives next to nothing: `dr-final` raises the tilt one step at its
  crossing and hardly ever two. No setting gave more than 36.0. The run out ends at
  the platform's far edge, so a faster root has no more room. `dr`'s
  `minCrossingAxisDiff` does not change those hand-overs. It changes how many
  crossings `dr`'s own passes find: at 0.25 several times what 0.35 finds, at 0.38 as
  few as 3 in a pass, and at a higher window 0.35 or 0.38 ends `dr` by its third
  oscillation. `dr`'s oscillations past the sixth, its speed rule and the fixer's tilt
  do not change the hand-overs either. In the ending a frame is worth 1.5 to 2 of
  crossing speed: the squish comes 26 frames after a crossing at 36.0 and 27 after one
  at 34 to 35 (ROADMAP 4.36).
- A log full of "Error writing to CSV row -1" comes from a build older than the fix of
  2026-12-09, the official build of b7c2171 among them. Such a build, running a search
  with `csvSamplePeriod` 0 whose script forces rows into the CSV, as the ending's does,
  sends those rows to a file that is not open, and tries each five times. The results
  are not affected, but the log is: a sweep's ending wrote 95 MB of these lines into it
  in three minutes. With such a build a large period, such as 1000, opens a CSV that takes
  the forced rows instead. Since the fix a period below 0 means no CSV: nothing is
  written or printed. A period of 0 is a CSV of the forced rows alone (the maintainer,
  2026-12-09), so a config that set 0 to turn the CSV off gets one now; -1 turns it off
  (ROADMAP 4.37).
- An oscillation stage that makes no blocks ("Found 0 solutions in 50000 shots, 84
  blocks", the blocks being its roots) is refusing every state that comes from a root.
  The tilt's floors do that in a stage that continues another's oscillations, when its
  roots are at a lower tilt than their lineages had earlier. It happens when the fixer
  hands over at a higher tilt than the `dr` stage's exit window, so that `dr` brings the
  tilt down. The stage after it then compares its roots with the tilt before them. Its
  climb rule asks for a tilt within 0.02 of the highest the lineage has had, the fixer's
  hand-over included. Its floor below the rest is the lower of the rest's tilt less
  `maxDropBelowRest` and its own `startXzSum`. On 2026-12-01 the hand-over was at 0.675
  and the roots at 0.615, and the two rules asked for 0.655 and 0.64. The committed
  `dr-final` therefore has the window rule in the floors' place (`"tiltRule": "window"`
  in its `normalSpecs`; the maintainer, 2026-12-01). A stage without that setting has
  the floors, as `dr` does (ROADMAP 4.35).
- The window rule looks one frame back, not at the lineage. On every frame a tilt below
  the window floor (`startXzSum`) may not go down, and a tilt at or above it may not go
  below it. What that asks of `dr-final` depends on where its roots are. From roots
  below its window the tilt can only hold or rise, so the stage has to raise it to the
  window: one step of 0.02 in an oscillation is common, two are rare (the entry on
  `dr`'s settings above). From roots above its window the tilt may come down to the
  window and no further. The `dr` stage keeps the floors (the maintainer, 2026-12-02).
  Tried on `dr` from a rest below its floor, the window rule got the stage through but
  took more shots: about twice as many to fill a middle pass, and a half to three
  quarters as many crossings in the last pass (three runs, a rest at 0.575 under a
  window at 0.61 to 0.63; ROADMAP 4.35). A config that still names `tiltGate`, the
  setting the window rule replaced, is refused for an unknown key.
- The running loop gives no hand-over on this setup and is off in the committed config
  (`moves.runningLoop` 0). That is known, not a broken move. Two things stand against
  it. The first is room, and when there is room. For the whole oscillation Mario has
  to stay on the low side of the equilibrium point, with the lava below him, and that
  room shrinks on every frame. A walk turns 2048 a frame at any speed, so a loop is as
  wide as it is fast. With the move's climb up the slope first, a loop fits when it
  begins by about frame 17 of the oscillation: one in ten finishes then, and none
  that begins from frame 21 on. A loop takes 16 to 19 frames. So the loops that fit
  end seven or more frames before the crossing is due, with Mario at the lava and
  nowhere to wait. The second is speed. From the same state and over the same frames, a loop
  after a 3-frame brake is no faster than a turnaround, which faces downhill as soon
  as it stops. After a 2-frame brake a loop is about 3 faster, and those loops need
  the most room. In 16 runs of `dr-final` that drew the loop, none of 846 hand-overs
  came from one, and no loop was followed by a crossing. `minCrossingAxisDiff` does
  not change that on either stage: six more runs, from the roots of a `dr` at 0.25,
  0.30 and 0.35 and with `dr-final` taking every cell from 0.24 up, gave no crossing
  after a loop either. Nor does the tilt window: at five tilts from 0.595 to 0.675
  no loop was followed by a crossing. The lower tilts suit the loop a little
  better, with one well-started loop in nine finishing from 0.635 down against one
  in 14 to 18 above it. After a loop Mario is at the top's low edge and still
  turning, and the next frame takes him off it. The `dr` stage, run without
  the climb, gave no crossing it keeps either. Before turning the loop on for another
  setup, check that the reversal there has room for a loop about ten frames before
  the crossing (ROADMAP 4.38).
- An oscillation stage with the dive recover turn on (`moves.diveRecover`) that hands
  over nothing, with every row of its CSV still in the uphill-turn phase, is refusing
  every turn. That is known, not a broken move, and it is not the move's weight. The
  stage needs three things besides the weight.
  The first is a window floor under the turn's dip. While the rollout is above the
  pyramid's band the tilt falls 0.02 a frame, for 4 to 7 frames after a dive at 29 to
  30, and both tilt rules refuse that. From roots at 0.677, a `startXzSum` of 0.64
  gave 4 crossings in a run, 0.60 gave 313 and 0.50 about as many.
  The second is an exit cell the turn can reach. From those roots its crossings have
  the normal's z at 0.48 to 0.51, and `oneCell` with a difference of 0.38 asks 0.52.
  The third is speed. A dive needs 29 after five to eight frames of turning uphill,
  and the run out's other moves lose speed, so only roots that cross at about 33 dive.
  A weight on the probe's run (`probeRun`) lets Mario gain speed before the turn: with
  it roots down to 28.4 dived. A faster dive also loses less tilt, and from 31 some
  rollouts keep the band.
  With all three, the turn's crossings are about 2 to 4 faster than a turnaround's at
  the same z, up to z 0.50, and 36 to 39 where a turnaround's are 33 to 36. Three
  things come with that speed. The more tilt the flight lost, the faster the crossing
  and the lower its z, so the fastest have the least tilt across the squish edge. The
  oscillation takes 43 to 50 frames against 34 to 42, three of them the pause. And
  the ending's first runs from such hand-overs are not to be trusted: they found 17
  to 1,018 squish cancels a set, or none, because of a fault in the ending, the next
  entry. Without the pause no rollout landed in time. The move is off in the
  committed config, and the `dr` stage's floors refuse it too (ROADMAP 4.39).
- An oscillation stage with the dive recover turn on that finds nothing for most of
  its shots, and then dozens of crossings from one root, has its exit cell too close
  under its roots. That is known, not a broken move, and more shots are not the
  cure. Measured with roots at a tilt of 0.697 and one exit cell two tilt steps
  under them, (-0.137, -0.520): two runs of 500,000 shots found 39 and 29 crossings,
  the first at shot 166,590 and 56,700, each run's from one root, at 33.3 at the
  most. The tilt rule was not the cause: 19 finished turns in 20 passed it. The
  cell can be reached by one kind of turn only, one whose flight lost exactly two
  steps of tilt. A turn that lost less cannot come down to the cell, since on the
  way back the tilt can only rise there. A turn that lost more is under the window
  floor. And the frame of the cell's crossing is fixed by the root, 31 to 38 frames
  after the root's crossing. The turn takes about 20 of them, so only the roots
  with the most frames, those that crossed with the normal's x furthest out, leave
  the way back its 15 to 17 frames. Turnarounds do not
  reach that cell from those roots at all: none in 500,000 shots. A cell three or
  more steps under the roots had 83 to 197 crossings in a run, from 6 to 24 roots,
  the first within 3,000 to 71,000 shots. The cell with z at 0.51 did best with the
  window floor below it: 164 and 183 crossings, 17 to 20 of them at 35 or more.
  Look at the roots' tilt and the exit cell's before anything else (ROADMAP 4.39,
  "One exit cell two steps under the roots").
- Until 2026-12-02 the ending gave next to nothing from a hand-over that had a dive
  recover turn in it. The ending's metric script reads every frame from the fixer's
  hand-over on, the oscillations among them. It took the turn's dive, rollout and
  landing stop for the ending's own dive recover approach, and held from then on
  that Mario stood at the squish edge. So the ending offered such a hand-over only
  the moves that leave the platform. Three sets, 229 hand-overs, gave no squish
  cancel in 150,000 shots each. The script now goes back to the run's phase, with
  no approach, once Mario walks on the platform at over 16 and is still gaining
  speed. With that the same sets gave 6,305 to 20,372 squish cancels a run, by all
  four approaches, 13 to 638 of them with a frame of tilt to spare and, in two of
  the sets, 5 to 13 with two. A set of 100 turnaround hand-overs from the same roots
  gave 4,119 and 5,729.
  Any number for the ending from dive recover hand-overs that was measured before
  that day says nothing about them. An ending that finds nothing from hand-overs of
  a new kind of oscillation move may have the same fault: replay a hand-over under
  the ending's metric script and read the phase on its last frame, which has to be
  the run's (`SWING`) with no approach (ROADMAP 4.39, "The ending read the turn as
  its own approach").
- A config that names `export`, as a stage's key or as a stage's type, is refused for
  an unknown key or type. The pipeline wrote a movie for every solution of such a stage
  until 2026-12-07, and writes none now (the maintainer). A squish cancel's movie comes
  from the solutions database: the database viewer, or `sc_db.py m64`. That covers the
  official build's published runs. A squish cancel of a local build's run needs a
  solutions file of that one solution, written by hand, for `--export-row`; a solution
  of a stage before the ending has no command that makes its movie (ROADMAP 4.44).
- A plot of the database viewer that stays empty under its Velocity button, or draws
  fewer arrows than the result has rows, with a status line that says rows are not
  drawn, has rows published before 2026-12-07. Velocity draws Mario's velocity over the
  ground (`xzYaw`, `xzSpeed`), and those rows have neither column. The Facing button, the
  choice at every start, draws them by facing and forward speed. A run that finds such a
  squish cancel again replaces its row (ROADMAP 4.7). The store on R2 has no such rows since
  2026-12-08, when the maintainer had it emptied before the first sweep. A store in a
  folder that was mirrored or copied from it earlier can have them.
- In the scattershot viewer a zoom or a pan is undone at the next redraw while the
  Autoscale box is ticked, and the box is ticked at every start. Every redraw then sets
  the plot's view again: to the run's fixed `view`, which every tab of the committed
  config has, or fitted to the arrows. Untick the box to keep a zoom or a pan
  (README.md, "The viewer").
- A publish refused with "commit <the run's commit> is not in this repository ... fetch
  it first", when the commit is there, most likely means that git refuses the whole
  repository. `sc_db.py` asks git about the commit and takes any failure of git for a
  missing commit. Git refuses a repository whose folder belongs to another account
  than the one that runs it ("detected dubious ownership"). That happens when the
  clone was made from an elevated console, so that Administrators own it, and
  `bitfs-turn` is started without elevation. `git -C <the clone> status` from the same
  kind of console shows git's own message. Two things cure it: git's own exception
  for the folder, `git config --global --add safe.directory <the clone>`, or a start
  from an elevated console. A run that was refused is published by hand with the
  command its log gives. This happened to the first sweep by the official build
  (2026-12-08): the pipeline's publish of its first runs was refused, and they were
  published by hand (ROADMAP 4.7).
- An ending's run of the official build with a run manifest, `solutions/ending.run.json`,
  and no `solutions/ending.json` was published. That is the rule, not a lost file:
  `publish` removes the solutions file once the store has the run's squish cancels and
  their inputs (the maintainer, 2026-12-08). The run's log says so, with the file's
  size. `scripts/ending_coverage.py` then finds no file for that run; its squish cancels
  are read from the database. A published run's file that is still there was published
  by an `sc_db.py` from before that day: `publish` given the run again removes it. A
  local build's run is never published and keeps its file (docs/solutions-database.md,
  "No second copy of a published run").

## Glossary

- **BitFS**: Bowser in the Fire Sea. **DR**: dive recover. **SC**: squish cancel. **ABC**:
  A button challenge, a run that never presses A; the setup is for one, so no A after the
  level entry.
- **Pyramid normal / xzSum**: the tilting platform's surface normal; `|nX| + |nZ|` measures tilt.
- **Track platform**: the platform near the level's start that rides a track along x at
  z = 0, past both pyramids and back (`gObjectPool[85]`). It starts once Mario has been on
  it for 21 frames in a row and then moves for good, 10 units a frame; a lap of its track
  takes 1,081 frames. Its wall on the pyramids' side is at z = -306 wherever it is, and a
  wall reaches Mario from 50 units. No rule keeps a stage away from it (the maintainer,
  2026-12-06): a squish cancel says whether Mario touched it (ROADMAP 4.28).
- **Index (of the track platform)**: how many times the track platform has updated since
  its last frame at rest. The term is the maintainer's (2026-12-06). It is taken to be
  the frame number of STROOP's track platform table, which counts the same thing. It is
  0 while the platform waits for Mario, 1 on the frame it starts, and one more on every
  frame after that; a paused frame does not count. It says where along its track the
  platform is. On the track movie the platform starts
  at frame 3116, so its index is 164 at the stages' start, frame 3279.
  `BitFsTrackPlatformIndex` reads it off two fields of the platform. An ending's solution
  has it for the frame before the squish, `trackPlatformIndex`, and the solutions
  database stores it, 0 for a platform that never started.
- **Contact (with the track platform)**: one of Mario's collision checks finding a
  triangle of the track platform: a wall that pushes him, or the floor or the ceiling a
  search for one stops at. A frame makes several such checks: before Mario's action runs,
  where the game pushes him out of walls and finds his floor and his ceiling, and then in
  each quarter step of his movement. A punch and a bully's push make a wall check each as
  well. The game keeps only what he touches when the frame ends, so the corner records a
  contact as it happens, whichever check it is: the platform's index on the last frame
  with one (`trackPlatformContactIndex`, -1 for none). A contact counts for a squish
  cancel when that index is 100 or more (`BitFsTrackPlatformContactFrom`). Mario starts
  the platform by standing on it, and that is no contact: in the track movie he last
  touches it at index 18. An ending's solution says whether there was one,
  `trackPlatformContact`: on any frame the stage's corner played, from the corner's import
  to the frame before the squish, or on the squish's own frame under one of the pushes the
  solution lists.
- **Assisted / unassisted**: a squish cancel whose Mario touched the track platform, or
  did not: `trackPlatformContact` true or false (the maintainer's words, 2026-12-12, for
  the two boxes of the database viewer's partition section; docs/viewers.md). A row of a
  run that kept no record of the platform is neither.
- **Pyramid movie / track movie**: `movies/bitfs-pyramid-jp.m64`, the pipeline's source
  movie, which crosses the track platform without starting it, and
  `movies/bitfs-pyramid-track-jp.m64`, the same movie with it started, 29 frames longer.
- **Crossing / oscillation**: the tilt direction reversing past equilibrium; the oscillation
  count rises once a crossing, and the crossings alternate direction from the first, which
  the leg's direction sets, so an oscillation number names a direction. An oscillation is
  what Mario does between two crossings: the run on toward the chord's end, the turnaround
  and the run back until the tilt reverses again; a dr pass is one oscillation. A crossing
  within `minOscillationFrames` of the one before is not counted and ends the lineage.
- **Chord**: the line across the oscillation corner that Mario runs back and forth on. It
  goes from beside one of the corner's two edges to beside the other, so its two ends lie
  toward the two neighbouring corners: from corner 3, toward corner 4 and toward corner 2.
  Along it the normal gains on one axis what it loses on the other, so the tilt stays
  about the same.
- **Far / near (a crossing's direction)**: which end of the chord Mario runs toward as he
  leaves a crossing (`firstCrossingDirection`, `lastCrossingDirection`). Far is toward the
  corner the squish edge is at, near the other way, and the ending needs a hand-over
  whose last crossing is far. Which end that is follows from the config's top-level
  `targetEdge`: from corner 3, far is toward corner 4 for uscx and toward corner 2 for
  uscz (corner 1 is +x +z, 2 is +x -z, 3 is -x -z, 4 is -x +z). A config with no
  `targetEdge` has far toward the next corner in the order 1, 2, 3, 4, 1.
- **Run out / way back**: the two halves of an oscillation. The run out is what Mario does
  from a crossing to his turnaround; the way back is from the turnaround's end to the next
  crossing. The turnaround takes all the speed he had, so the speed at a crossing comes
  only from the way back, about 1.5 for each frame he faces downhill (ROADMAP 4.12). The
  turnaround itself takes 4.9 of speed a frame while he faces uphill and 3.1 while he
  faces downhill, so the dr stage keeps only turnarounds that are uphill on every frame
  (ROADMAP 4.26). How many frames the way back has depends on how far out Mario ran, so
  a faster run out does help, until the platform's edge cuts it short (ROADMAP 4.36).
- **Running loop**: a way to reverse at the end of the run out that keeps part of
  Mario's speed (the maintainer, 2026-12-02). He slows on one to three frames of a
  turnaround, breaks it off into a walk, and turns as far as a walk turns, 2048 a
  frame, round through the downhill until he faces the way he has to run back. He
  may climb a few frames up the slope first, for room. A turnaround stops him, and
  the way back then begins at 8. The loop takes more frames, and he gains speed on
  most of them. A walk turns the same 2048 at any speed, so a loop is as wide as it
  is fast: its radius is 5.1 times the speed. The oscillation stage's `RunningLoop`
  move and the config's `moves.runningLoop`, 0 in the committed config: on this setup
  a loop fits on the platform only early in the oscillation, and then ends seven or
  more frames before the crossing is due (ROADMAP 4.38).
- **Dive recover turn**: a way to reverse on the run out (the maintainer, 2026-12-02):
  a PBDR up the slope and a quickturn, in the turnaround's place. Mario turns uphill,
  dives from 29 of speed or more, and rolls out about 300 units to the platform's far
  side. A frame with no stick on the landing stop takes his speed. He may stand there
  for some frames. Then he leaves facing any way, at 8 of speed. He is ready to run
  back about five frames sooner than a run and a turnaround leave him. While the
  rollout is above the band the tilt dips: by 0.08 to 0.14 after a dive at 29 to 30,
  by less after a faster one, and not at all after some from 31. The normal's z at
  the next crossing is lower by about as much unless he waits. The oscillation stage's
  `DiveRecoverTurn` move and the config's `moves.diveRecover`, 0 in the committed
  config. What a stage needs for it is under the known problems (ROADMAP 4.39).
- **Quickturn**: how a stopped Mario comes to face any way at once. One frame of the
  smallest stick the game reads makes him walk at next to no speed, and a frame with
  no stick after it leaves him idle. From idle a stick faces him where it points on
  that frame. A walk turns only 2048 a frame, so without this a stopped Mario would
  need up to 16 frames to turn round.
- **First person**: the game's look-around mode, and what a C-up press changes about
  Mario. The press turns the camera's C-up mode on, and from the next frame his update
  puts him in first person while his action allows it. A walk then becomes a brake, or
  under 16 of speed a slowdown of 1 a frame, and the stick ends neither. A Mario who
  stops stands still in the game's first-person action. With the camera zoomed out, as
  the source movies have it from frame 2964, a press only zooms it back in. So where the
  camera is zoomed out, the ending's C-up move (`CUP_DECEL`) first zooms it in. It
  rewrites the two frames before the frame it starts on: a C-up press on the first and
  none on the second (the maintainer, 2026-12-09). The ending uses first person for
  one thing, the C-up NUT spot trick (below). A departure in first person is not that
  trick by itself: most are a plain step off the edge (ROADMAP 4.11).
- **Leg**: the dr stage's first pass, before any oscillation: Mario runs from the fixer's
  resting spot along the pyramid until he can turn around. Its solutions, all of them up to
  the pass's `maxSolutions`, are the states the first oscillation's pass starts from.
- **Frames left (of the first oscillation)**: how many more frames the first oscillation
  has to turn back in. The leg runs against the steeper axis of the hand-over's normal,
  and that axis steps toward flat by 0.01 on every frame until Mario is back past the
  equilibrium point on it. The stage refuses a normal under `minAxis` on an axis, so the
  frames left are the steps that axis can still take: 27 from the committed hand-over.
  The leg, the turnaround and the way back have to fit in them (README.md, "The first
  oscillation's deadline").
- **Lead**: how far the pyramid's goal is from its normal on one axis. That is how far
  Mario is from the equilibrium point on that axis, in the normal's units. The pyramid
  steps each axis 0.01 a frame toward its goal. An oscillation stage keeps only frames
  on which each lead is at least a full step long: a shorter step moves the normal off
  the values the fixer set and loses the adjusted remainder error. A crossing needs
  each lead a full step long one way on one frame and a full step the other way on the
  next (`Leads` and `Steps` in `Scattershot_BitfsDr`).
- **Planned crossing**: the move that ends the first oscillation's way back
  (`PlanCrossing`; 2026-12-07, ROADMAP 4.45). One frame's stick decides whether the
  next frame can cross, so the last frames have to be chosen together. The move tries
  the sticks of up to four frames in the game, nine a frame, the facing turned by up to
  2048 either way. It keeps the first run of frames that ends on a crossing the pass
  counts, and fails where there is none. Which stick is tried first is drawn. It is in
  the draw once both leads are short enough for four frames to use them up. The later
  oscillations do not have it: their way back is still the one-frame moves' (ROADMAP
  4.46).
- **Rest (the fixer's hand-over)**: where the ARE fixer leaves Mario for the oscillation
  stages. It rests him on the pyramid and hands him over running a few frames later. The
  oscillation stages' tilt floors measure from the tilt at that hand-over and call it
  the rest's. The tilt moves in steps of 0.02 from there, so a crossing's tilt differs
  from the rest's by a multiple of 0.02.
- **Pass / pool / roots**: an oscillation stage runs one search for each oscillation, a
  pass. A pass's solutions are the crossings it made. All of them are its pool, and the
  `keepTop` fastest are the roots the next pass starts from. Both are written under
  `analysis/solutions/`, as `<stage>.oscillation<n>.pool.json` and
  `<stage>.oscillation<n>.json`.
- **Regime / climb rule (the tilt's floors)**: the regime is the tilt above
  `startXzSum`. A lineage whose tilt has been over it is in the regime from then on:
  the speed rule compares its crossings, and under the floors its tilt may not fall
  back below `startXzSum`. Below the regime the climb rule applies instead: once the
  tilt has begun to rise, it may be at most 0.02 under the highest tilt the lineage has
  had. With the floor below the rest (`maxDropBelowRest`) these are the three floors,
  the `dr` stage's rule for the tilt, judged on every frame after the leg.
- **Window rule / window floor**: the final oscillation stage's rule for the tilt, in
  the floors' place (`"tiltRule": "window"`; the maintainer, 2026-12-01). The window
  floor is the tilt `startXzSum`, the low end of the exit window unless the config puts
  it lower. On every frame of an oscillation a tilt below the floor may not go down,
  and a tilt at or above it may not go below it. The rule compares a frame with the
  frame before it and with the floor, never with what the lineage did earlier, so it
  holds whatever tilt the stage's roots came by.
- **Exit window**: the tilt a crossing of a stage's last pass must have to count as a
  solution, from `minXzSum` to `maxExitXzSum`.
- **Axis difference (of a crossing)**: how far apart |nX| and |nZ| are at a crossing,
  the larger less the smaller. An oscillation stage keeps only the crossings whose
  difference is at least its `minCrossingAxisDiff`, from the second crossing on. Each
  axis steps 0.01 a frame, so the differences a crossing can have lie 0.02 apart, as its
  tilts do. Under the committed target normal they are 0.008246256 plus a multiple of
  0.02 where |nZ| is the larger axis, as at the final oscillation's crossings, and
  0.011753744 plus one where |nX| is. A setting asks for the first of them at or above
  it: 0.39 asks 0.408246256. At one tilt a higher difference puts the crossing lower over
  the lava (the equilibrium point below).
- **Rewind (of an oscillation stage)**: what the stage does when one of its passes finds
  nothing. It hands the next stage the solutions of its own earlier passes that are
  inside the exit window, from the passes that cross the same way as the last pass
  (`handOverFallback`).
- **Cell (of the normal)**: a 0.01 by 0.01 square of the pyramid normal's x and z
  components; two states are in the same cell when both components round to the same
  hundredths. The dr stage's hand-over log groups the solutions it carries by cell.
- **HAU**: hexadecimal angle unit, an SM64 angle divided by 16.
- **Equilibrium point**: the spot on the platform where the pyramid has caught up with
  Mario: if he stood there, the tilt would stop (the maintainer's name, 2026-10-21). It is
  500 times the normal's x and z over its y, from the home. The pyramid tilts toward
  Mario, so the point moves toward him about six units a frame on each axis; on an axis
  where he is further out than the point the normal's part grows, where he is closer in it
  shrinks. A crossing is the frame he is past the point on both axes toward the chord end
  the oscillation heads for, so the crossing's normal is the point's position. The dr
  stage's `targetCrossing` move aims its run at the equilibrium point the window's normal
  would have (ROADMAP 4.12). The face's height at the point follows from the normal
  alone: 346 + 307 / ny - 500 / ny² above the lava, 153 when the pyramid is flat and
  lower the more it tilts (`BitfsDrMetrics::EquilibriumClearance`). Mario is near that
  height when he crosses, from 47 units below it to 16.5 above it on the frames just
  after a crossing (the sweep of 2026-12-08), so a tilt and an axis difference whose
  point is well under the lava give no crossing above it. The sweep's lava check uses
  this (README.md, "Sweeps").
- **ARE**: adjusted remainder error, distance in float ULPs from a target normal after
  stepping in 0.01 increments (see `CalculateARE`).
- **Departure**: the first frame at whose end the pyramid is not Mario's platform (he is
  more than 4 units above its surface, or past its edge); its normal returns toward flat
  from there unless he lands back on it, and the ending's squish cancel is a frame after
  it, with the normal the target's on that frame. A dive recover's flight over the
  platform, above the band with the pyramid still the floor under him, is not one (the
  maintainer, 2026-10-12): it is the approach, and a flight past the platform's edge is
  a departure like any.
- **NUT spot**: a spot at the platform's edge where the frame's displacement, through the
  rounding its name recalls (non-integer unit truncation, the maintainer's recollection of
  it), leaves Mario off the platform, so an action that cancels to freefall (idle, a stop,
  a deceleration) falls on the next frame with no step of his own; running does not.
  After the departure the ending refuses a landing back on the platform anywhere else (the
  maintainer, 2026-11-22): a landing starts the fall again, and the tilt does not last a
  second fall. A NUT spot is narrow, 0.005 to 0.8 units wide where it was measured, and
  few frames have one: the game's floor test is on whole numbers, and the spot is there
  only where the frame's carry takes Mario past the edge's new whole number. A landing
  on one after the departure needs a frame on the platform before it, a hover or
  another such landing: the pyramid carries Mario only when he was its platform at its
  update before as well, and the spot is there only through that carry. Such a landing
  keeps the fall's vertical speed (VSC, below), so the fall goes on. The fall's search
  keeps such a landing, and plays sticks aimed at one, where the config's
  `moves.airNutSpot` is above 0 (2026-12-16). It is 1 in the committed config (the
  maintainer, 2026-12-17). In a config without the line the weight is 0, and the
  ending then gets such a landing by chance only (ROADMAP 4.56).
- **C-up NUT spot trick**: a leave of the ending (the maintainer, 2026-12-16). Its point
  is to start Mario's fall without departing the platform, so that his falling speed
  builds while the pyramid still tilts toward him (the maintainer). Hover frames and
  landings on a NUT spot after it do the same thing, and are chained with it. In first
  person Mario begins a frame on a NUT spot, walking or slowing down at 1 of speed or
  under. On that one frame the game turns his walk into the slowdown, the slowdown
  takes 1 off his speed and stops him, and a stopped Mario who is off his floor falls.
  So he leaves with no step of his own on the ground, and the frame's stick and B act
  on the fall's first frame: it can strain, hover or dive. A speed of exactly 1 stops
  him too, by the game's code, so the limit is part of the range (`CUpNutSpeed`). Over
  1 he keeps some speed and takes a step on the ground first. If that step takes him
  over the edge, it is a plain step off, not the trick. Without first person only a
  frame with no stick falls this way, since a stick turns a slowdown back into a walk.
  The proof that the trick worked on a frame is Mario's vertical speed at the frame's
  end: -4, one step of a fall (the maintainer, 2026-12-16; `CUpNutFallYSpeed`). A
  step off the edge ends its frame at 0. The -4 is there wherever the fall's step
  left him: in the air, in a hover, or landed back on the top. Landed back on a NUT
  spot, he is dropped again a frame later: a NUT spot chained from the trick.
  A solution says whether Mario left by the trick, `leaveFirstPerson`: he departed on
  the frame of that fall. It is also true where that frame was a hover and he departed
  later, from the air, which is the agent's reading and not yet reviewed. And it is
  true where he departed from a chained NUT spot. The fall's search makes such falls
  where `moves.airNutSpot` is above 0, and squish cancels come of them: the trick's
  frame a hover, the next a landing on a NUT spot, the next the drop, which is the
  departure. The pyramid tilts toward him on all three (ROADMAP 4.55, 4.56). The
  ending's C-up move searches the trick
  (`CUP_DECEL`, the config's `moves.cUp`), and the fall's move plays the fall from the
  NUT spot. A run of 100,000 shots keeps 7 to 111 presses of the move. Fewer lead to a
  squish cancel, and six runs of twenty-one had none (ROADMAP 4.11).
- **VSC (vertical speed conservation)**: the game keeps Mario's vertical speed through
  a landing until an action sets it to 0 (the maintainer's term, 2026-12-16). A walk,
  a slide and a landing action that runs its step set it to 0. Standing does not, and
  neither does a landing action that the game turns into a fall before its step. Two
  things follow for the ending. A landing on a NUT spot after the departure is dropped
  again on the next frame with the fall's speed kept, so the fall goes on and does not
  start again: there VSC helps (the maintainer; ROADMAP 4.56). And a dive recover
  cannot land straight on a NUT spot (the maintainer): its rollout lands while Mario
  still moves upward, so a drop from the landing stop rises first (ROADMAP 4.11, "The
  NUT spot moves, counted").
- **Strain**: the stick held while Mario is in the air. A full stick across his facing
  moves him 10 units a frame sideways, at once; a full stick along his facing changes his
  speed by 1.5 a frame.
- **Velocity over the ground (xz velocity)**: the x and z parts of Mario's velocity, the
  game's `vel[0]` and `vel[2]`: where he is going over the ground, and how fast. While
  he walks it is his forward speed along his facing, to within the rounding of the
  game's angle tables. In the air the strain adds up to 10 units a frame sideways, so
  there it is neither his forward speed nor along his facing. Its size and its
  direction (a game angle from the game's `atan2s`: 0 toward +z, 16384 toward +x, 0 for
  a Mario who does not move) are `MarioXzVelocity::Speed` and `Yaw`. The stages' CSVs
  have the four values as `MarioXVel`, `MarioZVel`, `MarioXzSpd` and `MarioXzYaw`. An
  ending's solutions and the solutions database have them as `xSpeed`, `zSpeed`,
  `xzSpeed` and `xzYaw`. Both viewers draw their arrows from the size and the direction
  under their Velocity button, and from his facing and forward speed under Facing, the
  choice at every start (the maintainer, 2026-12-08). Under Velocity the arrow of a Mario
  who does not move points the way he faces, since the direction 0 the game gives him is
  no direction of his own (the maintainer, the same day).
- **Hover**: a frame after the departure on which Mario is in the air with the pyramid his
  platform again, within the band over the top. It is not a landing: his fall goes on, and
  the pyramid tilts toward him on the next frame instead of toward flat. That first tilt
  does not move him: the game carries Mario with the pyramid only when he was its
  platform on the frame before as well. It takes a
  low-speed departure and the right strain (the maintainer, 2026-11-22). The ending has a
  move for each: `LEAVE_SLOW`, the slowest walk off a stop at the edge, as soon as the
  stop allows it, and `FALL_TO_CATCH`, which searches the falls a state has, hover
  frames among them. A dive recover that lands close to the edge has that departure in time; a
  brake's stop can too, though seldom on the committed setup (ROADMAP 4.11). A fall has
  up to three hover frames, anywhere in its first four frames (measured 2026-11-24: of
  41,656 states with three, none got a fourth). Each keeps the side under the squish
  edge steep for about 0.4 of a frame longer, and a third to a half of the dive
  recover's squish cancels exist only through their two (ROADMAP 4.27).
- **PBDR**: pause-buffered dive recover: a dive, a pause in which B is released, and B
  pressed on the slide's first frame for the rollout (the ending's `Dive`, `Rollout` and
  `Landing` moves); the pause freezes three frames, so the press is the fourth frame after
  the dive's. The pause buffer is the one place a BitFS script presses START (the
  maintainer, 2026-10-13): no move draws it, and the ending refuses a frame that pressed
  it with Mario not on the dive slide. The oscillation stage's dive recover turn plays
  the same pause, inside its one move (ROADMAP 4.39).
- **Punch cancel**: a leave from a landing stop that keeps its facing (the maintainer,
  2026-10-21). B on the stop, its first frame included, is the standing punch, which steps
  10 in the facing on its first frame, then 7, 5 and 3; a stick on the punch's next frame
  cancels the punch into a walk that keeps the 10 and gains about 0.9 a frame, and the
  walk steps off the edge. The punch alone never falls off a sweeping edge: it moves one
  quarter step past it a frame and the edge is under him again by the next. The ending's
  `PUNCH_CANCEL` move.
- **Slide to the edge**: an approach of the ending (the maintainer, 2026-11-24): a dive
  with no pause and no rollout, held on its slide until the slide carries Mario off the
  squish edge. The slide runs up the slope there and slows by itself, so Mario leaves
  slowly with no stop and no leave of his own. A brake can leave on the same frame,
  two frames after the dive recover, but the search reaches such a leave far more often
  through the slide: on the committed +z edge it brings most of a run's squish cancels.
  On the +x edge it leaves and no fall after it is caught yet. Where the edge stands
  under 100 above the lava a slide does not fall off it: Mario steps down onto the
  lava. The ending's `DIVE_SLIDE` and `SLIDE` moves, the approach `DIVE_SLIDE` in a
  run's CSV and solutions (ROADMAP 4.27).
- **Boost**: a dive recover taken early for its speed, not to land at the squish edge
  (the maintainer, 2026-11-30). The dive adds 15 to Mario's speed, 48 at most, and the
  rollout keeps it. A stick on the landing stop's first frame turns the stop into a run
  at that speed. A walk reaches 32 by itself, and on the tilted top the game does not
  slow a faster run back to 32. The frames after such a landing are boosted: `boosted`
  in the metric script, `Boosted` in a run's CSV and `BOOST_` before the approach's name
  there (`BOOST_BRAKE`; `BOOST` alone before any approach), "boosted" before the
  approach's name in `scripts/ending_coverage.py`. The ending's `BOOST_DIVE` move. It is off in the
  committed config, where it finds no squish cancel (ROADMAP 4.33). After a boost the
  run may brake, crouch slide, or dive again: a second dive recover, to the landing
  zone at the squish edge and aimed further up the edge (the maintainer, 2026-12-01;
  the ending's `SECOND_DIVE` move, the config's `moves.secondDive`). A run's CSV names
  the move that made each row in its `Move` column, and has every row after a boost.
- **Crouch slide**: Z on a run with the stick held and not back. It is the dive's slide
  without the dive: it slows up the slope by itself and leaves the platform into a fall,
  with no stop after it. From a run's speed it slows less than a turnaround (4.0 a frame
  at 34 across the slope, against 4.9). Fast and straight up the slope it slows more
  (6.0 at 46). The ending's `CROUCH_SLIDE` move, offered after a boost, and the approach
  `CROUCH_SLIDE` in a run's CSV and solutions (ROADMAP 4.33).
- **Run off along the edge**: a leave of the ending: Mario runs off the squish edge at
  over 16 of speed, facing 40 to 75 degrees up the edge. His fall then moves 90 units
  and more up the rising edge, so the top is far enough above him after five air frames,
  where a slow leave's fall needs six. The squish then comes a frame sooner, with a
  frame of tilt to spare, or it still comes from a leave two frames later than any slow
  leave's can be. The same fall can end in a ceiling stop instead (see below). The
  ending's `RUN_OFF` move searches such a leave (the maintainer, 2026-12-01): from a
  run within 150 units of the squish edge it plays none, one or two frames of the stick
  held back and then a stick up the edge until Mario is in the air, and keeps one of
  the leaves whose fall has a catch ahead. The fall's move, `FALL_TO_CATCH`, is the
  only move offered on such a departure. The `PARALLEL` move makes the same leave by
  chance, a stick along the edge held for one to six frames. A leave from a run at over
  16 has the approach `RUN_OFF` in a run's CSV and solutions (ROADMAP 4.34).
- **Ceiling stop**: a way a fall ends at the squish edge (the maintainer, 2026-12-01).
  The game moves Mario through a frame of air in four quarter steps. A falling Mario
  cannot move in under the edge: the side face is a ceiling over that place, and the
  game does not take a quarter step to it. At 16 of speed or under the frame then
  ends with his speed set to 0. He is left right at the edge, as far as the
  frame's earlier quarter steps took him, and is squished a frame later with no speed.
  Such squish cancels lie up to one frame's sweep further in than those the sweep
  comes over. Over 16 the same frame is a bonk, and a bonking Mario is invulnerable:
  no bully knocks him back, so the squish is not cancelled. A run off therefore has to
  slow down in the air first. `CeilingStop` in a run's CSV, `ceilingStop` in a
  solution, and `scripts/ending_coverage.py` counts them by approach (ROADMAP 4.34).
- **Dive in the fall**: B on a frame of the fall after the departure (the maintainer's
  third example, 2026-10-21; also "the dive in the air"). It adds 15 to Mario's speed
  along his facing, 48 at the most, and keeps his vertical speed. The strain still moves
  him. A dive up the rising edge brings him under the top sooner. A late dive keeps him
  near where he left the edge and makes him fast only on the last frame or two. Two of
  the game's rules bound it. At 26 of speed or more a dive is an attack: the bully does
  not knock Mario back, so the squish is not cancelled. And a side face that stops a
  dive makes it a bonk, so a diving Mario is never under the edge and has no ceiling
  stop. The fall's move, `FALL_TO_CATCH`, searches the frame of the dive together with
  the fall's sticks, from the fall's first frame to its last (since 2026-12-06). The
  config's `moves.airDive` is how often a fall that can end either way dives: at 1, one
  call in two. A squish cancel that dived has `ACT_DIVE` in the `MarioAction` of its CSV
  row, where the others have `ACT_FREEFALL` (ROADMAP 4.27). The solutions database has
  the same action in the row's `squishAction`.
- **Leave along the edge**: a leave of the ending, the one a dive in the fall needs (the
  maintainer, 2026-12-05). From a stop at the squish edge: the quickturn, then a slow
  walk off the edge that faces 45 degrees or more from straight off it, toward either
  end of the edge. The facing is what counts. A dive straight off the edge carries Mario
  out of the sweep's reach in a frame. Along the edge, the sideways strain of 10 a frame
  can hold him beside it. A walk from idle starts at the stick's magnitude, 8 at the
  most, and the dive adds 15, so a slow leave keeps the dive under 26: nine in ten of
  the dive recover's lineages that end in a dive left at 5 of speed or under. The
  ending's `LEAVE_ALONG` move, kept where the fall after it has a catch.
  `FALL_TO_CATCH` is the only move offered on such a departure, whichever move made it
  (ROADMAP 4.27).
- **Snake**: a final run of the ending that climbs before it runs downhill (the
  maintainer's word, 2026-12-14). From the hand-over Mario turns up the slope for some
  frames, which gains him room above the lava. He then has the room to run at the
  minimum downhill angle for longer, so he is faster when he leaves or dives. Each frame
  of the climb is a frame of tilt, and the ending has none to spare. So a snake pays
  only where its speed makes a later step shorter: a fall of four frames where the
  others take five, or a dive recover's rollout that stays in the band. In the database
  of 2026-12-14 the snake is the cause of both, and both are areas nothing else had
  reached. So the ending has a move for it, `SNAKE`, the config's `moves.snake`: a
  climb of one to six frames and the turn back onto the downhill run, as one move. It
  is 1 in the committed config (the maintainer, 2026-12-14), and 0, off, in a config
  without the line. Without it a climb of three frames or more comes about by chance
  in 13 lineages of 1,000. At a weight of 1 a run takes no longer and finds about as
  many squish cancels and lineages as without it. At 4 it finds fewer: less than half
  the squish cancels at the highest tilts, and a fifth fewer lineages at a middle one
  (ROADMAP 4.53).
- **uscx / uscz**: the squish cancel off the x-aligned or the z-aligned edge of the pyramid's
  top, the edge running along that axis (the maintainer's naming, 2026-10-06); the edge's
  height above the lava is set by the other axis's tilt component. Both are served by
  the same scripts and the same four stages (the maintainer, 2026-11-23 and 24): no
  script and no stage is specific to an edge, the corner and the edge are settings, and
  a config targets one edge. Never add a stage for one edge beside the other's. The
  committed config targets uscx from corner 3: the final run goes along the -x edge into
  corner 4 and the squish is off the x-aligned +z edge (the maintainer's southwest
  example's setup). uscz from the same corner is the run along the -z edge into corner 2
  and the squish off the z-aligned +x edge. One setting chooses between them, the
  config's top-level `targetEdge` (README.md, "Targeting the other edge").
- **Frames to spare**: the tilt a squish cancel had left: the frames after the squish's
  own on which the side under the squish edge would still have been steep (its normal's
  y above -0.5). The side loses steepness on every frame from the hand-over's crossing
  on. Nearly every squish cancel found has 0, a few have 1 (`framesToSpare` in the
  solutions; ROADMAP 4.27). From hand-overs that had a dive recover turn, 13 to 638
  in a run had 1 and up to 13 had 2, those off the ending's own dive recover (ROADMAP
  4.39).
- **Cell (of the coverage)**: one combination of the normal at the squish and of Mario's
  facing, speed, place along the squish edge and height above the lava, in steps of 10
  degrees, 2, 10 and 8; what `scripts/ending_coverage.py` counts to say how much ground
  a run's squish cancels cover and how alike two runs are.
- **Sweep (of the squish edge)**: the outward movement of the pyramid's top edge as its
  tilt flattens, about 3.3 units a frame on the squish edge; a Mario falling beside the
  edge is overtaken by it. In the text on the ending, "the sweep" is this one.
- **Sweep (of the pipeline)**: the whole pipeline run once for each tilt in a list, and
  with a list of axis differences once for each difference at each tilt, to find out
  which tilts and differences give squish cancels (the maintainer, 2026-12-08; ROADMAP
  4.6). The config's `"sweep"` block describes it and turns it on. Each run differs from
  the others only in its tilt and its difference (README.md, "Sweeps"). A run whose
  final oscillation could hand over only under the lava can be skipped before it starts
  (`skipUnderLava`).
- **Target tilt (of a sweep)**: a tilt a crossing can have under the config's target
  normal: the normal's own tilt plus a multiple of 0.02. The committed target normal has
  a tilt of 0.558174578, so its target tilts near 0.63 are 0.618174578, 0.638174578 and
  0.658174578. A sweep's range chooses the tilts its runs are made at: `minTilt` to
  `maxTilt`, both ends included (the maintainer, 2026-12-15). Without a spacing those are
  the target tilts in the range. With a spacing they are also the tilts a multiple of the
  spacing from a target tilt, up to halfway to the next one. A run at such a tilt moves
  both axes of the target normal by half the difference, so that the crossings can have
  that tilt and the axis differences they can have stay the same (the maintainer,
  2026-12-08). For one run, give a range that holds one such tilt, or the tilt itself as
  both ends. A range that holds none is refused. Until 2026-12-15 the two settings were
  `minWindow` and `maxWindow`: the floors of the lowest and the highest of a row of
  windows 0.02 wide. A target tilt was then called the window target, since each of
  those windows held one (README.md, "Sweeps").
- **Window (of a sweep's run)**: the 0.02 of tilt around the run's tilt, from 0.01 under
  it to 0.01 over it (the maintainer, 2026-12-15). It holds the run's tilt and no other
  tilt a crossing of that run can have, and the tilt is never at an end of it. The stages
  the sweep's block names get it as their tilt settings (`startXzSum` and `minXzSum` at
  its floor, `maxExitXzSum` 0.02 above), each moved by its offset: in the committed
  config the final oscillation stage has the window itself and the `dr` stage the one
  0.02 below.
- **Catch**: the frame on which the sweep first covers a falling Mario's position at the
  frame's start, with the top more than 78 above him and the side face within 150 of the
  lava: the frame the game squishes him. The ending's bully is tried on the frame before it.
  A falling Mario cannot move in under the edge himself. Less than 78 below the top he
  lands on it; lower, the game stops him at the edge and his fall loses its speed. So the
  sweep comes to him, and he is caught beside the edge or just under it (ROADMAP 4.27).
- **Catch window**: the stretch of the squish edge where a squish can be cancelled. The
  edge stands between about 120 and 150 above the lava there at the catch, and the top's
  low end is at least 52 units further along the edge. The push lands Mario that far
  downhill along the edge at the least, and it has to land him on the top, where the top
  is over 100 above the lava and within 78 above him.
- **Push**: the distance a bully's knockback moves Mario, on the line from the bully to
  him. It is over 52 units and at most 115: the bully knocks him back only when its
  centre is within 63 units of his (its hurtbox radius), and then sets him 115 from it.
  The probe tries 26 distances across that range, the shortest first, each in five
  directions (ROADMAP 4.30).
- **Pancake**: a squish that no bully push cancels; Mario stays squished on the lava.
- **Band**: the 4 units above the pyramid's top within which the game keeps the pyramid as
  Mario's platform; the normal steps toward flat on both axes while he is out of it. A
  dive recover's rollout that flies out of it over the platform is still the approach by
  the metric script's reading (see Departure). A flight above it flattens the run's axis,
  which the squish cancel's side face needs steep, so the ending flies a rollout in the
  band wherever a flight keeps it. The ending's `landingBand` setting is the share of
  dive recovers, from 0 to 1, that must keep the band (the maintainer, 2026-12-15; true
  or false before that). Such a dive is refused where no flight keeps the band (the
  maintainer, 2026-11-22). Every other dive is taken wherever its rollout lands in
  reach. At 1 every dive must keep the band, at 0 none, and at 0.5 one in two. It is 0
  in the committed
  config (the maintainer, 2026-11-23): from hand-overs at a tilt of 0.665 no rollout keeps
  the band, and the dive recover's squish cancels are wanted all the same. At a tilt of
  0.6982 some rollouts do keep it: a dive at 30 of speed, headed nearly straight up the
  slope, from a hand-over that is fast and high above the lava. Such a dive recover is
  squished with up to 0.415 of tilt along the squish edge, where all the others but
  one have 0.365 at most. Of ten runs with the setting at 1 at that tilt, six found
  them, each from one hand-over of the run's 20 or 100, and none found the usual dive
  recovers (ROADMAP 4.53).
- **Aim**: the point on the squish edge the run and the dive recover head for, where the
  edge will stand at a chosen height within the catch window.
- **Steep side**: the side face under the squish edge with its normal's y above -0.5,
  the game's condition for walking a squished Mario along it, which the cancel needs.
- **Lineage**: the chain of states through which the search reached a state, and what it
  reaches from there. A rule that ends the lineage refuses the state, so nothing is
  searched from it. In the ending's counts, squish cancels whose inputs are the same up to
  the departure are one lineage: they differ only in the fall.
- **Official build / local build**: `bitfs-turn.exe` as CI builds it from a pushed commit
  (`.github/workflows/official-build.yml`), released on GitHub as `bitfs-turn-<commit>`
  with its SHA-256 and never replaced. Only its runs are published to the solutions
  database. Any other build is a local build, and says so when it starts (README.md, "The
  official build").
- **Rerun (of a published run)**: the run made again, with its official build, config,
  hand-overs and seed, to get a row's movie when the run stored no inputs (`sc_db.py
  m64`). It finds the same squish cancels only for a run in the deterministic mode. The
  determinism check shows that such a run repeats on another machine: with every official
  build, one deterministic run is made on two machines and the two are compared (README.md,
  "The official build").
- **Duplicate (in the solutions database)**: a squish cancel with the same state as
  another of the same setup. The state is the ten values `--export-row` checks: the squish
  frame, Mario's position, speeds and facing, and the pyramid's normal. The inputs and the
  run may differ. Two copies that both say whether Mario touched the track platform, and
  say it differently, are not duplicates (the maintainer, 2026-12-12): the store keeps
  both, each in the folder of its answer. A copy that says nothing of it is a duplicate
  of one that does. The store keeps one copy of each squish cancel (the maintainer,
  2026-12-05), so `publish` leaves duplicates out. The exception is a new copy that has a
  value in every column where the stored row has one, and in at least one more. It
  replaces the stored row: the views leave that row out, and the next `merge` deletes it
  (docs/solutions-database.md, "Duplicates").
- **Key file**: the user's file that holds the key for the solutions database's store on
  R2, a key for each bucket: `sc_db_keys.json` in the folder of `sc_db.py`'s settings
  file, or the file `SC_DB_KEY_FILE` names. The user makes it, in an editor or with Key…
  in the database viewer's store window, which saves a key only once R2 takes it. The
  commands of `sc_db.py` only read it. No environment variable holds the key (the
  maintainer, 2026-12-12; README.md, "The solutions database").
- **Fingerprint (of a pack)**: a SHA-256 of the files in a pack of the database viewer's
  release, taken over each file's path and SHA-256, except `version.json` and the
  packages' install records (`RECORD` in a `.dist-info` folder: pip's list of the files
  it installed, which on Windows changes with every installation, and which the viewer
  never reads). It is in `version.json`, which `analysis/release/build.py` writes into
  the pack. Two packs with the same files have the same fingerprint, even where the
  archives differ, as a zip's times do.
  The release workflow publishes a release only when a pack's fingerprint differs from
  the latest release's (the maintainer, 2026-12-14), and the release offers an update
  only when the latest release's pack for its system has another fingerprint than its
  own (ROADMAP 4.52, "The update").
- **Block / segment / pellet / shot**: scattershot terms, defined in ARCHITECTURE.md.
