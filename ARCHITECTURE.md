# Architecture

How the pieces fit, what the invariants are, and where the sharp edges live. Written from
the code as of 2026-09-07; where behavior is inferred rather than documented it says so.

The purpose of the framework, in the maintainer's words (2026-09-12): to make it easier and
more organized to make TASes for a game, without having to manage the overhead of state more
than necessary. Every design choice below is measured against that.

## Layers

```
bitfs-turnaround/                config-selected pipeline stages (Stages.cpp), sweeps of runs (Sweep.cpp) + m64 export
        |
tasfw-scripts                    BitFS scripts, metric scripts, scattershot stages
        |
tasfw-scattershot (header-only)  Scattershot, ScattershotThread, builders
        |
tasfw-core                       Script / TopLevelScript / Resource / SlotManager / Inputs / M64
        |
tasfw-resources                  LibSm64 (game DLL)   BitfsCorner (the pyramid corner, the decomp's own text)
        |
res/sm64_jp_N.dll                wafel libsm64: SM64 decomp compiled as a native x64 DLL
```

`tasfw-core` depends on nothing but the standard library and OpenMP. `tasfw-resources` sits
below `tasfw-scripts` in CMake even though it is drawn below core here; the header
`tasfw-core/inc/sm64/` is the shared vocabulary.

## Resource and savestates

