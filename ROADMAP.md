# Roadmap

Status as of 2026-09-15: Phases 1 to 3 are done (Phase 3's last item was 3.17, the
guidelines for TASing with the framework, docs/tasing.md; the rest landed in #94, #95, #97
and #98 and 3.2's access contract last; the latent defect in the bare scattershot builder
found while writing 3.17 is 4.15); Phase 4 has 4.1 and 4.5
done; Phase 5 has its first item, per-scenario movement options, done. Items are ordered; each phase makes the next one safe to do with an AI
agent. Check boxes as work lands and keep "Done when" honest.

**Cross-cutting rules:**

- Performance is as important as correctness and the target is zero-cost abstractions (see
  [docs/performance.md](docs/performance.md)). Every item below must leave the gated
  performance counts unchanged or better, and any item that touches a hot path reports its
  delta table. Nothing in this roadmap is "done" if it made the search slower.
- Every item must build clean with MSVC, clang-cl, GCC and Clang, the six toolchains CI runs
  (see [docs/compilers.md](docs/compilers.md)). Compiler-specific workarounds are documented
  there, never hidden in `#if` forks.
- The documentation describes the current state of the repository. Every change is
  reconciled with AGENTS.md, ARCHITECTURE.md, this file, README.md and docs/ before the
  turn ends: extensions of what is documented are updated in place, deviations from a
  documented rule, goal or claim are reported and wait for approval. The Stop hook in
  `.claude/settings.json` enforces this (see AGENTS.md, "Documentation must match the
  repository").

**How this file is kept** (the maintainer, 2026-12-07). An item here is short: what it is,
where it stands, what is left to do and its "Done when", in about twenty lines at most.
Everything longer is in the item's own file under [docs/roadmap/](docs/roadmap/), which the
item links to as "Detail": the measurements, the causes, what was tried and the history.
Other files cite an item by its number. A citation that also names a passage, such as
`ROADMAP 4.27, "The air model's carry"`, means a passage of that item's file. New findings
go into the item's file, and the item's few lines are brought up to date.

## Phase 0: where things stood when this roadmap was written

The starting point, kept as written so the items below read against it.

- Builds clean from a fresh configure with VS 2022 (0 errors, 29 warnings).
- No tests of any kind, correctness or performance. The only executable runs the whole BitFS
  pipeline. Timing instrumentation exists (rdtsc counters, scattershot summary) but mixes units
  and has no baseline to compare against.
- Runtime inputs (DLLs, .m64) are gitignored and undocumented except in [docs/libsm64.md](docs/libsm64.md).
- The game DLL is a pinned March 2022 wafel libsm64 build; several hacks depend on that exact binary.
- `main.cpp` is a 537-line experiment log with hardcoded `C:\repos` paths.
- Last substantive work: Dec 2025 ("script dump"). Last framework refactor: 2023.

## Phase 1: make the repo verifiable

Goal: an agent can build, run something small, and know whether it broke anything, in
correctness and in speed.

- [x] **1.0 Onboarding docs.** AGENTS.md, ARCHITECTURE.md, ROADMAP.md, docs/libsm64.md,
      docs/performance.md, `scripts/build.ps1`.
- [x] **1.1 DLL layout self-check.** The `VerifyLayout` script (`tasfw-scripts/inc/VerifyLayout.hpp`)
      cross-checks the copied structs against relationships the game guarantees (Mario's object
      is a whole slot of `gObjectPool`, its behavior is `bhvMario`, `oPos` and `gfx.pos` mirror
      `MarioState::pos`, the floor normal is unit length), reading through `ReadState()`
      only. The pipeline runs it once on one resource before its first stage and stops with the
      report on a failure. Until 2026-09-12 it was a `LibSm64` method called per scattershot
      thread through a `Resource` virtual; the maintainer's review moved it out, since the
      framework has no business knowing about layouts (AGENTS.md, hard rules 9 and 10).
      `dllcheck.exe <dll> <m64> <frame> [--save-mode full|fixed|dirty]` prints the same report,
      adds whether the `fixed` slices cover every hot symbol, and prints frame-advance and
      save/load cost. Result
      (2026-09-07): the pinned 2022 DLL and wafel's 2023 DLL both pass every check, so the newer
      DLL is a drop-in replacement as far as layout goes.
- [x] **1.2 Correctness test tier.** `tasfw-tests` (doctest), run by `scripts\test.ps1` or
      `ctest`, 49 cases / 700 assertions on 2026-09-07:
      - DLL-free: joystick mapping checked against a brute force over all 65,536 stick
        positions, `M64` round trip and gap filling, `BinaryStateBin` packing and clamping,
        `SlotManager` LRU eviction, `LevelStack` (on-demand levels, in-place reset and
        storage reuse, reference stability, slot release on erase), and the script engine's
        invariants on `MockResource` (diff recording, movie fallback, Execute/Modify/Test/ad-hoc
        semantics, exact restore on `Load`, bit-identical replays, hierarchy input resolution,
        `Rollback`, cache invalidation after rewriting a frame, a child's saves surviving
        `Modify`, and metric scripts: recursive metrics, queries ahead of the cursor computed
        in a sandbox, states following the diff on Execute/Modify, unasserted states stored
        as defaults, the metric script type guard); and the bitfs-turn pipeline library (config
        schema and path resolution, scattershot override layering, rejected keys and
        references, solution-file round trip, selection, `input:<metric>` arguments).
      - libsm64 smoke test (skips unless `TASFW_LIBSM64`/`TASFW_M64` are set): loads the DLL,
        passes `VerifyLayout` at frame 3330, plays the movie twice with identical Mario and
        pyramid state, and pins that state to exact golden values. Any one-frame change to the
        movie or the engine before frame 3330 fails it.
      Runs in CI on all four compilers (DLL-free part), and since 2026-09-13 the libsm64
      group as well on the Windows jobs and an Ubuntu 26.04 job, on the bitfs-sbb build
      unlocked from the `LIBSM64_KEY` secret (2.1). `PyramidUpdate` against the DLL is
      covered by 3.3; the scattershot loop end to end by 3.13 on the mock resource (Tier D
      covers it on the game).
- [x] **1.3 Performance test suite.** Done 2026-09-08. It implements docs/performance.md as
      the `tasfw-perf` target tree plus the `bitfs-turn` runs, in Release and RelWithDebInfo
      builds only. Tier A is microbenchmarks that need no DLL, with heap allocations counted
      and gated. Tier B is the resource: frame advance, save and load in each save mode,
      thread scaling from 1 to 16 and resident memory per slot. Tier C is framework
      workloads with exact-count gates, on frozen copies of their scripts since 2026-09-21.
      Tier D is scattershot end to end through `bitfs-turn`: a deterministic run with exact
      counts and a throughput run. `scripts\perf.ps1` runs the suite and `perf_compare.py`
      prints the delta table against the committed baselines. Since 2026-09-12 time is gated
      against the baseline commit's own binaries, run in the same session. CI runs every
      Tier A family once and, since 2026-09-13, the Tier D exact counts on a CI-sized
      workload.
      *Done when:* a deliberate extra frame advance in `LoadBase` fails Tier C, a deliberate
      10% slowdown in `GetHash` fails Tier A, and a PR template asks for the delta table.
      Verified 2026-09-08; both mutations were reverted.
      [Detail](docs/roadmap/1.3-performance-test-suite.md).
- [x] **1.4 Split `main.cpp`.** Done 2026-09-07: `bitfs-turn` runs named stages from a JSON
      pipeline config (`PipelineConfig`: DLL directory and pattern, threads, movie, output
      directory, scattershot defaults, per-stage overrides, typed `args`, `select`, `export`),
      all of them or `--stage <name>`; stage results persist as `solutions/<stage>.json` and
      feed the next stage in memory or from that file; `--list` and `--dry-run` need no
      search. The `error.m64` dump goes through `Configuration::CsvOutputDirectory`. No
      absolute path remains in source; range-v3 is gone. `tasfw-tests` covers the config
      schema, solution files and argument helpers (`tasfw::bitfs_pipeline`). The
      single-threaded pyramid-oscillation experiment in the old `main.cpp` was not ported: it
      cannot link (4.1).
- [x] **1.5 Warnings and the bugs behind them.** Done 2026-09-08. Fixed 2026-09-07:
      C4715/-Wreturn-type in the `TurnAround` lambda, the `printf("%d", uint64_t)` calls, the
      root `Segment` argument order (RngHash was being truncated into `nScripts`),
      `Rotation::Negate`, the two empty-body `if (...);` statements in the Approach/Recover
      stages (now `return false`), the always-false `&&` in `TurnUphill_1f`, eight dropped
      `.executed` results, missing `override`s, unhandled `switch` cases, `main` returning
      `false`, a bool/s32 compare in `PyramidUpdate`, int16-to-int8 narrowing in `Inputs.cpp`.
      Fixed 2026-09-08: the three MSVC C4244s (an `int` literal for the float
      `CrossingDto::speed` in `BitfsDrMetrics.cpp`; the `TiltTargetShot.hpp` initializer
      lists first blamed were never the source), clang-cl's `getenv` deprecation (one
      `tasfw::testing::Env` helper, `_CRT_SECURE_NO_WARNINGS` on its consumers) and Google
      Benchmark's `/MP` under clang-cl (silenced on the two benchmark targets).
      `TASFW_WARNINGS_AS_ERRORS` now covers every first-party target
      (`cmake/Warnings.cmake`) and every CI job passes it; on the way,
      `tasfw-scripts-scattershot-bitfs-dr` got the `add_optimization_flags` call every
      sibling had (LTO, and the GCC `-Wno-missing-requires`; docs/performance-changelog.md). This left all
      four compilers warning-free at their default levels only (MSVC `/W1`, since CMake
      stopped adding `/W3` in 3.15; GCC and Clang without `-Wall`); 1.7 raised them.