A resource is anything that fulfils the basic TASing contract: advance one frame with given
inputs, save the state, load it back, read memory, and say which frame it is at. The frame
is part of the contract: the state machine must have indexable steps (maintainer, 2026-09-12),
so `getCurrentFrame` survives a change of game; only how a resource counts is its own. It
need not be the game. With the full
game, rewinding (a load) is slow compared with advancing, and that ratio dictates which
TASing algorithms are viable; a custom state machine that simulates only the part of the
game a search cares about (`BitfsCorner`, the BitFS resource of ROADMAP 4.13, on the
decomp's own structs and serving `LibSm64`'s symbols)
makes both advancing and rewinding much faster
and so changes what is affordable. The game's DLL and the corner are two kinds of one
resource, `Sm64Resource` (`tasfw-resources/inc/Sm64Resource.hpp`): an abstract class over
`Resource<Sm64Mem>` that adds nothing, and `Sm64Mem`, the one state type they share, which
holds either resource's savestate (`LibSm64Mem` or `BitfsCornerMem`) or nothing until a
save fills it, and refuses to hand one resource the other's. A script is written once, as
`Script<Sm64Resource>`, and runs on whichever resource it is given; since `advance`, `save`,
`load`, `addr` and `setInputs` are `Resource`'s virtuals, the script pays nothing for not
knowing which (the maintainer's design, 2026-10-12, over templating every script on the
resource). A script on the game hands a run on the corner its state with
`ExportSave<Sm64Mem>(level, objects)`. The savestate policy (`shouldSave`/`shouldLoad`, the slot
manager) is one policy for every scenario, the agnostic cost model below. A policy chosen
per run at the top-level script is designed and tabled (ROADMAP Phase 5, "A savestate
policy the run chooses"); the maintainer's framing is that the policy belongs to the
scenario, not to the resource type.

`Resource<TState>` (`tasfw-core/inc/tasfw/Resource.hpp`) is the abstract game: `save`, `load`,
`advance`, `addr(symbol)`, `getCurrentFrame`. A state's contents live from `save` until its
slot is erased; a state type that holds a reference to something outside itself defines
`dispose()`, which the slot manager calls at that point, resolved at compile time
(`LibSm64Mem`'s dirty baseline). Everything reaches a slot only through the resource,
`SaveState`, `LoadState`, `DisposeState` and `HasState`: the slot manager is private to it,
and the tests and benchmarks whose subject is the slot manager itself reach it through
`PerfAccess` (`tasfw-testing`), the friend declared for that. The start save, the state a
top-level run begins from and returns to: `SaveStart(frame)` makes the current state it
(`TopLevelScript` does this the first time it runs on a resource), `LoadStart()` returns to
it uncounted (how an imported resource is reset for its next run), `LoadState(-1)` is a
script's own load of it, counted like any load, and `InitialFrame()` is its frame, -1
before one is taken. The state itself is private; a derived resource may only ask
`IsStartSave(state)` (`LibSm64`'s dirty mode does not count it as a live slot). It also owns
the counters, `work` (`ResourceWork`: counts and rdtsc cycles of advances, saves and loads,
and the slot manager's high-water marks, pool reuses and evictions; docs/performance.md,
"Existing instrumentation").

- `SlotManager` stores savestates by integer slot id, evicts least-recently-touched slots when
  the resource's limit would be exceeded, and throws if a single save cannot fit. The limit
  is the one argument of `Resource`'s constructor, so a derived resource passes its number
  and never touches the slot manager (`LibSm64Config::savestateBudgetBytes`, 8 GB by
  default; `BitfsCorner::SavestateBudgetBytes` for a corner; 64 MB for the mock). `SlotBudget` is the
  process-wide budget and its balance: a resource subtracts its limit from the balance when
  it is created, or throws if the balance is too low, and adds it back when it dies; a
  resource that is moved takes its slot manager and its limit with it, and the one it was
  moved from gives nothing back. The
  application sets the budget once, the pipeline from `resources.savestateBudgetMB`; no
  budget is the default (ROADMAP 3.5). Erased and evicted states go to a bounded pool (32) as the map's own
  nodes, which the next save links back in, so the slot manager never copies or moves a
  state and a save into a recycled state is the save's one copy; pooled memory counts toward the
  limit.
- `shouldSave(n)` / `shouldLoad(n)` compare the measured average cost of a save or load
  (rdtsc cycles, from `work`) against `n` frame advances: whether a replayed stretch has
  earned a savestate, and whether a save that lies between the cursor and a target ahead
  is worth loading rather than advancing to. Every "cost-based" decision in the framework
  routes here.
  `useCostModel = false` makes both return false, so a run creates no automatic savestates
  and is independent of timing; the pipeline exposes it as `resources.costModel`. It exists
  for diagnosis (it is how ROADMAP 4.5 was bisected) and costs replay time.

`LibSm64` (`tasfw-resources/src/LibSm64.cpp`) loads the DLL with `LoadLibrary`, calls
`sm64_init`, and treats the game's bytes of the `.data` and `.bss` sections as the whole game
state. The sections' edges hold the state of the C runtime the DLL was built with, which the
loader writes from every thread of the process (a TLS callback at each thread's exit), so no
save mode copies or restores them: `LibSm64KnownGameBytes` bounds the game's bytes per known
build, verified at construction (docs/libsm64.md, "The game's bytes"; ROADMAP 3.12):

- Three save modes, `LibSm64SaveMode`, chosen once at construction (`resources.saveMode` in
  the pipeline config; docs/libsm64.md, "Savestates") and invisible to scripts: `full` copies
  the game's bytes of both sections (about 2.4 MB + 4.9 MB); `fixed` copies five hardcoded 100 KB-granular
  slices (about 1.5 MB) found empirically for the pinned DLL build, not derived from
  symbols; `dirty` (the default) write-protects the sections, records first writes per page
  and copies the pages written since a baseline the resource takes on its own at the first
  save of a run. Same code on Windows and Linux.
- `advance` calls `sm64_update`. Inputs are written straight into `gControllerPads` by
  `Script::SetInputs` before each advance.

`BitfsCorner` is the second `Resource` (docs/libsm64.md; ROADMAP 4.13): the pyramid corner
of BitFS from the decomp's own text, on the same structs and symbols as the game, so every
script runs on either, a frame costing about a tenth of the game's and a save or a load a
sixtieth. The stand-in it replaced, `PyramidUpdate`, a small C++ struct with its own tilt
loop and floor finding that the oscillation scripts probed for the downhill angle, is gone
(2026-10-12): what it answered is now one frame of a child script on the resource the
script runs on (`GetMinimumDownhillWalkingAngle`), reverted with it. A corner's level is
read once from a running game and shared by every corner of the process. That game stays
loaded while they run: a corner still reads an object's animation list out of the game's
read-only data, so a corner run after its game was closed stops on an access violation
(`BitfsCornerMem.hpp`).

Frame ordering that answer depends on: within a game frame the terrain objects (the
pyramid) update **before** the player object, so the pyramid loop reads Mario's object
position and platform pointer as his previous update left them, steps the normal 0.01
toward its goal, and displaces `gMarioState->pos` before Mario's own update runs. One frame
on, whatever that frame's inputs, the floor under Mario carries the normal his next step
walks on, which is what the child script reads, from Mario's floor as it is after that
frame: the game rebuilds its surface pool every frame, and the pyramid's surfaces take
other slots when the other pyramid's collision loads or unloads at 1000 units from Mario,
so a surface pointer kept across the frame can point at a slot nothing reloaded
(docs/tasing.md, "Pitfalls").

## Scripts

`Script<TResource>` (`Script.hpp` / `Script.t.hpp`) is the unit of work. A script is a class
with `validation()`, `execution()`, `assertion()` and a nested `CustomScriptStatus`.

Lifecycle (`Script::Run`):

1. `validation()` runs inside `ExecuteAdhoc`, so any frames it advances are reverted.
2. `execution()` runs inside `ModifyAdhoc`; its input diff is kept if it returns true.
3. `assertion()` runs inside `ExecuteAdhoc` and is reverted.

The parent gets a `ScriptStatus<T>`: the child's `CustomStatus` plus `BaseScriptStatus`
(validated/executed/asserted flags, the `M64Diff`, timing and save/load counts).

Running children:

| Call | Effect on parent state |
|---|---|
| `Execute<T>(args...)` | Child runs, then parent reverts to the frame it was on. Diff returned in status. |
| `Modify<T>(args...)` | If asserted, child's diff is merged into the parent's diff and the cursor moves to the frame after the diff's last frame. Otherwise reverted. |
| `Test<T>(args...)` | `Execute` with the diff removed from the returned status. |
| `ExecuteAdhoc` / `ModifyAdhoc` / `TestAdhoc` | Same three semantics for a lambda returning bool, run on the *same* script object at `_adhocLevel + 1`. |
| `Compare<T>` family | Run `T` for each parameter tuple, keep the best by a comparator, optionally stop early. Its 32 entry points are `Script.compare.hpp`, a member include of `Script`, each forwarding to `ScriptCompareHelper.hpp`, where its comparator, terminator, parameter generator and ad-hoc candidate are concepts on the call's result type, so a callable of the wrong shape leaves no viable overload at the call site. |

Both forms manage savestates, reverts, the input diff and metrics coherence
automatically; the author never touches a slot, and never touches the resource: every
interaction goes through `Script`'s methods. `ReadState("symbol")` is the one way a script
sees game memory, an untyped address until the Phase 5 contract types and guards it, and
`ExportSave<UState>(params...)` hands the script's state, at the current frame or at a
frame it loads and returns from, to a run on another resource (`ImportSave`), through
`Resource::State` (AGENTS.md, hard rule 9). The manual `Save`, `Load`, `LongLoad`,
`OptionalSave` are escape hatches for
the cases the automatic management does not cover, not the normal way to work. The same
boundary shapes what a resource may ask of the framework: nothing. A resource decides its
own representation and policy (`LibSm64`'s save modes and their baselines) from what it
observes; a check on the game is a script (`VerifyLayout`), and only a tool or test whose
subject is the resource itself drives it directly, outside any script, with its own loop.
Changing the framework's own shape is designed with the maintainer first (hard rule 10).
The difference is weight and reuse: a
one-off attempt ("try these inputs, keep them if it worked") is better as an ad-hoc lambda,
which captures whatever locals it needs instead of routing results through a status type;
heavier or reusable logic warrants a named script class with its own `CustomScriptStatus`
and lifecycle. The engine is built on the ad-hoc form: `Run` executes validation and
assertion inside `ExecuteAdhoc` and execution inside `ModifyAdhoc`, and every scattershot
pellet is one.

Per script and per ad-hoc level the framework keeps: the input diff (`BaseStatus[level].m64Diff`),
a `saveBank` of savestate handles keyed by frame, a `saveCache` and `inputsCache` that
memoize lookups into ancestors, a `frameCounter` that accumulates replay cost per frame,
and a `loadTracker`. Each is a `LevelStack<T>` (`tasfw/LevelStack.hpp`): levels are pushed
and popped in stack order, every level (including 0) is constructed on first use, and a
popped level is reset in place (`clear()`, or `BaseScriptStatus::Reset()`) and its storage
reused. Entering or leaving an ad-hoc level therefore neither hashes nor allocates, and a
script that never saves never constructs a save bank. The containers themselves, and
`M64Diff::frames` (so every diff and the source movie), are `FrameMap`s
(`tasfw/FrameMap.hpp`, ROADMAP 3.7; the load tracker a `FrameSet`): a vector sorted by
frame with the subset of `std::map`'s interface the framework uses and the same meanings,
which allocates nothing until its first entry and keeps its storage across `clear()`.
Entries arrive at increasing frames, are cut as a suffix after a write and are found by a
frame or the nearest frame below one, which a sorted vector does with a binary search, an
append and a resize; a `std::map` did it with a node per entry and, on MSVC, a head node
allocated whenever a map was constructed or move-constructed, which is what made child
scripts and metric scripts expensive (11 allocations for an empty child script, all of them
head nodes of the `M64Diff` a status object carries through the sandboxes). What differs
from a map: an insert or erase invalidates iterators and references into the container,
so nothing holds one across a call that can insert (the metrics stay a node
container for that reason: a metric script reads its previous states by reference while it may
track another frame).

Input resolution (`GetInputsMetadata`): to find the inputs for frame *f*, walk the current
script's ad-hoc levels from innermost outward, then the parent chain, then the source `M64`,
then default to neutral. The root has its own copy of the walk
(`TopLevelScript::GetInputsMetadata`), ending in the movie instead of a parent; one walk
for both, ending in a private virtual the root overrides for the movie, measured slower on
MSVC and was dropped (docs/performance-changelog.md, 2026-09-15).
Along the way the first level whose diff starts before *f* becomes
the frame's "state owner"; its frame counter is the one charged for replays through *f*.

Loading (`LoadBase`): find the latest usable save at or before the target across levels and
ancestors, never searching past the start of a level's own diff (that would desync). Load it
if the target is in the past. If the target is ahead and that save lies between the cursor
and it, load it when `shouldLoad` says the frames it skips cost more than a load (from
2022-06-14 to 2026-09-13 this branch compared the save with the target instead of the
cursor and never fired, so a forward load always replayed from where it stood; ROADMAP
3.11). Then `AdvanceFrameRead` to the target, creating
savestates along the way when `shouldSave` says the accumulated frame counter justifies it.
Those automatic saves go into the frame's state owner's bank, and they are the only
timing-dependent decision in the engine: two runs of the same deterministic search differ
only in which savestates exist, never in which states are reached.

Savestate ownership follows input ownership: a save at frame *f* is valid for a level exactly
when none of that level's inputs before *f* have changed since, so writes at a level erase
that level's saves after the written frame, and a level's bank only ever holds saves after the
start of its own diff. `Revert` (after `Execute`) therefore keeps only the child's saves at or
before the first frame the child wrote (in practice none) and drops the rest with the bank,
then loads the original frame, forcing a load if the child changed any frame before the
cursor. Until 2026-09-08 it moved *every* child save into the parent when none was synced;
a later backwards load from a level whose diff started after such a save then restored a
state made with reverted inputs. That was ROADMAP 4.5, and `test_script_saves.cpp` pins it.
`ApplyChildDiff` (after `Modify`) merges the diff and moves saves, then `Load(lastFrame + 1)`.
The cursor ending after the child's diff rather than where the child stopped is by design:
the common case is to keep going from there. A caller that needs the frame the child stopped
on loads it (`ScattershotThread` does after every `ChooseScriptAndApply`, because a block is
keyed by that frame), and a caller that wants to decide later runs `Execute` instead and
applies the returned diff when it chooses.

Other cursor operations: `Load(f)`, `LongLoad(f)` (no caching, always saves at the end),
`Rollback(f)` (erase diff from *f* on, then load), `RollForward(f)` (drop diff before *f*),
`Restore(f)`, `Save()`, `OptionalSave()`.

**Invariant:** every reachable game state must equal "load the start save, then apply the
resolved inputs frame by frame." Anything that writes DLL memory directly breaks replay and
therefore breaks savestate reuse and scattershot decoding. A metric script's probe is the
one exception (AGENTS.md, hard rule 1: the ending's, and the export's of the bully pushes,
`BitfsScEndingPushes`): its writes live inside a sandbox that, after them, advances with written
inputs and reads only, so no savestate is taken after them (a plain advance takes none; a
replaying load or an explicit save would) and the revert loads a clean one made before.

## Top-level scripts, builders and metric scripts

`TopLevelScript<TResource, TMetricScript>` is the root of a hierarchy. It owns the `M64`
pointer and the resource. It is started through `TopLevelScriptBuilder<T>::Build(m64)` with
one of:

- `.Run(args...)` on a default-constructed resource,
- `.ConfigureResource(cfg).Run(...)`,
- `.ImportResource(&res).Run(...)` (resource shared across runs; start save reset on entry),
- `.ImportSave<TState>(frame, stateArgs...).Run(...)`, or from inside a script
  `.ImportSave(ExportSave<TState>(args...)).Run(...)` (resource initialised from a state
  object; how a corner is seeded from the game, `Sm64Mem`'s corner state converting from
  the resource it is exported from).

A script may depend on the game's state in the past or the future of its cursor, not only
the present. The **metric script** exists to make that state available automatically and
cheaply: a script asks for the state at any frame and never manages the saves, loads,
replays or caching behind the answer. Metric scripts are how game state gets decorated with
derived information: whenever a decision rests on a metric more complicated than a raw
memory variable, it belongs in a metric script rather than in the script, so the metric needs no
management inside the script and is available at any frame (maintainer, 2026-09-12;
`BitfsDrMetrics` is the model). They are also how a script reads a raw variable at a past
frame without a rewind, and a look into the future can be worth the sandboxed run to that
frame (the maintainer, 2026-09-16; docs/tasing.md). A metric script is a `Script` whose `CustomScriptStatus`
describes the game at one frame (e.g. `BitfsDrMetrics`: phase, oscillation count,
crossing history, ARE). The top-level script caches
`metrics[script][adhocLevel][frame]` and fills it lazily: after every frame advance or
load, `RecordMetrics` runs the metric script at that frame inside a reverted sandbox, and a request
for a frame ahead of the cursor loads or advances to it in that sandbox and reverts, so the
requesting script's cursor never moves. Because the metric script is a script, it may itself
advance frames to look further ahead (`CalculateOscillations` does).
Metric scripts may call `GetMetrics(frame - 1)` to compute recursive metrics; the cache
makes this linear. The call names no metric script: a metric script reads its own state, a root or a
stage script its metric script's (`TopLevelScript` declares `MetricScript` from its template
parameter, `MetricScriptOf` in MetricScript.hpp resolves it from the calling class through a C++23
explicit object parameter), and a child script that reads metrics declares
`using MetricScript = X;` once; `GetMetrics<T>(frame)` still asks about a named metric script. Entries after a modified frame are erased on `AdvanceFrameWrite`,
`Apply`, `Rollback`; on `Modify` they move from child to parent with the saves.
`GetMetrics` returns a `const` reference into that table and a finished metric script's
`CustomStatus` is moved into it, not copied. A script's entry in the table is created on its
first recorded frame and dropped when the script's scope ends; the root verifies the
requested metric script type by comparing a per-type tag (`MetricScriptTag`), not with RTTI.

`ConfigureMetricScript(args...)` on any builder supplies constructor arguments for the
metric script; the framework instantiates it through `MetricScriptFactory`.

## Scattershot

Scattershot is a randomized search that explores by coverage of a quantized state space:
one block per distinct state bin, holding the best-fitness path that reached it, extended
by firing random "pellets" from existing blocks. It predates this framework and has proven
a good general-purpose algorithm for SM64, though configuring it (bin resolution, fitness,
movement mix) is the hard part. It was ported here to be pushed further: the original
works on individual per-frame inputs, whereas a pellet in TASFW can apply a whole scripted
move (one of a search's `CustomMoves` may be a script, not just a random stick), so the search can be
more discerning about which movements it tries. The aim is to find good paths faster and to
keep the state space from exploding, because each move is a meaningful step rather than a
random frame. The metric script is the other contribution: because a thread's state bin,
fitness and validation can read metrics, a bin can describe progress that no single
frame shows (oscillations completed, crossing history, phase) and a fitness can use a
look-ahead the metric script computed, so the search ranks and distinguishes states by where they
are going, not only by where they are.

`Scattershot<TState, TResource, TMetricScript, TOutputState>` is the shared search state;
`ScattershotThread<...>` is a `TopLevelScript` that each OpenMP thread runs. A concrete
search subclasses `ScattershotThread` and implements:

- `SelectMovementOptions()`: choose weighted options using `AddRandomMovementOption`, one
  draw per decision (stick magnitude, stick direction, buttons, which scripted move) from a
  braced list of `{option, weight}` pairs that is walked in enum order whatever order it is
  written in. The framework's input groups are `BasicMoves`, which `RandomInputs` reads;
  a search's own moves are its public nested `enum class CustomMoves`, a magic name the way
  `CustomScriptStatus` is one (and public for the same reason: the framework reads it from
  outside the class), and go through the same calls (`AddMovementOption` and
  `CheckMovementOptions` too), typed to that enum: another search's enum does not compile,
  and a search without one has only `BasicMoves`. The options selected for the script
  are one bit each per enum, in a vector that grows with the enum and is cleared per script.
- `ApplyMovement()`: turn those options into frames (random inputs or a scripted move).
- `GetStateBin()`: quantise the game state into a `TState` (a `BinaryStateBin<16>` in practice).
- `ValidateState()`, `GetStateFitness()`, `IsSolution()`, `GetSolutionState()`.
- Optional CSV hooks `GetCsvLabels()`, `GetCsvRow()`, `ForceAddToCsv()`. A script's
  options are cleared only when the next script's are selected, so the hooks can still
  ask `CheckMovementOptions` which move made the row. The ending's `Move` column is
  written that way (`Scattershot_BitfsScEnding::AppliedMove`).

Vocabulary:

- **Block**: one state bin plus the best fitness seen for it and the segment chain that reaches it.
- **Segment**: (parent, RNG seed, number of scripts, optional piped-diff index). A block is
  reproduced by walking its segment chain from the root and re-running `ChooseScriptAndApply`
  with `SetTempRng(seed)` for each script. Nothing but seeds is stored. The chain from a
  seed is the framework's own hash (`HashByte`, FNV-1a per byte, in `Scattershot.hpp`)
  applied to the previous value, the same on every platform.
- **Shot**: pick a base block, decode it, verify the state bin matches (`ValidateBaseBlock`;
  a mismatch is counted in `ValidationFailures`, shown in the status line and the end-of-run
  summary, printed with both bins in hex, and dumped as `error.m64`), then fire pellets.
- **Pellet**: up to `PelletMaxScripts` scripts within `PelletMaxFrameDistance` frames; each
  script result is validated, binned, scored and offered to `UpsertBlock`.
- **UpsertBlock**: open-addressed hash table over `BlockIndices` (3x `MaxBlocks`). A new bin
  becomes a block; an existing bin is replaced when fitness improves (or ties, if
  `FitnessTieGoesToNewBlock`). Solutions are recorded with the thread's `GetTotalDiff()` and
  capped at `MaxSolutions`; solved blocks are never chosen as base blocks.
- **Piping**: `PipeFrom(solutions)` seeds the next stage's root blocks with each solution's
  diff. Their segments carry `pipedDiff1Index` so decoding applies the diff instead of scripts.
- **Determinism**: `Configuration::Deterministic` serialises every read and write of the
  shared search state (a block's upsert, the base-block selection, the shot and solution
  counts a thread stops on) through a ticket queue (`QueueThreadById`): a thread's k-th
  call is served after every thread's (k-1)-th and after the lower thread ids' k-th, the
  order a barrier per round gave until 2026-09-14, but a thread waits only for its own
  turn (a bounded spin, then a wait on the turn counter that the holder wakes when it
  passes the turn), so its next script runs while others finish the round; a thread
  retires from the queue when its shots end. Piped-in input solutions go to the threads in
  rounds keyed on the thread id, one queue call per thread per round, so a run with them
  is in the queue too. A run is reproducible for a given `Seed` and thread count. Not in
  the queue, and not reproducible: the CSV rows (sampled and written in arrival order).
- **CSV**: every `CsvSamplePeriod`-th novel block of the search is written as a row (one
  count for all threads, in the order they reach the export): `Shot`, `Frame`, `Sampled`,
  then the search's own columns (`GetCsvLabels`). So is every novel block the search
  forces into it (`ForceAddToCsv`). `CsvRows` is printed so plotting can run mid-search.
  With the period at 0 the CSV holds the forced rows alone. With the period below 0, or a
  file that could not be made, there is no CSV: no row is written, and the search is not
  asked whether to force one (ROADMAP 4.37).
- **Viewer**: a `Visualization` (`Visualization.hpp`: the viewer's path and interpreter, the
  four columns the plot reads, the bin sizes, range filters, the categorical columns, an
  optional fixed view) handed to a builder's
  `Visualize()` makes the run write it with the CSV's path to a JSON file beside the CSV
  when the CSV opens and launch the viewer, detached, with that file; at the end the file
  is rewritten with `finished` and the row count. The search never waits for the viewer or
  reads from it, and a run without a CSV launches nothing. The viewer is
  `analysis/visualizer.py` (README.md, "The viewer"): one window, a tab per run, reading
  the CSV incrementally at its own refresh rate.

Threads: `MultiThread` opens an OpenMP parallel region of `TotalThreads`. Each thread must
have its own `LibSm64` (own DLL file) supplied by `ImportResourcePerThread`. Shared state is
guarded by named `omp critical` sections listed in `CriticalRegions`. The end-of-run
statistics print load/save/advance/overhead percentages; "overhead" is mostly block decoding.

## The BitFS pipeline (`config.json`)

`bitfs-turn` reads a pipeline config (README.md, "Configuration"), constructs one `LibSm64`
per thread in the configured save mode, and runs the configured stages in order, or one of
them. A stage is a
named instance of a stage type from `Stages.cpp`, with its own scattershot overrides and
typed arguments; its result is a `SolutionSet` (input diffs plus named metrics per
solution) that is written to `<outputDirectory>/solutions/<stage>.json`, handed to the next
stage in memory, or read back from that file when a stage runs alone or a run starts at a
later stage (`start`); the oscillation stage also writes each pass's carried roots to
`<stage>.oscillation<n>.json`, which a run starting at a pass reads. An argument written as
`"input:<metric>"` takes the value from the first input solution, which is how the equilibrium
frame found by the tilt search reaches the oscillation stages. Solutions cross a stage
boundary as diffs only; the new stage's solution data starts out default.

With the config's `sweep` enabled, `bitfs-turn` runs no stage itself. It makes a sweep:
the whole pipeline once for each tilt in a list, and with a list of axis differences once
for each difference at each tilt (README.md, "Sweeps"). `Sweep.cpp` works out the runs
from the config (`PlanSweep`: the target tilts from the block's `minTilt` to its
`maxTilt`, the tilts a spacing apart from each, and the differences) and writes each
run's config (`SweepRunConfig`: the sweep's config with the run's window, 0.02 of tilt
around its tilt, and its difference in the named stages, both axes of the target normal
moved by half for a tilt that is no target tilt, and a `sweepRun` block that names the
sweep and the run). `PlanSweep` also marks the runs the lava check
skips: from a run's tilt and difference it works out the height over the lava of the
final oscillation's highest possible crossing (`BitfsDrMetrics::EquilibriumClearance`,
game-free), before any run starts. The run's config names no output directory:
`PipelineConfig` gives a config with `sweepRun` the folder its file is in, so each run
writes into its own folder. `RunSweep` in `main.cpp` then starts `bitfs-turn` again on
each run's config that is not skipped, one process a run, copies what the run prints
into the run's `log.txt`, and keeps the table of the runs in `sweep.json`. A Ctrl+C
reaches the sweep and the run it is on, since the two share a console. The run ends,
and the sweep records it as stopped, starts no other run and prints its table
(`RequestSweepStop`). A run is a single run like any other, so everything below holds
for it.

Stage types, in the order the committed config uses them:

1. **are-fixer** (`BitFsAreFixer`, ROADMAP 4.8), one stage on the first resource and no
   search: from the run before the movie's dive onto the platform (frame 3279 of the
   track movie, which the committed config names; 3250 of the pyramid movie), the
   target's ARE set on each axis of the pyramid's normal, one at a time, and Mario handed
   over running with both axes stepping, the hand-over frame the oscillation stage starts
   from (`handoverFrame`). An axis's error is the goal's float on the last frame the normal
   snapped to it (`approach_by_increment` sets the normal to the goal exactly whenever the
   goal is within 0.01 of it), and the goal is a function of Mario's position alone, so each
   axis is set by where Mario is on one frame. The x axis is set by a rest, a dive recover
   whose rollout is steered to land where its rest puts the x goal on the right float, a
   curve of positions near the rest asked for rather than a point; the z axis by the turn
   out of a short run from that rest along x, during which x steps and z keeps snapping,
   toward the chord the oscillation's first leg runs, the frame z last snaps on setting it
   from Mario's position the frame before, which the run's last frames' sticks place. Both
   errors must step reversibly over the tilts the oscillations use, so they survive them,
   with the step parity the final oscillation needs (one more run frame flips x's), in the
   oscillation's corner (`quadrant`; the target's own when absent, the error matched being
   the target's wherever the hand-over lies), z the steeper axis (the leg from such a
   hand-over runs x toward the corner and z away, the run's and the turn's own directions),
   at a tilt near the oscillation's regime (`minXzSum`, stated in the config; ROADMAP 4.6)
   and within 20 units of the corner's diagonal (the swings after the first do not cross
   from further off). `tolerance` is in ULPs of the target, 0 an exact match, and which
   errors a normal can hold is the target float's own residue (from the former x target -0.17944f only 1,
   -3, 5, ...; on z the even ones), so validation refuses a target the arithmetic cannot
   hold before any frame, the least error each axis admits (`LeastError`), and the stage
   prints the reason; the pyramid is the one the movie's own dive lands on, found by
   playing the movie's inputs to the dive slide in a block that reverts. The landing
   search aims the rollout's constant stick at the rest asked for by a Newton on the
   rollout and its settle, its stick the one whose effect is nearest the aim among the
   distinct sticks (`StickEffects`), gives a way up whose aim ends over 4 units off, and
   then sweeps the last air frames' sticks for a landing whose rest lies on the x curve
   (the settle rounds rests onto a staircase coarser than the floats, and about one rest
   in five near the curve lies on it). The x curve is a line of landings, any of which
   sets x: the search asks for the nearest one, and before that it moves the rest along
   the curve to where the turn from it can set z (`AimForTurn`; ROADMAP 4.43). A way
   whose landing left idle fails is tried again with a walk after the landing, a frame or
   two of stick before the settle, which rounds onto another staircase (`Walks`). The turn search measures each run stick's effect on
   the position that sets z end to end, through the turn, predicts every combination's z
   error by the goal's slope, computes it exactly on the predicted floats for the
   combinations within the slack, and plays the nearest, re-ranked by the median offset
   of the plays' actual errors, until one sets z. The way onto the platform is its own: it
   plays every way (the run's length, the dive's yaw and air stick, the slide frames) with
   a straight rollout to its rest, nearest the rest asked for first;
   it exports. Every
   later stage starts at 3279, since its solutions do. It replaced the three `tilt-target` stages
   (`TiltTargetShot`: the target normal in X, then in Z with the X ARE fixed to what the
   first found, then a normal box), which remain a stage type for the Tier D workloads
   (`perf/tierd-*.json`, from frame 3330).
2. **dr-oscillations** (`Scattershot_BitfsDr`) once per target oscillation from the
   equilibrium frame, a pass's solutions the crossings that reached its oscillation (the
   frame the count rose on, the run it can make from there probed in a sandbox and
   ranking the roots; the leg's rule is its own), piping solutions forward, its
   direction set at the start by the leg's (the first crossing is the leg's reversed,
   the crossings alternate, and a pass ends a lineage at a crossing the other way, at one
   within `minOscillationFrames` of the one before, or at any frame past its own
   crossing), keeping the fastest few between oscillations, asking a speed of the
   first crossing when the config names one (`minFirstCrossingSpeed`), and requiring
   increment-frame parity at the end. Its first pass is the swing's first leg from the rest
   (ROADMAP 4.6): the pyramid keeps the adjusted remainder error only through frames whose
   goal is a full 0.01 step from its normal on both axes, and from the rest both leads are
   zero, so the pass runs a scripted leg toward the chord's end on the far side of the
   tilt's steeper axis, the chord's direction with a random deviation walked back until
   the frame steps (`FirstLeg_1f`; `platform` and `quadrant` name the pyramid and the
   corner) until Mario is fast enough to turn around, then every swing steered by the
   leads until its turnaround (`LeadRun_1f`: the stick of a fan around the face yaw that
   leaves the thinner lead largest among those keeping both axes stepping; after a
   crossing the probe's own run beside it, `ProbeRun_1f`, one frame downhill at the
   minimum angle from the facing; and, where the config gives them a weight, three
   one-frame moves for what the example movies do, ROADMAP 4.12: `RunUpAxis_1f`, a frame of
   the run out, from the crossing to the turnaround, up the axis whose tilt has to flatten;
   `FaceDownSlope_1f`, the frame a turnaround stops on, with the stick just past the angle
   the game counts as held back, on the downhill side, so that the way back, from the
   turnaround to the next crossing, begins down the slope; and `KeepFacing_1f`, a frame of
   the way back that does not turn; and, off unless the config gives it a weight,
   `RunningLoop`, ROADMAP 4.38: the reversal as a loop Mario runs, a few frames up the
   slope for room, a turnaround's first one to three frames, and then a walk that
   turns 2048 a frame, round through the downhill until he faces the way he has to
   run back; and `DiveRecoverTurn`, ROADMAP 4.39, off in the same way: the reversal as
   a pause-buffered dive recover up the slope, a stop on its landing and a quickturn,
   after which he leaves facing any way; and, on the first oscillation only and whatever
   the config's weights, ROADMAP 4.45: `RunUpAxis_1f` drawn on the run out as often as
   the lead run, and `PlanCrossing` at the end of the way back, the planned crossing: the
   sticks of up to four frames tried in the game, the first run of frames that ends on a
   crossing kept), the tilt kept
   in the corner's
   quadrant (`minAxis`), never more than `maxDropBelowRest` below the rest's own (0.05, a
   swing's amplitude; where `startXzSum` is lower than that floor, the tilt may fall as
   far as `startXzSum`, the lower of the two), below the regime's
   tilt climbing with at most one shift of 0.02 outstanding against its highest yet, and,
   once it has reached the regime's (`startXzSum`), never below that again (these three
   floors are the stage's rule for the tilt, `Scattershot_BitfsDr::TiltPasses`, judged on
   every frame after the leg. A stage with `tiltRule` at `window` has the window rule in
   their place, as the final oscillation stage does, ROADMAP 4.35: a tilt below the
   window floor, `startXzSum`, may not go down, and a tilt at or above it may not go
   below it, `BitfsDrMetrics::TiltStepAllowed`. The floors compare a state with what its
   lineage did earlier, which refuses the roots of a stage that continues another's
   oscillations; the window rule compares a frame with the one before it and with the
   floor only. The metric script judges each frame and carries the answer from frame to
   frame as `windowRuleBroken`, which starts again after a crossing); a turnaround
   is uphill throughout: it begins only from a frame Mario ran uphill, the metric's
   `ranUphill`, the slope having taken speed, and he runs uphill on every frame he slows
   on, which the chord's ends allow for every oscillation that starts at a crossing (uphill a
   turnaround takes 4.9 of speed a frame, downhill 3.1; his facing is fixed while he
   slows and the pyramid keeps tilting, so one that began uphill can come to face downhill.
   The search checks a state only where a move ends and the turnaround's move plays all
   of its frames, so the metric script carries the answer from frame to frame,
   `turnaroundUphill`, and the rule reads that; ROADMAP 4.26); the
   first swing, from the rest's equilibrium, where the normal has no lag and the chord
   ahead is downhill, may turn from any frame (a `handoverXzSum` above
   the rest's tilt makes the first pass the old lineup instead, running the tilt up to it
   before the oscillation counts), and every frame any of
   its moves writes goes through `StepFrame`, which tries the stick
   asked for and then its neighbors until the game confirms the pyramid steps; the
   run-downhill move deviates from the minimum downhill angle toward the floor's downhill
   or toward the target (the return run's crossing needs the reversing axis's share of
   Mario's speed); validation
   holds the error exactly to the equilibrium frame's, which the full steps do only from a
   rest whose normal steps reversibly across the tilts the oscillations use (half of the
   float values do; the fixer accepts only such a rest, `BitFsAreFixer::StepsReversibly`);
   the last pass's solutions must reach `minXzSum` and not exceed `maxExitXzSum`, and
   with `oneCell` they must cross at one normal, the first cell of the lattice whose two
   axes differ by `minCrossingAxisDiff` or more at that tilt.
3. **sc-ending** (`Scattershot_BitfsScEnding`), piped from the oscillation solutions, its
   metrics from the fixer's hand-over frame (so its metric script reads the oscillations'
   frames too; a turnaround there looks like the ending's brake and a dive recover turn
   like its dive recover, and the script is back in the run's phase, with no approach,
   once Mario runs again after either, ROADMAP 4.39): the final run along the edge into the target
   corner, the approach (a dive recover whose rollout is steered in the air by a model of
   the game's own arithmetic to a landing within a zone inside the squish edge, within 4
   units of the top all the way wherever a flight can be (`landingBand` is the share of
   dive recovers, from 0 to 1, that are refused where none can; it is 0 in the committed
   config, so that the dive recover is tried wherever it lands), a dive held on its slide
   until the slide, which runs up the
   slope and slows by itself, carries Mario off the squish edge, or a brake to a stop;
   a config can also turn on the boost, a dive recover taken early for its speed, whose
   landing a stick turns into a run at that speed, followed by a brake, by a crouch
   slide, Z on that run, or by a second dive recover to the landing zone at the edge;
   it is off in the committed config, where it finds no squish cancel, ROADMAP 4.33),
   the leave over the squish edge, the far edge of that corner
   (`targetEdge`; a slow walk off, the slowest walk off a stop as soon as the stop allows
   it, a run off along the edge, which leaves at over 16 of speed facing far up the
   edge, so that its fall is caught after five air frames where a slow leave's needs
   six, or ends in a ceiling stop, with no speed at the squish; a move searches that
   leave, playing its braking frames and its stick up the edge in the game and keeping
   a leave whose fall has a catch ahead, and a stick along the edge held until Mario
   leaves makes it by chance (ROADMAP 4.34), a
   quickturn to idle, a leave along the edge, which is that quickturn and then a slow
   walk off that faces 45 degrees or more from straight off the edge, toward either
   end of it, kept where its fall has a catch (the leave a dive in the fall needs,
   ROADMAP 4.27), a
   punch cancel out of a landing stop, the C-up NUT spot trick, which is a C-up press
   and a walk that ends on a NUT spot at 1 of speed or under, searched and kept where
   the fall from there has a catch (the glossary; ROADMAP 4.11), a wait for
   the displacement, a stop searched onto a NUT spot with the strain on its fall's first
   frame) and the air
   after it (the strain in and out, a dive pressed in the air, a frame with the pyramid his platform again, a
   hover within the band over the top or a touch down on a NUT spot, for
   the tilt those frames give, and the whole fall as one move, its first frames a hover
   in the band where a stick gives one, then strained up the rising
   edge so that the top is far enough above him for the squish a frame sooner; the
   move searches the fall's sticks in a model of the game's air arithmetic, with B on
   any one frame as well, the dive in the fall, and plays one fall that ends in a
   catch, ROADMAP 4.27; where the config's `moves.airNutSpot` is above 0, which it is
   not in the committed config, the search also keeps a fall that lands on a NUT spot
   and goes on from it, and plays sticks aimed at the NUT spots in reach, ROADMAP
   4.56). Every option is a weighted move and a solution
   records which it took. The metric script makes that search for a departure the fall
   is the next move from, a run off or a walk off that faces along the edge, and for
   the last frame on the platform before the C-up NUT spot trick's fall, whose first
   frame is then searched with the rest of the fall. It makes
   it once, on that frame, and the frame's status carries the falls. So the
   pellets that begin on that departure read one search, and the stage's script keeps
   nothing from one pellet to the next (hard rule 3). On any other frame the move
   searches for itself. After the departure a landing back on the platform ends the
   lineage unless it is on a NUT spot, since a landing starts the fall again and the tilt
   does not last a second fall. The error is conserved exactly throughout, through the
   departure, the first frame at whose end the pyramid is not Mario's platform; the
   solution is a frame within the window after it from which the metric script's squish
   probe (a bully hacked next to Mario in its knockback action, one frame played, in a
   sandbox that is reverted, as hard rule 1 allows a probe; tried at each push the game
   allows in turn, the shortest first, ROADMAP 4.30) leaves Mario idle, fast and
   above the lava, with the pyramid's normal the target's two floats on that frame; or,
   with no target in the config, at any normal on the hand-over's own lattice, which
   the error is then conserved against, the solution recording the normal (ROADMAP 4.11).
   A solution also records Mario on the frame before the squish (his position, facing and
   speeds, his velocity over the ground among them, and his facing and place in the squish
   edge's own terms) and the frames of tilt
   it had to spare; `scripts/ending_coverage.py` reads these to say what a run's squish
   cancels cover (ROADMAP 4.27). After the search, and after a corner stage's replay check
   on the game, the pipeline replays every solution once more on the stage's own
   resources and plays every placement of the bully on its last frame. On the corner the
   bully's push is the game's, bit for bit. A metric script derived from the ending's does
   it, with the probe's own code for one placement (`BitfsScEndingPushes`, the second
   probe hard rule 1 allows). Each solution then lists the pushes that cancel its squish,
   by their numbers in the solutions database's table of pushes (ROADMAP 4.31). The
   committed config has one stage of this type,
   `ending`: it starts from the final oscillation stage's crossings toward corner 4, with
   the x-aligned +z edge the squish edge (uscx). Both kinds of squish edge are served by
   the same scripts and the same stages (the maintainer, 2026-11-23 and 24): the corner
   and the edge are settings, and a config targets one edge, stated once at its top level
   (`targetEdge`). The oscillation stages name their crossings' directions by it and the
   ending takes its edge from it and its corner from its input (README.md, "Targeting the
   other edge"). The setup's target normal is stated once there too (`targetNx`,
   `targetNz`), for the fixer and the oscillation stages. A stage's own values come
   first. The ending does not read the top level's: its own target is optional, and
   without one a squish cancel at any normal on the hand-over's lattice counts. A stage
   finds its input by name, so it
   can take the solutions of a stage that ran several stages before it.