- [x] **1.6 Build hygiene and compiler matrix.** Done 2026-09-08: the matrix is green on
      `master` (the merge of PR #79) for windows-msvc, windows-clang-cl, ubuntu-gcc (GCC 13)
      and ubuntu-clang (Clang 17), each configured from its `CMakePresets.json` release
      preset with `TASFW_WARNINGS_AS_ERRORS=ON`, building everything and running the
      DLL-free tests and every Tier A family. `CMakePresets.json` has one
      `<compiler>-<config>` configure preset per compiler and config (`msvc-release`,
      `clang-cl-debug`, `gcc-release`, `clang-relwithdebinfo`, ...) with the build
      directories `build.ps1` always used, plus build and test presets of the same names,
      and `build.ps1` configures and builds through them. The Visual Studio and Ninja
      Multi-Config leftovers in `build/` are gone. Getting the first matrix green
      (2026-09-07) took three runs: CMake 4 rejecting nlohmann/json's minimum version, three
      missing `template` keywords MSVC had accepted, f-suffixed `std::` math functions, a
      missing `<cmath>` (docs/compilers.md). Also fixed there: the CMake compiler-ID bug that
      left MSVC builds without any `/arch` flag, and FP contraction is now off on every
      compiler (docs/compilers.md).
- [x] **1.7 Raise the warning levels.** Done 2026-09-08: `cmake/Warnings.cmake` puts `/W3`
      on MSVC, `/W4` on clang-cl (its spelling of `-Wall -Wextra`; a GNU-style `-Wall` there
      is MSVC's `/Wall`, which is `-Weverything`) and `-Wall -Wextra` on GCC and Clang, on
      every first-party target, and the 1.5 option passes on all four. The inventory before
      the fixes: 106 unique MSVC sites (80 C4244 narrowing conversions, 12 C4018
      signed/unsigned compares, 6 C4267, 5 C4996 `sprintf`, 2 C4101, 1 C4065); 126 clang-cl
      sites at `-Wall` (91 unused variables, 10 set-but-unused, 8 `&&` inside `||` without
      parentheses, 7 unused private fields, 5 unused functions, 3 constructor-order, 2
      deletes through a non-virtual destructor); 155 GCC and 166 Clang sites at `-Wall
      -Wextra` (the same plus 22 sign compares, 18 unused parameters, 3 `-Wtype-limits`, one
      `-Wdangling-reference`, one `-Wmaybe-uninitialized`). Nearly every fix is an explicit
      cast of the conversion that was already happening, a deleted dead local or field, or
      an unnamed parameter; the rest: `Resource` has a virtual destructor, `sprintf` is
      `snprintf`, the metrics hooks and `BitFsPyramidOscillation_Iteration` take
      `int64_t` levels and frames, `RequireObject` takes a `std::string_view`, and
      `BitFsScApproach_AttemptDr_BF` lost an unused constructor argument. Done in one pass
      rather than tree by tree because the casts are codegen-neutral; the perf delta table
      is in docs/performance.md. GCC and Clang were checked in a Docker container before CI
      saw the change (docs/compilers.md, "GCC and Clang locally").
- [x] **1.8 Bump nlohmann/json to 3.12.** Done 2026-09-08: 3.12.0 writes `operator ""_json`,
      which newer clang wanted. The `CMAKE_POLICY_VERSION_MINIMUM` workaround stays, for
      doctest 2.4.11's `cmake_minimum_required(VERSION 3.0)`, not for json. On the way the
      dependency handling became version-safe: every tarball is hash-pinned and cached by
      CMake in `build/downloads` (`TASFW_DOWNLOAD_DIR`), replacing `build.ps1`'s reuse of any
      `<name>-src` directory under `build/`, which would have kept 3.11.2 on this machine
      after the bump.

## Phase 2: loosen the grip of the pinned DLL

Goal: the DLL becomes a reproducible, swappable artifact instead of a mystery binary.

- [x] **2.1 Document and script DLL production.** Done 2026-09-13, closed by the maintainer.
      `scripts/unlock_libsm64.py` fetches the pinned bitfs-sbb build, unlocks it from a ROM
      or from the key in the environment, checks both sides by SHA-256 and writes the
      per-thread copies. The source movie is committed as `movies/bitfs-pyramid-jp.m64`. CI
      runs the libsm64 tests and the Tier C count gates on that build with the `LIBSM64_KEY`
      secret, and skips them on forks. ROMs and unlocked binaries never enter the repository
      (the maintainer, 2026-09-08). The provenance is in docs/libsm64.md, "Known builds":
      the pinned DLL is wafel v0.8.1's libsm64, and bitfs-sbb's Windows DLLs are wafel
      v0.8.5's, locked again. Nobody has recorded the decomp fork, the commit and the build
      command behind the wafel builds. The item was closed without them; a build from source
      would be an item of its own if it is ever wanted.
      *Done when:* a fresh machine can populate `res/` from a wafel release plus a ROM by
      following the doc. It holds from a ROM alone, in one command, and the pinned build's
      provenance is recorded.
      [Detail](docs/roadmap/2.1-dll-production.md).
- [x] **2.2 The sm64 headers against the DLL and the decomp.** Reframed and done 2026-09-13,
      the reframing approved by the maintainer that day. The item first asked for the
      hand-copied headers under `tasfw-core/inc/sm64/` to be generated from the decomp or
      from the DLL's DWARF. What replaced it: the copied headers stay and are checked from
      both sides, without the game. `scripts/dll_layout.py` writes
      `tasfw-tests/src/sm64_layout.inc` from the pinned DLL's DWARF, every field offset and
      struct size of the seven structs the code reads through, and `test_sm64_layout.cpp`
      compiles it against the headers. `scripts/decomp_pin.json` pins each copied file to
      its upstream commit and path, and `scripts/decomp_diff.py` checks that, in CI too
      (docs/decomp.md). Result: 818 fields and 7 sizes, no mismatch. The headers are not
      generated because the DWARF lacks the constants and the object-field names, the Linux
      `.so` has no DWARF, and the copies were already exact. Whether to copy at all is a
      Phase 5 question ("One declared source for a game's vocabulary").
      *Done when* (reframed): checking a new DLL against the headers is one command
      (`dll_layout.py` on it, diff the table) and every copy's origin is recorded and
      verified.
      [Detail](docs/roadmap/2.2-headers-against-dll-and-decomp.md).
- [x] **2.3 Lightweight saves that do not depend on the pinned DLL's offsets.** Closed by
      the maintainer 2026-09-12. The ask was a lightweight save that does not depend on the
      pinned DLL's offsets. `LibSm64` now has three save modes, chosen inside the resource,
      with nothing new for a script author (`LibSm64SaveMode`; docs/libsm64.md,
      "Savestates"). `full` copies both sections. `fixed` copies the old hand-tuned slices.
      `dirty`, the default, write-protects the sections, copies the pages written since a
      baseline and restores from the baseline on a load. `dirty` saves and loads exactly on
      the pinned DLL, wafel 2023, bitfs-sbb 2026 and the Linux `.so`. On the BitFS search it
      is slower than `fixed`: about 10% on the deterministic Tier D workload and about 25%
      on the throughput one. So the pipeline and the Tier D workloads select `fixed` (the
      maintainer's decision), and `dirty` serves every other build and Linux. Slices derived
      from symbols and a calibration at start-up were rejected; a new baseline taken during
      the search was built, measured and dropped.
      *Done when:* a lightweight save mode works unchanged on a different DLL build, and the
      search on the pinned build is no slower than before. Both hold. The maintainer amended
      the wording: it first asked that the new mode itself be no slower than the old
      offsets, which it is not on this search.
      [Detail](docs/roadmap/2.3-lightweight-saves.md).
- [x] **2.4 Object indices: keep them, verify them.** Decided by the maintainer 2026-09-08 after
      `dllcheck --objects` showed the live pool: BitFS spawns two objects running
      `bhvBitfsTiltingInvertedPyramid` (slot 84 at home x = -1945, the one the setup happens
      on; slot 83 at x = -2866), so the behavior alone cannot name the pyramid and the slot
      index stays the identifier. Home position happens to tell the two apart here, but that
      is not a rule that holds for every object, so it was not made the lookup. Instead each
      hardcoded slot is declared once, with the behavior and (optionally) the home the level
      script gives it (`BitFsExpectedObjects` in `tasfw-scripts/inc/BitFsObjects.hpp`: slots 84,
      83 and 85), and the `VerifyLayout` script verifies the declaration before the pipeline's
      first stage, so a spawn-order change fails start-up with a message instead of feeding
      scripts another object. `bitfs-turn --dry-run` runs the same script to the first
      stage's frame and prints its report. Verified: the three slots report `ok` on
      the pinned DLL and bitfs-sbb's 2026 DLL, and `test_libsm64_smoke.cpp` shows a wrong home, a
      wrong behavior and an empty slot each produce a `FAIL`.
- [x] **2.5 US ROM support.** Done 2026-09-13. `movies/1keyU.m64` (a whole US 1-key run)
      reaches BitFS at frame 3068 and the JP movie at 3001, by the same route; `m64splice`
      (on the `LevelTransitions`, `SpliceMovie` and `MarioTrace` scripts, with `dllcheck
      --levels` and `--trace` beside it) joined them into `movies/bitfs-pyramid-us.m64`,
      which plays the JP movie's 803 in-level frames identically on the US DLL once both
      are cut ten frames before entry: the US movie turns the 8-directions camera during
      the warp, and that offset persists across levels (docs/libsm64.md, "A movie for the
      US game"). Frame 3397 there is the JP movie's 3330, the same golden state, and the
      libsm64 test group passes on `res/sm64_us_0.dll` (`scripts/test.ps1` runs it there
      whenever the DLL exists; not in CI, by decision). `Rom` and
      `CountryCode` have the US values; `M64` reads the game a movie is for from its header
      and writes it back, and `ExportM64` marks an export with the source movie's;
      `LibSm64::CheckMovie` compares a movie with the game a DLL was declared to be
      (`LibSm64Config::countryCode`, kept declared by decision: from the DLL's file name, a
      `--version` flag, or the movie itself in the pipeline, whose `dllPattern` follows the
      movie through `{version}`). A re-basing helper for diffs (what `SpliceMovie` does by
      hand) was considered and not wanted.

## Phase 3: framework hardening

Goal: the core's implicit invariants become explicit and enforced. Status 2026-09-15: every
item is done; then Phase 4.

- [x] **3.1 Frame cursor semantics.** Decided by the maintainer 2026-09-08: `Modify` leaves the
      cursor at the end of the child's diff on purpose, because the common case is to keep
      going from there. A caller that wants the child's stopping frame loads it (what
      `ScattershotThread` does, since blocks are keyed by that frame), and a caller that wants
      to roll back runs `Execute` and applies the returned diff later. Written into
      ARCHITECTURE.md; the TODOs that proposed changing `Modify` are gone.
- [x] **3.2 Encapsulation.** Done 2026-09-15 in three stages, each on the maintainer's
      decisions. `ScriptFriend` is retired: `Script` befriends `TopLevelScript` directly.
      `startSaveHandle`, `TopLevelScript::_m64` and `resource` are private. The slot manager
      is private to `Resource`, and a slot is reached only through `SaveState`, `LoadState`,
      `DisposeState` and `HasState`. Tests and benchmarks whose subject is the slot manager
      reach it through `PerfAccess`. The start save is `SaveStart(frame)`, `LoadStart()` and
      `InitialFrame()` on `Resource`. The access contract of hard rule 9 is in place.
      `ReadState("symbol")` is the one way a script sees game memory, and the 203 reads in
      33 files that went through `resource->addr()` now go through it. `ExportSave` hands a
      script's state to a run on another resource. Five public methods without callers stay
      as escape hatches. What the contract still lacks is Phase 5's, with the hacks (the
      maintainer, 2026-09-15): reads typed by symbol, their const-ness, a guard against
      invalid access, and the write side, `HackMemory`.
      [Detail](docs/roadmap/3.2-encapsulation.md).
- [x] **3.3 PyramidUpdate drift test.** `test_libsm64_pyramid.cpp` imports `PyramidUpdateMem` from
      the DLL before each of 240 frames (Mario walks to the pyramid's centre, then it settles;
      91 frames move the normal), advances both, and requires the normal to match
      bit-for-bit. Passes with max |diff| = 0 on MSVC and clang-cl (2026-09-07), which is also
      the bit-exactness test for the FP flags in docs/compilers.md. 2026-09-08: also max
      |diff| = 0 with GCC 15 and Clang 21 on Linux against bitfs-sbb's JP `.so`, and on
      Windows against bitfs-sbb's 2026 JP DLL (3.4, docs/libsm64.md). Learned on the way:
      terrain objects update before the player, so the pyramid reads Mario's previous-frame
      position (ARCHITECTURE.md).
- [x] **3.4 Linux parity.** Done 2026-09-13. The `ubuntu-26.04-gcc` and `ubuntu-26.04-clang`
      jobs pass the libsm64 test group, `dllcheck` with a zero-byte leak scan, the dry run
      and the Tier C count gates against the `.so` unlocked from the secret (2.1). The Linux
      save path is the same `dirty` mode as on Windows (2.3). `fixed` is refused on the
      `.so`, whose sections are smaller than the slices. One difference from the Windows
      results was found and resolved. The CI-sized Tier D search took another path on Linux,
      because scattershot's block hash and RNG went through `std::hash<std::byte>`, which
      libstdc++ and MSVC's library implement differently. With the framework's own
      `HashByte` the Linux search reaches the DLL's exact counts, and one
      `perf/baselines/tierd-ci.json` serves every job (docs/compilers.md; docs/libsm64.md,
      "Linux"). The `.so` needs glibc 2.43, which is why these jobs run on Ubuntu 26.04.
      *Done when:* the DLL-free tests run on Linux CI and the Linux `LibSm64` path passes
      the smoke test against a Linux libsm64 build.
      [Detail](docs/roadmap/3.4-linux-parity.md).
- [x] **3.5 Savestate memory budget.** Done 2026-09-14. The 8 GB cap was per resource, so
      16 threads could address 128 GB. Now `SlotBudget` in `SlotBudget.hpp` is a process-wide
      budget and its balance: a resource subtracts its limit from the balance when it is
      created (the one argument of `Resource`'s constructor; `LibSm64Config::savestateBudgetBytes`,
      16 MB for `PyramidUpdate`, 64 MB for the mock), or throws if the balance is too low,
      and adds it back when it dies. Whether it uses the memory does not matter. Nothing on
      the save or load path changed; no script and no run touches a resource for it. The
      application sets the budget: the pipeline from `resources.savestateBudgetMB` (default
      8192, what one thread alone was allowed before), giving each thread's game resource
      an equal share less the 16 MB a script's `PyramidUpdate` takes per thread. The
      maintainer's framing (2026-09-14): an application-wide budget and balance across all
      active resources, each subtracting its configured limit in full, and nothing more;
      not a scattershot setting, and not usage accounting. What the pipeline holds, from
      the slot line 3.6 added: at most 3 savestates per thread with the cost model off and
      25 to 27 with it on (35 to 38 MB of `fixed` slices), zero evictions in every run, so
      no count changed at the default; the checks are in docs/performance-changelog.md.
- [x] **3.6 Unify timing instrumentation.** Done 2026-09-13. `Resource::work`
      (`ResourceWork`, docs/performance.md "Existing instrumentation") holds the counts,
      their rdtsc cycles and the slot manager's high-water marks, pool reuses and evictions;
      every duration is rdtsc cycles, `ExecuteAdhocBase` included (it alone had recorded
      milliseconds through `std::chrono`, and the cheaper clock reads on the empty ad-hoc
      row as -15%); the Tier C benchmarks and `bitfs-turn` read the struct instead of
      copying fields, and the stage summary prints the slot line. Every gated count
      identical; the delta table is in docs/performance-changelog.md.
- [x] **3.7 Remove known non-zero-cost spots**, each gated by the suite. Done from
      2026-09-07 to 2026-09-14; nothing of the item remains. `LibSm64` caches the pointers
      that `setInputs()` needs. `LevelStack` replaced the six per-level `unordered_map`s in
      `Script`, with its containers made on first use and reset in place. `GetMetrics`
      compares a per-type tag in place of a `dynamic_cast` and returns a reference. A
      `SlotHandle` move that copied the slot id was fixed: because of it, every save a child
      handed to its parent on `Modify` was erased and replayed later. `LibSm64::addr` keeps
      a table of the names it has resolved. `FrameMap` and `FrameSet` (`tasfw/FrameMap.hpp`)
      hold the movie's frames and the five per-level containers in place of `std::map`. That
      design was presented under hard rule 10 and accepted on its numbers: an empty child
      script went from 408 to 197 ns and from 11 allocations to 2, and the two Tier D runs
      were 4.1% and 2.9% faster with every count identical. Virtual dispatch on `Resource`
      was measured at 0.02% of a run's samples and left as it is. The numbers are in
      docs/performance-changelog.md.
      [Detail](docs/roadmap/3.7-non-zero-cost-spots.md).
- [x] **3.8 Hotspot investigations.** Done 2026-09-14. The ask was to work through the
      "known hotspots" list in docs/performance.md, measurement first, with the Tier C and D
      delta table. `bitfs-turn`'s stage summary now prints a `CPU time` line, and a sampled
      profile of the Tier D workloads and the Tier C family gave the rest. On the throughput
      run the resource takes 76% of the CPU, and 95% of the frame advances are replays. Done
      from the list that day: the framework's allocations and map nodes per sandbox and per
      frame (3.7, `FrameMap`); `addr` per call (3.7); the metric scripts' status objects,
      now `std::array`s; the movement-option weights, now `initializer_list`s with the
      options a bit vector (the `dr` stage's wall time fell 14%); and the barriers of
      `Deterministic` mode, replaced by tickets served in order (`QueueThreadById`). With
      the tickets the deterministic Tier D run went from 112 to 92 s, and its counts changed
      once. The Tier D rows carry `overheadPct`, gated at 2 points. The `PyramidUpdateMem`
      import and `CalculateOscillations` were measured at under 0.02% of the `dr` stage and
      closed. Block decoding went to 4.3, and deterministic mode with piped-in solutions to
      3.14. The list in docs/performance.md has the numbers.
      [Detail](docs/roadmap/3.8-hotspot-investigations.md).
- [x] **3.9 Pool savestate buffers.** Done 2026-09-07: `SlotManager` keeps erased and evicted
      states in a bounded pool (32) that the next `CreateSlot` reuses, so a save into a
      recycled state is one copy. `dllcheck`: full save 1561 -> 191 us against a 222 us load,
      lightweight 285 -> 50 us against 53 us. Pooled memory counts toward the slot budget.
      Gated by the Tier B `SaveErase`/`Load` benchmarks (docs/performance-changelog.md).

- [x] **3.10 Make the compare concepts actually constrain.** Done 2026-09-13. The concepts in
      `ScriptCompareHelper.hpp` were `requires { std::same_as<...>; }` blocks, which check
      that the expression is well-formed and never that it holds: a comparator, terminator or
      parameter generator that could not be called at all was rejected, but any return type
      passed; and `AdhocCompareScript` there and `constructible_from_tuple` in
      `SharedLib.hpp` (`Concepts.hpp` now), which unpacked the tuple with `std::apply` around a lambda whose
      `static_assert` a requires-expression never instantiates, accepted every tuple and
      made a non-tuple a hard error inside `std::tuple_size`. Each is now a constraint on the
      call's result type, the two tuple ones through a partial specialization for
      `std::tuple<Ts...>`, so a wrong callable or tuple leaves no viable overload at the call
      site (docs/compilers.md, "A concept-id as a requirement expression is always
      satisfied"). No caller changed: every BitFS script passes generic lambdas of the right
      shape. `test_script_compare.cpp` pins it with static_asserts on each concept and on
      the `Compare` and `CompareAdhoc` calls themselves, and holds the first runtime tests
      of the family on the mock resource. `-Wno-missing-requires` is gone from
      `add_optimization_flags`, so GCC's warning is live again. Verified as the "Done when"
      asks with MSVC, clang-cl, GCC 13 and 15 and Clang 17 and 21, warnings as errors;
      compile-time only, so the machine code is the same instruction for instruction
      (docs/performance-changelog.md).
- [x] **3.11 Pluggable savestate policy.** Closed 2026-09-14: analysed and moved to Phase 5
      ("A savestate policy the run chooses", where the design discussion is recorded); nothing
      of it remains in this phase. The item as first
      written was wrong on one point, corrected by the maintainer: the policy is the
      scenario's, not the resource's. What stood on its own was done instead. The
      `shouldLoad` branch that never fired was a regression: `Load` and the revert path
      both compared the found save's frame with the target when the branch was written
      (2022-03-22), `Load` was corrected to compare with the cursor on 2022-04-09, and the
      2022-06-14 refactor that folded `Load` into the revert path kept the wrong one, which
      `LongLoad` copied in August 2022. Fixed 2026-09-13 in both; the counts and times are
      in docs/performance-changelog.md. The other weakness noted here, every scattershot
      pellet starting with empty frame counters, is ownership, not a bug: a pellet's
      counters belong to its ad-hoc level and die with it, so only a different policy can
      change what a rewound stretch costs. The counters and timings became one struct
      (3.6) and the budget is 3.5.

- [x] **3.12 Sixteen-thread hang under CPU pinning.** Found 2026-09-12, fixed 2026-09-13.
      With the `^BM_LibSm64Scaling` family pinned to the performance cores, 1 launch in 10
      hung at the 16-thread `FrameAdvance` row. The cause was in the savestate. The game
      DLL's mingw-w64 runtime keeps a critical section in the last page of `.bss`, and the
      Windows loader runs the DLL's TLS callback on every exiting thread of the process. A
      `dirty` or `full` load on one thread restored that page while another thread was
      inside the callback, and so reset the lock while that thread held it. `LibSm64` now
      leaves the C runtime's bytes out of every savestate: `LibSm64KnownGameBytes` bounds
      the game's bytes of each section for each known build, derived by
      `scripts/dll_game_bytes.py` (docs/libsm64.md, "The game's bytes"). `fixed`, the
      pipeline's mode, never reached those bytes. A test in `test_libsm64_savemodes.cpp`
      requires a load to leave that critical section alone. The gate was 100 pinned launches
      with none hung. That is a weak control, since the build before the fix did not hang
      that day either; the crash dump and the test are what show the fix. `perf.ps1` keeps
      the scaling family and the throughput run unpinned, by choice.
      [Detail](docs/roadmap/3.12-sixteen-thread-hang.md).
- [x] **3.13 Scattershot on the mock resource.** Done 2026-09-14: `test_scattershot_mock.cpp`
      runs a `ScattershotThread` on `MockResource` (a four-byte bin of frame offset and a
      checksum byte, a movement that writes one random-stick frame, the cost model off so
      every count is exact) in well under a second, and pins what only the CI-sized Tier D
      pinned before: a seed reproduces its search, shots, scripts, blocks, solutions and the
      resource's work alike, single-threaded and on two, three and four threads in deterministic mode, and
      another seed does not; a limit of one slot evicts and replays without changing the
      search; and a bin that is not a function of state (it counts its own calls) fails the
      base-block validation of 4.5 and is counted, with the diagnostics' `error.m64`
      written. The thread reads the run's totals through `PerfAccess` in its `assertion()`.
      Found on the way: the 4.5 diagnostic sized its `error.m64` from the last frame of the
      total diff, undefined when the failing base block is the root with nothing applied;
      guarded. Identified 2026-09-14 when 3.5 went in with the pipeline-config test, the
      slot tests and the Tier D slot line as its only checks.
- [x] **3.14 Deterministic mode with piped-in input solutions.** Done 2026-09-14 (branch
      `queue-fixes`). Found the same day (3.8): the `dr` stage's second pass, which starts
      from the solutions its first pass piped in, differed between two runs of one binary
      in deterministic mode (8,334 and 7,788 scripts on the same seed) and, under CPU
      contention, hung with every thread spinning in `WaitForTurn` for a turn passed to a
      ticket no thread takes, while a first pass with no inputs reproduced to the last
      count. `Initialize` handed the input solutions out through a shared index, so which
      thread applied which input was timing order, and an input count that is not a
      multiple of the thread count left the threads with different queue-call counts and
      their later calls pairing across that boundary. Now the inputs go out in rounds
      keyed on the thread id: in round r thread i applies input r * threads + i when there
      is one and makes its queue call either way, so every thread makes the same number of
      calls (the shared index and its critical section are gone). Verified: the dr stage's
      second pass reproduces run to run and between a Release and a RelWithDebInfo build
      (1,004 blocks, 15,047 scripts), the mock test pins piped-in runs on three threads
      with two inputs and on two threads with three, and the no-input workloads keep their
      counts (the CI-sized Tier D). The counts of a stage with inputs change once, as they
      must: the dr scratch stage's first pass went from 9 to 148 solutions. A day of
      chasing a "build-dependent" divergence on the way was a stale binary: `test.ps1`
      builds only the tests target, so `bitfs-turn.exe` stays at whatever `build.ps1` last
      made (AGENTS.md, "Build and run").

- [x] **3.15 The ticket wait spins on libomp.** Done 2026-09-14 (#94).
      Seen in the clang-cl perf suite: the deterministic Tier D run's wall time fell 40%
      against the pre-branch binaries while its process cycles rose 57%, where the MSVC
      run's cycles fell with its wall time; `WaitForTurn` (3.8) spun until its ticket came
      up, and libomp's barriers had slept after their spin budget where vcomp's spun.
      `WaitForTurn` now spins for `SpinBudget` (4,096) pauses and then waits on the turn
      counter (`std::atomic::wait`), which `PassTurn` notifies after its store. Measured
      on both runtimes (docs/performance-changelog.md): cycles -59% (MSVC) and -5%
      (clang-cl) against the references where the spin read -29% and +57%, CPU outside the
      resource 24% where it was 56%, wall within 2% (MSVC) and 5% (clang-cl) of the spin
      version and 28 to 35% under the references, counts unchanged; a four-times-larger
      budget bought 1.5 s of wall for 22% more CPU and was not taken.

- [x] **3.16 `BM_M64_Save_10k` is 20% slower on clang-cl since the FrameMap commit.** Done
      2026-09-14 (#94). Seen in the clang-cl perf suite (1.4 to 1.7 ms;
      MSVC's build of the row went the other way, 2.1 to 1.8 ms) and bisected to 0fb3aaf,
      the sorted-vector containers of 3.7, with its parent still fast. An xperf profile of
      the benchmark on both builds (clang-cl, Release codegen with symbols) named it: a
      third of the samples in `FrameMap<uint64_t, Inputs>::operator[]`, a call per lookup
      that clang-cl does not inline into `M64::save`'s loop (four lookups per frame), where
      the map's lookups had been inlined and MSVC inlines both. `M64::save` walks the sorted
      frames once instead: 0.8 ms on both compilers (clang-cl -41% and MSVC -61% against
      their pre-branch references). Three rewrites of the loop had "changed nothing" the
      same day because they were measured with `perf.ps1 -NoBuild` after `test.ps1`, which
      builds only the tests: the perf binary was the old one every time (AGENTS.md, "Build
      and run").

- [x] **3.17 Agent instructions for TASing with the framework.** Done 2026-09-15:
      [docs/tasing.md](docs/tasing.md), the how-to, and the maintainer's rules as a section
      of AGENTS.md, "TASing with the framework", which points to it. The maintainer asked
      for it on 2026-09-14, so that Phase 4 starts from an agreed way of working: which tool
      to reach for (an ad-hoc attempt, a script class, a metric script, a scattershot
      stage), how a goal becomes a script and a run, how a result is checked, and which hard
      rules matter while TASing. The page also says that there is no general-purpose script
      runner: a new script runs as a stage type, a test, a benchmark, a tool or an
      executable of its own. The maintainer's clarifications of 2026-09-16 are written in.
      Writing the page found 4.15 and 4.9.
      *Done when:* the guidelines exist and an agent given the repository and them can
      create, run and check a new script without further instruction. The first half holds;
      the second is borne out, or not, by the first Phase 4 script written from the page
      alone.
      [Detail](docs/roadmap/3.17-tasing-instructions.md).
- [x] **3.18 Perf baselines on the Visual Studio 2026 toolset.** Done 2026-09-15. With
      Visual Studio 2026 installed, `scripts\build.ps1` (vswhere, latest install) builds with
      its MSVC 19.51 and clang-cl 22; `perf\baselines\tyler-desktop*` and the references
      under `perf\reference\` were 19.44's and clang-cl 19's, against which 19.51 read most
      of the Script family 14 to 35% slower (3.19 found why and closed most of it) and the
      throughput Tier D 12% faster. Both baselines and both references are re-saved from
      the 3.19 code on the new toolset (`-SaveBaseline`, then `-Compiler clang`). While
      they were stale, a change was measured against master built with the same toolset
      and passed with `-Reference`, as 3.2's and 3.19's tables were; that remains the way
      to measure across a toolset change (docs/performance.md). The uncached `GetInputs`
      rows had proved placement-sensitive beyond the gate on 19.51 (master with one
      unrelated benchmark appended read them 15 to 28% over master's own binary, the
      counters showing byte-identical code retiring the same instructions, mispredicts and
      misses in more cycles); with 3.19 the same probe moves them 1 to 6%, so they need no
      rule of their own (docs/performance-changelog.md).
- [x] **3.19 The input walk's front-end cost.** Found and fixed 2026-09-15 while
      root-causing 3.2's perf rows (docs/performance-changelog.md). On MSVC 19.51
      `LevelStack::operator[]` was not inlined into `Script::GetInputsMetadata`, a call per
      container per level, twelve per uncached lookup at depth 1 and 22% of the loop's
      samples: the compiler had inlined the cold `Grow()` into the accessor, a function
      with one call site whatever its size, and then the accessor nowhere (19.44 had not;
      docs/compilers.md). `Grow()` is `TAS_FW_NOINLINE` and the accessor, 23
      instructions, inlines everywhere again. And the walk returned its 40-byte
      `InputsMetadata` by copying a local it assembled after the parent's answer, its
      several returns defeating MSVC's named return value optimization, 34% of the walk's
      samples on that copy: the recursion now writes into the caller's object
      (`GetInputsMetadata(frame, metadata)`), the by-value form being that object built in
      the return slot. Both behind unchanged interfaces, no behavior change, the engine
      tests unchanged and green on both compilers. MSVC 19.51 against master on the same
      toolset: the Script family 8 to 33% faster, every count identical, Tier D flat;
      against the 19.44 baseline the uncached `GetInputs` rows read +3.3%, -3.9% and
      -18.5% and `Execute_ChildOneFrame` -25.8%, with `AdvanceFrameWrite` and
      `AdvanceFrameRead` still +6 to +7% (the toolset's remainder). clang-cl 22: depth 16
      -18.3%, the rest within noise. The accessor's inlining was verified in MSVC's
      disassembly and clang's by measurement; GCC runs only in CI, whose Tier C gate is
      counts. The placement sensitivity went with the cause (3.18).
- [x] **3.20 Core file layout.** Done 2026-09-15 on the maintainer's decisions, with no
      functional change, in three commits so that the history survives. The multi-class
      headers of tasfw-core were split into one header per concept, each with its `.t.hpp`
      where it has definitions. Every class then got one member order, and the `.t.hpp`
      files follow their header's order (AGENTS.md, "Conventions"). The compare family's 32
      entry points became `Script.compare.hpp`, a member include of `Script` (the
      maintainer's choice over a base class). `<tasfw/Script.hpp>` stays a script's one
      include. tasfw-scattershot got the same treatment the same day: `Scattershot.hpp`
      keeps the search and pulls in the thread and the builders at its bottom. Verified on
      MSVC 19.51, clang-cl 22 and GCC 14, with the tests unchanged and the perf suite flat
      (docs/performance-changelog.md).
      [Detail](docs/roadmap/3.20-core-file-layout.md).

## Phase 4: the squish-cancel brute forcer

Goal: finish the thing the framework was built for.

- [x] **4.1 Re-enable the disabled stages.** Done 2026-09-08: `Pyramid.cpp` and `Surface.cpp`
      restored from `69792ad` into `tasfw-core/src/decomp` (plus a `free` for the surfaces
      `get_surfaces` mallocs per call), so the downhill-angle scripts link again;
      `dr-approach`, `dr-recover` (`phase`: `attempt-dr` / `c-up-trick`) and
      `pyramid-osc-approach` are stage types, and the dive-recover chain is in `config.json`
      after `osc-final`. Verified to link and run a few shots from a config; whether the
      chain finds anything is unknown (it never ran to completion in `main.cpp` either), so
      the stage descriptions say "unverified" until a real run says otherwise.
- [x] **4.2 Persist search state.** Assessed and closed 2026-09-19, not built. The ask was
      to serialize blocks and segments so a multi-hour run can be resumed; solutions already
      persist per stage (1.4), and that is the mechanism that stays: a stage's solutions
      become the next stage's root blocks, `--stage` reruns one stage from its input's file
      and `input` may name any earlier stage, so a search continues as a new stage entry of
      the same type with `input` set to the stopped one, and work is broken up judiciously
      with configurations (the maintainer, 2026-09-19). For the ending's debugging loop
      (2026-10-06) the mechanism gained `start`, a top-level config option and `--start`:
      a full run begins at the stage named, from the files, or at an oscillation pass of
      the `dr` stage, from the roots each pass now writes to
      `<stage>.oscillation<n>.json` as it ends, and fails when the file it needs is missing. What that loses is the non-solution
      blocks. A checkpoint of the table would be small to write (a bin, a fitness and a
      segment per block, a seed and a script count per segment; the index rehashes) but
      tied to one binary and one stage entry, since a segment's seed decodes only by
      rerunning the identical `ApplyMovement`, so an edit to a stage script between save
      and resume turns every decoded block into a validation failure; it could not
      reproduce a deterministic run; and the `dr` stage's passes live in Stages.cpp, so a
      resume would carry the pass and its kept solutions too. The one run it would rescue
      is a stage that dies before its first solution, the tilt stages' shape
      (`maxSolutions` 1, up to a million shots, about ten shots a second at 200 pellets),
      whose fitness climb a restart loses; accepted. What an interruption loses today is
      everything, since solutions are written when the stage returns and nothing handles
      Ctrl+C: a cancellation that exports the solutions found so far is a Phase 5 item.
- [x] **4.3 Faster block decoding.** Assessed and closed 2026-09-19, not built. Each shot
      replays the base block's segment chain from the root, and the ask was a savestate
      cache per block. Decoding is 2.3% of the tilt-target run and at most about 9% of the
      `dr` stage. A model of a per-thread cache (`scripts/decode_cache_model.py`) recovers
      about 4% of one stage for 6 GB of states. Three things stood against it: a state
      cannot move between threads, a cached state arrives without its metrics, and the cache
      would need a new `Script` member (hard rule 10). The replay cost that matters more is
      the evaluation to the pyramid's equilibrium after every tilt-target script, a
      stage-script change that is not scheduled.
      [Detail](docs/roadmap/4.3-block-decoding.md).
- [x] **4.4 Analysis.** Done 2026-09-19: the R script became `analysis/visualizer.py`, a
      live viewer of a run's CSV. The maintainer asked for live updates in a lightweight app
      that starts itself, a tab per run, and no compute taken from the brute forcer. The
      search's side is a `Visualization` given to a builder's `Visualize()`. When the CSV
      opens, the run writes the viewer's parameters beside it and launches the viewer,
      detached; nothing is on a hot path. The pipeline takes a top-level `visualizer` and a
      `visualize` block per stage. A tab has a filter panel over every CSV column. Its
      categorical columns are declared in that block, never inferred (the maintainer,
      2026-10-03). Later asks of the maintainer are built as well: text values in
      categorical columns (2026-10-06); counts and ranges that follow the filter (2026-10-13
      and 2026-10-17, the ranges changed 2026-12-07); an equal scale, and one redraw after a
      resize (2026-12-04); since 2026-12-07, a zoom that is kept while Autoscale is
      unticked; and, since 2026-12-08, the arrows' length set in each window, in both
      viewers, with every arrow ending in a head whose tip is at Mario's position and
      which is a third of its arrow, so it never hides the arrow's length, and
      Arrows buttons in each window that draw Mario's facing and forward speed, at start,
      or his velocity over the ground; and the panel's columns in groups that open and
      close. Since 2026-12-09 both plots show the level from above, x across and z down.
      Since 2026-12-12 a head always points along its arrow's direction, and a negative
      speed's shaft comes out of the head's tip. Since 2026-12-15 no head is too small to
      see, so a state that moves slowly or not at all shows on the plot. CI renders a sample headless with `--once`. docs/viewers.md is the
      spec, and README.md ("The viewer") lists the columns each stage writes.
      [Detail](docs/roadmap/4.4-analysis-viewer.md).

- [x] **4.5 Base-block validation failures.** Done 2026-09-08. `ValidateBaseBlock` found
      state-bin mismatches on about 2% of shots (5 to 9 per 400-shot deterministic
      `tilt-target` run, single- and multi-threaded, lightweight and full saves, at different
      shots from run to run). Root cause, found by bisecting with the new
      `resources.costModel` switch (0 failures without automatic savestates, 8 with, same
      seed): `Script::Revert` moved every save of a reverted child into the parent's bank when
      none of them was synced, and a later backwards load from a level whose diff started
      after such a save restored a state made with reverted inputs (ARCHITECTURE.md,
      "Savestate ownership"). Dated 2022-06-18. Automatic savestates made it visible because
      they fill child banks; explicit saves alone rarely hit the pattern. Fixed in `Revert`
      and pinned by a mock-resource test. Verified on the three 400-shot deterministic runs
      (1 and 4 threads, lightweight and full saves): zero failures, at a wall-time cost
      recorded in docs/performance.md, since the old speed came partly from loading wrong
      saves instead of replaying. The Tier D deterministic run (1.3) does not exist yet;
      when it does, it asserts zero validation failures. Kept from the investigation: the
      failure counter and hex bins, the re-decode diagnostic that tells "decoding is not
      deterministic" from "the recording is wrong", `dllcheck --leak-scan`,
      `scripts/dll_symbols.py`, and the camera and controller coverage checks in
      `dllcheck --save-mode fixed`.

### After the makeover: the three squish-cancel goals

Once the BitFS squish-cancel brute forcer is running end to end again, the shorter-term
goals are (status as stated by the maintainer, 2026-09-08):

- [ ] **4.6 Enumerate every corner.** A brute forcer that enumerates the squish cancel and
      fast bully battery possibilities on all 16 pyramid corners, not just the one the
      pipeline targets. Taken up 2026-09-21 on the maintainer's word: either pyramid (slots
      84 and 83), any of its four corners and either edge (`uscx`, `uscz`), with a first
      oscillation that lines up quickly for each. Built: the `dr` stage takes the corner and
      the pyramid as settings (`quadrant`, `platform`). The fixer rests Mario in the corner
      asked for, and only on a normal that keeps the adjusted remainder error through the
      oscillations (`StepsReversibly`). The first oscillation begins with a leg from the
      rest (`FirstLeg_1f`), and the leads steer every oscillation (`LeadRun_1f`). What fixed
      the first oscillation was its exemption from the uphill-turnaround rule (2026-10-04):
      its pass then filled its cap in 16 of 16 runs. The fixer rests in all four corners of
      slot 84, and a case of `bitfs-turn --test` asks each corner for 200 first oscillations
      within 2,000 shots. The sweep over the hand-over's cells came here from 4.12 when it
      closed (2026-11-22). A setup has at most about 2,300 cells of the normal. Since
      2026-11-23 `oneCell` holds a run's hand-overs to one cell, the first whose difference
      is `minCrossingAxisDiff` or more. Since 2026-12-08 `bitfs-turn` makes a sweep over
      the tilt and the axis difference (the config's `sweep`; README.md, "Sweeps"): the
      whole pipeline once for each pair, each run a process with its own folder, config
      and log, published like any run. A run whose final oscillation could hand over only
      under the lava is skipped (`skipUnderLava`): the tilt and the difference give the
      crossing's normal, and with it the height of its equilibrium point. That height is
      why `dr-final` found nothing from the tilt 0.653 up in the first official sweep.
      Since 2026-12-15 the block names its range as tilts, `minTilt` to `maxTilt`, both
      included, so a sweep can be one tilt alone, and a run's window is 0.01 to either
      side of its tilt.
      *Open:* slot 83, the other pyramid, needs its own way in, and the stages other than
      `dr` still read slot 84 when this was written. For the sweep: the first one by an
      official build, started 2026-12-08, to be checked once it has ended (which runs
      gave solutions, and that every ending is in the store); the lava check's margin,
      since `dr-final` handed over nothing where the point was 2.7 or less above the
      lava, and the committed 20 skips only from 20 under; what it does not vary yet (the
      seed, and the settings 4.12 left unmeasured: the moves' weights,
      `maxOscillations`, the rest's tilt, the speed rule); picking up a stopped sweep; a
      second try of a refused publish; the viewer's tabs in a long sweep; the squish
      cancels by approach in its table; what the window around the tilt changes for the
      targeted crossing's aim and for a fixer named in `windows`, which was not measured.
      And whether the error pair within a cell changes whether a squish cancel happens
      there.
      [Detail](docs/roadmap/4.6-enumerate-every-corner.md).
- [ ] **4.7 A solutions database.** Store the squish cancels with numerical data about each,
      queryable and filterable. Taken up 2026-12-03 on the maintainer's word: a cloud store
      shared with a few named people, every run published with its seed and commit, only
      from a binary whose checksum is its commit's, and the movie of any row fetchable. The
      design and the maintainer's decisions are in
      [docs/solutions-database.md](docs/solutions-database.md). Its five pull requests are
      built: the run manifest, `bitfs-turn --export-row` and `scripts/sc_db.py`; the
      database viewer (`analysis/db_viewer.py`); the official build with the rerun; the
      store on Cloudflare R2 with `mirror`, `retract` and `merge`; and the bully pushes
      (4.31). So is what came after them: the viewer's launcher and store window, one copy
      of each squish cancel, the pipeline's own `publish`, Mario's velocity over the
      ground, no second copy of a published run, `sc_db.py fetch`, and since 2026-12-12 the
      viewer's filter on the runs' config settings, which a mirror takes too, and a folder
      for each answer on the track platform inside each setup's, with `sc_db.py migrate`,
      which moved the store on R2 into those folders on 2026-12-12, and copies whose
      answers differ kept as two, and the viewer's partition section, which filters by
      pyramid, corner, squish edge and track platform from the start, and the key for R2 in a file
      of the user's, no longer in environment variables, with Key… in the viewer's store
      window to save it there once R2 takes it. Since 2026-12-13 the store has macros
      for the pyramid on a frame near the squish, which the viewer filters on. Since
      2026-12-16 `leaveFirstPerson` is a corrected flag: one rule in `sc_db.py` corrects
      its values wherever a row is read, and a merge writes them into the files, as the
      merge on R2 did that day at the maintainer's go. Since
      2026-12-09, by the maintainer's workflow, a mirror holds the squish cancels that pass
      a filter and is brought up to date only when asked, from the viewer or with
      `sc_db.py mirror`, reading only the store's files with runs it has not checked; a
      publish goes to the store alone; and each Run of the viewer reads the store as it is.
      *Open:* the check of a reader's key, which comes last; a publish to R2 since that
      move; the rest of the week's test of
      R2; tests in CI for `sc_db.py` and the viewer; a mirror's sync after the merge that
      ran on R2 on 2026-12-16, the first with the plan of 2026-12-09; the viewer's movies,
      each of which opens the store again (making movies
      has to be fast, the maintainer, 2026-12-09); `publish`'s refusal that takes any
      failure of git for a missing commit;
      `scripts/ending_coverage.py` on a published run; a band of push angles that goes
      round from 32767 to -32768, which the panel cannot filter; the panel's ranges under
      a wide filter, the maintainer's to decide; the duplicate check read from a mirror of
      a whole setup; the agent's choices in the partition section, in copying from the
      viewer's table and in the Pyramid on a frame group, and that group's cost, over R2 and in the plot's query, which
      works its filters out on every row; a plain message from the
      commands, as the key window gives, for a wrong `accountId` in the key file; and
      Linux, where none of it has run. The file
      has the rest under the "Open:" of each part.
      [Detail](docs/roadmap/4.7-solutions-database.md).
- [ ] **4.8 Fine-tuned targeting.** A squish-cancel brute forcer that hits floating-point
      precise target values from a sufficiently close starting movie. Taken up 2026-09-21,
      the first of the Phase 4 items; the maintainer judged the old `tilt-target` chain
      flaky and inefficient. Built in its place: `BitFsAreFixer`, the `are-fixer` stage type
      and the config's `are-fix` stage, the pipeline's first, with its cases in `bitfs-turn
      --test`. Mario comes to rest on the pyramid by the movie's own dive recover. Since
      2026-10-05 the fixer sets one axis at a time: the rest sets the adjusted remainder
      error on x, the turn out of a short run from the rest sets it on z (`SolvedRest`,
      `SearchTurn`), and Mario is handed over running. `tolerance` 0 asks for an exact
      match, and validation refuses a target that no rest can hold (`LeastError`): an eighth
      of the possible error pairs step reversibly, so exactness depends on the target's
      float, not on search effort. On the config's targets both axes are exact in 98,549
      frame advances. The regime case of `bitfs-turn --test` holds what the fixer reaches:
      since 2026-12-07 (4.43), every corner at the tilt floors 0.4, 0.5 and 0.6, exact and
      within 100 ULPs, on both movies.
      *Open:* the item lists no step still to build and has no "Done when". Its known
      limits: with two fine frames an exact match is found in corners 3 and 4 only, and the
      fixer has been run on the 24 target pairs nearest the config's only.
      [Detail](docs/roadmap/4.8-fine-tuned-targeting.md).
- [ ] **4.9 Defects in the stage scripts.** Found 2026-09-15 writing 3.17; docs/tasing.md
      lists them as not to copy. Two left with their scripts on 2026-10-05, when the ending
      stage (4.11) replaced `osc-final`, `dr-approach` and `dr-recover`:
      `Scattershot_BitfsDrRecover::IsSolution` read its previous state from the current
      frame, so its C-up phase's `ACT_DECELERATING` check compared a frame with itself, and
      `Scattershot_BitfsDrApproach` offered a C-up move its `ApplyMovement` never
      dispatched (that header's C-up trick also drew its yaw without adding the range's
      lower bound). `CustomMoves::REWIND` is checked by `Scattershot_BitfsDr::ApplyMovement`
      and offered by no `SelectMovementOptions`. `BitFsPyramidOscillation_TurnThenRunDownhill.cpp:150` reseeds
      the fine sweep's uphill half from the coarse midpoint (`midHau`) rather than the
      coarse winner (`midHau2`), which may or may not be intended. Neither is fixed here:
      each changes what a stage searches, so each needs that stage's counts before and after.
      Tier C is untouched either way: since 2026-09-21 it runs on frozen copies of the
      scripts (`tasfw-perf/workloads/`). Found 2026-09-21 building 4.8:
      `Scattershot_BitfsDr::Pbd` and `BitFsScApproach_AttemptDr` expect `ACT_DIVE_SLIDE` on
      the frame after the dive's B press, but a dive from a run is airborne for about ten
      frames first (the game gives it 20 of vertical speed), so neither move ever applies;
      `Pbd` has weight 0 in every phase anyway.
- [x] **4.10 The viewer's cost, gated.** Done 2026-09-19. Nothing measured the viewer while
      it followed a live run, and that is the cost the maintainer cares about: no compute
      taken from the brute forcer. The viewer has a headless follow mode
      (`TASFW_VISUALIZER_HEADLESS=1`), and the perf suite runs both Tier D workloads a
      second time with the viewer following them. It gates four things: the viewer's CPU at
      10% of one core over the run (the maintainer's choice), its longest redraw at one
      second, the run's wall time against the plain run, and every count of the
      deterministic workload (docs/performance.md, "Tier D"). Measured that evening: the
      viewer took 1.7% of one core on the deterministic workload and 4.1% to 5.5% on the
      throughput one, and the counts were identical. The window shows its own CPU over the
      last 30 seconds beside its refresh rate.
      [Detail](docs/roadmap/4.10-viewer-cost.md).
- [ ] **4.11 The ending.** Taken up 2026-10-05 on the maintainer's word: the earlier stages
      target an ARE and build the oscillations reliably, and the ending is to explore the
      full space of valid squish-cancel scenarios, not optimize one. Built as one stage,
      `sc-ending` (`Scattershot_BitfsScEnding`, `BitfsScEndingMetrics`). A solution is a
      frame after the departure on which the squish probe succeeds: a bully hacked beside
      Mario pushes him and the squish is cancelled. The stage has the top face as the game
      places it (`Face`, `CatchPlacements`), an air model (`AirStep`), a time budget, and
      the rule that a landing after the departure ends the lineage unless it is on a NUT
      spot. The first squish cancels came on 2026-10-11, by the brake. The dive recover is
      three moves (`Dive`, `Rollout`, `Landing`). On 2026-11-23, with `LEAVE_SLOW` and the
      hover in `FALL_TO_CATCH` built and `landingBand` off in the committed config, it
      reached a squish cancel from 9 to 17 lineages a run. Since 2026-12-15 `landingBand`
      is the share of dive recovers that must keep the band, 0 to 1, and 0 in the
      committed config. The other moves, each weighted in
      the config's `moves`, are `LEAVE_ALONG`, `STRAIN_BACK`, `WAIT_FOR_TILT`,
      `PUNCH_CANCEL`, `AIR_DIVE`, `NUT_STOP`, `NUT_LAND` and `CUP_DECEL`, the C-up move.
      Since 2026-12-09 that move gives Mario first person. Before that it never did: the
      camera was zoomed out, and the press only zoomed it in. Since 2026-12-16 it searches
      the C-up NUT spot trick (the glossary), and a solution's `leaveFirstPerson` says that
      Mario left by that trick, not that he left in first person (4.55).
      What a run finds depends on the hand-over: on the setup measured, the normal's z at
      the crossing at 0.488 or more, a crossing at 30 or more, and a probed downhill run
      that reaches 37. The fall's search and the later work on the ending, with the
      numbers of today's runs, are under 4.27.
      *Open:* a hand-over with the tilt, the z and the speed together (4.6, 4.12); the catch
      under a steep side, which three catches in four miss by a step or less: the steepness
      judged as the game judges it, and the plan's last steep tilt (`CatchAcross`) taken
      with all three components of the normal as they will stand at the catch;
      `NUT_STOP`, built again or taken out: its search finds no NUT spot, and since
      2026-12-16 it keeps the two drops from one that come on its own frames, which
      few calls have (the detail, "The NUT spot moves, counted"; the landings after the
      departure are 4.56); and a line in the
      ending's log that gives the frames of tilt its hand-overs have left. The file has
      smaller points under its earlier "Open" and "Not verified" paragraphs.
      [Detail](docs/roadmap/4.11-the-ending.md).

- [x] **4.12 The hand-over's lag: speed against a normal further back.** Opened 2026-10-07
      on the maintainer's word: the oscillation stage selects for speed at the crossing,
      where the squish cancel is usually better served by a normal further behind Mario,
      which gives him time to cross the platform to the squish spot. Closed 2026-11-22 on
      the maintainer's word: the lag is a setting to sweep, not a question the stage has to
      answer. `minCrossingAxisDiff` sets how far the normal is behind Mario at a crossing
      and the tilt windows set the tilt, and the sweep of 4.6 varies both. The bar below is
      met at the committed settings: a margin of 0.3, and 40 to 121 squish cancels in
      500,000 shots of the ending. Built on the way: the two oscillation stages, `dr` and
      `dr-final`; a pass's solution is the crossing, ranked by the probed downhill run
      (`downhillPeak`); the settings `speedRule`, `speedGates`, `minOscillations`,
      `firstCrossingDirection`, `maxExitXzSum` and `lastKeepTop`; and the moves
      `ProbeRun_1f`, `RunUpAxis_1f`, `FaceDownSlope_1f` and `KeepFacing_1f`.
      `TargetCrossing` is in the code at weight 0. The full 0.01 steps stay (the maintainer,
      2026-11-21). The turnaround that is uphill throughout went to 4.26.
      *Open:* for the day the uscz setup comes back, its `dr-final` window at 0.67 to 0.69
      with the new weights, or the old weights.
      *Done when:* the stage hands the ending roots at the regime's tilt with the normal
      behind Mario by a stated margin, the example's 0.2 or more, and the ending's run from
      them reaches the squish spot.
      [Detail](docs/roadmap/4.12-hand-over-lag.md).
- [x] **4.13 A BitFS resource: the pyramid corner of the game reimplemented from the
      decomp.** Opened 2026-10-11 on the maintainer's word: a resource that runs only what
      the squish-cancel search needs of the game (Mario's physics, the lava, the two
      pyramids, the track platform), so that a stage runs on it or on `LibSm64`. Every
      condition below was met by 2026-10-12. `BitfsCorner` holds the decomp's own structs
      and serves the game's symbols. It and `LibSm64` are kinds of `Sm64Resource` over one
      state type, `Sm64Mem`, so a script is the same on either. Its frame is the decomp's
      own text, and its four objects are optional (`BitfsCornerObjects`). The parity harness
      (`test_libsm64_parity.cpp`) finds it exact against the game over a million fuzz frames
      a case and over the solution movies. A frame takes 1.82 us against the game's 14.5 to
      15 and a save 0.7 us against 42.7; the `dr` stage is the same search about five times
      faster. A stage names its resource in the config, and a corner solution is replayed on
      the game before it counts. Later work is in 4.22 (the pause), 4.28 (the track platform
      moves), 4.17, 4.18 and 4.44.
      *Open:* whether the pipeline may cut the game to the corner's objects before the start
      save, a rule 1 question for the maintainer.
      *Done when:* the harness is exact over its fuzz and the solution corpus; every stage
      runs on either resource from the config; a Tier D run on the resource reports its
      delta table and work counts beside `LibSm64`'s; every solution the resource finds
      reproduces on the DLL; `PyramidUpdate` and `tasfw-core/src/decomp` are gone.
      [Detail](docs/roadmap/4.13-bitfs-resource.md).
- [ ] **4.14 The block cap ends the process, not the run.** Found 2026-10-08: `UpsertBlock`
      throws "Block cap reached" at `MaxBlocks` from inside the threads' parallel region, so
      the exception is never caught, `std::terminate` ends the process with 0xC0000409, and
      nothing is written: no solutions file, no summary, the stage's log ending mid-line
      after a loop's statistics. ARCHITECTURE.md and docs/tasing.md say the run stops at
      the cap, which is the intent; the ending stage hits it at about 970,000 blocks in
      every run that gets going (4.11), so its 50,000-shot runs have never finished. Fix:
      the cap ends the search as the shot and solution caps do, the blocks found so far
      kept and the solutions written, with a line saying the cap was hit; a bug fix behind
      an unchanged interface in tasfw-scattershot (the documented behavior), with a case in
      `test_scattershot_mock.cpp` that reaches a small cap, and the suite's delta table
      (rule 8). Until then a stage that may reach the cap needs `maxBlocks` raised or its
      shots cut: the committed config's cap is 10,000,000 since 2026-10-12, about 1 GB of
      blocks with their segments, the cap's behavior unchanged (the maintainer's choice).
- [ ] **4.15 The bare scattershot builder does not compile when used.** Found 2026-09-15
      writing 3.17. `ScattershotBuilder::ConfigureMetricScript` (ScattershotBuilder.hpp)
      calls `std::make_shared` without its template argument, and the same class's
      `PipeFrom` names a return type without the metric-script parameters it constructs
      with. Both are members of a class template no caller instantiates: every committed
      stage calls `ImportResourcePerThread` first, and the import and config builders
      override both members correctly, so the bare order has never been compiled and a
      stage written in the other order fails to build with an error deep in the header.
      Fix: the two forms the derived builders use, and a case in `test_scattershot_mock.cpp`
      that builds a search in the bare order. A bug fix behind an unchanged interface
      (hard rule 10 does not apply); the suite's delta table is still owed (rule 8), and
      docs/tasing.md drops its note on the order once it holds.
- [ ] **4.16 The scaling family's efficiency gate trips on unchanged code.** Seen
      2026-10-11 while measuring the slot manager change (docs/performance-changelog.md):
      `^BM_LibSm64Scaling` is gated on efficiency, the rate at n threads over the rate at
      one thread, within 5 points of the reference at 2, 4 and 8 threads. Two runs of the
      same binaries, minutes apart, tripped it on different rows each time (`SaveErase` at 8
      threads by 5.1 points, then `FrameAdvance` at 2 and 4 by 6.3 and 5.1), while every
      per-thread time stayed within 3% of the reference: the one-thread row that divides
      every other moves by a few percent between runs, and the family is unpinned by
      design. Fix: measure the run-to-run spread of the ratio over, say, ten runs of one
      binary and set the tolerance from it, or gate these rows on the per-thread time
      against the reference (which the compare already has) and report the efficiency
      without gating it, as the 16-thread rows are. A `scripts/perf_compare.py` change
      with docs/performance.md's "Gate" paragraph following.
- [ ] **4.17 A load to a frame before the start save overflows the stack.** Found
      2026-10-12 running the tilt-target stage on the corner: the corner was imported at
      the stage's start frame, the stage rewinds ten frames before it
      (`TiltTargetShot`, `LongLoad(_initialFrame - 10)`), and the framework, finding no
      save at or before that frame, recursed until the stack ran out (a 0xC00000FD exit,
      no message, the crash dump's one frame repeated). On the game it never shows: a
      resource played from frame 0 has its start save there, and any frame of the movie
      is reachable. The pipeline avoids it by importing the corner `lead` frames early
      (README.md, "Configuration"), but the framework should refuse such a frame with a
      message naming it and the start save's frame, in `Script::LongLoad` or the save
      lookup under it (`GetLatestSave`), with a case in `test_script_*.cpp` on the mock
      resource. A `tasfw-core` change: the maintainer's call first (rule 10).
- [x] **4.18 A forced CSV row is written with the CSV off.** The bug of 4.37, found first,
      on 2026-10-12. 4.37 has what is known of it.
- [ ] **4.19 Tier C on the corner.** Since the `PyramidUpdate` stand-in was removed (4.13,
      2026-10-12), the downhill look-ahead is a frame of a child script on the resource
      the script runs on. The frozen Tier C workload `PyramidOscillation` is the old
      oscillation script, which asks for that look-ahead every frame, so on the game the
      row is now mostly game frames: 188,621 frame advances an iteration where it had
      42,923, 2.9 s where it had 0.68 (docs/performance-changelog.md), so a change in the
      framework shows less in it than before. The pipeline's own stages ask rarely and were not
      moved. The rows are meant to measure the framework, so the fix is a corner variant
      of the Tier C workloads (the corner imported from the game at the anchor, as the
      Tier B corner rows do), the game rows kept beside it or retired once the corner
      rows are baselined; the frozen copies run on `Sm64Resource` already, so this is
      `bench_framework.cpp` and a baseline, no script change.
- [ ] **4.20 The first oscillation's yield with the exact look-ahead.** Since 2026-10-12
      `GetMinimumDownhillWalkingAngle` answers with the game's own floor normal one frame
      on. With that exact answer the every-corner case of `bitfs-turn --test` found fewer
      first-oscillation solutions within its 2,000 shots than with the `PyramidUpdate`
      stand-in. A facing 64 units inside the downhill range (`DownhillMargin`) made no
      difference beyond one run's spread (2026-10-13). Since #110 the case fails its bar of
      200 in one corner, and which change lowered the counts is not established. Which
      corner fails follows the fixer's hand-over, not the corner. On the committed config
      every corner is under the bar (2026-12-07): the case takes the fixer's tilt floor from
      the config, 0.63 since 2026-12-01, and the first oscillation finds fewer the higher
      the hand-over's tilt.
      *Open:* measure the seed-6 dr stage with the margin, and the pyramid's own normal
      after the frame; find the change before #110 that lowered the counts; run corners 2 to
      4 with the floor at 0.5; then name the floor in the case's measured setup
      (`MeasuredFixerSetup` in `Tests.cpp`) or let the bar follow the floor.
      *Done when:* the yields are measured with a margin inside the range (and with the
      pyramid's own normal after the frame, the other exact reading) on the same seeds, and
      the better rule is in the script with its numbers in docs/performance-changelog.md, or
      the exact answer is kept with the reason written down.
      [Detail](docs/roadmap/4.20-first-oscillation-yield.md).
- [x] **4.21 The dr stage's rewind under mixed tilts.** Done 2026-10-12, the maintainer's
      decision. The rewind is what an oscillation stage does when one of its passes finds
      nothing. It used to hand on only the carried roots of the nearest earlier pass that
      crosses the right way. Solutions at the exit tilt in other passes, or in the part of a
      pool that the hand-over dropped, were lost, and a run could end with no solutions. Now
      every pass writes its whole pool beside its pass file
      (`<stage>.oscillation<n>.pool.json`). A pass that finds nothing hands on every
      solution that meets the exit rules, from the pool of every earlier pass that crosses
      the right way (README.md, "Configuration"). Whether a solution is eligible depends on
      the solution: the exit tilt `minXzSum` and the step parity. The direction is the
      pass's. The rules applied are those of the run that rewinds.
      [Detail](docs/roadmap/4.21-rewind-under-mixed-tilts.md).

- [x] **4.22 The corner resource and the pause.** Done 2026-10-12, on the maintainer's word.
      On the corner resource a pause did nothing. In the game, START freezes the level and
      the camera for three frames. The pause-buffered dive recover is made of those frames,
      so on the corner no rollout landed. Built: the play mode and the pause menu's state in
      `BitfsCornerMem::Globals`, the pause entry and `play_mode_paused` in
      `BitfsCornerGame`, and the pause menu as a pinned copy of the decomp
      (`decomp/ingame_menu.inc`). The menu's exit from the course and its camera options are
      refusals. The parity harness's fuzz presses a pause on one frame in fifty. The corner
      is exact against the game over a million frames with 37,522 START presses, and again
      with the bully on Mario. The ending's dive recover then lands on the corner (4.11).
      [Detail](docs/roadmap/4.22-corner-and-pause.md).
- [ ] **4.23 The replay check on the game takes time.** Found 2026-10-13 timing the dr
      stage's rewind. A corner stage's check plays every solution on the game and on a
      corner before it counts (`VerifyOnGame`), on one copy of each. Played one solution
      after another from the start frame, it took 668.4 s on an ending that kept 100,000
      squish cancels, where the search took 352 s. Since 2026-12-04 a stage can turn it
      off, `"replayOnGame": false` (the maintainer); the committed config leaves it on.
      Since 2026-12-08 the check plays the solutions' inputs as a tree: a frame that
      several solutions play alike is played once, and the check goes back, by a load,
      only to where they part. On 37,928 squish cancels of one run it took 6.6 s where
      the old check took 290 s, and every reading was the same as the old check's. The
      check saves at those points itself: with the framework's saves alone it took 19 to
      35% longer on the game, with the cost model on.
      The Tier D corner row counts the check's run on a corner, which now makes 2 more
      saves, 5 fewer frame advances and 2 fewer loads; the maintainer chose to re-baseline
      it, and it was (2026-12-08). *Left:* the check is to be measured on a whole ending.
      The first plan, the check split across copies of the game, would now gain little.
      *Done when* a whole ending's check is measured.
      [Detail](docs/roadmap/4.23-replay-check.md).
- [x] **4.24 A row forced into the CSV while the CSV is off prints a write error.** The bug
      of 4.37, found again on 2026-11-20. 4.37 has what is known of it.
- [ ] **4.25 `--start` at the final oscillation stage runs it from a leg.** Found
      2026-11-22 measuring the hand-over's tilt (4.11). The `dr-final` stage takes the
      `dr` stage's crossings and adds one oscillation to each. Started with
      `--start dr-final`, it does not: it treats the crossings as rests, runs a leg from
      them, finds nothing within seconds ("the leg found 0 solution(s)") and the pipeline
      stops. The cause is in `Stages.cpp`. A stage continues its input's lineages only
      when the run's start stage is another stage, so that `--start <stage>:<n>` can read
      the stage's own pass files instead. With no pass given the start pass is 0, and
      pass 0 is the leg. `--start dr-final:6` does not work either: it asks for
      `dr-final.oscillation5.json`, a pass file that stage never writes, since its first
      pass is the oscillation after the input's. `--stage dr-final` followed by
      `--stage ending` continues the crossings as a full run does, and so does
      `--start dr`. Still to do: `--start` at such a stage with no pass begins at the
      oscillation after the input's, with a case beside the stage's others in
      `Tests.cpp`; the README ("Running the pipeline") says today that the first stage run
      reads its input from the file its input stage wrote, which is what this stage should
      then do.
- [x] **4.26 A turnaround that is uphill throughout.** Done 2026-11-22. Carried over from
      4.12 when it closed. The maintainer, 2026-11-21: a turnaround must be uphill, so that
      it takes speed as fast as the game allows, 4.9 a frame while Mario faces uphill
      against 3.1 while he faces downhill. The stage's rule had not held: it read only the
      one frame before the state it checked, and the turnaround's move plays the whole
      turnaround. Built: the metric script's field `turnaroundUphill`, which says whether
      the frame before the turnaround ran uphill and every frame Mario has slowed on since
      did too. The stage refuses a state in a turnaround where the field is false, and the
      draw offers a later oscillation's turnaround only after a frame that ran uphill. The
      first oscillation stays free of the rule (4.6). The margin on the facing that the item
      had planned was not built. On the pipeline, 629 of the `dr` stage's 16,000 solutions
      came from a turnaround with a downhill frame before the change and none after, with
      the same hand-overs and the same work. A case of `bitfs-turn --test` holds the rule
      ("a turnaround is uphill on every frame Mario slows on"). Not run: GCC locally, the
      ending, the every-corner case of `bitfs-turn --test` and the perf suite.
      [Detail](docs/roadmap/4.26-uphill-turnaround.md).
- [ ] **4.27 What the squish cancels cover.** Taken up 2026-11-23 on the maintainer's word:
      the ending is to reach a wide range of the states a squish cancel is possible from,
      and runs of the same compute are to give much the same result.
      `scripts/ending_coverage.py` measures what a run covers. It was little, and the cause
      is the tilt: nearly every squish cancel comes on the last frame on which the side
      under the squish edge is still steep, so only the quickest leaves and falls fit.
      Built: the dive recover's aim and dive distance for both edges; one route for both
      edges, with `targetEdge` and the target normal named once at the config's top level;
      the slide to the edge (`DIVE_SLIDE`, `SLIDE`); a rule that drops falls that cannot be
      squished in time (`FallInTime`); the air model's carry and ceiling made the game's;
      the fall searched in the air model (`FALL_TO_CATCH`, `FallSearch`, 2026-11-30), which
      took a run of 500,000 shots from 125 to 218 squish cancels to 11,148 to 22,719; and
      the dive in the fall searched with it (2026-12-06), with the slow leave along the edge
      (`LEAVE_ALONG`) and a departure's falls held by the metric script (`SearchFall`), so
      that no script keeps state between pellets (hard rule 3). The dive gives a full-size
      run 36% more lineages for 38% more search time.
      *Open:* the +x edge (uscz) has not been run with the searched fall or the dive, and
      the slide finds nothing there; the dive recover's numbers from before the air model's
      fix are to be measured again; holding the falls in the metric script costs 24% more
      CPU time than the form the maintainer ruled out, and three ways to get part of it back
      were assessed, none built; whether to refuse a departure that has no fall, and to
      allow for two hover frames in the falls' rule, each the maintainer's; a solution
      says whether its fall dived (`squishAction`), but not on which frame; why one run
      finds four times what another finds; the air model's floor search, which tests the
      top's two triangles in the other order from the game's, a difference only on the
      line the two triangles share; and a frame of tilt to spare, which only the hand-over
      gives (4.6).
      The file lists the rest under "Open" and its two "Still open" lists.
      [Detail](docs/roadmap/4.27-squish-cancel-coverage.md).
- [ ] **4.28 The track platform started.** Taken up 2026-11-24 on the maintainer's word: the
      pipeline's movie crossed the BitFS track platform without starting it, and the setup
      is wanted with it started. Done: the track movie, `movies/bitfs-pyramid-track-jp.m64`,
      made by `trackstart`, which `config.json` names since 2026-11-24; and the first
      oscillation from its hand-over, which a `legExitSpeed` of 27.5 had left too few
      frames. Since 2026-12-06 the corner moves the platform, the same as the game over a
      million fuzz frames a case, and `trackPlatform` is among the config's `objects`. The
      rule that kept the stages 50 units from the platform's wall (`trackPlatformClearance`)
      was removed that day. In its place a squish cancel says whether Mario touched the
      platform after he started it, from the corner's record of his collision checks
      (`trackPlatformContactIndex`), and where the platform was: `trackPlatformContact` and
      `trackPlatformIndex`, also columns of the solutions database. On the committed setup
      no squish cancel touches it. The threshold of index 100 for a contact and the rule's
      removal from the fixer are the agent's readings.
      *Open:* a row stores the flag, not the index of the last contact; duplicates are
      judged without the two values; a stage with `probeFrames` over 1 needs the bully's
      checks recorded too; the stage's CSV and `scripts/ending_coverage.py` have neither
      value; nothing checks the corner against the US game, and there is no US track movie.
      The file has them under "Still open".
      [Detail](docs/roadmap/4.28-track-platform.md).
- [ ] **4.29 A hand-over that already runs at the leg's speed gives the first oscillation
      two states to start from.** Found 2026-11-24 (4.28). The fixer hands Mario over
      running, 5 or 6 frames after the rest. Taken 6 frames after it he already has the
      17.5 of speed at which the leg ends, so the leg is over on its first frame. The
      leg's pass then finds two solutions and fires all its shots looking for more
      (20,000 in the committed config, about a second on 16 threads), and the first
      oscillation starts from those two states, where a leg of a frame or two hands it
      1,000. It still comes: 912 to 981 solutions in 20,000 shots from the pyramid
      movie's hand-over, and 1,000, 356 and 247 within 4,000 from the three such
      hand-overs of 4.28's test case. But it takes more shots. From the one hand-over
      both were measured on, 1,000 first oscillations took 6,760 to 10,764 shots from
      two states (`legExitSpeed` 16) and 2,534 to 5,019 from a pool (17.5). And from
      the pyramid movie's hand-over the two states' first oscillations cross nearer the
      middle of the chord, which costs the second oscillation's pass two to three times
      its shots (docs/performance-changelog.md, 2026-11-24). The every-corner case's
      corner 1 has the same two. Done when: the first oscillation's yield from such a
      hand-over is measured against a leg made to last a frame or two (or a pool made
      some other way from the hand-over), and the better one is in the script with its
      numbers.
- [x] **4.30 The squish probe tried only part of the pushes the game allows.** Found
      2026-11-28 on the maintainer's question, fixed 2026-11-29. A bully knocks Mario back
      only from within 63 units and sets him 115 from its centre, so a push is over 52 units
      and at most 115. The probe tried three pushes of 57.5 to 80.5 units, each in one
      direction, and a run rejected squishes that a shorter push cancels, all near the low
      end of the squish edge. `CatchPlacements` now offers 26 pushes from 52.1 to 114.9
      units, each in five directions, and the probe plays them shortest first and stops at
      the first that cancels the squish (`PushRange` reads the two radii from the objects).
      A parity case checks the 63 units. A run finds about as many squish cancels as before,
      36 to 86, and a few more lineages; the dive recover has 24 squish cancels in seven
      runs, where the four runs before had none. The maintainer's two decisions that came
      with it, to track the squish cancels that only one push gives and to record the range
      of pushes, went to 4.31. Not verified: a GCC build and the other edge (`"targetEdge":
      "z"`).
      [Detail](docs/roadmap/4.30-probe-pushes.md).
- [x] **4.31 How much room a squish cancel leaves the bully.** Done 2026-12-04, with the
      solutions database's fifth pull request (4.7). It came from the maintainer's two
      decisions on 4.30 (2026-11-29): a squish cancel counts when only one push within a
      unit gives it, but such squish cancels are to be tracked, and a solution is to record
      the range of pushes that cancel its squish. After an ending's search the pipeline
      plays every placement of the bully on the frame before each squish
      (`BitfsScEndingPushes`), on the stage's own resource. Each solution then lists the
      pushes that cancel its squish, by their numbers in the table of pushes, with
      `pushShortest` and `pushLongest`. The search's probe stays as it is, and the stage's
      CSV gets none of it for now (the maintainer, 2026-12-03). `scripts/ending_coverage.py`
      counts a run's squish cancels by their pushes. On an ending of 100,000 squish cancels
      each has 31.4 pushes on average, from 1 to 88, and 9,880 have every push within a unit
      of the shortest.
      *Done when:* a solution carries the pushes that cancel its squish, as played in the
      game (the shortest and the longest distance, and the directions at them), and
      `scripts/ending_coverage.py` counts a run's squish cancels by it.
      [Detail](docs/roadmap/4.31-bully-room.md).
- [ ] **4.32 Most falls are caught too near the low end of the squish edge for any
      push.** Found 2026-11-28 (4.30). A push moves Mario at least 52 units toward the
      low end of the squish edge and has to land him on the top. In 4.30's run, 14,769
      of the 15,466 catch frames under a steep side were under 48 units from that end.
      By approach, under 52 units from it: the dive recover 12,087 of 12,089, the slide
      to the edge 2,809 of 3,199, the brake 24 of 178. The reason is the route. The
      final run comes along the -x edge into corner 4, and corner 4 is the low end of
      the +z edge, so Mario arrives at the end the catch has to be away from. The aim
      and the window rule know the edge's height and not this room: `LeastEdgeHeight`
      asks that the top stand over 100 where the shortest push lands him, as if the
      edge went on past its end. On the committed setup the edge still stands about
      125 at its low end, so the height never refuses a state there. Pruning near the
      corner was studied once on another setup and dropped at 0.4% (4.11); there the
      edge fell under 100 before its end, here the end comes first. Not assessed:
      whether an aim and a window rule that ask for the 52 units bring more falls into
      the catch window, or only refuse the ones that miss it. Done when: measured, the
      share of a run's falls that can still get 52 units from the end when they leave,
      and a run with the aim's low end at that room against one without, by squish
      cancels and lineages per approach, the dive recover's first.
- [ ] **4.33 The boost and the crouch slide.** Built 2026-11-30 on the maintainer's word: a
      dive recover taken early for its speed, so that the brake's approach is faster, and
      the crouch slide as an option after such a landing. The ending has the moves
      `BOOST_DIVE` and `CROUCH_SLIDE` and, since 2026-12-01, `SECOND_DIVE`, a second dive
      recover after a boost (the weights `boost`, `crouchSlide` and `secondDive` under the
      config's `moves`). Its CSV has a `Move` column, and `Approach` names the boost. On the
      committed setup none of the three finds a squish cancel, and the boost is off in the
      committed config. With it on, a run of 250,000 shots has about a third of the
      lineages. A boost lands 38 to 120 units inside the squish edge, most boosted runs
      leave over another edge or too fast, and the flight flattens the tilt along the squish
      edge. The second dive recover is never taken. The crouch slide from the plain run was
      tried and not kept. Two cases of `bitfs-turn --test` pin the mechanics.
      *Open:* no test runs the boost's dive or the naming of a boosted frame; the second
      dive recover's own frames have never been played; GCC, the +x edge and a hand-over
      with room for a boost were not run; whether a run straight at the squish edge brings
      the brake there sooner was not assessed.
      *Done when:* the maintainer has decided whether the moves stay (the boost, the crouch
      slide and the second dive recover), and either a setup on which a boost lands with
      room has been run with them, or the item is closed on the measurements it has.
      [Detail](docs/roadmap/4.33-boost-and-crouch-slide.md).
- [ ] **4.34 The run off along the edge.** Taken up 2026-12-01 on the maintainer's question:
      one squish cancel of the maintainer's run lay about 7 units further in from the squish
      edge than every other that far up it. The question was what caused it and how to get
      more there. It came off a run off along the edge: Mario left at 21 of speed, facing
      56.5 degrees up the edge, and was squished a frame sooner, with a frame of tilt to
      spare. Built: `PARALLEL` holds its stick for one to six frames, and the move `RUN_OFF`
      (`moves.runOff`) searches the leave, on the maintainer's decision of that day. From a
      run within 150 units of the squish edge it plays 18 leaves in the game and keeps one
      whose fall has a catch; `FALL_TO_CATCH` is the only move offered after it. Such a
      leave has the approach `RUN_OFF`. `CeilingStop` in the CSV and `ceilingStop` in a
      solution mark a fall that a side face stopped, the other kind asked for. A run of
      500,000 shots then has 450 to 480 squish cancels near the outlier, of both kinds,
      where it had 2 to 55. The search took 18% longer when built. Tests:
      `test_bitfs_ending_geometry.cpp`, `bitfs-turn --test`.
      *Open:* which leaves give a ceiling stop with a frame of tilt to spare; what the fall
      after every run off costs when drawn less often; `maxLeaveSpeed` at 13, the
      maintainer's; a rule on the tilt that would spare a third of the failed calls. The
      file lists the rest under "Open".
      *Done when:* the maintainer has looked at both kinds in a run of his own, and the open
      points are decided or have items of their own.
      [Detail](docs/roadmap/4.34-run-off-along-the-edge.md).

- [x] **4.35 A stage that continues another judges its roots by the tilt they had before
      it.** Found 2026-12-01 in the maintainer's run of that day: `dr-final` made no block.
      Its roots were at a lower tilt than their lineages had had earlier, and two of its
      tilt rules, the climb rule and the floor below the rest, compared each state with what
      its lineage did before the stage began. Done that day and the next, on the
      maintainer's decisions. The committed `dr-final` has the window rule in the floors'
      place: on every frame a tilt below the window floor (`startXzSum`) may not go down,
      and a tilt at or above it may not go below it. The rule compares a frame with the
      frame before it and with the floor, never with what the lineage did earlier. A stage
      chooses with `tiltRule` in `normalSpecs`: `"floors"`, which a stage without the
      setting has and `dr` keeps (the maintainer, 2026-12-02), or `"window"`. `tiltGate`,
      the setting of the first step, is gone. Two fixes came with it: the floor below the
      rest allows 0.001 under it, and an oscillation stage's rewind reads only the stage's
      own pass files. Tests: `test_bitfs_dr_rules.cpp` and a case of `bitfs-turn --test`.
      Not run: GCC, the long cases of `bitfs-turn --test` other than those the file names, a
      whole pipeline run and the perf suite.
      *Done when:* `dr-final` makes blocks from hand-overs whose tilt is below the fixer's
      rest, under the form of the two rules the maintainer chooses, with a test. Met
      2026-12-01, and met again under the window rule that replaced the two.
      [Detail](docs/roadmap/4.35-roots-judged-by-earlier-tilt.md).

- [ ] **4.36 What the stages before `dr-final` can change about its hand-overs.** Assessed
      2026-12-01 on the maintainer's question: with `dr-final`'s settings fixed, can the
      settings of the stages before it give faster hand-overs? Not faster than the working
      config of that evening already had. Its fastest hand-over crosses at 36.0, and no
      setting of `dr` or of the fixer gave more. Nothing was built and no setting was
      changed. What counts is how many tilt steps `dr` hands over below `dr-final`'s window.
      One step below, as the working config had it, gives the fastest crossings and the only
      ones at 35.5 or more. At `dr-final`'s own tilt or a step above it the fastest is 34.2
      to 35.1, and two steps below gives next to nothing. `dr`'s `minCrossingAxisDiff`
      changes only how many crossings `dr`'s own passes find. Its oscillations past the
      sixth, its speed rule and the fixer's tilt do not change the hand-overs. In the ending
      a frame is worth 1.5 to 2 of crossing speed. Since no setting gives more, the
      maintainer turned to new moves (4.38, 4.39).
      *Open:* the maintainer's: `minCrossingAxisDiff` in `dr` at 0.25 or 0.30, whether `dr`
      runs 6 oscillations, and whether a hand-over of both kinds of root is wanted. Not
      done: the ending from more than two hand-over sets, any window of `dr-final` but the
      working one, the +x edge.
      *Done when:* the maintainer has decided the first two.
      [Detail](docs/roadmap/4.36-dr-final-hand-overs.md).

- [x] **4.37 A search with `csvSamplePeriod` 0 tried to write its forced rows.** Found
      three times running the ending with the CSV off: 2026-10-12 (4.18), 2026-11-20
      (4.24) and 2026-12-01. Fixed 2026-12-09. With the period at 0 no CSV was opened, but
      a row the script forced into it (`ForceAddToCsv`; the ending forces its departures,
      catches, squish cancels and dive recover rows) still went to the export
      (`ScattershotThread::AddCsvRow`). Each such row was tried five times and printed
      nine lines, "Error writing to CSV row -1: 6" and "Retrying CSV row -1" (6 is the
      stream's failbit and badbit). In a sweep's run on 2026-12-09 that was 3.3 million
      lines, 95 MB of the run's `log.txt`, in the ending's first 169,000 shots. The
      results were not affected. The export now returns at once when no CSV is open,
      before it asks the script whether to force a row. The same day the maintainer
      decided what each value of the period means: below 0 no CSV, 0 a CSV of the forced
      rows alone, and a period n every nth new block and the forced rows. A config without
      the key has no CSV. Since then the framework's `CsvSamplePeriod` is a signed number,
      and the plain Tier D configs have -1. A case in `test_scattershot_mock.cpp` runs one
      search at each of the three: below 0, no row is asked for or written; at 0, the file
      has every forced row and no sampled one; above 0, it has the sampled rows too. The
      blocks, frame advances, saves and loads are the same in all three. The suite's
      numbers are in docs/performance-changelog.md. A failed write to an open CSV is 4.48.

- [ ] **4.38 The running loop.** Built and measured 2026-12-02, on the maintainer's idea:
      reverse at the end of the run out by running a loop, which keeps part of Mario's
      speed, where a turnaround stops him. The move is `RunningLoop` in
      `Scattershot_BitfsDr`, with a climb up the slope before the loop, added the same day.
      Its weight is the stage's `moves.runningLoop`, 0 in the committed config, and at 0 the
      move is never drawn. A case of `bitfs-turn --test` holds what the game does on the
      move's frames. On this setup the loop gives no hand-over: all 846 hand-overs of the 16
      `dr-final` runs that drew it came from a turnaround, and no loop was followed by a
      crossing. A loop fits on the platform only when it begins early in the oscillation,
      and it is then over seven or more frames before the crossing is due. After a 3-frame
      brake it is also no faster than a turnaround over the same frames. Other values of
      `minCrossingAxisDiff` on both stages and five tilt windows did not change that. On
      2026-12-02 the maintainer kept the move for now, to try other settings with it.
      *Open:* whether the move stays in the code, off, as the boost does (4.33), or comes
      out; that is the maintainer's to decide. The file lists what was not run under "Not
      done", among them the `dr` stage with the climb, a deterministic pair of runs with the
      weight at 0, GCC and the +x edge.
      *Done when:* the maintainer has decided whether the move stays.
      [Detail](docs/roadmap/4.38-running-loop.md).

- [ ] **4.39 The dive recover turn.** Built and measured 2026-12-02, on the maintainer's
      second idea for a new move: reverse on the run out with a pause-buffered dive recover
      up the slope and a quickturn, in the turnaround's place. The move is `DiveRecoverTurn`
      in `Scattershot_BitfsDr`. Its weight is the stage's `moves.diveRecover`, 0 in the
      committed config; a deterministic pair of runs showed that a weight of 0 changes no
      count. A case of `bitfs-turn --test` holds what the game does. Its crossings are at 37
      to 39 where a turnaround's are at 33 to 36, with less tilt across the squish edge and
      5 to 9 movie frames later. A stage needs three things for it: a window floor
      (`startXzSum`) under the turn's dip, an exit cell three or more tilt steps under the
      roots, and from slower roots a weight on the probe's run (`probeRun`). Until a fix of
      the same day the ending's metric script took the turn for the ending's own approach
      and found next to nothing from such hand-overs. The fix is one rule in
      `BitfsScEndingMetrics::CalculatePhase`, held by a test. With it the ending found 6,305
      to 20,372 squish cancels a run from dive recover hand-overs, by all four approaches.
      *Open:* the maintainer's: whether the move stays in the code, off; whether the turn's
      own frames are left out of the window rule (4.35), so that the window floor can stay;
      and where `dr-final`'s exit cell lies under the roots when the move is on. The file
      lists what was not run under "Not done".
      *Done when:* the maintainer has decided whether the move stays.
      [Detail](docs/roadmap/4.39-dive-recover-turn.md).

- [ ] **4.40 The workflows use actions made for Node.js 20.** Found 2026-12-04 in the
      warnings GitHub attached to the official build's first run and to PR CI's jobs.
      GitHub has deprecated Node.js 20 for actions. It runs such an action on Node.js 24
      instead, and adds a warning to every job that uses one. In `build.yml` these are
      `actions/cache@v4` and `ilammy/msvc-dev-cmd@v1`. `official-build.yml` has those
      two, and `actions/upload-artifact@v4` and `actions/download-artifact@v4` besides.
      Every job passes with them. Not done: move each to a version made for Node.js 24,
      where one exists.

      Done when: a run of each workflow has no Node.js 20 warning.

- [ ] **4.41 A save row of the perf suite takes two different times on one binary.** Found
      2026-12-07 (4.28). `BM_BitfsCorner_SaveErase` took 0.68 us in one launch and 0.89 us
      in another, on the same binary, and the gate flagged it. The cause is the heap, not
      the corner. Every save allocates two small nodes, and what they cost depends on how
      many blocks of that size the process has live. Any save row of that shape can differ
      by 30% between two launches. There are two fixes, either or both. The suite can
      measure such a row at a few counts of held nodes and report the fastest. Or the slot
      manager can keep the two index nodes in its pool, so that a save allocates nothing: a
      measured optimization in `tasfw-core` behind an unchanged interface, with the suite's
      delta table.
      *Done when:* the corner's `SaveErase` row has no slow state left. Launched with a
      padding environment variable of every size from 0 to 64 characters, in steps of 8, it
      takes the same time each time, within the spread between its repetitions
      (docs/performance.md, "Noise control", has how that is launched).
      [Detail](docs/roadmap/4.41-save-row-two-times.md).

- [ ] **4.42 A whole save of the perf baselines.** Since 2026-12-07 a full perf run
      reports two regressions on unchanged code and exits non-zero
      (docs/performance.md, "Running the suite"). They are
      `BM_Framework_PyramidOscillation`, about +320% on both compilers (4.19), and
      `BM_Scattershot_UpsertBlock_Redundant`, about +14% on MSVC. Both are measured
      against the reference binaries of 2026-09-15, and a save of one family leaves
      those binaries as they are. A whole `scripts\perf.ps1 -SaveBaseline` on each
      compiler replaces them with the current build's, and both rows are then compared
      with their own code. The track platform's change (4.28) saved only the families it
      moved. A whole save rewrites every baseline file of both compilers, and the
      binaries it keeps are better built from a merged commit than from a change
      still under review.

      Done when: a full run on each compiler, made right after the save, reports no
      regression, and docs/performance.md and the known problem in AGENTS.md no longer
      list the two rows.

- [x] **4.43 Three more cases of `bitfs-turn --test` fail on the committed config.** Found
      2026-12-07, running the cases for the track platform's contact record (4.28): three
      cases of `bitfs-turn --test` failed on the committed config, besides the known
      every-corner case (4.20). Done the same day. The fixer's refusals case named a frame
      of the pyramid movie; it now takes its frame from the stage's start. The fixer's
      regime case showed a fault in the fixer's landing search, which is fixed: the search
      asks for the landing on the x curve nearest the one it has (`NearLanding`), and the
      rest is placed for the turn (`AimForTurn`). On a grid of 168 runs on each movie the
      fixer now solves 156, where it solved 116 on the track movie and 128 on the pyramid
      movie, in about half the frame advances. The case now asks for the whole regime, 29
      sub-cases. The five hand-overs case had its 100 first oscillations set when
      `legExitSpeed` was 17.5; at the config's 22.5 it now asks each hand-over for 20. The
      committed config's hand-over moved with the fixer, to a tilt of 0.678 from 0.658; what
      that costs the first oscillation is 4.45. The 35 cases besides the every-corner one
      pass; that one still fails, for a reason in the config (4.20).
      *Done when:* each of the three passes on the committed config. That is by a fix of the
      case's frame, of the fixer or of the stage, or by an expectation measured again and
      written into the case with its reason. AGENTS.md's known problem then lists only what
      is left.
      [Detail](docs/roadmap/4.43-test-cases-on-committed-config.md).

- [ ] **4.44 Movies that only the pipeline's export made.** Found 2026-12-07, when the
      pipeline's movie export was removed (4.7). A movie is now made from a published squish
      cancel's row, in the database viewer or with `sc_db.py m64`. Three things had their
      movies from the export and have nothing in its place: a squish cancel of a run that is
      not published, a solution of a stage before the ending, and the parity harness's movie
      set under `analysis/m64` (4.13). Since 2026-12-08 that folder holds only the movies of
      one run's ending stage and 14 picked by hand.
      *Done when:* a command writes the movie of solution `n` of any stage's solutions file,
      checked on the game as `--export-row` checks a row where the solution has a squish
      cancel's state; and the docs name the one place the parity harness's movies come from.
      Or the maintainer decides that one of the three is not wanted.
      [Detail](docs/roadmap/4.44-movies-only-the-export-made.md).

- [x] **4.45 The committed config's first oscillation finds a handful of crossings.** Found
      2026-12-07, checking the `dr` stage from the fixer's new hand-over (4.43): on the
      committed config the first oscillation's pass found 0 to 10 crossings in its 20,000
      shots, and a pass that finds none stops the pipeline. Done the same day. The
      maintainer decided before the fifty runs were made: the pass is to find many more
      crossings and must never find none. The cause was in the stage's moves, not in the
      settings. The way back's moves chose each frame by itself, and nearly every crossing
      they reached was too low over the lava for `minEndClearance`. Two changes in
      `Scattershot_BitfsDr`, for the first oscillation only: the run out draws the run up
      the axis (`RunUpAxis_1f`) as often as the lead run, and a new move, the planned
      crossing (`PlanCrossing`), ends the way back. The pass now finds 21 to 66 crossings,
      over 55 runs, and the settings stay as they are. The whole stage takes 127 to 136 s
      where it took 115 to 118 s, and the ending shows no difference.
      *Open:* in other items. From a hand-over at a higher tilt the pass still finds few
      (4.47). The planned crossing on the later oscillations, and why the later passes find
      fewer crossings, are not measured (4.46).
      *Done when:* it is known how often the first oscillation's pass finds nothing on the
      committed config, over fifty runs or more, and the maintainer has decided what follows
      from it: the settings, a retry of the pass, or nothing.
      [Detail](docs/roadmap/4.45-first-oscillation-crossings.md).

- [ ] **4.46 The planned crossing on the later oscillations, and what the later passes make
      of more first crossings.** Found 2026-12-07 with 4.45, which changed the first
      oscillation only. Three things were left unmeasured. First, the later oscillations'
      way back is still made of one-frame moves. How many of a later pass's turnarounds
      reach a crossing, and which rule refuses the crossings they reach, is not known.
      Second, with 4.45 the third to fifth oscillations find fewer crossings than before
      (the fifth 173 to 191 against 236 to 257), and `dr-final` handed over 32 and 29
      against 39 and 37. The likely reason is the speed rule, which now compares with faster
      crossings; that is not measured, and two runs of `dr-final` do not tell its difference
      from the difference between any two runs. Third, the first oscillation's count levels
      off as the shots grow, and whether there are kinds of first crossing the pass still
      does not reach has not been looked at.
      *Done when:* the counts of 4.45 are made on a later pass (turnarounds begun, crossings
      reached, crossings refused by each rule); the planned crossing is either offered on
      the later oscillations, behind a weight and judged by `dr-final`'s hand-overs and the
      ending's squish cancels, or shown to gain nothing there; and the second point is
      settled over ten runs or more of the stage before and after 4.45.
      [Detail](docs/roadmap/4.46-planned-crossing-later-oscillations.md).

- [ ] **4.47 The first oscillation from a hand-over at a higher tilt.** Found 2026-12-07
      with 4.45. With the moves of 4.45 the first oscillation's pass finds 21 to 66
      crossings from the committed hand-over, from the fixer's floor at 0.63. From the
      hand-over of a higher floor it is still close to finding nothing: 0 to 14 crossings at
      0.65, 1 to 4 at 0.67, none at 0.69. The maintainer sweeps the fixer's floor and the
      target normal, and a pass that finds nothing stops a run. The pass reaches thousands
      of crossings there, and two rules refuse them. A crossing in which z reverses first,
      or both axes on one frame, is too low over the lava for `minEndClearance`. A crossing
      in which x reverses first is high enough and under the 17 of `minFirstCrossingSpeed`,
      because the frames that reverse x run uphill. A lower `legExitSpeed` does not cure it.
      A run up the axis whose stick is chosen by the leads gave what the built moves give
      and was not kept.
      *Open:* not tried are other weights for the run out's moves on the first oscillation,
      a planned crossing of more than four frames, and a first oscillation planned back from
      its crossing as a whole. Why the floor 0.65 does so much worse than 0.63 at the same
      tilt is not worked out.
      *Done when:* from the hand-overs of the fixer's floors 0.65 and 0.67 the first
      oscillation finds 20 crossings or more in every run of ten, under the committed rules.
      Or a search of the first oscillation that is not limited to the stage's moves shows
      that no more such crossings exist there, and the maintainer has decided what follows.
      [Detail](docs/roadmap/4.47-first-oscillation-higher-tilt.md).

- [ ] **4.48 A failed write to an open CSV loses the rows before it.** Found 2026-12-09
      with the fix of 4.37, in the loop that tries a row again when it did not write
      (`ScattershotThread::AddCsvRow`). The write errors found so far were all 4.37's, to
      a file that was never opened, so no CSV is known to have lost rows this way. The
      loop has three faults. A retry opens the file again, which empties it, and writes
      the row where the failed one began, so the rows before it are lost. The loop counts
      its tries in a variable of its own, not in the one the check after the loop reads,
      so five failures in a row never stop the export, and every later row is tried five
      times as well. And the stop it is meant to make, `CsvEnabled` false, is written
      under the export's lock (`csvexport`) while the threads read it under another
      (`csvcounters`).
      *Open:* whether a row that fails is tried again at all, or ends the CSV at once.
      *Done when:* a failed write on an open CSV keeps the rows written before it, an
      export that cannot write stops with one message, and a case in
      `test_scattershot_mock.cpp` makes a write fail on an open CSV.

- [ ] **4.49 The overhead gate of the Tier D rows that run on the current build alone.**
      Found 2026-12-09 with 4.37. `TierD_DeterministicViewer` and
      `TierD_DeterministicCorner` run on the current build only, so their `overheadPct`,
      the share of CPU time outside the resource, is gated against the baseline, saved on
      another day. The gate allows 2 points. A full run that day flagged both, 2.2 and 2.5
      points over, and neither flag came from the change. On the viewer row the change
      did the same work as before. The corner row, run four times on master's build and
      four times on the change's, measured 68.9 to 72.0% and 69.3 to 75.5%, with
      identical counts. One build's runs differ by more than the gate. The rows that run
      beside the reference are gated against it in the same session and were within 0.3
      points of it. The corner row runs alone because the reference binaries of
      2026-09-15 cannot read its config. A whole save of the baselines (4.42) makes the
      current build the reference, and that build can.
      *Done when:* five full runs of the suite on unchanged code flag the overhead of
      neither row, and docs/performance.md, "Tier D", says how they are gated.

- [ ] **4.50 Whether the CSV repeats in deterministic mode.** Raised 2026-12-09 by the
      maintainer, who recalls designing the CSV's sampling to repeat in deterministic
      mode. If it did, the CSV not repeating now is a regression. Today it does not
      repeat. All threads share one counter for the sampled rows (`CsvCounter`), and each
      thread adds one to it when it reaches the export. So the order in which the threads
      arrive, which timing decides, chooses the blocks that are sampled. The rows are
      written in that order too. Two deterministic endings of one build sampled
      different blocks on 2026-12-08 (docs/performance-changelog.md, that day's entry on
      the replay check). The export runs after the deterministic queue's turn
      (`ScattershotThread::AddCsvRow`, after `UpsertBlock`). It did so already on
      2025-12-12 (`4db3b23`), before this year's work, when the queue was a set of
      barriers that released every thread at once. The counter dates from 2023-05
      (`34f9db5`) and the deterministic queue from 2023-06 (`0989cd0`): the commits from
      there to `4db3b23` are where to look.
      *Open:* whether the CSV ever repeated, which commit changed that if it did, and
      whether it should: the sampled blocks, the rows' order, or both.
      *Done when:* the history is known and the maintainer has decided. If the CSV is to
      repeat, a case in `test_scattershot_mock.cpp` runs one deterministic search twice
      and compares the two CSVs.

- [x] **4.51 Two searches started in the same second wrote one CSV.** Found 2026-12-09
      by the maintainer, and fixed the same day. A search names its CSV after the second
      it started: `csv_<Unix time in seconds>.csv`, in the run's `runs/` folder
      (`Scattershot::OpenCsv`). Opening a file of that name empties it. The `dr` stage's
      leg takes under a second, so the first oscillation's pass could start in the same
      second, get the same name and empty the leg's CSV. The leg's rows were lost, the
      run's log printed the same `CSV file name:` twice, and the viewer opened two tabs on
      the one file, since the viewer's parameters file is named after the CSV. That
      happened in the first run of each of four sweeps on 2026-12-08 and 2026-12-09. Now
      a search first checks whether a file of its CSV's name exists. If one does, it adds
      `_2`, `_3` and so on to the name, so the two passes write `csv_<second>.csv` and
      `csv_<second>_2.csv`, and the viewer opens a tab on each. A case in
      `test_scattershot_mock.cpp` runs two searches that start in the same second into
      one folder and finds two files, each with its own rows. Without the fix it finds
      one.

- [ ] **4.52 The database viewer as a download.** Raised 2026-12-12 by the maintainer:
      official releases of the database viewer that a user downloads and runs without a
      clone, doing everything the viewer does now, with as little to install and set up
      as possible. Decided (the maintainer, 2026-12-12 and 13): the release has no
      `bitfs-turn` and no game, so it writes every row's movie itself, unchecked, and
      plays no push; a run that stored no inputs needs a clone. The store keeps each
      run's source movie. PyInstaller packs it, and it writes nothing outside its own
      folder. Each reader types their own read-only key into Key…. Every merge to master
      makes a release, for Windows and Linux, not signed; no pack for macOS. It is
      published only when its packs changed (2026-12-14). Built: the movie
      writer with its test in CI on the game, the source movies in the store and the
      refusal of a newer store layout (2026-12-12); the release, its check, its workflow
      and README.md (2026-12-13), released for both systems the same day as
      `db-viewer-e94f349…`; the update (2026-12-14): a look for a newer release at each
      start, Update in the store window, which keeps the `data` folder, Move to the new
      layout for a mirror, and pinned packages, checked on Windows and by the workflow,
      started by hand, on both systems. Left: a Linux pack started on a Linux desktop, a
      reader's key, not made yet, opened in the release, and an update between two real
      releases.
      *Done when:* a release on GitHub starts with nothing installed on Windows and
      Linux, opens the store on R2 with a reader's key and a mirror without one, writes
      movies of rows and leaves nothing outside its folder; it refuses a store layout
      newer than its own; it updates itself to a newer release and keeps its `data`
      folder; a test in CI on the game finds its movies the same, byte for
      byte, as `--export-row`'s; and README.md says how to get and start it.
      [Detail](docs/roadmap/4.52-db-viewer-release.md).

- [ ] **4.53 The snake in the final run.** Raised 2026-12-14 by the maintainer. A snake
      is a final run that first climbs the slope for some frames and then has the room to
      run downhill for longer (the glossary). In the database it is the cause of the two
      groups of squish cancels that lie beyond all the others: the one fall of four
      frames, and 43 dive recover lineages whose rollout keeps the band. By the
      maintainer's rule a cause of a new area is worth building (AGENTS.md, "What this
      project is"), so the ending has a move for it since that day: `SNAKE`, a climb of
      one to six frames and the turn back onto the downhill run, behind `moves.snake`,
      with a case in `bitfs-turn --test`. Measured in 48 local runs. At a weight of 1 a
      run takes no longer and finds about as many lineages, and the committed config has
      that weight (the maintainer, 2026-12-14, after the runs). At the tilt 0.6982 the
      runs with the move reach one kind of squish cancel just beyond the database, a run
      off after a long climb, by small steps. No run found a second fall of four frames.
      The dive recovers that keep the band came back with `landingBand` on, with the
      move or without. At a weight of 4 a run finds fewer.
      *Open:* the maintainer's: runs with `landingBand` over 0 (since 2026-12-15 it is
      the share of dives that must keep the band; "on" above is 1). No run with the move is
      published. The move's numbers are not tuned. One `--test` case searches without
      the move (4.54). Not followed up: the 15 hand-overs of the row's run with the most
      tilt across the squish edge, run alone, find several times what all 100 find. Not
      measured: which oscillation settings give hand-overs with the frames to spare that
      both groups came from.
      *Done when:* a published run with the move on has been judged against the
      database by the test for new areas.
      [Detail](docs/roadmap/4.53-snake-in-the-final-run.md).

- [ ] **4.54 A test case that depends on which squish cancels its search finds
      first.** Found 2026-12-14. The `bitfs-turn --test` case "export-pushes: a push
      that takes Mario against the track platform makes the squish cancel one that
      touched it" searches three times with the committed config's ending stage. Its
      last check needs a squish cancel that touches the wall under the search's own
      push, and not on Mario's own frames, among the ten its third search finds first.
      Which ten those are follows from the stage's settings. With `moves.snake` at 1 all
      ten had touched the wall on Mario's own frames, and the check failed with nothing
      broken. So the case writes `moves.snake` 0 into its stage since that day, and
      finds what it found before. It can fail the same way when another setting of the
      committed ending changes (AGENTS.md, "Known problems"). On 2026-12-09 the case was
      changed for a like reason: a fixed number of shots had made it pass or fail by the
      seed's luck.
      *Left:* a check that does not depend on which squish cancels a search finds first.
      One way, not tried: play a squish cancel of the first run again from its own
      inputs with the wall in place, under the stage's metric script, so that the push
      tested is the search's own.
      *Done when:* the case passes with the committed config's weights as they are, the
      snake's among them, and writes no weight into its stage.
      [Detail](docs/roadmap/4.28-track-platform.md), "The push".

- [ ] **4.55 The C-up NUT spot trick.** Reported 2026-12-16 by the maintainer:
      `leaveFirstPerson` is meant to say that Mario left by the C-up NUT spot trick (the
      glossary), and it was true for every departure in first person. Corrected that day
      in three places. The metric script tells the trick by the game's state: the proof
      is Mario's vertical speed at the end of the fall's first frame, -4 (the
      maintainer). The ending's C-up move searches the trick: presses that end on a NUT
      spot, found in the pyramid's model, played in the game, and kept where the fall
      has a catch. And `sc_db.py` corrects the flag in the database's rows (4.7). A run
      of 100,000 shots keeps 7 to 111 presses, and 0 to 210 squish cancels come of them,
      all but three after the quickturn. Of the trick's cells, 58% are in no other row
      of the eighteen runs compared. With `moves.airNutSpot` above 0 (4.56) the trick's
      fall gets a NUT spot chained to it: the trick's frame a hover, the next a landing
      on a NUT spot, the next the drop, which is the departure. Two runs of seven had 4
      and 2 such squish cancels, and a case of `bitfs-turn --test` replays one.
      `nutLandings` is 0 for them: it counts from the departure on, and stays so (the
      maintainer, 2026-12-17).
      *Open:* the chain's other form, in which the trick's own frame lands Mario on a NUT
      spot, was not seen on the game; the trick planned from the dive recover's start
      (4.57); the agent's choices about the trick, which the maintainer has not
      reviewed; the +x edge. The detail lists each.
      *Done when:* the maintainer has kept or changed those choices; a published run has
      rows marked by the trick; and the trick has been run on the +x edge.
      [Detail](docs/roadmap/4.11-the-ending.md), "The C-up NUT spot trick".

- [ ] **4.56 Landings on a NUT spot after the departure.** Raised 2026-12-16 by the
      maintainer's question, how thoroughly the ending aims at NUT spots. Such a landing
      keeps the fall's vertical speed (VSC, the glossary), so the fall goes on, and its
      frame is one more on which the pyramid tilts toward Mario. The ending did not
      search for one, and a run got one by chance: 34 squish cancels in 26 runs. Built
      the same day behind `moves.airNutSpot`, which is 0, off, in a config without the
      line. The maintainer kept what was built, and the committed config has the weight
      at 1 (2026-12-17). With it the fall's search keeps such a landing and plays sticks
      aimed at the NUT spots in reach: every whole unit of the edge, none preferred. At
      a weight of 1 a run of 100,000 shots has 173 to 517 squish cancels through a
      landing, from 57 to 182 lineages, and about as many squish cancels in all. About
      24 lineages a run have a frame to spare only through a landing. Of 609 such
      lineages, 21 lie beyond the database and every other squish cancel of the same
      runs. A random draw has 1.5. A weight of 4 changes little. Two cases of
      `bitfs-turn --test` replay a searched landing on the game.
      *Left:* the fall's move on a hover frame or a landed one; a hover after a landing,
      on the game; the +x edge and other tilts. `NUT_LAND`, offered only where it cannot
      land Mario on a NUT spot, is 4.60. The determinism check's run, which does not
      search the landings, is 4.61.
      *Done when:* a published run has squish cancels through a searched landing, and
      the setting has been run on the +x edge.
      [Detail](docs/roadmap/4.56-nut-spot-landings.md).

- [ ] **4.57 The C-up NUT spot trick planned from the dive recover's start.** The
      maintainer, 2026-12-16: the trick needs precision, so it may be best to decide on
      it when the dive recover begins, and to make the dive recover part of the
      targeting. Precision and variation are both wanted. Today the trick is looked for
      only once the dive recover has landed. The C-up move (`CUP_DECEL`) starts wherever
      the landing stop and the quickturn left Mario, and looks for a press whose slow
      walk ends on a NUT spot. A NUT spot is within its reach in under four calls of ten, and
      a press ends on one in one call of 135 (4.11). Not built. It can rest on the list
      of NUT strips that 4.56 built for the fall, which the maintainer kept
      (2026-12-17). 4.56's file has a design to start from, which is not decided.
      *Done when:* the maintainer has agreed a design; the share of C-up presses that
      end on a NUT spot is measured before and after; and the trick's squish cancels are
      judged by the test for new areas (4.53).
      [Detail](docs/roadmap/4.56-nut-spot-landings.md), "The trick planned from the
      dive recover's start".

- [ ] **4.58 The fall's search runs out of room in its largest searches.** Counted
      2026-12-16. The search holds at most 60,000 states for a frame and 512 pyramids.
      In a run of 100,000 shots the pyramid table is full in 35 to 82 of about 100,000
      to 130,000 searches, and the state table in 103 to 180. That is so with the
      landings on a NUT spot searched and without: the limits are older than 4.56. A
      full pyramid table drops states, 10 to 45 million a run, and nothing reports it.
      What those searches lose is not known.
      *Left:* count the catches, and the places along the edge, that a search with
      larger tables has and the built one has not, and what larger tables cost in time.
      *Done when:* that is measured, and the tables are larger or the detail says why
      they stay.
      [Detail](docs/roadmap/4.56-nut-spot-landings.md), "The search's two tables".

- [ ] **4.59 The review hook's `check` waits on an open input.** Found 2026-12-16.
      `python .claude/hooks/doc-review.py check` reads its input whenever that is not a
      terminal. The hook's other modes need that: Claude Code sends them their event
      there. `check` needs none: it takes its mode from its argument and its session
      from `CLAUDE_CODE_SESSION_ID`. Run from a shell that leaves the input open, it
      waits without end, which an agent's shell did in one call of two. With an empty
      input, `< /dev/null`, it answers at once, and the hook's own test calls it that
      way (AGENTS.md, "Documentation must match the repository").
      *Done when:* `check` does not read its input, and a case of
      `.claude/hooks/doc-review-test.py` calls it with an input that stays open.

- [ ] **4.60 `NUT_LAND`: what the move is for now, to be discussed.** The maintainer
      wants to understand the move further before deciding whether it stays
      (2026-12-17). `NUT_LAND` is a one-frame move of the fall (`moves.nutLand`, 1). In
      the air beside the squish edge it plays the gentlest of seven sticks that makes
      the pyramid Mario's platform for the frame: a hover, or a touch down on a NUT
      spot. The stage offers it only on a frame on which the pyramid is not his
      platform. A landing from such a frame is never on a NUT spot (the glossary), so
      the touch never comes: none of the 2 million landings the move played in six runs
      was on one. What is left is the hover, in 11.7% of its calls. The other calls
      fail, and a failed move ends its pellet. The fall's search (`FALL_TO_CATCH`)
      finds hovers too, and since 4.56 the landings on a NUT spot.
      *To discuss:* three ways. Keep the move for its hover. Take it out. Or offer it on
      a hover frame, the one kind of frame in the air that a landing on a NUT spot can
      follow, where no move offered today aims at one. Not measured: what a run loses
      without the move.
      *Done when:* the maintainer has decided, and the move is changed or the detail
      says why it stays.
      [Detail](docs/roadmap/4.56-nut-spot-landings.md), "`NUT_LAND`: what is to be
      discussed".

- [ ] **4.61 The determinism check does not run the committed ending's two newest
      moves.** Found 2026-12-17. The check's config, `determinism-check.json`, names
      neither `moves.snake` nor `moves.airNutSpot`. Both are 0 in a config without the
      line, and the committed config has both at 1. So the run that the two machines
      compare has no snake and searches no landing on a NUT spot. The check is there
      for a run that stores no inputs: such a run is made again on a reader's machine to
      get a row's movie (README.md, "The official build"). With the committed config's
      moves such a run plays both. Known so far, for the landings: with `airNutSpot` at
      1 the check's ending wrote the same solutions file in ten runs on one machine, by
      builds of both compilers (4.56's file, "The maintainer's review"). Two machines
      were not compared.
      *Done when:* the check's config names both moves at the committed weights and the
      check passes on its two runners, or the maintainer has decided that the check's
      run stays as it is.

## Phase 5: toward a game- and console-agnostic framework

Not scheduled. Listed so decisions in earlier phases do not paint us into a corner.

- `Resource::getCurrentFrame` and the `gControllerPads` write in `Script::SetInputs` are SM64-specific; they belong in the resource.
- `Inputs`/`M64` assume an N64 controller and the Mupen m64 format; console-agnosticism
  means the controller and movie format become properties of the resource or console, and
  the frame stays as the resource's indexable step (ARCHITECTURE.md, "Resource and savestates").
- A second resource (another libsm64 build or an emulator core) is the real test of the
  abstraction. The first is the BitFS resource of 4.13, the pyramid corner of the game on
  the decomp's own structs, serving the same symbols as `LibSm64` (decided 2026-10-11).
- **One declared source for a game's vocabulary.** How the game's structs, constants and
  reimplemented logic enter the repository today is copying: headers copied by hand at
  different decomp revisions, the physics as the corner resource's copies of the decomp's
  own text (the two rewrites of it were removed with 4.13), and the decomp pin and the DWARF table
  as after-the-fact checks (docs/decomp.md). Haphazard by the maintainer's own
  account (2026-09-13); it stays because it is verified. When the framework takes a second
  game, decide this once: a game module derived from a declared source (a DWARF layout, a
  decomp revision), or an access contract that needs no copies (the typed `ReadState`
  Phase 5 owes, below), and the copies go.
- **Generators for new scripts and resources.** The end user (AGENTS.md, "Who it is for")
  should be able to start a script or a resource from a working skeleton and tweak it,
  rather than from the templates' declarations: a script class with its
  `CustomScriptStatus` and the three lifecycle methods, a scattershot thread with the
  overrides it must provide, a resource with `save`, `load`, `advance`, `setInputs`,
  `addr`, `getStateSize` and `getCurrentFrame` over a state type, each placed in the
  right directory and added to its CMake target so it builds at once. Cross-platform is a
  requirement (the maintainer, 2026-09-14); the repository's tooling of that kind is
  already Python (`scripts/unlock_libsm64.py`, `perf_compare.py`, the DLL scripts), so a
  `scripts/new_script.py` and `new_resource.py` are the natural shape, with the skeletons
  kept as templates the generator fills in, not as strings in the script.
- **A cancellation handler that exports solutions** (from 4.2's close, 2026-09-19). An
  interrupted stage writes nothing: solutions are saved when the stage returns
  (`main.cpp`), and a run does not handle Ctrl+C, so a million-shot stage killed with 900
  solutions in memory loses them all. (A sweep catches Ctrl+C only to record the run it
  was on as stopped: README.md, "Sweeps".) The design as discussed: a stop request on
  `Scattershot`, an atomic flag each thread reads in the per-shot stop check it already
  makes beside the shot and solution counts (in deterministic mode inside the queued turn,
  so every thread stops at the same round); the pipeline sets it from a SIGINT handler,
  the stage returns what it has, `Save` runs as it does now, the `dr` stage's pass loop
  checks the same flag before its next pass, and the pipeline exits non-zero rather than
  run the next stage on a partial set. One relaxed atomic load per shot; the handler is
  optional and the pipeline's only. A rule 10 change to the search's surface, agreed before
  it is written; a continuation is then a stage entry with `input` set to the stopped one.
- **Per-scenario movement options** (done 2026-09-14: `CustomMoves`, on C++23).
  `BasicMoves` (then `MovementOption`) was one enum for every scenario's scripted moves plus the framework's
  three input groups (stick magnitude, direction, buttons, which `RandomInputs` reads), a
  compromise the maintainer would rather not keep as scenarios add moves. The script
  author's side had to stay plain, `AddRandomMovementOption({{X, 4}, {Y, 1}})`, and no
  C++20 shape managed it: a member function template deducing the enum from that call
  fails (the inner braces are a non-deduced context for `std::pair<T, double>`, the snag
  the first attempt hit), a fifth thread template parameter threads the enum through every
  type that names the thread, and a deducible entry type or an id with a converting
  constructor costs a word or a concept per entry. C++23's explicit object parameter is
  the missing piece: the three calls have an overload taking `this Self&`, constrained on
  `Self::CustomMoves` being an enum, so the enum is known from the object before
  the braced list is considered and nothing is deduced from it. A search declares
  a public `enum class CustomMoves` nested in its class, the magic name the way
  `CustomScriptStatus` is one (and public like it), and writes today's syntax; a foreign enum does not compile;
  the framework's input groups stay in `BasicMoves` through the same calls. The
  selected options are a second bit vector, and the draw is the 3.8 list walk over either
  enum (`DrawOption`). The cost is the toolchain floor (GCC 14, Clang 18, MSVC 17.2; CI
  moved to GCC 14 and Clang 18), none at run time: the deterministic Tier D and dr counts
  are identical (docs/performance-changelog.md), and `test_scattershot_mock.cpp` runs a
  search on its own enum and pins the typing with static assertions. The five searches
  moved their moves out of `BasicMoves` the same day, each `CustomMoves` listing them in the
  order they had, so every draw walks the same order and every count is identical
  (docs/performance-changelog.md); `BasicMoves` is the three input groups only.
- **Hacks as a kind of input.** Today a direct write into game memory (`//! UNSAFE`) cannot
  be replayed from a savestate, which is why hard rule 1 forbids it. The intent is to make
  hacks a special input type the framework applies at a frame like any other input, so they
  are part of the diff, replayed on decode and reverted with the sandbox. Design not yet
  discussed; nothing should assume inputs are only controller states. The write side of the
  access contract goes with it, `HackMemory` beside `ReadState`, and `ReadState`'s own
  remainder from 3.2: reads typed by symbol, const, and guarded against invalid access (the
  maintainer, 2026-09-15). The ending's squish probe (4.11, 2026-10-05) is the first
  consumer and the measure of the design: a write inside a metric script's sandbox, which
  hard rule 1 now allows under its discipline, that this input type would replace. The
  export's probe of every placement of the bully (4.7, 4.31; allowed by the rule since
  2026-12-03, built 2026-12-04) is the second.
- **A savestate policy the run chooses** (3.11, tabled here 2026-09-13). The design
  discussion settled this much before the item was tabled. The policy belongs to the
  scenario, not to the resource type: a run sets it at the top-level script
  (`UseSavePolicy()` on the builders), and the per-frame decision stays static. Two
  policies were named: the agnostic one of today, and an interval one. It is tabled because
  the engine's per-level bookkeeping (`frameCounter`, `OptionalSave`) is the agnostic
  model's own state. A real abstraction lets a policy own its state, and that is the same
  shape question as 3.2 and the console-agnostic resource above. Until then `useCostModel`
  stays on the resource and the pipeline sets it there.
  [Detail](docs/roadmap/5-savestate-policy.md).