No stage keeps clear of the track platform (ROADMAP 4.28; the rule that did was removed
on 2026-12-06). An ending's solution says instead whether Mario touched the platform
after he started it, and where along its track the platform was. Both rest on the
platform's index: how many times it has updated since its last frame at rest, read off
two of its fields (`BitFsTrackPlatformIndex`, `BitFsObjects.hpp`).

The game's state shows only what Mario touches when a frame ends, so a contact within a
frame is the corner's to record. Where one of Mario's collision checks accepts a triangle
of the platform, a wall that pushes him or the floor or ceiling a search stops at, the
corner notes it (`NoteContact`, `BitfsCornerGame.hpp`). The note is made inside the three
searches every check goes through, so it does not matter where in Mario's update the check
is made. The first are made before his action runs, where the game pushes him out of walls
and finds his floor and his ceiling (`update_mario_geometry_inputs`). A punch looks for a
wall ahead of him (`check_kick_or_punch_wall`), and a bully's push ends with a wall check
where it lands him (`push_mario_out_of_object`). The rest are made by the action, most of
them in its quarter steps. The last is the check for the platform he stands on, after the
objects have updated. Then the corner writes the platform's index into its state
(`trackPlatformContactIndex`, `BitfsCornerMem.hpp`). The record is part of a savestate, so
it follows every load the search makes. The checks of another object's update, the
bully's, are not Mario's and are not noted. Nor are the camera's, which come after the
frame's record is taken.

The ending reads the record through `ReadState`, like any symbol: at the solution's
frame, for everything the corner played up to it, and in the probe after the squish's own
frame, which no input of the solution plays. A contact counts from the platform's index
100 on (`BitFsTrackPlatformContactFrom`), so that standing on the platform to start it
does not. After the search, the pipeline's replay of the bully pushes sets the flag as
well where Mario touches the platform on the squish's frame under another push the
solution lists (`WorkOutPushes`, `Stages.cpp`). Only a corner with the platform among its
objects keeps the record. On any other resource the stage reads nothing, and the solution
leaves the flag out.

`pyramid-osc-approach` is the original single-threaded experiment (`BitFsPyramidOscillation`
then `BitFsScApproach` from the start frame) as a stage; it is not in the committed config.
Its run prints one line of what the oscillation script did (asserted or not, oscillations,
the tilt at the start and at the two chord ends, the top speed toward each, the normal at
the end), so that it can be compared with the search's swings (ROADMAP 4.6).
No stage writes a movie (the maintainer, 2026-12-07). Until then `export` was a stage type
that passed its input through, and `"export": true` on any stage wrote one movie per
solution under `<outputDirectory>/m64/<stage>/`. A config that names either is refused. A
squish cancel's movie is made from its row in the solutions database instead: in a clone,
the database viewer and `sc_db.py m64` run `bitfs-turn --export-row` (`ExportRow`), which
writes the movie only if the game reaches the row's state, and ends it with five seconds
of no input. The database viewer's release has no game, and writes the same file itself,
unchecked (ROADMAP 4.52).

## Coupling to the game binary

Everything below assumes the pinned DLL in `res/` (see `docs/libsm64.md`):

- Struct layouts in `tasfw-core/inc/sm64/Types.hpp`, `ObjectFields.hpp`, `Camera.hpp`,
  `Surface.hpp`, and the corner's `SurfaceLoad.hpp`, `Controller.hpp` and `Area.hpp`;
  constants in `Sm64.hpp`, `SurfaceTerrains.hpp`; trig tables in `Trig.hpp`.
  Each is a copy of an n64decomp/sm64 file at a pinned commit (docs/decomp.md), and the
  thirteen structs the code reads through are checked against the pinned DLL's DWARF by
  `test_sm64_layout.cpp` on every run of the tests (docs/libsm64.md, "Struct layouts").
- Symbols resolved by name through `GetProcAddress` (`dlsym` on Linux), once per name and
  resource, `LibSm64::addr` answering from its own table after: `gMarioState`,
  `gMarioStates`, `gMarioObject`, `gObjectPool`, `gCamera`, `gControllerPads`,
  `gGlobalTimer`, `gCurrCourseNum`, `gCurrAreaIndex`, `bhvLllTiltingInvertedPyramid`,
  `bhvBitfsTiltingInvertedPyramid`, `sm64_init`, `sm64_update`. The two behavior names are
  the pinned build's; later builds export `bhvBitFSTiltingInvertedPyramid` and
  `bhvLLLTiltingInvertedPyramid`, and `LibSm64::addr` falls back from one spelling to the
  other through `LibSm64SymbolAliases` (docs/libsm64.md, "Renamed symbols").
- The pyramid is `gObjectPool[84]` in the BitFS area of the source m64 (the far pyramid is
  slot 83, the track platform slot 85). The slots are the identifier by decision (ROADMAP
  2.4); `BitFsObjects.hpp` declares what each must hold and the `VerifyLayout` script
  verifies it before the pipeline's first stage (the track platform's home excepted: the
  game moves it along the track once the platform has started).
- The `fixed` save mode's slices (`LibSm64FixedSlices` in `LibSm64.hpp`); `dirty` and
  `full` depend on nothing in the build.
- The `VerifyLayout` script (`tasfw-scripts/inc/VerifyLayout.hpp`) verifies all of the above
  relationships at run time, reading through `ReadState()` only: the pipeline runs it
  once on one resource before its first stage, `--dry-run` and `dllcheck` print its report,
  and `dllcheck --save-mode fixed` adds the slice coverage (docs/libsm64.md). The framework
  itself has no layout concept.
- `M64` reads the game a movie is for from its header (the ROM CRC and country code, `Rom`
  and `CountryCode` in `M64.hpp`) and writes it back; `ExportM64` marks an export with
  its source movie's. Written over an existing movie, `M64::save` writes its count of
  inputs and its game into the header and keeps the header's other fields, such as the
  description. It shortens the file to end at the movie's last input, so nothing of an
  earlier, longer movie is left. Whether a movie and a DLL are the same game is libsm64's
  question, not the framework's (`LibSm64::CheckMovie`, asked by the pipeline before its
  first stage, the tests and `dllcheck`); the pipeline's `dllPattern` picks the DLLs by
  the movie's game (`{version}`).

The decomp checkout at `C:\repos\sm64` is not part of the build; it is reference material,
and `scripts/decomp_diff.py --checkout` reads the pinned upstream files from it instead of
GitHub (docs/decomp.md).

## Performance model

The full measurement plan is in [docs/performance.md](docs/performance.md); this is the
mental model behind it.

Cost hierarchy, most to least: frame advance (`sm64_update`, measured at about 10 us),
savestate save/load (about 7 us in `dirty` mode for the 122 pages BitFS play touches,
41 to 49 us for the 1.5 MB `fixed` slices, 190 us for a 7.3 MB `full` copy; memory-bandwidth
bound now that slot buffers are recycled),
block decoding (replay from the root every shot), metric scripts (run at every frame advance
and load, and may advance frames themselves), `Script` bookkeeping (map operations per frame
per hierarchy level), synchronization (named critical sections, barriers in deterministic
mode), and the downhill look-ahead's child frame and revert per call.

The framework's job is to minimize **frames advanced per frame of useful output**. Every
mechanism above exists for that: savestates avoid replays, the cost model in
`Resource::shouldSave` / `shouldLoad` decides when a save is cheaper than replaying, caches
short-circuit ancestor lookups, and the corner resource replaces the game's frame with one
that runs only the pyramid corner, about a tenth of the cost, where that is all a search
needs.

Design intent is zero-cost abstraction with the complexity kept inside the framework: the
script author, a person or agent comfortable with coding but not necessarily with C++,
writes a class with three lifecycle methods and a status, or a resource with a save, a
load and an advance, and everything else (savestates, replays, the hierarchy, the search's
synchronization) happens without their knowledge (AGENTS.md, "Who it is for"). Resource,
metric script and state-bin types are template
parameters constrained by concepts; `if constexpr` compiles state tracking out when the
metric script is `DefaultMetricScript`; LTO is on for every configuration. Where the code falls
short today (virtual per-frame calls on `Resource`, measured at nothing separable from
noise; `shared_ptr` segment chains; one `std::map` node per metrics) is listed in
the performance doc and on the roadmap.

Instrumentation already in the code: `Resource::work` (counts, rdtsc cycles and the slot
manager's marks), per-script durations and counts in `BaseScriptStatus`, and the
scattershot end-of-run percentages, all in the same cycles.
Counts are the metrics to trust; they are deterministic and machine-independent.

## Sharp edges worth knowing

- `Modify` moves the cursor to the end of the child's diff (see above).
- `GetMetrics` throws if the root is not a `TopLevelScript` with that metric script type, the
  one named or the one deduced from the calling class (its own for a metric script, its
  `MetricScript` alias otherwise).
- `GetMetrics` returns a reference into the root's table. A write at or before that
  frame (`AdvanceFrameWrite`, `Apply`, `Rollback`) invalidates it; copy the state
  (`auto state = ...`) when it has to survive one.
- `SlotManager` limits are per resource; `SlotBudget` bounds their sum, so a resource created
  when the balance is too low throws, which is why the pipeline reserves the corners' share
  before it divides the rest among the threads.
- `BinaryStateBin` throws on out-of-range values; a state bin that can throw will abort a
  pellet inside an `ExecuteAdhoc`, which is treated as "invalid state", not as a crash.
- `Configuration::MaxBlocks` is a hard cap; hitting it throws "Block cap reached".
- `ValidateBaseBlock` failures mean the encode and the decode of a block saw different
  states: a stale savestate (the ROADMAP 4.5 bug in `Revert`, fixed), a non-deterministic
  `ApplyMovement`, or a direct memory write somewhere upstream. The failure handler
  re-decodes the block and reports whether decoding itself is deterministic; a run with
  `resources.costModel` false removes automatic savestates from the suspect list.
