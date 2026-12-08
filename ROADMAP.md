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
- [x] **1.3 Performance test suite.** Done 2026-09-08 (see the sub-items; what is left is
      listed under them and is not part of the done condition). Implements
      [docs/performance.md](docs/performance.md) as a `tasfw-perf` target tree plus the
      `bitfs-turn` runs, Release/RelWithDebInfo only:
      - [x] Tier A microbenchmarks (Google Benchmark, DLL-free): hashing, state bins, input
        mapping, m64 I/O, `SlotManager`, `Script` per-operation overhead, hierarchy depth,
        metric scripts. `scripts\perf.ps1` runs and compares; first baseline committed
        (2026-09-07). Heap allocations per iteration are counted on every benchmark and
        gated at 0.1 (2026-09-07). Runs in CI since 2026-09-08: every Tier A family once
        per job with a short minimum time, to prove the binary executes; nothing is gated
        there.
      - [x] Tier B resource benchmarks. 2026-09-07: frame advance, save (recycled and
        fresh) and load, one family per save mode (`full`, `fixed`, `dirty`), in `bench_libsm64.cpp`; `perf.ps1` finds the
        DLL like `test.ps1` and the families are skipped without it. 2026-09-08: thread
        scaling 1 to 16 (`^BM_LibSm64Scaling`, one DLL copy per thread, unpinned;
        efficiency computed and gated by `perf_compare.py`) and resident set per live slot
        at 100 and 1,000 slots (`ResidentPerSlot`, `stateBytes` exact). Numbers in
        docs/performance.md.
      - [x] Tier C framework workloads with exact-count gates. Done 2026-09-08:
        `bench_framework.cpp` (`^BM_Framework`): the pyramid oscillation, 1,000 downhill-angle
        calls through `PyramidUpdate`, and a 500-frame `BitfsDrMetrics` sweep, with the
        cost model off so frame advances, saves and loads are exact; replay ratio and
        overhead % reported, overhead gated at 2 points. Since 2026-09-21 the workloads
        run on frozen copies of their scripts under `tasfw-perf/workloads/`
        (docs/performance.md), so the rows measure the framework alone while the live
        scripts change with the brute forcer (4.6 to 4.9).
      - [x] Tier D scattershot end to end. Done 2026-09-08: `perf.ps1` runs `bitfs-turn` on
        `perf/tierd-deterministic.json` (8 threads, cost model off, exact counts including
        zero validation failures, see 4.5) and `perf/tierd-throughput.json` (16 threads,
        rates and peak resident set), and folds both into the same delta table.
      - [x] JSON output, checked-in baselines under `perf/baselines/`, a compare script that
        prints the delta table for PRs (`perf_compare.py`: time, allocation, exact-count and
        overhead gates), the regression policy from the spec, and a PR template
        (`.github/PULL_REQUEST_TEMPLATE.md`) that asks for the table.
      - [x] Relative gate and machine checks. Done 2026-09-12: `perf.ps1` runs the baseline
        commit's binaries (`perf\reference\`, filled by `-SaveBaseline`) interleaved with the
        current ones and `perf_compare.py --reference` gates time and efficiency against
        them, the committed baseline anchoring the counts and showing the day's drift as a
        machine factor; Tier D and the scaling family are pinned to the performance cores of
        the hybrid CPU; the runner refuses a VM or a busy CPU, calibrates against the
        baseline, switches the power plan for the run and reports missing Defender
        exclusions (`-SetupDefender`); every row carries CPU cycles next to wall time
        (reported, not gated). docs/performance.md, "Running the suite".
      - [x] Tier D exact counts in CI. Done 2026-09-13 on a CI-sized workload
        (`perf/tierd-ci.json`: 100 shots, 4 threads, about 40 s on the desktop) with its own
        committed counts, alongside `dllcheck`'s layout checks and leak scan and the
        pipeline's dry run (docs/libsm64.md, "Continuous integration"). The full
        deterministic workload stays local (eight copies, minutes on a hosted runner).
      *Done when:* a deliberate extra frame advance in `LoadBase` fails Tier C, a deliberate
      10% slowdown in `GetHash` fails Tier A, and a PR template asks for the delta table.
      Verified 2026-09-08 against the first baselines: one extra save/advance/load per
      `LoadBase` call read as `frameAdvances 42923 -> 44331` and `500 -> 501` (two count
      regressions, plus time and allocation ones); a 3x `GetHash` loop read as +189% and
      +273%. Both mutations were reverted.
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

- [x] **2.1 Document and script DLL production.** Done 2026-09-13 (closed by the maintainer;
      see the end of this item). Record which wafel release the 2022 DLL came from,
      how to unlock a `.dll.locked` against a JP ROM with `libsm64_lock`, and add a script that
      makes the N per-thread copies. *Done when:* a fresh machine can populate `res/` from a wafel
      release plus a ROM by following the doc. Progress 2026-09-08: docs/libsm64.md now
      documents a second, scripted source, bitfs-sbb's `fernet-lock.py` (wafel's key
      derivation in Python), which unlocks both the Windows `.dll` and the Linux `.so` for JP
      and US from a ROM; its 2026-06-30 JP builds pass every check against the pinned DLL's
      golden state on both platforms. Policy set by the maintainer the same day: ROMs and
      unlocked binaries never enter the public repo; a CI job that needs them takes the key
      from a maintainer-only secret. Progress 2026-09-13: `scripts/unlock_libsm64.py` is the
      copies script (fetches the pinned bitfs-sbb build, derives the key from a ROM or takes
      it from the environment, verifies both sides by sha256, writes N copies), the source
      movie is committed as `movies/bitfs-pyramid-jp.m64`, and `build.yml` runs the libsm64
      test group and the Tier C count gates on the bitfs-sbb build with the `LIBSM64_KEY`
      secret on the Windows jobs and an Ubuntu 26.04 container job, skipping on forks
      (docs/libsm64.md, "Continuous integration"); the pinned DLL's provenance turned out
      not to be needed for that. Provenance recorded 2026-09-13 by unlocking every locked
      JP DLL in wafel's history with wafel's own locker: the pinned DLL is wafel v0.8.1's
      libsm64 (built 2021-06-17, committed `c155b258`), bitfs-sbb's Windows DLLs are wafel
      v0.8.5's re-locked, and the "wafel 2023" DLL is wafel's 2022-08-07 post-release
      update (docs/libsm64.md, "Known builds"). *Done when* holds: a fresh machine can
      populate `res/` from a ROM by following the doc, which the script makes one command,
      and the provenance of the pinned build is recorded. Not recorded by anyone, and closed
      without it by the maintainer's decision the same day: the decomp fork, commit and
      build command behind the wafel builds. A build from source with a recorded recipe is
      possible (jgcodes2020 built the Linux `.so` from the current decomp) and would be its
      own item if it is ever wanted; nothing depends on it today. Tier D counts in CI moved
      to 1.3.
- [x] **2.2 The sm64 headers against the DLL and the decomp.** Reframed and done 2026-09-13,
      the reframing approved by the maintainer the same day (the original item read
      "Generate the sm64 headers:
      replace the hand-copied `tasfw-core/inc/sm64/*.hpp` with headers generated from the
      decomp source, or from wafel's `sm64_layout` DWARF dump, for the exact DLL build. Done
      when regenerating for a new DLL is one command and 1.1 passes"). What replaced it: the
      copied headers stay and are verified from both sides, without the game.
      `tasfw-tests/src/sm64_layout.inc` is the table of every field offset and struct size of
      the seven structs the code reads through, written by `scripts/dll_layout.py` from the
      pinned DLL's DWARF through wafel's `sm64_layout`, and `test_sm64_layout.cpp` compiles
      it against the headers with `offsetof` and `sizeof` on every run of the tests
      (docs/libsm64.md, "Struct layouts"). `scripts/decomp_pin.json` pins each copied file
      to the n64decomp/sm64 commit and path it came from with the hash of its residual
      edits, and `scripts/decomp_diff.py` recomputes them, in CI too (docs/decomp.md).
      Result: 818 fields and 7 sizes, 0 mismatches against the pinned build; the v0.8.5
      build lays them out identically (its table differs in two `Camera` filler names); 42
      names the newer decomp added are absent from the headers and harmless; the copies are
      Refresh 13 of the decomp except `SurfaceTerrains.hpp` (Refresh 15). *Done when*
      (reframed): checking a new DLL against the headers is one command (`dll_layout.py` on
      it, diff the table) and every copy's origin is recorded and verified. Why not
      generated: the Windows DLLs carry full DWARF, but the constants and the `o*`
      object-field names are not in it (wafel injects them from its own hand-kept table),
      the Linux `.so` has no DWARF at all, the build's own source is a private fork ahead
      of upstream master (docs/libsm64.md, "Reproducing the DLL from source"), and the
      comparison found the copies already exact; a generator would have replaced curated,
      proven headers with a dependency and still needed a hand-kept table for half their
      content. Generating from the DLL stays the option if a build with another layout
      ever appears. The copying itself is the wrong pattern by the maintainer's account and
      is a Phase 5 question ("One declared source for a game's vocabulary").
- [x] **2.3 Lightweight saves that do not depend on the pinned DLL's offsets.** Derive the hot
      regions of `.data`/`.bss` from symbol addresses (Mario state, object pool, surfaces,
      camera, RNG, timers) or adopt the dirty-page tracking that the Linux branch already
      sketched. *Done when:* a lightweight save mode works unchanged on a different DLL
      build, and the search on the pinned build is no slower than before. Both hold
      (amended and closed by the maintainer 2026-09-12: the original wording asked for the
      new mode itself to be no slower than the old offsets, which it is not on this search,
      see below; the offsets stay available as `fixed` by decision). Decided by the
      maintainer 2026-09-12 after a first attempt was erased for putting the policy in the
      wrong place (scripts called a `BeginEpoch` hook on the resource; "stage" and "epoch"
      were pipeline words). The design that replaced it stays inside `LibSm64` and adds
      nothing for a script author: `LibSm64SaveMode`, one of `full` (both sections), `fixed`
      (the old hand-tuned slices, kept for their constant cost) and `dirty` (the default;
      docs/libsm64.md, "Savestates"). `dirty` write-protects the sections, records the first
      write to each page, copies the written pages per save and restores from a baseline
      snapshot on load; the resource takes a new baseline by itself whenever it saves while
      holding no live slots, which is the start save and the first slot of every run. A
      build whose sections are smaller than the slices refuses `fixed` at construction with
      the reason. Symbol-derived slices were rejected (a missed name leaks silently; the
      Windows DLL has no symbol sizes) and start-up calibration too (coverage is a sample).
      Verified 2026-09-12: `dirty` saves and loads exactly (`--leak-scan` zero bytes) on the
      pinned DLL, wafel 2023, bitfs-sbb 2026 and the Linux `.so`, at about 7 us against 41 to
      49 us for `fixed`, on MSVC, clang-cl, GCC 13, Clang 17, GCC 15 and Clang 21. `dirty`
      itself is slower than `fixed` on the BitFS search: the dirty set grows to 525 pages
      (pellets die, the level reloads), so `dirty` first ran the deterministic Tier D
      workload 3.6% slower than `fixed` and the 16-thread throughput workload about 20%
      slower (docs/performance-changelog.md). The maintainer's decision: the pipeline and
      the Tier D workloads select `fixed`; `dirty` is the code default and the mode for any
      other build and for Linux. Follow-up, same day, on the re-baseline idea: implemented
      as a baseline the resource takes at a save once the loads under the current one had
      written back four times the sections' size (in the search, the base save that opens a
      shot), measured, and dropped. It gained about 2% on the deterministic Tier D workload
      and nothing on the 16-thread one, where the cost model's frequent saves made it fire
      about a thousand times per thread: the dirty set regrows to about 500 pages within a
      shot whatever the baseline, because pellets die and the level reloads, and `fixed`'s
      five contiguous ranges stay cache-resident while `dirty`'s scattered pages do not
      (docs/performance-changelog.md). What stayed from the attempt: baselines hold
      copy-on-write pages filled in by the fault handler instead of a whole-section
      snapshot, so taking one copies nothing and memory is only the pages written since
      each began, and a baseline's pages are kept while any live slot's state names it.
      Final numbers, `dirty` against `fixed`: about 10% slower on the deterministic
      workload, about 25% on the throughput one. The decision stands. The two smaller
      leftovers are done: the libsm64 benchmark families anchor 60 frames after the run's
      first slot (the `dirty` rows measure 122 pages) with the frame-advance row registered
      last, and both baselines are re-saved.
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
      decisions. `ScriptFriend` is retired: `Script` befriends `TopLevelScript` with the
      primary's constrained template-head, which MSVC 19.44 and 19.51 and clang-cl 19 and 22
      accept (docs/compilers.md has the forms that do not); the IntelliSense check in Visual
      Studio 2026 was the maintainer's. The root's copy of the level walk in
      `GetInputsMetadata` stays: one walk for both, ending in a private virtual the root
      overrides for the movie, cost 7 to 18 ns per uncached lookup on MSVC 19.51 against the
      root's own walk (docs/performance-changelog.md), so the override reads its levels
      through the friend. A metric script's own frames skip the root's `RecordMetrics` at the call
      site; the root sets its tag itself. `startSaveHandle`, `TopLevelScript::_m64` and
      `resource` are private. The resource's surface: the slot manager is private to
      `Resource` and its own data private, a slot is reached only through `SaveState`,
      `LoadState`, `DisposeState` and `HasState`, and the tests and benchmarks whose subject
      is the slot manager itself reach it through `PerfAccess` (tasfw-testing), the friend
      Scattershot already had; `SlotHandle`'s pointer and id are private with `Script` their
      friend; the start save is `SaveStart(frame)`, `LoadStart()` and `InitialFrame()` on
      `Resource`, the state itself private behind the protected predicate `IsStartSave` that
      `LibSm64`'s dirty mode asks; `sign` and `CopyVec3f` left `Script` for `ScriptMath` in
      tasfw-scripts; the five public methods without callers (`OptionalSave`, `RollForward`,
      `Restore`, `GetBaseDiff`, `TestAdhoc`) stay as escape hatches. The access contract
      (hard rule 9): `ReadState("symbol")` on `Script` is the one way a script sees game
      memory, and the 203 reads in 33 files that went through `resource->addr()`,
      `ScattershotThread`'s six included, go through it; `ExportSave<UState>(params...)`
      hands the script's state to a run on another resource through `Resource::State`, which
      `PyramidUpdateMem` now converts from (`const Resource<Sm64Mem>&`), so the 23 sites
      that passed `*resource` read `ImportSave(ExportSave<PyramidUpdateMem>(pyramid))` and
      the drift test exports the same way; its second form takes a frame, loaded through the
      script's own loads and returned from after, and both carry `Resource::State`'s
      constraint so a frame is never taken for a state parameter, restated as a concept-id
      because Visual Studio 2026 18.10's IntelliSense never satisfies it asked of `State` in
      a requires-expression (docs/compilers.md, "Visual Studio 2026 IntelliSense"). The
      engine tests read the
      mock they own, which answers `ReadState("checksum")` for the scattershot mock. What
      the contract still owes, reads typed by symbol, their const-ness (the 53 helper
      prototypes taking game pointers non-const stay as they are), a guard against invalid
      access and the write side, `HackMemory`, is Phase 5's, with the hacks (the maintainer,
      2026-09-15).
- [x] **3.3 PyramidUpdate drift test.** `test_libsm64_pyramid.cpp` imports `PyramidUpdateMem` from
      the DLL before each of 240 frames (Mario walks to the pyramid's centre, then it settles;
      91 frames move the normal), advances both, and requires the normal to match
      bit-for-bit. Passes with max |diff| = 0 on MSVC and clang-cl (2026-09-07), which is also
      the bit-exactness test for the FP flags in docs/compilers.md. 2026-09-08: also max
      |diff| = 0 with GCC 15 and Clang 21 on Linux against bitfs-sbb's JP `.so`, and on
      Windows against bitfs-sbb's 2026 JP DLL (3.4, docs/libsm64.md). Learned on the way:
      terrain objects update before the player, so the pyramid reads Mario's previous-frame
      position (ARCHITECTURE.md).
- [x] **3.4 Linux parity.** Done 2026-09-13: the `ubuntu-26.04-gcc` and `ubuntu-26.04-clang`
      jobs pass the libsm64 test group, `dllcheck` with a zero-byte leak scan, the dry run
      and the Tier C count gates against the `.so` unlocked from the secret (2.1), so both
      halves of the "Done when" hold in CI. The one divergence from the Windows results,
      noted as this item asks and then resolved the same day: the CI-sized Tier D search
      first took a different path on the `.so`, identically in `dirty` and `full` mode and
      on both compilers, which pointed away from the save path and, on inspection, away
      from the game too: scattershot's block hash and RNG chain went through
      `std::hash<std::byte>`, which libstdc++ and MSVC's STL implement differently. With
      the framework's own `HashByte` (FNV-1a per byte, MSVC's value, so every Windows
      result stands) the Linux search reaches the DLL's exact counts with GCC 15 and Clang
      21, and one `perf/baselines/tierd-ci.json` serves every job (docs/compilers.md,
      docs/libsm64.md "Linux").
      Build with GCC/Clang, confirm the `mprotect`/`SIGSEGV` save path works,
      and note any divergence from MSVC results. *Done when:* the DLL-free tests run on Linux CI
      and the Linux `LibSm64` path passes the smoke test against a Linux libsm64 build.
      Progress 2026-09-08: both halves hold once, by hand. The DLL-free tests run on Linux CI
      (1.6), and in an Ubuntu 26.04 container the whole libsm64 test group passes against
      bitfs-sbb's JP `.so` with GCC 15 and Clang 21: every layout check, the identical
      golden state at frame 3330, save/load determinism and the drift test at max |diff| = 0.
      `dllcheck` there reads 21.0 us per frame advance and about 45 us per save or load
      (docs/performance-changelog.md). What keeps this open: the `.so` needs glibc 2.43
      (for `sqrtf`), which Ubuntu 24.04, CI's `ubuntu-latest`, does not have, so a CI run
      needs a 26.04 runner as well as the maintainer-only secret for the unlock key. Closed
      by 2.3 (2026-09-12): the Linux save path is the same `dirty` mode as on Windows, one
      page set per instance with a handler that finds the owner of a faulting address, so
      several `LibSm64` per process work; `fixed` is refused on the `.so` because its
      sections are smaller than the slices, and the tests fall back to `dirty` there. Two
      things had to change to get here, both in docs/libsm64.md: the decomp renamed the
      pyramid behaviors, now bridged by `LibSm64SymbolAliases`, and doctest's `<ciso646>`
      include is a `#warning` under Clang 21 (docs/compilers.md).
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
- [x] **3.7 Remove known non-zero-cost spots**, each gated by the suite. Done 2026-09-07:
      `Resource::setInputs()` with cached `gControllerPads`/`sm64_update`/`gGlobalTimer`
      pointers in `LibSm64` (measured within noise: `GetProcAddress` is 62 ns here); the six
      per-level `unordered_map`s in `Script` replaced by `LevelStack` (ad-hoc overhead -56%,
      child scripts -24 to -32%, recorded frames -22%, deep rewinds -46%; docs/performance.md).
      Also done 2026-09-07: per-level containers constructed on first use and reset in place
      on pop (no allocation per ad-hoc level, no save bank for scripts that never save);
      metrics entries created on first insert; the `dynamic_cast` in `GetMetrics`
      replaced by a per-type tag compare; statuses moved rather than copied out of finished
      scripts and `GetMetrics` returning a reference; and a `SlotHandle` move that
      copied the slot id, so every save a child handed to its parent on `Modify` was erased
      by the child's bank and replayed later (now pinned by a test). Allocation counts and
      timings are in docs/performance-changelog.md. Done 2026-09-14, from the 3.8 profile:
      scripts resolving symbols per execution (`LibSm64::addr` keeps a table of the names
      it resolved; 17 ns alone and 45 ns at 16 threads against 61 ns and 5.6 us through
      the loader lock, the new Tier B `Addr` rows), and virtual dispatch on `Resource` per
      frame, measured and closed: `LibSm64::advance` and `setInputs` together are 0.02%
      of the throughput run's samples, so the virtual call is not separable from noise.
      Last done 2026-09-14: the `std::map` head node MSVC allocates for each container a
      script touches, and one map node per cached frame. Every one of the 11 allocations
      of an empty child script and most of the 14 of a recorded frame were sentinel nodes
      of `M64Diff`'s and the per-level caches' maps, constructed and moved per status
      object and per level, about 9% of the throughput run's CPU with the map code (3.8).
      `FrameMap` and `FrameSet` (`tasfw/FrameMap.hpp`, ARCHITECTURE.md "Script
      hierarchy", pinned by `test_framemap.cpp`) now hold `M64Base::frames` and the five
      per-level containers; the metrics stay a node container because a metric script
      reads its previous states by reference while it may track another frame. Design
      presented under hard rule 10, prototyped at the maintainer's request and accepted on
      its numbers (2026-09-14): an empty sandbox 73 -> 25 ns and 2 -> 0 allocations, an
      empty child script 408 -> 197 ns and 11 -> 2, a recorded frame 753 -> 452 ns and
      14 -> 3, the movie's load 10,004 -> 27 allocations, `UpsertBlock` -42 to -57% (a
      solution carries a diff); Tier D deterministic -4.1% and throughput -2.9% in wall
      time against the same day's binary, every count identical, 0 regressions in the
      suite (docs/performance-changelog.md). Closed with it: nothing of this item remains.
- [x] **3.8 Hotspot investigations.** Work through the "known hotspots" list in
      docs/performance.md, measurement first, one PR each, with the Tier C/D delta table.
      Measured 2026-09-14 (docs/performance-changelog.md, "where the Tier D CPU time goes";
      the list in docs/performance.md now carries the numbers): `bitfs-turn`'s stage
      summary prints a `CPU time` line, the resource's advance, save and load as shares of
      the process CPU time over the stage, and a sampled profile of both Tier D workloads
      and the Tier C family attributed the rest. On the throughput run, the pipeline's
      shape, the resource takes 76% of the CPU (game 62%, `fixed` loads 13%, saves 1%) and
      the 24% outside it is 11% heap (7% of it the tilt-target metric script's `std::vector`
      status, copied per recorded frame), 5% map code, 3% `GetInputsMetadata`, 1.5% symbol
      resolution under the loader lock, and the search's own code; 95% of the frame
      advances are replays, the evaluation to the pyramid's equilibrium after each script.
      The deterministic gate run is 58% barrier spin-wait, the spread of a script's cost
      under `QueueThreadById`'s barriers, so its `process cycles` row measures waiting.
      Block decoding is 2 to 3%; `UpsertBlock`, the `print` section and the slot budget are
      nothing. Done from that list the same day: the framework's per-sandbox and
      per-frame allocations and map nodes (3.7, `FrameMap`), `addr` per call (3.7, the
      table), and the metric scripts' status objects (`std::array`s instead of `std::vector`s
      for the per-axis values in the tilt-target, osc-final and DR metric scripts and their
      solutions, the tilt-target metric script reading its previous states by reference; a
      stage-script change, measured in docs/performance-changelog.md). The
      `dr-oscillations` stage was profiled the same day for the two suspects the
      tilt-target workload never runs: the `PyramidUpdateMem` import and
      `CalculateOscillations` are below 0.02% of that stage's CPU (the crossing path runs
      rarely for what the search advances), so the list's items 2 and 3 close as
      measured; what the stage pays for is per script, its scripts being one frame each
      (docs/performance-changelog.md, "where the `dr-oscillations` stage's CPU time
      goes"). The movement-option weights, a `std::map<MovementOption, double>`
      `AddRandomMovementOption` took by value and every DR script built from a braced
      list (4.1% of that stage with the `movementOptions` set reassigned per script), are
      `initializer_list`s walked in key order and the options a bit vector that grows with
      the enum since the same day, designed under hard rule 10 and prototyped for the
      maintainer's decision:
      the draw is the same (the `dr` stage's first pass identical in deterministic mode,
      3.17 M scripts), wall -14% on that stage (docs/performance-changelog.md).
      The last item, the barriers of `Deterministic` mode, closed the same day: every call
      of `QueueThreadById` takes a ticket (call k of thread i is k·N+i) served in that
      order by a shared turn, so the upserts keep the order the barriers gave them while a
      thread waits only for its own turn; base-block selection and the end-of-shot
      counts take tickets too, since they read shared state, and a thread retires from
      the queue when its shots end. Designed under hard rule 10, prototyped on a branch,
      accepted by the maintainer on its numbers with the implementation in the `.t.hpp`
      and a four-thread reproduction added to the mock test: the deterministic Tier D
      run 112 -> 92 s, reproducible to the last count on two runs, on a different path
      than the barriers' (a thread selects its block at its ticket, not after a lockstep
      round), so the deterministic counts changed once and `perf/baselines/tierd-ci.json`
      was regenerated; the perf baselines' `TierD_Deterministic` row is re-saved with
      the next `-SaveBaseline` (docs/performance-changelog.md). Also done the same day:
      the Tier D rows carry `overheadPct`, the share of CPU time outside the resource,
      gated at 2 points like Tier C's (its same-binary spread that day was under 0.3
      points; docs/performance.md, "Tier D"). Block decoding at 8.4% of the `dr` stage
      is 4.3's. Found on the way and left as 3.14: deterministic mode with piped-in
      input solutions does not reproduce.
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

- [x] **3.12 Sixteen-thread hang under CPU pinning.** Found 2026-09-12 while pinning the
      perf suite to the performance cores: with the `^BM_LibSm64Scaling` family (16 threads,
      one DLL copy each, `dirty` saves) pinned to the i9-13900K's 16 performance-core logical
      CPUs at High priority, 1 launch in 10 hung at the 16-thread `FrameAdvance` row, for the
      current build and for the baseline commit's binary alike; unpinned, 0 in 20. Windows
      Error Reporting logged one thread dying with `0xC0000264` (`STATUS_RESOURCE_NOT_OWNED`,
      a lock released by a thread that does not hold it) in `ntdll.dll`; the other threads
      then wait at Google Benchmark's end barrier for a thread that no longer exists, and the
      process lives on with 5 s of CPU. Named 2026-09-13 from the three crash dumps of the
      12th (ntdll's public symbols and the DLL's own COFF symbols were enough; no PDB needed):
      the thread died in `RtlLeaveCriticalSection`, called from the game DLL's mingw-w64 TLS
      callback (`__dyn_tls_dtor` -> `__mingw_TLScallback` -> `__mingwthr_run_key_dtors`,
      `tlsthrd.c`), which the loader runs on **every** exiting thread for **every** loaded
      DLL. The critical section it had entered, `__mingwthr_cs`, lives in the last page of
      the DLL's `.bss`, and at the moment of the leave it read as pristine: unlocked, owner
      0. The lock was not released by the wrong thread; it was reset under the right one.
      The benchmark keeps one `LibSm64` per thread alive for the process and every thread
      ends its `FrameAdvance` measurement with a load before it exits, so one thread's final
      `dirty` load restored the last `.bss` page of *its* DLL (dirtied by the exiting
      thread's own first write to that critical section) while the exiting thread was
      between the enter and the leave in *that* DLL's callback. Pinning spread the threads'
      finishing times enough for the two to overlap. Nothing in the fault handler or the
      registry was at fault; the framework's own locks were never involved. Fixed in
      `LibSm64` by leaving the C runtime's bytes out of every savestate: `LibSm64KnownGameBytes`
      bounds the game's bytes of each section per known build (derived from the DLL's COFF
      symbol table by `scripts/dll_game_bytes.py`, verified at construction against that
      critical section), `full` copies the two ranges, `fixed` cuts its slices to them, and
      `dirty` copies and restores each page but for the part outside them; unknown builds
      (the Linux `.so`) stay whole (docs/libsm64.md, "The game's bytes"). The test in
      `test_libsm64_savemodes.cpp` sets that critical section's spin count and requires a
      load to leave it; on the build without the bounds a `dirty` or `full` load put the old
      count back, on both the JP and the US DLL. `fixed`, the pipeline's mode, never reached
      the tail and was never exposed; `dirty` (the default, the scaling family, the Linux
      CI) and `full` were. Gate (2026-09-13): 100 pinned launches of the family on the
      fixed Release binary, 100 ok, 0 hung (`scripts\perf_scaling_hang.ps1 -Binaries current
      -Placement pinned -Runs 100`). The control is weaker than hoped: the reference binary,
      built before the fix, also passed its 30 pinned launches that day, and 60 more earlier
      the same day, where on the 12th it hung 1 in 10, so the day's machine never produced
      the race on either binary; what shows the fix works is the crash dump (the reset
      section) and the test (the load that puts the old spin count back without the
      bounds), not the count. Tier B and D numbers in docs/performance-changelog.md: every
      row within noise of the reference, counts identical. `perf.ps1` keeps the scaling
      family and the throughput run unpinned, now by choice rather than necessity: 16
      threads on the 8 performance cores' SMT siblings is not the pipeline's shape
      (docs/performance.md).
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
      [docs/tasing.md](docs/tasing.md), with the maintainer's rules (use the framework's
      idioms and do not hack around it; bring up what seems impossible; the existing
      scripts as a guideline, not a constraint; the compare family; the fastest TAS and the
      most efficient script from the framework, the decomp and algorithms; ad-hoc for
      one-offs; metrics for decisions) as a section of AGENTS.md, "TASing with the
      framework", pointing to it. The shape decided as both: the rules where every agent
      reads first, the how-to where long-form material lives. The page covers the four
      things this item asked for below, with the pitfalls the committed scripts encode, and
      it states that there is no general-purpose script runner (a new script runs as a
      stage type, a test, a benchmark, a tool, or its own executable in a new folder with
      a `main.cpp`). The maintainer's clarifications of 2026-09-16 are written in: the
      speed-versus-efficiency tradeoff is contextual (movie frames usually, overall
      performance for the squish-cancel brute forcer), metrics also serve raw variables in
      the past and looks ahead, scattershot is a route finder in general, simulating the
      relevant subset of the game as a resource is often worth it, a rewind generally costs
      more than a frame advance. Writing it found 4.15 and 4.9. Added
      2026-09-14 (the maintainer): guidelines, for an agent or a person, on how to TAS
      with the framework
      once the pieces above are settled, so that Phase 4 starts from an agreed way of
      working rather than from the code alone: which tool to reach for (an ad-hoc attempt,
      a script class, a metric script, a scattershot stage), how a goal turns into a script
      and a run, how a result is checked (counts, reproduction, exports) and which of the
      hard rules bite while TASing. Not complicated, the maintainer's words; written
      after 3.2, whose encapsulation the guidelines describe as settled, and before
      Phase 4.
      *Done when:* the guidelines exist and an agent given the repository and them can
      create, run and check a new script without further instruction. The first half
      holds; the second is borne out, or not, by the first Phase 4 script written from the
      page alone.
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
- [x] **3.20 Core file layout.** Done 2026-09-15 on the maintainer's decisions, no functional
      change, three commits so history survives: the multi-class headers of tasfw-core split
      into one header per concept (`Concepts.hpp` out of `SharedLib.hpp`; `M64.hpp` and `M64.cpp`
      out of `Inputs`; `SlotBudget.hpp`, `ResourceWork.hpp` with `get_time` and `SlotManager.hpp`
      out of `Resource.hpp`; `SlotHandle.hpp`, `ScriptMetadata.hpp`, `MetricScript.hpp`,
      `TopLevelScript.hpp` and `TopLevelScriptBuilder.hpp` out of `Script.hpp`, each with its
      `.t.hpp` where it has definitions), every declaration's text and relative order kept;
      then one member order for every class and the `.t.hpp` files in the header's order
      (AGENTS.md, "Conventions"), data members untouched so no layout moved; then the compare
      family's 32 entry points as `Script.compare.hpp`, a member include of `Script` (the
      maintainer's choice over a base class), since a constrained member template has to be
      defined in its class on MSVC. `<tasfw/Script.hpp>` stays a script's one include and
      pulls in the root and the builders at its bottom: `GetMetrics` reaches into
      `TopLevelScript`, so a script's translation unit needs both. Verified on MSVC 19.51,
      clang-cl 22 and GCC 14 (the container), tests unchanged, the suite flat
      (docs/performance-changelog.md). A declaration without a definition or a caller,
      `Script::AdvanceFrameRead(uint64_t&)`, went with it (the maintainer: meant for cost
      modelling once, never written). tasfw-scattershot got the same treatment the same
      day: `Configuration.hpp` with a `.t.hpp` for its member template, `Segment.hpp`,
      `Block.hpp`, `ScattershotSolution.hpp`, `ScattershotThread.hpp` over the existing
      `.t.hpp` and `ScattershotBuilder.hpp` for the three builders came out of
      `Scattershot.hpp`, which keeps the search, `HashByte` and the critical-region names and
      pulls in the thread and the builders at its bottom; `Scattershot` and `ScattershotThread`
      declare in the convention's order and their `.t.hpp` files follow; two commented-out
      blocks and two redundant forward declarations went.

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
      replays the base block's segment chain from the root (`DecodeBaseBlockDiffAndApply`),
      and the ask was a savestate cache per block, bounded by the memory budget. What there
      is to gain (docs/performance.md, "Known hotspots, measured"): 2.3% of the tilt-target
      throughput run, 8.4% of the `dr-oscillations` stage at 30,000 shots and 281,650
      blocks, growing with the log of the shot count; each oscillation pass of that stage
      restarts its table from the previous pass's solutions, so about 9% of the `dr` stage
      is the ceiling. What a bounded cache recovers, by `scripts/decode_cache_model.py`
      (the block tree under the search's own rule, a uniformly random base block and the
      root every 100th shot at the run's novelty rate, with a per-thread least-recently-used
      cache of decoded chain states that also keeps the ancestors a decode passes through;
      the ancestors many blocks share are the shallow ones, which are also the cheapest part
      of a chain): 64 states per thread (1.5 GB over 16 threads of 1.5 MB `fixed` states)
      save 35% of the replayed decode scripts on the profiled pass and 26% over a
      200,000-shot pass, 256 states (6 GB) 49% and 37%, 1,024 states (24 GB) 60% and 46%,
      and 52% at most on the Tier D tilt-target run whatever the size: about 4% of one
      stage for 6 GB, at 3 to 5 extra saves per shot. Three things stood between that and
      "add a cache". A `LibSm64Mem` is the bytes of its own DLL copy, the game's pointers
      included, and the copies sit at different base addresses, so a state cannot cross
      threads (docs/libsm64.md, "Why one copy per thread"). The DR metric script reads the
      previous frame's metrics (`BitfsDrMetrics.cpp`) and metrics are erased with the
      sandbox that recorded them, so a cached state arriving without its metrics makes the
      first `GetMetrics` on a hit walk back to the equilibrium frame, a load or a replay per
      step, on the one stage where the cache pays. And a savestate belongs to a level and is
      valid while that level's earlier inputs are unchanged (ARCHITECTURE.md, "Savestate
      ownership"), where a block cache is states from different input histories outliving
      their sandbox: `ExportSave` and `GetTotalDiff` cover the export, but the only import
      is the builder's at the start of a run, so the cache needs a new `Script` member that
      imports a state with its inputs and metrics into a running level (hard rule 10).
      Determinism was not the obstacle: decoding draws from the temp RNG seeded per segment
      and never from the thread's, and the deterministic queue takes one turn per decoded
      script, which a cache would still take, so shots, scripts, blocks and solutions would
      not change. The replay cost that does matter is item 9 of the hotspot list, the
      evaluation to the pyramid's equilibrium after every tilt-target script, 95% of that
      run's frame advances; fewer or cheaper evaluation frames (`PyramidUpdate` as the
      stand-in) is a stage-script change, not scheduled.
- [x] **4.4 Analysis.** Done 2026-09-19: the R script is `analysis/visualizer.py`, a live
      viewer rather than a plot at the end (the maintainer's ask, 2026-09-19: live updates
      at a rate set in a very lightweight app that starts itself when a run is configured
      for it, a tab per run so an earlier run stays in view, and no compute taken from the
      brute forcer). The search's side is a `Visualization` (`Visualization.hpp`: the
      viewer's path and interpreter, the plot's four columns, its bin sizes, range filters,
      and an optional fixed view, a window centered on a point that a redraw goes back
      to (at every redraw until 2026-12-07; since then only while Autoscale is ticked),
      which the maintainer asked for on 2026-09-19 so the BitFS stages show a 900-by-900
      square on the pyramid while other scripts choose their own) given to a builder's
      `Visualize()`: when the CSV opens the run writes it with the
      CSV's path to a JSON file beside the CSV and launches the viewer, detached, with that
      file, and at the end rewrites the file with `finished` and the row count; nothing on
      any hot path, nothing without a CSV. The pipeline takes a top-level `visualizer` (the
      script's path) and a per-stage `visualize` block, the `dr` stage titling a tab per
      pass. The viewer owns a localhost port; a later launch hands its file to the running
      viewer and exits, so a pipeline's runs are tabs of one window. It reads the CSV
      incrementally, folds rows into a newest-per-bin table (the R script's grouping, once
      per row, raw rows dropped), redraws only the selected tab and only when rows came in,
      at the refresh rate in the window, lowers its own priority, stops polling a finished
      tab and doubles a tab's bins past a segment cap; a tab's filter panel lists every CSV
      column in the manner of a shop's facets (the maintainer's ask, 2026-10-03: every
      column a min and max under the range seen, the columns the run names categorical as
      checkboxes with counts; it starts as the run's `filters`, and a change re-reads the
      CSV, the raw rows being gone). The categorical columns are declared, never inferred
      (the maintainer's rule, 2026-10-03): `Visualization::categorical`, a list of column
      names set in the `visualize` block, the maintainer's choice over a marker in the CSV
      header or a virtual beside `GetCsvLabels`, because the block is already where columns
      are named for the viewer (fine for now, the maintainer said, and open to a revisit
      once the panel has been used); `--once` renders a PNG headless (`--filter` a filter
      as text),
      which CI does on `tasfw-tests/data/scattershot_sample.csv`. Setup is none: with
      `python` on PATH (the unlock script's and the doc hook's requirement already) the
      viewer creates `analysis/.venv` and installs `requirements.txt` there on first start.
      The columns each stage emits are in README.md ("The viewer"). `test_visualization.cpp`
      pins the parameters file and the launch command, `test_pipeline.cpp` the config block.
      Since 2026-10-06 (the maintainer's ask, for the ending's debugging) a categorical
      column is text where text makes sense: the stages write Mario's action in hex with
      its decomp name in parentheses (`Sm64ActionNames.hpp`, generated from the copied
      `Sm64.hpp` by `scripts/action_names.py`; CI's `--check` keeps it current), their
      phases and approaches by name and the ending's flags as true or false, and the viewer
      reads a hex cell as a number shown as written, the name left out of the comparison,
      and, in a categorical column only, a text as a value shown and filtered as written
      (`Phase in SWING AIR`); CI pins it on a second sample (`scattershot_text_sample.csv`),
      and `--once --csv` takes `--categorical`. Since 2026-10-13 (the maintainer's ask) a
      value's count follows the filter on every other column, as a shop's facets do, and a
      value stays listed at 0 when that filter passes none of its rows. Since 2026-10-17
      (the maintainer's ask) a range column's least and greatest, the "seen" under its
      boxes, follow the same rule, so a column's own bounds leave its range alone; the
      ranges covered every row before. CI pins the counts on the text sample; what the
      change costs is in docs/performance-changelog.md. Since 2026-12-04 (the
      maintainer's ask) a tab without a fixed view is square to its units while the Equal
      scale box is ticked, as it is at every start: a unit is as long across the plot as
      up it. A plot is also redrawn once a resize has ended, not at every step of it: a
      drag of 0.6 s on a tab of 142,216 arrows redrew it seven times and now redraws it
      once. The spec of the viewer, of the database viewer and of the code they share is
      docs/viewers.md. Since 2026-12-07 (the maintainer's asks) three things are
      different. The arrows show Mario's velocity over the ground, not his facing and
      forward speed. Every stage's CSV has four more columns on every row, `MarioXVel`,
      `MarioZVel`, `MarioXzSpd` and `MarioXzYaw`, and the committed config names the last
      two as the plot's `speed` and `angle`. The framework's defaults stay `MarioFSpd` and
      `MarioFYaw`, so a run of another script, and a config that names neither column,
      draw as before. A range column's "seen" is over the rows the whole filter passes,
      its own bounds included, in place of the rule of 2026-10-17. Under that rule a
      column with the only filter kept the range of all its values, which looked as if it
      had not been updated. A value's count keeps its rule. And with the Autoscale box
      unticked, no redraw changes a plot's scale. Before, a tab with a fixed view went
      back to it at every redraw, whatever the box said, and every tab of the committed
      config has one. CI pins the new range on its 600-row sample. The Autoscale box was
      checked by a script outside the repository, since CI opens no window. What the four
      columns cost is in docs/performance-changelog.md.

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

- [ ] **4.6 Enumerate every corner.** A brute forcer that enumerates the squish-cancel and
      fast-bully-battery possibilities on all 16 pyramid corners, not just the one the
      current pipeline targets. Progress exists in the current scripts and stages. Taken up
      2026-09-21 on the maintainer's word: the brute forcer is to target either pyramid
      (slots 84 and 83), any of its four corners and either edge of the corner (an
      unassisted squish cancel on the x or the z axis, `uscx` and `uscz`: 16 setups), and
      the first oscillation, flaky and inefficient since the scripts were written, should
      line up quickly for any of them. The first oscillation is the `dr` stage's first pass,
      from the fixer's rest to the tilt the oscillation runs at, and its second, the first
      crossing. Why it never lined up, measured from the fixer's rest with 300 deterministic
      shots on 16 threads (`--stage dr`): 0 solutions, 39,742 blocks, 246,444 scripts, and 0
      in the 50,000 shots the config allowed, the same from a rest in the target corner.
      Three causes, each seen in the game and confirmed in a float32 model. First, the
      pyramid keeps the adjusted remainder error only through frames whose goal (Mario's
      direction from the home) is a full 0.01 beyond the normal on both axes, so that
      `approach_by_increment` steps instead of snapping: from idle a stick sets Mario's
      speed to 8 at once, which leads both axes on the corner's diagonal only within about
      200 units of the home, and a random stick keeps the lead about one frame in three, so
      the initial phase's random inputs left the corridor within a few frames and the
      pellets died. Second, the tilt grows 0.02 a frame in |nX| + |nZ| and Mario cannot run
      slower than it (walking accelerates downhill and a released stick brakes only from
      16 speed) while the platform's low corner sinks into the lava as it tilts: at the 0.69
      the config called the regime, the equilibrium point is thirty units of height above
      the lava and every lineup arrived within twelve of it with no frame that keeps the
      pyramid stepping, since a lead is reversed only by moving the goal across the whole
      gap in one frame; at 0.6 there is room. Third, the search held the error exactly to
      the equilibrium frame's, and 0.01f added to the normal and taken away does not always
      round back: the error drifts by an ULP or two whenever the normal crosses a float
      binade (0.25, 0.5; from the old rest's -0.309 the x error goes from -57 to -55 at
      -0.509), so every path past that was rejected whatever the sticks. The check is
      intentional (the maintainer, 2026-09-21: the ARE is to be preserved throughout the
      oscillations, and the fixer is to reject the floats that rounding affects), and the
      model shows it can be met: of the float values a rest's normal can take, exactly half,
      every other ULP, step reversibly across the whole range the oscillations use on that
      axis, both binades included, and the fixer had landed on the other half on both
      axes (its x lattice reversible for 3 steps down, its z for 8). Done the same day:
      `Scattershot_BitfsDr` has a lineup move for the initial phase, `LEAD_TO_CORNER` (the
      corner's diagonal with a random deviation of up to 45 degrees, walked back until the
      game confirms both axes lead, a brake when the goal is two steps ahead, any stepping
      frame when nothing leads), and every frame any of its moves writes goes through
      `StepFrame`, the stick asked for or its nearest neighbor (16 HAU at a time to either
      side, then a brake) that keeps the pyramid stepping, so a pellet never spends frames
      on a path validation rejects; the fixer accepts a rest only when its normal steps
      reversibly over `minNormal` to `maxNormal` (0.13 to 0.61 in magnitude) on both axes
      and past the origin to `farNormal` (0.02) on the far side, or to the target when it
      lies there, since the final oscillation goes over to the adjacent corner along an
      edge (the maintainer's diagram, 2026-09-21: `uscz` along a z edge, the normal's x
      crossing the origin, `uscx` along an x edge, z crossing; the committed setup
      oscillates in corner 4 and runs toward corner 1 along the +z edge, its target's x
      still on the oscillation's side) (`BitFsAreFixer::StepsReversibly`, the game's
      arithmetic walked a step at a time each way with every step undone and the error
      recomputed, the oscillation's side being the rest's own; `bitfs-turn --test` checks
      the config's rest): in the model every value reversible on the oscillation's side
      crosses the origin intact, and the far side's own binades set the limit, +0.24 for x
      and -0.02 for z with the config's targets, which a setup whose target lies past the
      origin runs into (its own targets align the lattice differently, and the fixer's
      check says whether any rest serves); and the search's exact conservation stays as it
      was; the initial
      phase's exit and the oscillation's floor are `startXzSum`
      (0.6) and the last pass's solutions must reach `minXzSum` (0.69); the exit, the
      search's box and the direction the stage commits to follow the configured
      `quadrant`, and `platform` names the pyramid's slot, checked against
      `BitFsObjects.hpp` (the metric script and the search read it; the other stages still
      read slot 84). The fixer's rest is asked for on the corner's diagonal, (-2045, -615),
      and lands 117 units from the home in x and 146 in z (tilt 0.49): the rollout reaches
      about 120 units in -x and all four corners near the home (measured rests at
      (-112, 152), (-120, -190), (193, 177) and (197, -212)), so the four corners of slot 84
      are within this movie's reach and slot 83 needs its own way in. Measured from that
      rest, deterministic, 16 threads: the first pass finds 100 lineups in 16 shots (0.4 s,
      67,186 frame advances) at 0.69 and in 186 at 0.6; at 0.69 and at 0.65 the second pass
      finds nothing in 3,000 shots (the lava); at 0.6 it finds 4 first oscillations in
      3,000 shots, then 100 second ones in 267, 100 third in 880 and 100 fourth in 842, the
      tilt growing over the swings (0.61 to 0.73 at the second oscillation, median 0.67,
      the increment parity kept throughout), and the last pass, the fifth oscillation with
      the regime's tilt required, 12 in 3,000 shots (113,763 blocks), every one at 0.693
      with 19.5 to 30.9 speed and the parity kept; the stage end to end 345 s, 14.0 million
      frame advances, 613 thousand saves and 4.65 million loads on 16 threads; those runs
      held the error to a neighborhood while the drift was still taken for the game's
      doing. With the exact check on the reversible rest, the same config at 3,000 shots a
      pass: seed 7 runs end to end, the lineup 100 in 115 shots, the first crossing 6 in
      3,000, then 100 in 143, 315 and 996 shots and the last pass 5 in 3,000, 335 s; seed
      6 lines up in 189 shots, crosses 4 times in 3,000, finds 100 second oscillations in
      240 shots and none of the third in 3,000 (its ten roots had crossed at the x edge's
      middle rather than the chord's end); seed 8 lines up in 52 shots and finds no first
      crossing, its hundred lineups all the same seven-frame straight run with no
      continuation. Every normal in every block of those runs lies on the rest's lattice.
      Handing over at 0.55 or 0.5 instead is worse (no first crossing from any of the three
      seeds at 0.55; at 0.5 the lineups themselves are rare). The unchanged search from the
      same rest at 0.6: 0 in 300 shots. The lineup works from every corner once the rest is
      within about 190 units of the home (the first frame from idle leads both axes only
      there; at 196 it does not, and a rest at tilt 0.6 or more leaves the initial phase at
      once with nothing to lead), and the fixer's rollout from the movie's dive reaches such
      a rest in each corner with the right request and slide frames (measured 2026-09-21,
      the target's magnitudes with the corner's signs; rests relative to the home):
      corner 1 asked at (80, 80) with 4 slide frames rests at (95, 145), the lineup 100 in
      16 shots and the first crossing 31 in 3,000; corner 2 asked at (90, -90) with 2 rests
      at (142, -97), the lineup 100 in 16, no first crossing in 3,000; corner 3 asked at
      (-60, -60) with 4 rests at (-116, -123), the lineup 100 in 16, no first crossing;
      corner 4 as configured. A request of 30 to 60 units or slide frames the rollout
      cannot afford leave the fixer unsolved, and corners 1 and 2 need the slide frames,
      the dive's momentum carrying the rest past 190 otherwise.
      The fixer from the new rest solves in one round (26,644 frame advances in `--test`
      then, against 51,090 from the old one; 520,993 with the dive's yaw candidates, each
      failing candidate costing its rounds; 29,415 now, with the movie's dive and the
      distance candidates in place), on a reversible normal. `bitfs-turn --test` checks the
      first pass from the config's rest on one thread. Open: the first crossing is the
      bottleneck now (3 to 6 in 3,000 shots from two seeds, none from a third: the lineups
      the first pass hands over are at the same tilt by construction and mostly straight
      runs facing the corner, while the path that crosses runs on along the chord toward the
      far target, a 90-degree turn at 11 degrees a frame with the lava a few frames below,
      so only the bent lineups make it; searching the first oscillation straight from the
      rest is worse, the shots going to the lineup's early blocks whose pellets die, and so
      is turning uphill when the lava is near, which shrinks both margins and snaps). What
      the crossing needs, measured in the game from the config's rest (a straight run of k
      frames along the corner's diagonal, then the stick held toward the far target or
      past it): only k = 6 crosses, at margins of 0.036 and 0.042, 17 speed and 59 units
      above the lava, on the turn's seventh frame; k of 5 or less snaps (the lead too small
      for the turn's creeping increments) and k of 7 or more ends in the lava; and the turn
      has to be sharper than the far target's yaw, 22 or 45 degrees past it, the stick at
      the target itself snapping even at k = 6. The search's run-downhill phase offered only
      the minimum downhill angle toward the target, the soft turn, and offering the move
      that turns harder at random there as well only moved the luck between seeds (2, 0 and
      0 first crossings for seeds 6, 7 and 8 against 4, 6 and 0), and so did a move that
      looked for the crossing itself, plans of a few frames straight then the stick past
      the far target played ahead in a reverted sandbox until the metric recorded a
      crossing (1, 0 and 0 offered in the run-downhill phases; 0, 0 and 0 offered near the
      handover too, and the lineups slower, 1,565, 171 and 3,000 shots), so that move is
      gone. What the blocks of a first-crossing pass show instead (seed 6, every block
      exported): the swing runs its outbound leg turning uphill for ten to twenty frames to
      the x edge's middle, turns around there (speed 16 to 17, about (-300, -120) from the
      home) and dies on the return run at the frames the margins reach zero (9,108 of
      13,522 blocks in the pre-crossing phase, 8,091 of them finishing the turnaround near
      x -325), because with the tilt about (-0.5, 0.2) there the minimum downhill angle
      toward the far target is only 19 degrees from +z and the goal's motion on the
      reversing axis, x, is 0.003 to 0.006 a frame at the speed the return has built (15),
      short of the 0.01 a full step over the band needs; the eleven blocks that crossed did
      so at 21 speed with the goal moving 0.010 to 0.011. The crossing toward the other
      target, from the +x end with the tilt symmetric and the run at the chord's 45
      degrees, is the easy one (100 in 240 shots), and the same hard crossing recurs in
      the regime (seed 6's fourth pass, the same shape and 0 in 3,000; seed 7's found 100
      in 315). So the run-downhill move's deviation from the minimum angle now goes either
      way, toward the floor's downhill as before or, once the turnaround is done, toward
      the target and no further than it (the first crossing 30 and 15 in 3,000 shots for seeds
      6 and 7 against 4 and 6, the return runs living longer: 87 and 112 thousand
      move-frames in the pre-crossing phase against 58 and 102 thousand; seed 8 still 0,
      its pellets all dying before any return run). The other half of the loss is
      the frames right after the handover: from the lineups' handovers (Mario running into
      the low corner at 18 speed, 47 units above the lava, margins 0.02 to 0.07 the
      corner's way) every scripted path, replayed frame by frame from six lineups, ends
      within seven frames, in the lava (the corner sinks about five units a frame from the
      tilt and eight from Mario's own run into it, so four frames) or on a step short (the
      axis that has to reverse can reverse only from a margin the walking turn, 11 degrees
      a frame, cannot reach in time), and the search's survivors are the lucky stick
      variants (seed 6's first pass: 15 thousand of 24 thousand move-frames in the
      run-downhill phase died, two thirds on a step short and a third in the lava; seed
      8's: all of them). A random stick offered in the run-downhill and uphill-turn
      phases for that variety made it worse (seed 6's first crossing 0, seed 7's 30, seed
      8's 0: the random sticks are mostly analog-back, and a turnaround in those phases
      is rejected as untimely, 2,900 such deaths for seed 6), so it is not offered; and
      the spread between seeds (0 to 31 first crossings in 3,000 shots) makes three seeds
      too few to trust, so the deviation was measured against the unchanged search on
      seven more (seeds 1 to 5, 9 and 10): 37, 34, 53, 25, 10, 50 and 57 first crossings
      in 3,000 shots against 5, 4, 3, 3, 2, 4 and 3, about ten times as many. What the probe says the handover needs, a heading already along an
      edge (the replayed survivor left the handover at -73 degrees, 17 from the -x edge,
      with a z margin of 0.034, and reversed z on its third frame), the lineup can only
      hand over by chance while its deviation from the diagonal is capped at 45 degrees,
      and widening the cap to 90 degrees is worse (the lineups 100 in 1,736 and 750 shots
      for seeds 1 and 2 against 189 and 115, and no first crossing from either, 257 and
      260 blocks: the walk back toward the diagonal settles on the widest heading that
      still leads, so those lineups hand over with one margin at its minimum), so the cap
      stays at 45. The probes those measurements used, a swing test case (the scripted
      paths from a lineup, frame by frame) and pellet-death counters in the search (a
      table per pass, by phase and cause), were scratch and are gone; the block census is
      the exported CSV (`csvSamplePeriod` 1) read by hand. More roots are not the lever
      either: with `maxSolutions` 300 the lineup pass collects 181, 131 and 126 roots in
      its 3,000 shots for seeds 8, 5 and 4 and the first crossing is 0, 24 and 24 against
      0, 10 and 25 from 100 roots. Open: the handover itself, the lineups' roots deciding
      the first crossing by their exact margins (seed 8 none in 3,000 shots with either
      search; every deterministic path from a handover dies within seven frames). Two
      designs measured and undone: the lineup ending at the swing's first step (the
      metric leaving its initial phase at the first reversal) with the uphill turn
      offered beside the lead (seed 6: 0 lineups in 3,000 shots, 40,808 blocks), and the
      same with a move that aimed the jump (`Reverse`: the first frame's stick chosen so
      the reversing axis's lead lands just over 0.01, the second the stick at the chord's
      far end, both tried through the game; 0 lineups on seeds 6, 7 and 8), because a
      probe of that move's candidates from the handovers shows the jump is not about the
      aim: the lead shrinks by at most 0.017 a frame, the jump needs Mario's motion on the
      axis at 0.0101 in one frame, a heading past the corner's edge at 20 speed, and from
      the handover's heading (the diagonal, give or take 45 degrees) the walking turn
      cannot get there before the lava (47, 35, 23, 11 units above it, then off). Only a
      handover already heading near the edge (the replayed survivor: -73 degrees, 17 from
      the -x edge) with a lead of about 0.035 on the reversing axis reverses in time. So
      the lead move now builds both leads to `SwingLead` (0.035) first (its deviation
      within 45 degrees of the diagonal, where both grow, and no brake) and then lets the
      deviation reach the edges, the walk back toward the diagonal stopping at the widest
      heading that keeps both leads at that size. Measured, that is worse too: the lineups
      slower (69, 71 and 68 in 3,000 shots for seeds 6, 7 and 8 against 100 in 189, 115
      and 52) and no first crossing from any (234, 249 and 222 blocks); so the handover's
      requirements are being measured directly instead, a probe trying every stick
      sequence of up to four frames from each lineup's handover and reporting which roots
      can reverse an axis at all, with their heading, leads, speed and height: 5 of the
      100 lineups from the 45-degree walk, 3 of the 69 from the `SwingLead` one, every
      viable root heading within about 25 degrees of an edge (-67 or -73 degrees for the
      z reversal, -22 or -28 for the x one), its lead on the reversing axis 0.034 to 0.042,
      at full speed (18.4; every braked root, 13.7, is dead), the reversal landing 2 to 13
      units above the lava after four frames of turning at the walking rate (the jump
      itself a lattice coincidence the probe's 6,561 sequences hit for those roots only).
      The 45-degree walk without the brake and with half its draws from the outer half of
      the range is worse still (lineups 71 to 94 in 3,000 shots and no first crossing on
      any of seven seeds): the viable roots turned toward the edge on their last frame
      only, and draws biased toward the edges spend the reversing axis's lead before the
      handover. So the lead move is unchanged from its first form (the brake, uniform
      draws within 45 degrees), and the first crossing stays a lottery on the roots that
      the return-run deviation makes ten times more productive. What would change it is
      out of this search's moves: a handover that is not a run into the sinking corner
      (the tilt built some other way, or from a rest the fixer places higher on the
      platform). The maintainer's go (2026-09-21) to adjust the fixer's handover for the
      oscillation's sake; the candidate being measured: the oscillation starting at the
      rest's own tilt (0.49) with its first leg run toward the chord's far end from the
      rest, where both leads are zero and so any stick takes both axes a full step at
      once, no corner run and no sinking, the tilt built by the swings' ends as the regime
      already does. Measured so far: the first crossing 109, 75 and 104 in 3,000 shots for seeds 6, 7
      and 8 (the pass's cap is 100) against 30, 15 and 0 from the corner lineup, but those
      crossings are not the regime's swing: 60 frames after the rest at (-283, +317) with
      the tilt at (+0.06, +0.49), the normal having wandered across x = 0 to the +z edge
      (the flatter platform lets the search roam where the sinking corner used to force
      the chord swing), and nothing continues from them (the second oscillation 0 in
      3,000 shots from 11 to 15 blocks). With the initial phase exiting on the first frame,
      though, the run-downhill phase's turning moves spend the one-step leads within two
      frames, and a floor on the tilt (each axis 0.13 or more into the corner's quadrant,
      the fixer's reversibility range) alone leaves nothing (24 blocks). So the design as
      built: the initial phase is the first leg itself, `FirstLeg_1f` running the chord's
      direction (the end on the far side of the corner on the tilt's steeper axis, away
      from the lower edge; a random deviation of up to 45 degrees walked back until both
      axes step) until Mario can turn around (16 speed, the turnaround moves' threshold),
      and only then the regime's phases (the maintainer's third point, 2026-09-22, that
      the handoff should be above 0.6, is met by decoupling the leg's handover from the
      tilt: the leg hands over on speed alone, and `startXzSum` is the regime's floor
      only, the tilt from which the oscillation may not fall back, `minXzSum` by default).
      Measured, a floor of 0.65 or 0.69 kills the regime: the first oscillation 0 to 16 in
      3,000 shots and the second nothing from 1 to 10 blocks on seeds 6, 7 and 8, since the
      swings' tilt moves about 0.05 either side of its mean and a floor inside that band
      rejects every swing once the mean has touched it (the old design's 0.6 sat below its
      regime's 0.61 to 0.73). At 0.6 the regime runs (seeds 7 and 8 ten oscillations,
      317 and 25 last-pass solutions in 209 and 411 s) but the first oscillation pays
      (26 and 36 in 3,000 shots against 140 and 118 with no floor, seed 6 none either
      way), so 0.6 is the committed floor, the maintainer's wish and the highest the swings
      allow; at 0.55 all three seeds run ten oscillations (the first 100 in 2,456 and
      2,401 shots and 95 in 3,000; 539, 882 and 21 last-pass solutions in 398, 157 and
      107 s), the alternative if the first oscillation's shots matter more than the floor. And `normalSpecs.minAxis` keeps each axis of the normal that far into the
      quadrant. Measured: the leg hands over 100
      roots in 16 shots (seven frames, 17 speed, the tilt (-0.30, 0.19)), but with the
      floor at 0.13 the first oscillation dies at frame 3340 (804 blocks): the leg toward
      A steps the z normal down from the rest's 0.274, and 0.13 leaves 14 frames, fewer
      than the swing's outbound leg needs; the fixer's lattice is reversible to 0.02 on
      the far side, so the floor is 0.05. With it (ten oscillations asked, 3,000 shots a pass):
      the tilt grows fast, 0.49 at the rest to 0.59 at the first crossing and 0.69 at the
      second (seed 6), but seed 6 stops at the third oscillation (0 in 3,000 shots, 101,988
      blocks, Mario turning around at the -x end with the tilt (-0.43, 0.19)), seed 8 at
      the fifth (135,663 blocks) and seed 7 at the first (5,615 blocks). The later stops
      sit where a crossing must beat the speed of the crossing two before it
      (`ValidateCrossingData`): from the rest the first swing is long and fast (the
      second crossing at 24), so the fourth, the slow return from the -x end (8 speed
      after the turnaround, a step and a half a frame), cannot; measured with that
      ratchet off (a scratch switch, gone again): seed 6 runs the whole stage, ten
      oscillations in 129 s, the first and third (the returns from the -x end) 42 and 20
      in 3,000 shots and every other pass 100 in 23 to 495, and the last pass 523
      solutions at the regime's 0.69 in 3,000 shots; seed 7 likewise, 117 s, its first
      oscillation 4 in 3,000 shots and its third 100 in 1,829, the last pass 327; seed 8
      likewise, 121 s, its first oscillation 68 in 3,000, the last pass 545. With the rule
      as it stood the same three seeds stopped at the third, first and fifth oscillation.
      The maintainer's decision (2026-09-21): keep the rule's downhill half only, the run
      from a crossing must still beat the peak speed reached from the crossing two before
      it, the crossings' own speeds no longer compared. Measured, that half alone stops all
      three seeds at the third oscillation too (0 in 3,000 shots, 104,559, 102,045 and
      137,362 blocks; the first oscillation 70, 28 and 100 in 3,000 or fewer): the fourth
      crossing, the slow return from the -x end, cannot beat the peak reached from the
      second, about 30 from the long first swing. The maintainer's word on it (2026-09-21): the point is to
      improve every time, and it may be unimprovable past a few oscillations with these
      parameters. Then his clarification (2026-09-22): the speed gates were meant for
      crossings at the same normal; while the normal still grows toward the target sum the
      crossings are not comparable. So the rule is its original form again, both
      comparisons, applied only when the crossing's tilt is not above the tilt two
      crossings before. The maintainer's intent (2026-10-06) is that the swings in the
      regime build speed, not tilt; the sum had still grown 0.02 an oscillation there, so
      the rule had never applied in the regime (seven swings handed over at 16 to 21 where
      three had at 23 to 24). Applying it there whatever the sum did, to every crossing once
      the regime was reached, was built and measured the same day, from the same pass-1
      roots:
      no lineage above 0.652, the last 0.02 step under the regime floor, survived the
      third, fourth or fifth pass (none among their sampled blocks), the carried roots sat
      at 0.652 from the third pass on, and the fifth pass found nothing in 2,000 shots
      where the third, in the same direction at the same tilt, had found its hundred in
      32 (and nothing again from the same roots with the end-clearance rule off): there the
      crossing met the one two before it at the same tilt, the rule's original case, and the
      speed rule is the one rule that differs between the two passes. A second run on the
      knob died at its sixth pass, its hand-over speeds falling 25.8, 23.5, 20.7, 19.2 at
      0.652, since what survives the comparison is the lineage whose earlier crossing was
      slow enough to beat. The crossing speed is the swing's own, from a turnaround to a
      stop down the chord: 24 to 26 at the second pass, 22 to 24 at the third, 16 to 21 at
      the seventh as the tilt grows and the far end sinks, whatever came before; so a
      crossing does not beat the one two before it, and the stage has only ever survived
      the rule by growing the tilt every oscillation, which exempted every crossing. The
      run before the change went through all seven passes, the tilt 0.672 to 0.732. The
      maintainer's form (the same day): the rule compares two crossings in the regime
      whatever the tilt did (`regimeSpeedRatchet`, true in the config), two below it at the
      same tilt as before, and never a crossing in the regime with one before it; each
      crossing records whether the regime had been reached (`CrossingDto::inRegime`), and
      `test_bitfs_dr_rules.cpp` pins the cases. Since 2026-10-10 the rule applies below the
      regime and in it alike, whatever the tilt did, never across the regime's edge, and the
      knob is gone (4.12). Measured twice from the same pass-1
      roots, 2,000 shots a pass: passes 2 and 3 full (hand-overs 24.6 to 26.5 at 0.652 to
      0.672, then 23 to 24.5 at 0.692), the fourth 3 and 100 (25.3 to 25.7 at 0.732; 23.2 to
      23.9 at 0.672 to 0.712), the fifth nothing both times, so the fall-back handed the
      third pass's roots to the ending, which found nothing in 50,000 shots. The crossings
      the regime form compares are the ones the chord bounds, so it starves where it
      applies, as the first form did; the rule's own shape is the open question. The fifth
      pass of the second run, instrumented: 6,010 fifth-crossing states in 2,000 shots,
      every one compared (both crossings in the regime), none faster than the third
      crossing's 24.15 (the fastest 24.09, the median 19.5; the downhill-peak condition was
      met by 1,015 of the 1,225 states it was computed for, so the speed condition alone
      refused them all). The ten roots all descended from one third-crossing ancestor
      (keepTop keeps the ten fastest, which were its subtree), so the bar was one number.
      The speed was the same at every tilt (medians 19.2 to 19.6 from 0.672 to 0.732), so
      the tilt's growth is not what slowed the crossing; the crossing speeds fall along a
      lineage (24.6, 24.2, 20.8 to 23.9, then a median of 19.5), the cause unmeasured. Found
      on the way and fixed (the maintainer's go, 2026-10-06): the downhill-peak prediction's
      early-out compared the crossing with the one before it where the rule compares with the
      one two before, so a crossing slower than the opposite direction's last had no peak and,
      when the rule applied, failed its second condition for that alone; it now skips the
      prediction only when the speed condition itself fails. The example movies' oscillation,
      measured the same day against ours (the ctypes driver, outside the framework; all eight
      pyramid movies share one oscillation, mirrored): the same chord, across the low corner
      between its two edges, the same turn (three frames of turning around down to 2 to 4) and
      the same gain after it (2.0 to 2.2 a frame in both), but the example keeps its tilt sum
      at 0.705 to 0.727 through all eight swings, the two components stepping opposite ways on
      every frame (the normal rotates between (0.47, 0.26) and (0.20, 0.51)), so its swings
      stay 30 to 32 frames and its turn points 50 to 127 above the lava, and the crossing
      speed climbs 18, 24.5, 26.6, 29.7, 30.9, 31.0 and holds near 30 into the final run;
      ours grows the sum 0.61 to 0.75 over as many swings, on the seven frames where both
      components step outward together, so the swings shorten 27 to 19 frames, the -x end
      sinks from 38 to 24 above the lava and the crossing speed falls 26 to 23. The speed the
      ending needs is the example's constant-tilt oscillation at the regime's sum, not more
      tilt. Why the example is faster at the same tilt (measured the same day): the crossing
      comes when Mario's target normal, normalize(dx, 500, dz), meets the lagging normal, and
      the speed at it is the turn's 2 to 4 plus about 2 a frame since the turn. The example's
      normal rides 0.19 to 0.31 of sum above the targets its turn points ask for (turns at
      280 and 296 from the home, inside the edges, where the target sum is 0.40 to 0.52, the
      normal at 0.71), so at every turn the normal is 0.27 to 0.41 behind on the axis of the
      next run, the crossing comes 13 to 16 frames after the turn, and the sum never moves,
      the targets being inside the normal on one axis and outside on the other on every
      frame. Ours turns 30 to 50 units farther out, at 319 to 344, past the edges on the
      side faces, where the target sum is 0.57 to 0.70 against a normal at 0.63 to 0.73: a
      margin of 0.02 to 0.09, the normal all but caught up at every turn, the crossing 8 to
      12 frames after it, 6 to 8 of speed short of the example, and the chord's middle pulls
      both components outward on the frames that grow the sum. Measured against the low
      corner's diagonal: the two chords are equally wide across it (about 220 to 240 either
      side), but the example's turn points lie 123 to 216 from the center along it and move
      inward swing by swing, ours 217 to 291 and moving outward; its crossings come 67 to 106
      off the diagonal, ours 25 to 78. The example begins each turnaround while the slope
      under Mario is still steeply uphill (0.3 to 0.47 of the unit normal along his motion),
      at 23 to 28 with the floor still rising under him; ours begins it when that slope has
      flattened to 0.0 to 0.1, the crest, which is the moment the normal has caught up with
      him on the run's axis and the lag is spent. Moving farther out buys tilt (the sum grows
      only on frames where Mario is outside the normal on both axes) and spends lag; the
      example separates the two in time, the rest setting the tilt and the swings turning
      inside, where the stage mixes them: its swings must carry the sum from the fixer's
      0.55 to the regime, and a pass keeps the fastest crossing of one oscillation, where
      turning inside pays only two oscillations later. Within the regime alone (the
      maintainer's question; our swings from the first turn at 0.672, six pass-7 lineages,
      all one ancestor's): the turns are alike in speed (22 to 27), length (4 to 6 frames)
      and drift (23 to 51), and differ only in where they happen: the example's begin on a
      slope of 0.28 to 0.47 uphill and end 84 to 127 above the lava where the position asks
      for a sum of 0.40 to 0.52 against a normal at 0.71; ours begin at 0.01 to 0.22, the
      crest, and end 18 to 54 above the lava where the position asks for 0.60 to 0.71
      against a normal at 0.67 to 0.73, which is also why our sum keeps growing 0.02 a swing
      in the regime. The speed is in the lag, and the lag
      is in turning inside the edges with the sum already at the regime's. The maintainer's
      first answer (2026-10-06): a pass keeps its `keepTop` fastest per 0.01 by 0.01 cell of
      the normal instead of per pass, so every tilt a pass reached is carried and the lineages
      whose tilt went another way get their later swings; built the same day, the hand-over
      line printing the cells (the line stays; the keep went back to the pass's fastest on
      2026-10-07 with 4.12's design). Measured from the same pass-1 roots at 1,000 solutions a pass,
      with the regime speed rule on and off: the hand-over carries 380 to 540 roots in 53 to
      92 cells, the stage goes through all seven passes either way (the regime rule no
      longer starves it, enough lineages beating their earlier crossing), in 170 to 190
      seconds where ten roots took 25 to 45 (the ending's result in these scratch runs is
      void: their configs carried `targetEdge` x, under which the edge-side rule refused
      every hand-over state at its first frame, found 2026-10-08). But the
      speed does not climb: the fastest root falls 29.7 and 30.0 at the second pass, 27 to
      28 at the third, 26 to 27, 25.7, 25.8, then 24.3 at the seventh, and the cells with a
      root at 25 or more go 43 to 52, then 0 by the seventh. Balanced cells, (-0.35, 0.34),
      are carried at every pass and are no faster. The fastest and the most balanced
      seventh-pass lineages replayed: margin 0.02 to 0.07 at every regime turn, the turn
      ending 20 to 50 above the lava, the crossing 8 to 11 frames after it, 20 to 25.7. So
      the cells keep the tilts the search reaches, and none of them is a lineage that turns
      with the normal behind: the search does not produce one, and the lever is on the
      move side, the turnaround taken up the slope as the example takes it, 6 to 8 frames
      into a climb of 0.3 to 0.47, where ours comes at the crest; the dilemma is 4.12's.
      The first-oscillation test under the working copy's cap of 1,000 (the committed
      config's is 100) finds 913 in corner 4 within its 2,000 shots, the same 913 with the
      per-pass keep and with the per-cell one (the leg hands the same roots over either
      way), so the shortfall is the cap's, not the selection's; the other corners fill
      1,000. With
      the rule's original form seeds 7 and 8 run ten oscillations (701 and 80 last-pass
      solutions at 3,000 shots a pass; 317 and 25 with the 0.6 floor), so the config asks
      for five again, the last pass a crossing toward the far end. From the rest the first leg always
      runs toward the far end, so the first crossing is toward it and the stage adds one
      oscillation (the direction commitment), the last pass landing on an odd oscillation,
      a crossing toward the far end as `osc-final` needs; the first such with the regime's
      tilt is the third (the second's tilt is 0.57 to 0.59), and the third is the slow one
      (the fourth crossing beating the second's peak): with `maxOscillations` 3 and 3,000
      shots a pass, the last pass finds 0, 1 and 60 solutions at 0.69 for seeds 6, 7 and
      8 (the second oscillation 100 in 184 to 265 shots before it). The committed config
      asks for 3 with its 30,000-shot last pass: on seed 6 the first oscillation 100 in
      17,736 shots, the second 100 in 331, and the last pass 3,365 solutions at 0.69 by
      24,000 shots (the run ended there without its summary, at the moment a debug
      instance of the executable started on the machine; not rerun). The first
      oscillation is the slow pass now (4 to 100 in 3,000 shots across seeds, 17,736 shots
      to 100 on seed 6), the return from the -x end with the tilt at (-0.48, 0.11) after
      the long first leg; the fixer's rest request looked like the lever (a rest with less x tilt and more
      z leaves the -x end less lopsided) but is not: of four requests only one other
      solves (rest (-2035, -553), normal (-0.17, 0.30)), and over seven seeds it gives 0,
      0, 0, 0, 266, 0 and 223 first oscillations in 3,000 shots against the committed
      rest's 26, 0, 152, 0, 226, 140 and 118; the first oscillation is a lottery over the
      search's stream, 0 to 226 in 3,000 shots, and the committed request stays. The
      maintainer's fourth point (2026-09-23): limit the fixer's rests so the oscillation
      starts near its regime, the same corner and a tilt not much below the target's. So
      the fixer accepts only a rest whose normal is in the corner it is asked for (`quadrant`,
      the oscillation's; the target's own when absent, since the maintainer wants the
      target's error matched from the oscillation's corner whether or not the target lies
      there, 2026-09-23) and whose tilt is at least its `minXzSum` (0.6 in the config; from idle a stick gives 8 speed and
      the first frame must step both axes, which holds within about 265 units of the home,
      a tilt of about 0.63 on the diagonal at most), and the config's request moved out to
      (-2140, -520) with 3 slide frames, which rests at (-146, 210) from the home, normal
      (-0.26, 0.37), tilt 0.633 (the requests at (-2122, -538) and (-2100, -560) the fixer
      cannot solve); From that rest the leg hands over (88 to 100 roots in 735 to 1,000 shots,
      the first frame's steps marginal at that distance) but no first oscillation comes on
      seeds 6, 7 and 8 at either floor (2,800 to 3,800 blocks): the rest is z-heavy, and
      from there the first stick toward the chord's A end moves the z goal only 0.0097
      (running toward A shortens the distance to the home, which takes from the step), so
      the leg fell back to the B end and the first crossing, from the +z edge, never came.
      Six requests near the diagonal with two to four slide frames give ten rests, every
      one z-heavy (z 205 to 231 from the home against x 146 to 183, the rollout's momentum
      carrying them that way, tilt 0.63 to 0.69) and every leg from them runs toward B:
      at tilt 0.6 the rest sits where a first frame from idle can barely step both axes at
      all (5.6 units each needed, 5.66 available on the diagonal), so the distance term
      decides the direction. Twelve x-ward requests at a floor of 0.55 give two rests on the diagonal, from
      (-2140, -570) and (-2150, -560) with two slide frames: (-153, 161) and (-159, 167)
      from the home, normals (-0.28, 0.29) and (-0.29, 0.30), tilts 0.573 and 0.593, the
      leg toward A from both (96 and 80 of the handovers), and the first oscillation 616
      and 519 in 1,500 shots against 0 to 226 in 3,000 from the old rest; every other
      solved rest is z-heavy again and gives nothing. The config's request is the second
      (the fixer's floor 0.55). From it, ten oscillations at 3,000 shots a pass: at the
      0.6 floor seeds 6 and 8 run through (the first oscillation 19 in 3,000 and 100 in
      937 shots, the last pass 353 and 638 solutions in 105 and 149 s) and seed 7 stops
      at the second, because its first pass's fastest solutions were wandering paths
      whose tilt had fallen to 0.35 (the floor engages only once the tilt has exceeded
      `startXzSum`, and a rest at 0.593 never touched 0.6 on them); at 0.55 seeds 6 and 7
      run through (523 and 177) and seed 8 finds no first oscillation. So the tilt is
      held from the first frame at a swing's amplitude (0.05) below the rest's own as
      well, and with that every run completes: at the 0.6 floor the first oscillation 100
      in 2,335 shots, 3 in 3,000 and 100 in 2,568 for seeds 6, 7 and 8, every later pass
      100 in 42 to 1,713, and the last pass 574, 1,017 and 407 solutions at the regime's
      tilt in 95, 139 and 122 s; at 0.55 the first oscillation 6, 100 and 16 and the last
      pass 103, 940 and 27. The committed floor is 0.6. The first oscillation is still the
      slow pass, 3 to 100 in 3,000 shots (the config gives it 30,000). The maintainer's
      next two points (2026-09-23): the dive itself can be redirected (the fixer takes the
      movie's dive as given, so the slide and the rollout inherit its line, and every rest
      it reaches falls along that line: against the requests the rests fell short in x by
      up to 46 and over in z by 12 to 54, more with more slide frames), and the rest's
      tilt should be no less than 0.02 below the target normal's own sum. So the fixer
      can start on the run before the dive (frame 3255, three run frames before the B
      press at 3258; every later stage starts where it does), steering those frames to a
      dive yaw, the movie's or up to `diveYawSteps` steps of 1024 to either side, and runs the
      landing search for each, and `minXzSum` is stated in the config as the target's sum less 0.02
      (0.553), an explicit parameter of the fixer by the maintainer's word, never derived. The dive's air frames keep the stick straight back as the approach always
      did: held at the dive's yaw the dive at 46 speed flies some 500 units and lands near
      (-90, -90) from the home, beyond the rollout's reach of any rest asked for. The redirected dive reaches rests from z-heavy to x-heavy (fifteen requests: (-158,
      155) to (-205, 124) from the home, tilts 0.55 to 0.71), and one of them is far
      better than any before: (-163, 138), normal (-0.30, 0.25), tilt 0.553, from the
      request (-2150, -560) with no slide frames, whose steeper axis is x, so its leg runs
      toward the B end and its first crossing is the easy one from the +x side: 1,331
      first oscillations in 1,500 shots on seed 6 (the z-heavy rests 0, the x-heavy ones
      further out 0 too, their leg's first step short on x the way the z-heavy ones' was
      on z). The whole stage from it, ten oscillations at 3,000 shots a pass with the 0.6
      floor: seeds 6 and 7 run through (the first oscillation 100 in 1,335 shots and 37
      in 3,000, the last pass 241 and 259 solutions in 135 and 114 s), seed 8 stops at
      the fourth (its third found 2). Against the diagonal rest's 574, 1,017 and 407 on
      all three seeds, the config kept the diagonal rest and the movie's dive (start
      frame 3269), the redirected dive an option of the fixer (`runFrames`,
      `diveYawSteps`) with its rests recorded here. The maintainer's word (2026-09-23):
      the dive is never a limiter; edit the approach from an earlier start for a better
      dive. So the fixer also chooses the dive's distance (`diveAirCandidates`: the air
      stick back, neutral or at the yaw, about 280, 340 and 500 units) and can start
      further back on the run for more turn. From frame 3250 with six or eight run frames
      the fixer rests at tilts 0.63 to 0.75 (thirty-six requests, twenty-one solved: 0.653
      on the diagonal at (-186, 182), 0.673 x-heavy at (-204, 178), (-210, 173) and (-228,
      156), 0.693 near the diagonal at (-195, 203), z-heavy from 0.693 to 0.753; ten run
      frames overshoot the ledge), so the dive limits nothing now. Then the maintainer
      (2026-09-23): the movement is the fixer's to work out, not the config's to spell out.
      So the knobs are gone (`runFrames`, `diveYawSteps`, `diveAirCandidates`,
      `slideFrames`; `restX`/`restZ` remain as an override): the fixer asks for the
      corner's diagonal at the radius whose resting tilt is the floor plus 0.02, plays every
      way onto the platform once with a straight rollout to its rest (`Ways`: run lengths
      to 12, the movie's dive yaw and up to four steps of 1024 either side, the three air
      sticks, 0 to 3 slide frames; from a dive slide the slide frames alone), orders the
      ways that rest on the platform by that rest's distance to the one asked for, and
      runs the landing search on each in turn, aiming the landing where the way's own
      rest-to-landing offset says and then bringing the rest to the one asked for through
      its measured response to the landing (`Response`, the ARE rounds' own), up to three
      shifts; the ways whose rest came within 20 units were taken first and any solving way
      after that (the maintainer, 2026-09-23: a rest as near the diagonal as the ways
      allow; since 2026-10-05 the positions that hold the error are tried nearest the rest
      asked for, each with the three ways resting nearest it, 4.8). The config starts every stage at
      3250 and asks for `quadrant` 4 at `minXzSum` 0.67 (the maintainer's floor). What limits is the
      first oscillation, and the numbers say why. The first frame from idle: a stick sets
      Mario's speed to 8, the walking frame adds 1.1 less speed/43, and the slope adds 1.7
      times its steepness when he faces within a quarter turn of downhill and takes it
      away otherwise; the ground step moves floor-normal-y times that, 8.5 units downhill
      of the boundary and 7.0 uphill of it at tilt 0.69. A full step on both axes along
      the diagonal's chord needs 0.01 of the distance to the point 500 below the home
      times root two, 8.1 units at tilt 0.69, so only the downhill side of the boundary
      steps, and only for a few degrees past it before the axis stepping toward the corner
      falls short (`scratchpad/first_frame_window.py`, the model the numbers below are
      from: about seven degrees at 0.59, five at 0.65, three and a half at 0.69, two at
      0.73). Off the diagonal the chord toward the end that relaxes the steeper axis lies
      on the uphill side by the tilt's angle from the diagonal, so that end has a first
      frame only while the angle is inside the window (the committed rest, 1.5 degrees
      off, does; a z-heavy rest at 0.69 has no first frame toward the -z end and only the
      +z end, which sinks the +z edge). A stick chosen from that (the downhill boundary
      on the end's side turned a random one to eight steps of 256 toward the corner and
      walked back to one, the rule's end first and the other when idle and the rule's has
      no first frame, the end Mario faces once walking) was tried and is worse: first
      oscillations per 3,000 shots on seeds 6 to 12, the chord's deviations against it,
      14/100, 100/0, 2/0, 100/0, 100/0, 100/3 and 100/100 (the leg toward the boundary
      curves with the tilt into the far end and the roots lose their variety), so the
      chord's deviations stay, and the model says why they work: 5.6 degrees toward the
      corner lands inside the window from a rest near the diagonal. From every rest at
      0.65 or more the first oscillation stays at 0 with either stick: 0 in
      3,000 shots for eight rests, 0 in 10,000 for the 0.653 diagonal and the 0.693
      near-diagonal ones, with the rest's tilt floor loosened to 0.15 below the rest as
      well (the pellets die at the floor, 0.04 below the rest, well above the lava; with
      the floor loosened they use 0.08 and still find nothing, while the committed rest
      drops from 100 to 0, so the floor stays). The cause is the lava: a crossing has
      Mario at the point whose goal is the normal, and the platform there is below the
      lava once the normal's steepness (the root of the squares) passes about 0.53 (the
      surface at his feet is 2,880 below the home less the normal's dot with his position
      over its y, the lava 191 below that; the crossings seen lie at 0.44 to 0.55, most
      under 0.52). The first leg moves the normal along the chord, whose steepness grows
      with every frame from the diagonal, so from a rest of sum S on it the first crossing
      must come within the square root of (0.55 squared less S squared over two) over
      0.0002 frames: 27 at 0.593, 22 at 0.653, 18 at 0.693 (at 0.52: 23, 17 and 12), and
      the fastest first oscillation the search finds takes 15 frames from the rest, the
      usual 20 to 25. A death census (2026-09-24, a scratch build counting every rejection
      and every move that ends a pellet, from the 0.673 rest and the 0.573 one, floors
      0.6, 3,000 shots) puts the lava second-hand at most: no pellet dies on the lava
      check; from 0.673 the deaths are 19,600 turn-uphill moves and 12,400 return-run
      moves that find no stick keeping both leads (the goal a full step past the normal on
      both axes), 4,900 at the rest's tilt floor and 750 at the regime's, and they come
      within 20 frames of the rest; from 0.573 the same moves fail (12,800 and 21,500) but
      the pellets live to 30 and 99 frames and 6 cross. At the failing frame the x lead is
      0.1 or more and the z lead under 0.02 in 24,000 of the 0.673 deaths (16,000 of the
      0.573 ones): the swing runs the lead of the axis it steps inward far ahead while the
      outward axis's runs out, and the reversal needs both to cross the band in one frame,
      so the leads at the turnaround, not the tilt itself, are what the higher rest
      shortens the time to build; the maintainer recalls much older versions oscillating
      from starts above 0.7, which is consistent if those starts carried leads (the old
      lineup arrived at speed with 0.03 to 0.04 on both axes) or did not hold the error
      exactly through the first swing (the maintainer: they were exact). So the leads are the
      difference, and the geometry says why a rest further out cannot build them: the goal
      is Mario's position over his distance to the point 500 below the home, so the axis
      the swing steps outward gains less goal per unit of his motion the further out he is
      (0.00118 per unit at 324 out against 0.00165 at 189), and at speed 20 along the chord
      that lead grows 0.004 a frame against 0.01 nearer in, while the inward axis's lead
      runs away (per-phase medians of the first-oscillation pass: from the 0.573 rest the
      swing reaches the -x end with leads -0.085 on x and -0.18 on z and crosses coming
      back; from x-heavy rests at 0.653 and 0.673 it reaches it with -0.018 on x and -0.15
      to -0.21 on z and dies, and from z-heavy rests at 0.653 and 0.673 the only steppable
      first frame points at the +z end, the swing runs across to +x and dies with +0.24 on
      x and +0.02 on z; 0 first oscillations in 3,000 shots for all four). Reweighting the
      turn-uphill phase (run forward 7 or 10 of 10, or a straight frame) changes none of
      them (the 0.573 rest: 6, 26, 4 and 1 against 6). The old lineup ran outward from a
      low rest where the goal answers strongly and arrived with 0.03 to 0.04 on both axes.
      So the first swing is now steered by the leads (`LeadRun_1f`, the maintainer's go,
      2026-09-24): in the run-downhill and turn-uphill phases before the first crossing, the
      frame's stick is the one of a fan around the face yaw (two steps of 2048 either side)
      that leaves the thinner lead largest among those keeping both axes stepping, the
      second best one time in three for variety, each candidate played in a block that
      reverts and the chosen one for keeps; the uphill turn stays as the frame that moves
      the phase on and the turnaround is the search's draw. From the 0.573 rest the first
      oscillation goes from 6 to 100 in 1,031 shots on seed 6 (seven seeds in the
      changelog). At 0.673 it stays at 0 from either side of the diagonal: the outward lead
      reaches 0.013 at the turnaround because the swing meets the platform's edge some 130
      units out, seven frames at speed 20, which buy 0.03 of lead that the turnaround eats;
      a rest that far out has no room to build the lead its return needs, and the old high
      starts crossed by the single-axis reversal needle catalogued above, not by a swing.
      The maintainer's next thought (2026-09-25), a swing that reverses by walking at low
      speed without the turnaround action: the lead run's fan was widened to a quarter turn
      either side (kept: 100 first oscillations in 677 shots against 1,031 on seed 6 from
      the 0.573 rest) and the first swing freed of the turn-uphill phase's 16-speed floor
      (kept), and a return move was tried that walks back toward the other end at any
      speed, each frame the stick leaving the least outward lead on both axes among those
      keeping both stepping, the search drawing when to start it once both leads reach
      0.02, with a crossing starting the next swing in the phase machine. It found nothing
      from the 0.673 rests and cost the 0.573 rest most of its first oscillations (9 in
      3,000; the few crossings still came through the turnaround), so it is out again. The
      reason a walking reversal is hard is the band: an axis whose lead is L must, each
      frame, either keep stepping out (its goal moving at least 0.02 - L that frame) or
      jump back past the band (at least L the other way); a walking turn crosses the zone
      between too slowly unless L is within a frame's motion of 0.01 at that very frame.
      The lead arithmetic, which is why the 0.57 to 0.6 rests cross and 0.67 does not: a
      swing's return consumes an axis's lead by its goal motion plus 0.01 a frame, and the
      axis reverses on the frame its lead sits in [0.01, that motion], so at a return speed
      whose goal motion is 0.025 the chance per axis is about 0.6 and both axes cross within
      a few frames when the leads at the turnaround are 0.08 or more (what the 0.573 swing
      carries, -0.085 on x and -0.18 on z), while the turnaround's standing frames cost
      0.03 an axis first; from 0.67 the outward lead peaks near 0.03 (seven frames of room
      at speed 20, or none uphill: at steepness 0.51 the slope takes 0.87 a frame, what the
      walk adds, so the speed stays at 8 and every frame snaps), which the turnaround
      spends whole. The uphill-first-step design (the fixer setting the error at the last
      snap so a swing can run outward on the light axis) falls to the same arithmetic and
      is closed: the light axis's swing is uphill at that tilt and never reaches the speed
      that steps, and a swing with a downhill component steepens the heavy axis into its
      edge. The rest's radius is the lead budget, and 0.6 is about where it suffices, and the
      rest must sit on the diagonal: asked for at tilt 0.6, a rest 8 units off it, (-166,
      174), gives 100 first oscillations in 3,000 shots, while (-189, 152) and (-157, 198),
      20 to either side, give none (from the z-heavy side the swing runs at the +z edge and
      from the x-heavy side at the -x end without the lead it needs). So the fixer's
      near-rest tolerance was 8 units (was 20; since 2026-10-05 a bound of 20 on the positions
      the fixer tries, measured on the stage, 4.8): with it the floors 0.58 and 0.6 rest at
      (-166, 174) and (-172, 168), 0.613 both, and cross (100 in 3,000 and 100 in 2,613
      shots), where the 20 let a 0.58 floor rest 17 units z-heavy and cross never. The
      maintainer's config at the time (dr `startXzSum` 0.67 with a rest at 0.6, forcing the
      tilt to climb to 0.67 before any dip, and `minFirstCrossingSpeed` 25) found no first
      oscillation for those two settings besides. The maintainer then held to his memory of
      oscillations from starts above 0.7, and the pre-fixer config shows how those began:
      Mario idle at the target normal itself ((-0.18, 0.39), sum 0.573, at (-100, 218) from
      the home) and the initial phase ending only once the tilt had reached `minXzSum`
      0.69, the old lineup running it up with random sticks and handing over with speed and
      leads. That handover is back as a mode (2026-09-25): a `handoverXzSum` above the
      rest's tilt (the stage passes the rest's tilt in `NormalSpecsDto::restXzSum`; the
      switch was `startXzSum` itself for a day, which made the working configuration, a
      0.573 rest under a 0.6 regime floor, run the lineup by mistake) makes the initial
      phase the lineup, random sticks with the chord leg and a corner-ward lead run
      (`LeadRun_1f` toward the corner) mixed in, exiting at the tilt asked for, and the old
      moves take the swing from there. From the diagonal 0.573 rest it hands over at 0.69
      three times in 10,000 shots (65 to 115 frames after the rest, speed 17, leads 0.046
      on both axes) and the first oscillation from those three comes 100 times in 926
      shots: the oscillation at 0.69 is not the hard part, the lineup to it is. From the
      old-style z-heavy rest at the target normal the lineup never passes 0.593 (0 in
      10,000 at 0.6 and at 0.69). A corner-ward lead run alone cannot even start the
      lineup: straight into the corner from these rests the first frame moves the goal
      0.0095 an axis, under the step, the cross term of the goal's geometry cutting an
      outward move on both axes where it helps a chord step. `bitfs-turn --test`'s
      first-pass case sets `startXzSum` to 0 so that it checks the leg from the rest
      whatever handover the config asks for. The maintainer's direction then (2026-09-26):
      the start may be low, but every oscillation must build speed and tilt consistently
      without a huge shot count. A per-pass death census from the 0.573 rest (floor 0.6,
      3,000 shots a pass, seed 6) found the third oscillation's pass, 25 solutions in
      3,000, losing 49,000 pellets to moves that find no stick keeping both axes stepping
      and 18,000 to the regime floor, and the fourth 107,000 and 21,000: the same
      lead-starving turn the first swing had, in every swing. So the lead run steers every
      swing now, not only the first: the passes go to 37, 396, 43, 177, 137 shots and the
      last 124 in 3,000 on seed 6 (from 37, 1,439, 29, 25 in 3,000 and 818), 28, 1,456,
      25, 79 and 393 on seed 7; the first oscillation is the one pass still over a few
      hundred shots. Ten oscillations on seeds 6 to 8: the tilt at the crossings climbs
      two hundredths a swing (0.63 to 0.69 at the first, then 0.69, 0.71, 0.73, 0.75) with
      passes 2 to 5 at 25 to 182 shots, and every seed stops at the sixth oscillation,
      where 0.75 on the diagonal is the platform's lava ceiling: the oscillation count has
      to end before it, which the config's 5 does. The speed at the crossings stays at 13
      to 21; a lead run that took the fastest stick once both leads were past 0.05 built
      it (25 at the second crossing) and cost the passes their reliability (the first
      oscillation 33, 46 and 0 in 3,000 on seeds 6 to 8), so the thinner lead stays the
      score. A rest off the diagonal with the leg toward the diagonal would have
      the steepness fall first and give 24 to 28 frames at 0.67, but that leg's first
      frame is uphill and snaps; the one design that would open it is the fixer setting
      the error after that first step rather than at the rest (the step's snap is a few
      thousand ULPs, and the landing search would measure the normal one frame later with
      a stated stick), a change to the fixer's contract for the maintainer to decide. So
      the config keeps the rest at 0.593 (the maintainer's 0.67 finds no oscillation from
      any rest the fixer reaches) and the fixer's start at the movie's dive slide. The
      first leg toward the other chord end gives no first oscillation on any of the three
      seeds, so the leg's rule stands. The rule is the maintainer's "gain speed each crossing"; as it stood, from the rest
      the first swing was long and fast and later crossings could not beat it. The speed it
      climbs from is the config's to set (the maintainer, 2026-09-23): `minFirstCrossingSpeed`
      asks a forward speed of Mario at the first crossing, 0 asking none. The handover tilt cannot rise with this search: 0.55, 0.65 and 0.69 each
      give no first crossing on seeds 6, 7, 9 and 10 (the lineups themselves are quick at
      0.65 and 0.69, 100 in 16 shots, with no continuation, 112 to 201 blocks), against
      30 to 57 at 0.6; the maintainer expects it nearer the regime's 0.69, so raising it
      waits on the handover being solved;
      `platform` for the other stages; the edge as a knob
      (the target normal and `osc-final`'s quadrant pair express it today); and one
      decision for the maintainer, the oscillation starting at 0.6 for a regime of 0.69.
      The maintainer's own oscillations from years ago, traced (2026-09-26;
      `movies/bitfs-osc-final-jp.m64`, frames 3315 to 3604, with `dllcheck --trace` now
      printing the pyramid's normal): exact, every frame from 3365 on a full step on both
      axes through fifteen axis reversals (3316 to 3364 snap the normal into place by hand,
      the movie's own fixer). The oscillation is Mario running the chord across the corner,
      between (-361, -15) and (0, 364) from the home, perpendicular to the diagonal, so the
      normal trades one axis for the other and the tilt holds (0.693 and 0.713 turn about,
      the two axes reversing a frame apart at each end); the turnaround is the stick held
      back, `ACT_TURNING_AROUND` for five frames from 27 speed and the finish from 8 gaining
      1.7 a frame, downhill because the lagging normal keeps the platform tilted toward the
      end just left; speed 17 at the first reversal and 28 by the sixth, the leads 0.1 to
      0.28 mid-swing, a half period of 26 to 31 frames. The search's own five-oscillation
      solution (seed 6, from the 0.573 rest, the lead run in every swing) is the same
      motion: the chord from (-315, 70) to (-55, 316), the reversals none to three frames
      apart, speeds 16 to 25, the tilt 0.593, 0.633, 0.693, 0.693, 0.713, 0.733 at the
      crossings, two hundredths gained for each frame between the two axes' reversals when
      the second to reverse is the one stepping outward (the other order loses as much,
      which is what the regime floor rejects). What differs is the start alone: the movie's
      oscillation grew out of a nearly flat platform (0.03 at 3372), Mario at 200 to 270
      from the home with both leads 0.1 to 0.26 and the normal chasing him two hundredths
      a frame for 23 frames (0.233 at 3419 to 0.693 at 3442), the turnaround at 0.43 to
      0.51 while the speed was still rising, the normal catching up during the return; the
      pipeline starts from a rest, where the leads are zero and a swing adds only the
      frames between its reversals. That start tried in the pipeline (the fixer at
      `minXzSum` 0.3 rests at (-82, 89), tilt 0.333, 154,757 frame advances; the handover
      mode from it): to 0.69, 27, 20 and 14 handovers in 10,000 shots on seeds 6 to 8
      (against 3 and 6 from the 0.573 rest) and a first oscillation 0, 1 and 0 in 3,000
      under the 0.67 floor, the swings arriving at 0.733 and dying where their axes
      reverse in the inward order; to 0.5 or 0.6, 100 handovers in 36 and 35 shots, with
      balanced leads (0.09 and 0.09, 0.16 and 0.07) at 20 to 24 speed, and every
      continuation dead within five frames: the swing moves run on outward until the
      thinner lead starves, and the movie's answer, a turnaround at rising speed, the
      phase rules reject (a turnaround counts only from the uphill-turn phase, which a
      speed drop opens); without a handover the leg from the 0.333 rest gives 100 in 23
      shots and no oscillation, the tilt-must-not-fall rule below the regime and
      `minAxis` leaving a low swing no room (the floor is not the killer: under 0.6 the 0.69
      handover gives the same 27 and 0, the plain leg 100 and 0). So the movie's start needs the stage's rules
      to change (a turnaround from a rising run, and the floor and the monotonic climb
      deferred until the oscillation is established), the maintainer's rules and his
      decision; the working start remains the diagonal rest at 0.57 to 0.61 under a 0.6
      floor, whose oscillation is the movie's. The maintainer's direction on that
      (2026-09-26): the turnaround check generalized to the frame before having run uphill,
      carried by the metric so that no frame is loaded for it; the climb kept, with one
      shift outstanding at most; the rest deferred only if that is not enough. Built:
      `BitfsDrMetrics` records `ranUphill` (Mario's floor angle against his facing, the
      test `apply_slope_accel` makes) and `maxXzSum`; a turnaround begins only from a frame
      that ran uphill (before, only from the uphill-turn phase, which a speed drop opened),
      the run-downhill phase offers the turnaround move when the last frame did, and below
      the regime the tilt may sit at most 0.02 under its highest yet (before, it had to
      rise on every frame). Measured at 3,000 shots a pass, five oscillations: from the
      committed rest (0.613, floor 0.6) seeds 6 to 8 went 24, 2,764, 0; 23, 15, 55, 135,
      291; 25, 1,251, 66, 91, 87 before and 24, 1,420, 53, 17, 29, 0; 23, 6, 40, 83, 186;
      25, 12, 54, 77, 158 after (seed 6 further, seeds 7 and 8 fewer first oscillations);
      from the 0.333 rest under the maintainer's floors (0.67, the last pass 0.69) the
      handover at 0.6 runs through on seed 6, 44, 90 in 3,000, 48, 77, 57 in 3,000 and 111
      at the last pass, at 0.5 too (36, 72, 16, 57, 47 and 30), at 0.69 and without a
      handover still not (27 in 10,000 and 0; 23 and 0); seeds 7 and 8 at 0.6 hand over in
      31 and 38 shots and die within two frames, their ten kept lineups being the fastest,
      which run straight into the corner with the z lead at 0.01 to 0.04, where seed 6's
      ten kept a balanced one, by the sampled CSV. A lineup counting as the first pass's
      solution only with 0.05 of lead on both axes was tried on that reading and reverted:
      seeds 6 and 7 then hand over in 45 shots and nothing follows, seed 6's working
      start included, while seed 8 goes 44, 40 in 3,000, 123, 1,174 and stops at the
      fourth: the gate reshuffles which seed's roots continue rather than making them
      continue, so the viable roots are not the balanced-lead lineups the sample
      suggested. The pool is: with the stage's `maxSolutions` at 1,000 instead of 100
      (so the lineup pass keeps 700 lineups from 3,000 shots rather than the first 100
      from 40, and every pass likewise) the same start runs through on all three seeds
      under the 0.67 floor with the last pass at 0.69: seed 6 721, 218 in 3,000, 795,
      1,000 in 2,399, 417 and 408 at the last pass; seed 7 746, 1,000 in 1,847, 1,000 in
      976, 1,000 in 1,999, 471 and 186; seed 8 722, 79 in 3,000, 1,000 in 2,210, 551, 194
      and 46; 270 to 320 s a stage. That is the maintainer's ask met from a low start
      (every oscillation building speed and tilt, no pass over 3,000 shots) and the
      configuration for it is his to set: the fixer's `minXzSum` 0.3, `handoverXzSum`
      0.6, the dr stage's `maxSolutions` 1,000, `startXzSum` 0.67 and `minXzSum` 0.69.
      Open: whether `keepTop` (10) or the lineup pass's cap is the better knob, since the
      roots' variety, not the leads, is what the first oscillation needs. The committed
      pipeline's inconsistent runs (the maintainer, 2026-10-03: oscillations that progress
      quickly one run and stall early the next) had a cause of their own, found from four
      logged runs: the first-oscillation pass found its 100 solutions every time, but the
      direction commit after it read `solutions[0]`, an arbitrary solution since a run's
      solutions come back in block order, and when that one was of the minority direction
      the stage dropped the 97 to 99 others and carried 1 to 3 slow ones at tilt 0.653,
      from which the next pass made no block in 5,000 shots. The commit now follows the
      direction most of the `keepTop` fastest solutions took, and the stage logs each
      pass's hand-over. The runs that still stall after that fix have one mechanism,
      measured on 28 logged runs of `--stage dr` (2026-10-03, Release, 16 threads, the
      config's non-deterministic mode; a run takes 18 to 180 s): the leg hands over with
      the normal's x at about -0.22 and Mario near the pyramid's x centre, from where x
      decays 0.01 a frame to the `minAxis` floor (0.05) in 17 frames, frame 3340 to 3357,
      and the first swing has to carry Mario far enough toward -x to turn that decay
      around in time. The search finds such a chain in about half the passes: the first
      oscillation yielded 100 solutions in 12 of 28 passes and 0 to 15 in the rest; a slow
      pass's population never reaches frame 3356, a fast pass's recovering lineage stands
      200 units toward -x with x at -0.27 at 3357 and crossing 2 counted. It is neither a
      budget nor a roots problem: the leg kept to 1,000 solutions (first oscillation 364,
      1, 3, 3, 1, 291), 20,000 shots a pass (7, 100, 1, 6, 2, 100, one full yield at shot
      11,564) and a root restart every 10 shots (5, 0, 1, 100, 1, 100) left the odds where
      5,000 shots and 100 roots put them (15, 0, 100, 0, 3, 100); the stage ran through in
      2, 4, 4 and 3 of 6 runs, a thin pass of 1 to 7 solutions continuing about two times
      in five now that the hand-over keeps the fastest. A deterministic seed replays
      exactly (seed 6 twice, identical passes). The remedies are the maintainer's to
      choose: hand the leg over with x margin (its solutions picked by |x| rather than the
      first 100 found, or its end asked for earlier); let the pre-regime search see the
      margin (its fitness is speed and its bin holds no normal, so a recovering lineage
      competes on speed alone); a lower floor for the first swing (0.05 was chosen over
      0.13, which left it too few frames); or a retry of a pass that yields fewer than
      `keepTop` from the same roots under a derived seed, which bounds the stage's failure
      at the lottery's odds to the power of the retries without touching the search.
      Measured further the same day: what kills the slow first-oscillation populations is
      the lava, not the floor (at `minAxis` 0.02 and 0.0 the odds are the same, 0, 0, 100,
      100, 3, 100 and 100, 2, 0, 9, 0, 100, and the slow populations still end at frame
      3354, standing on the sinking +z end with a median clearance of 3 units over the lava
      at -3071, which the end loses at about 4 a frame as the tilt pours into z; the first
      swing's fitness is speed, speed is downhill, and downhill is the sinking end, so a
      run succeeds when a lineage happens to run toward -x early instead: every winner is
      190 to 220 units toward -x with 50 to 70 of clearance at its second crossing). And
      what carries the chain from one oscillation to the next, from the 58 runs'
      hand-overs: into the second oscillation, the speed at the first crossing, the
      turnaround's 16 (every hand-over whose fastest root was under 16.1 died, 10 of 10,
      whatever its tilt or count; every one over 17.5 continued, 26 of 26), which is what
      `minFirstCrossingSpeed` asks and the config now sets to 17 (six runs: 100, 0, 0, 100,
      1, 100 at the first oscillation, the 1 carried at 17.4 and through to 459, no death
      at the second oscillation); through the later ones, the tilt sum at the crossing,
      with a ceiling near 0.73 (roots at 0.69 to 0.71 gave the next pass 100 to 583,
      at 0.733 12 to 142, at 0.753 nothing, 3 of 3; the sum climbs about 0.02 an
      oscillation, so from a regime entered at 0.67 the ceiling is the fourth or fifth
      oscillation, the maintainer's own experience of years ago). Both are rules of the
      script now, configurable in `normalSpecs` (the maintainer's go, 2026-10-03, on his
      principle that a solution that cannot be continued is not one): `maxXzSum`, the
      ceiling the tilt of a solution carried into a next pass may not exceed, and
      `minLavaClearance`, the least height of Mario over the lava a state may have.
      Measured, neither value helps and the config asks none of either: a ceiling of 0.733
      starves the fourth and fifth passes, whose crossings mostly sit above it by then (of
      the runs reaching the fourth oscillation 1 in 3 through, against about 17 in 20
      without; applied to the last pass too, 0 in 5); a clearance of 20 gave the first
      oscillation 100 solutions in 5 runs of 6 and then 2 of 8, 7 in 14 pooled, the same
      one in two as without (10 and 5: 2 and 1 in 6). Two lessons: six runs cannot tell a
      coin flip from a fix, judge the first oscillation on fifteen or more; and pruning the
      drowning states does not make the search find the lineage that leaves the end, so
      the first swing's lottery stands, and what is left for it is steering. The search's
      base block is drawn uniformly from the table (fitness decides only which block keeps
      a bin), so a region's share of the shots is its share of the blocks, which is why the
      sinking end, where the population runs, takes the shots and the lineage that turned
      starves, and why a breakthrough comes early, while the table is small, or never.
      The steering rule built on that (the maintainer's go, 2026-10-03): `maxRetreat`,
      how far the first swing may fall back from the leg's end along the way to its
      target before the state is refused (90 in the config; the metric keeps the leg's
      end, `legEndX`/`legEndZ`, and progress is the displacement from it along the rough
      target angle), so the states that run on to the sinking end never fill the table.
      Measured 2026-10-04 on 16 sequential runs a setting with nothing else on the
      machine, the first oscillation (full, thin) and the stage through: none, 8 and 3,
      11; 90, 8 and 1, 9. The rule does nothing (60 cuts the turnaround's own overshoot of
      up to 90 units, 3 of 16; a first table taken while series overlapped on the machine,
      a queued series having started on a stale exit marker, had said 14 of 16 at 90 and
      was wrong: thread interleaving is what this lottery turns on, so one search at a
      time). So refusing the wrong-way states does not give the lineage that leaves what
      it lacks, and the config asks no `maxRetreat`. The first oscillation stands at about
      one in two full and two in three through with the thin hand-overs the speed floor
      lets through. A retry exists as a diagnostic, `passRetries` (0 in the config,
      none): a pass that yields fewer than `keepTop` solutions (the last pass, none) runs
      again from the same roots under the run's seed plus 7,919 times the attempt, its
      solutions pooled, each retry logged and given its own viewer tab. With 3, 16
      sequential runs went 13 through against 11, the first oscillation ending none and
      the three failures all at the last pass from roots at the tilt ceiling; but the
      maintainer's rule stands (2026-10-04): retries should not be needed, a retry
      re-rolls the lottery rather than removing it, so the committed config asks none and
      the first oscillation's cause is the open item. The other failure, a pass with
      no solutions in the middle of the stage (oscillation 3 of a run of 2026-10-06, and
      oscillation 7 of the run before it with `maxOscillations` 7), has its mechanism
      measured: the roots hand over just past the crossing heading for the -x end at 23
      to 26 speed, 10 to 22 units above the lava, with the x tilt already the larger
      component (0.37 to 0.43 against a z of 0.27 to 0.32) and growing as the normal
      follows Mario; the -x end of the chord is then 0 to 3 units above the lava when he
      arrives and sinks about 3.6 a frame, so the three frames of a turnaround put him on
      the lava (the pass's CSV has every lineage's last frames at 0 to 10 above the lava
      at the end, and three roots replayed by hand lava-boost on the turnaround), while a
      run toward that end is downhill, so the turnaround rule has no uphill frame to begin
      from either. The pass that succeeded turned there 23 to 75 above the lava with an x
      tilt of 0.31 to 0.34. The selection brings it on: `keepTop` keeps the fastest at the
      crossing, and speed there correlates with the x tilt (0.53 over the 16 hand-over
      candidates of the run's second pass, the fastest at 0.40 to 0.43 and 11 to 22
      above the lava, the slowest at 0.29 to 0.34 and 40 to 63 above), so the ten carried
      are the ten most likely to drown at the next end, and the pass dies when all ten
      are. Done the same day as a root rule, `minEndClearance` (20 in the committed config):
      a solution of a pass with a pass after it counts only if a turnaround begun from its
      frame would end that high above the lava, Mario running on to a stop at the game's
      4.8 a frame, the normal stepping toward him meanwhile and the face's height read
      from the collision data under the unit normal (`BitfsDrMetrics::TurnaroundClearance`,
      game-free; `test_bitfs_dr_rules.cpp` holds it to the recorded hand-overs: the three
      roots replayed at -20 to +3, the slower candidates at 33 to 59). It is the precise
      form of the `maxXzSum` ceiling the config turned off: the sum was the wrong proxy
      and starved later passes, where the floor under the turnaround is what fails, and
      the ranking among the roots that pass stays speed. A chord-end form was tried first
      and dropped: the fast roots ran 30 to 50 units past the measured end, so a fixed
      end put the dead roots at 15 to 21. Under the rule the same run, restarted at its
      second pass from the same roots, went through: 100 solutions at every pass to the
      sixth and 40 at the seventh, the carried roots at 0.672 of tilt where the dead
      ones had been at 0.692 to 0.712, in 42 seconds. And a pass under the speed rule that
      yields nothing no longer ends the run: the stage hands on the roots carried from the
      last earlier pass whose crossing heads toward the squish-cancel quadrant, held to the
      last pass's rules (`handOverFallback`, the maintainer's design of 2026-10-06, kept on
      2026-10-10 over two forms tried between, 4.12; the leg test's third part pins it with
      a pass made to refuse everything). What is known: the pass either
      produces a second crossing at turnaround speed within its first hundred shots a
      thread or produces only slow ones (12 to 16) that cannot continue; roots, shots,
      restarts, the tilt floor, lava clearance and the retreat limit do not move it. What
      is not known is what, pellet by pellet, keeps the turning lineage from arising in
      the slow runs: the next step is a census inside the first-oscillation pass (which
      rule rejects each pellet, at which frame, after which move; how many reach the
      turnaround and the second crossing) on a seed that fails deterministically against
      one that succeeds. Done 2026-10-04 on seeds 6 to 11 (three cross, three never do):
      the rules are not the killer (5,400 rejections of 200,000 scripts, lava included;
      55,000 pellets end because no stick keeps both axes stepping; 139,000 states
      validate, 2,500 of them turning around, 29,000 running after the turn, and in a
      failing seed none of those ever at the second crossing); the crossing lineages never
      left the leg's end (the first crossings 120 to 180 units toward -x, 260 to 280 out
      on +z, at speed 18 to 20, at frames 3349 to 3350, ten frames after the leg ended at
      about -110 and 240); the population at large runs the other way first (every
      turnaround the census could place begins 20 to 160 units toward +x, after the lead
      steering carried Mario out, where no crossing comes before the sinking end is under
      him). The reversal that can cross must come within a frame or two of the leg's end:
      an uphill frame, which costs about a unit of speed, then the turnaround, which the
      game refuses under 16, from a leg that ends at the first frame of 16, drawn as a
      one-in-eleven move followed by another; three seeds in six never draw it in time.
      Two changes at that source: `legExitSpeed` in `normalSpecs` (17.5 in the config,
      16 by default), the speed at which the leg hands over, so the uphill frame and the
      turnaround fit; and the first swing's move weights, the uphill turn and the
      turnaround drawn as often as the run while `currentCrossing` is 1, the later
      swings unchanged. With those two, the six seeds all find the first oscillation
      (100, 100, 100, 100, 100 and seed 6's 4; five run through, seed 9 dying at its
      fourth pass at the ceiling), where three found none before. The thin seed is the
      return's needle: a crossing is the frame the reversing axis's goal jumps a full step
      past the normal, about six units a frame toward the far end on that axis, and the
      after-turn moves ran the downhill angle, which from the sinking end points along the
      slope's axis and leaves the other axis to the deviation's luck (the first crossings
      came at speed 18 to 20, from the lineages that drew a heading well toward -z). A
      return that ran straight at the chord's far end (the rough target angle, a
      deviation of up to 2048 either side, four draws in six beside the two downhill
      runs) was tried on top and is worse, reverted: five deterministic seeds of six found
      no first oscillation and 16 runs gave 3 full, 6 thin, 7 none; the downhill run
      keeps the speed the crossing needs where the straight run loses it uphill. The two
      changes that stand, measured: deterministic seeds 6 to 11, the first oscillation on
      all six (five full, seed 6 with 4) against three before, with the weights alone four
      of six; 16 non-deterministic runs, the first oscillation found in 15 (9 full, 6
      thin) against 11 before, one run dying there, and the stage through 11 of 16, four
      of the five failures now at the fourth and fifth passes. The census of the fixed
      source, seed 6 (4 solutions) against seed 7 (100): both cross at the same place and
      moment, 140 units toward -x, 285 out on +z, at frames 3351 to 3352, eleven frames
      after the leg's end, seed 7's lineage with 12 units over the lava, which lived, and
      seed 6's with 10, which drowned before its next frame; the exit speed bought the
      turnaround but spent a frame or two of the leg, so the crossing lands at the lava's
      edge. Two changes tried at that. `legMinClearance` in `normalSpecs`, the least
      height over the lava at the leg's end for the leg to count as a solution, is wrong:
      at 60 (the leg's ends run 55 to 65) seeds 6, 7 and 9 found no first oscillation at
      all and seed 8 found it in 50 shots, where without it all four do, so it stays at 0
      as a diagnostic; why a higher leg's end crosses worse is not explained. The first
      swing's weights raised to three times in four against the run: the six deterministic
      seeds all full, but 16 plain runs found the first oscillation in 12 (7 full) against
      15 (9 full), so the weights stay as they were. The first crossing's speed floor at
      none: 15 of 16 found (7 full), 12 through, and one run carried a single root that
      made no block at all, which the floor is there to refuse; it stays at 17. The census
      says what the crossing is: Mario crosses in the frame his turnaround finishes
      (`ACT_FINISH_TURNING_AROUND`, 17.6 speed, facing the target), both axes reversing by
      a full step in that one frame, 10 to 12 units over the lava, and the lineage that
      lives is the one the search plays on from (seed 7's 15 crossing states had 119
      children a frame later, seed 6's 49 none). Two leads open. The deterministic runs
      find the first oscillation far more often than the plain ones (11 full of 12 seeds
      against about 8 of 16 runs, the crossing by the twelfth shot a thread against the
      hundredth or never), with the same per-shot statistics. The threads' race is not it:
      on one thread (no race) seeds 6 to 11 found the first oscillation full in 4 and not
      at all in 2, at the plain runs' odds (3 full, 3 thin, 2 none of 8 on sixteen threads
      the same hour), so what helps the deterministic mode is its lockstep itself, the
      threads advancing a move at a time in turn, which is not understood yet. A return
      frame that crosses the moment a stick makes it (a fan of nine sticks around the
      downhill angle each return frame, the first whose frame reverses both axes toward
      the target, at the first crossing's speed floor) was tried and is out again: seeds
      6 and 7 thin (3 solutions each) where the plain return had seed 7 full; the stick is
      not what the double reversal waits on, the two leads' timing is. Nor do the leg's
      roots: every leg solution carried (`keepTop` 100) gave 8 full of 16 plain runs, the
      ten fastest 4 of 8 the same hour. And the deterministic mode's edge was the seeds:
      sixteen fresh seeds (12 to 27) in that mode found the first oscillation full in 8,
      thin in 2 and not at all in 6, the plain runs' odds; seeds 6 to 11, reused for every
      build's trial all day, are a lucky set, and a binary trial on them says little (a
      lesson, with the earlier one about six runs). So every setting tried leaves the
      first oscillation at about one pass in two within 5,000 shots: the crossing's rarity
      is the swing's own, a double full-step reversal at the first crossing's speed in the
      last frame or two over the lava, and the search's uniform draw finds it at a rate the
      budget decides, though not alone: at 15,000 shots a pass 12 of 16 came full (one in 11,626
      shots) and one still found nothing, its table saturated near 3,400 blocks with 10,000
      shots re-firing the same owners, so the bins decide what is reachable (the pre-regime
      bin held the cell, four yaw quarters, the action and the phase, nothing of the leads,
      the speed or the tilt's progress). The richer bin, the first swing's leads in 0.005
      regions, its speed in 2-unit regions, the z normal and the yaw in 32 regions beside
      the cell, is the fix on the search's side: the first oscillation's pass keeps about
      20,000 blocks instead of 3,400, and 16 plain runs of the committed config found the
      first oscillation in all 16 (13 full, the thin ones 8 to 22) against 15 (9 full); the
      4 that then failed died at the last pass, the climb. And the one lever
      that moved everything was the rest's tilt: the fixer asked for 0.55 rests at 0.573
      (frame 3327, normal (-0.289, 0.284)), and from there 16 of 16 plain runs ran through,
      the first oscillation found in all (9 full, 7 thin, every thin one carried on) and the
      last pass 54 to 1,505 solutions at tilt 0.693, against 11 of 16 and 20 to 450 from the
      0.613 rest, whose runs die at the last pass with roots at 0.753. The lower rest gives
      the first swing its margin over the lava and the climb its room under the ceiling at
      once; the maintainer took it the same day: the fixer's floor is 0.55 in the config
      (the rest at 0.573) and the oscillation passes fire 2,000 shots instead of 5,000. The two together, the richer bin from the 0.573
      rest: 16 of 16 plain runs through, the first oscillation's pass 46 to 100 solutions
      in every run (never under 46 where the 0.613 rest's thin passes were 2 to 22) and
      the last pass 19 to 3,434, runs 38 to 161 s (the richer bin's tables, up to 184,000
      blocks in a last pass, cost the time). What the later swings have that the first
      lacks, and an alignment after the fixer must produce (the maintainer's direction,
      2026-10-04): a Mario already running the chord with the normal lagging him equally
      on both axes, so the end ahead is uphill, the turnaround legal anywhere near it, and
      the two leads reach zero in the same frame on the way back. From a standing rest the
      only such run is the leg itself, and the leg's end decides whether its lead-building
      run has room: toward A, the +z edge, it is cut off at about 0.03 of lead by the
      sinking end; toward B, the -x side, the later swings turn with room. The leg points
      at A on a measurement from the lineup era ("the other end gives 0 on every seed",
      which no longer holds: B leaves the rest as well);
      the leg pointed at B (the two signs in `FirstLeg_1f` negated) leaves the rest as
      easily as toward A (100 legs in 16 shots) and on 16 plain runs of the current config
      found the first oscillation in all 16, full in 6 (407 to 1,526 shots), 14 through:
      better than nothing, not the later swings' pace. Its baseline, the leg toward A on
      the same config, and a census of the B source reading the first swing against the
      second in one run, are measured. The baseline is the same: 16 found, 6 full, 15 through,
      so the leg's end is not the lever. The census (seed 6, the B source) names what is:
      the second oscillation's pass runs 93 percent of its moves as the lead-steered run in
      the turning-uphill phase, 0.8 percent failing, turnarounds beginning over seventeen
      frames, 178 drownings in 52,000 states, 100 solutions in 16 shots, because the normal
      is still on the far side of the center from the crossing it starts at, so the chord
      ahead is uphill and the turnaround legal anywhere. The first swing's pass runs the
      downhill run and the return, 7 to 22 percent of its moves failing, because the rest
      is an equilibrium: the normal starts at Mario and chases him from behind, the chord
      is level and then downhill, the uphill frame the turnaround rule asks for never comes
      on it, and the lineages that veer to find one hit a wall (toward A the lava, 4,700
      drownings; toward B the quadrant floor, 5,574 states refused in the frame the z
      normal reaches `minAxis`), 48 states crossing in two frames. Being measured: the
      first swing's turnaround freed of the uphill rule (the move's offer and the
      validation, `currentCrossing` 1 only), on the B source: 16 plain runs, the first
      oscillation full in all 16, in 161 to 517 shots (median about 290) where the same
      config and rule took 737 to 2,000 and came full in 6; 15 through, the one failure a
      dead root at the fourth pass; runs 21 to 51 s. The rule was written for swings that
      start at a crossing, where the end ahead is uphill; the first swing starts at an
      equilibrium, where it is not, and the rule made it veer into the wall. With the leg
      toward A, the committed end, the same exemption: 16 of 16 full, 163 to 1,757 shots
      (median about 430), 15 through, the failure at the last pass; so the exemption is
      the fix and the leg's end a preference (B's first pass is about a third quicker).
      The exemption stands (the maintainer, 2026-10-04: "definitely keep it"), the first
      swing's `currentCrossing` 1 freed of the rule in the turnaround's offer and in the
      validation; the leg stays at A. A regression case guards it in `bitfs-turn --test` (the
      maintainer's ask): in every corner, the config's target normal mirrored into it, the
      fixer rests and the first oscillation's pass finds at least 200 solutions within
      2,000 shots, one thread, deterministic; the stage's per-pass yield (`passSolutions`
      on the solution set) is what it reads. The bar was the pass's own cap until
      2026-10-12, when the cap went to 1,000 for the pool's variety and the corners found
      768, 530, 1,000 and 772 within the budget; the maintainer set the bar at a fixed 200
      ("530 is still plenty" for the ten the next pass carries). The case reads the dr
      stage's pool cap and `keepTop` from the config it is given, so its yields follow
      them: under a working-copy config with the pool at 10,000 and `keepTop` 100 the
      same build found 768, 606, 425 and 1,047, and passed. The probe behind it: the fixer rests in corners 1 to 3 as in 4
      (frames 3325 to 3329) and their first oscillations came in 155, 214 and 142 shots on
      16 threads. After it, the climb: the sum rises about 0.02 an oscillation and the
      fifth pass works at the lava's limit. The fixer is at its limit (rests at 0.65 and
      above drown the first swing, off the diagonal it has no first frame).
      The maintainer (2026-10-13), for when the ending is settled: perhaps the brute forcer
      run separately on every error pair the fixer can reach and every relevant sum and
      difference of the normal. The scale, from 4.8's count and the corner resource's
      timings (the fixer 0.3 s on one thread; the dr stage about 84 s and 50,000 ending
      shots about 15 s on 16 threads): a setup has 28,147,276,212 pairs, and a run for
      each, at least 100 s, comes to some 90,000 years; the fixer alone, run 16 at a time,
      to about 17 years. The sum and difference pick a cell, one 0.01 step on each axis,
      and every cell holds every pair exactly once, as one float. So the cells are what
      can be enumerated: a setup has at most about 2,300 (48 steps on each axis over the
      oscillations' 0.13 to 0.61), so at most about 37,000 runs for the 16 setups, some 40
      days at 100 s, and fewer cells are relevant. The untargeted ending already records
      each squish cancel's exact normal (`probeNormX`, `probeNormZ`), and a targeted run
      (4.8) is the way to an exact float in a working cell. Open, to measure first once
      the ending is stable, with a few hundred pairs run on one working cell: whether the
      pair changes whether a squish cancel happens there. Within a cell a pair moves the
      normal at most 0.005 on an axis, under 2 units of the squish edge's height (the
      top's half-width is 307) against the catch window's 20.
      The sweep over the hand-over's cells, taken up from 4.12 when it closed
      (2026-11-22; the maintainer: the lag is a setting, and the plan is to run over many
      values of it). A cell is chosen in the config. The oscillation stages' tilt windows
      (`minXzSum`, `maxExitXzSum`) set the sum, and `minCrossingAxisDiff` sets a floor on
      the difference: at a tilt T a value D admits the crossings whose steeper axis is at
      (T + D) / 2 or more. The stage hands on its fastest crossings, which are the ones
      nearest that floor, so a run mixes neighbouring cells: with the floor at 0.27, 69,
      29 and 2 of 100 hand-overs over three cells. `oneCell` holds a run to one cell,
      the first whose difference is at that floor or over it (below). The first cells were
      measured by hand on corner 3 (4.11, "The tilt raised by the config"). The committed
      settings, a tilt of 0.665 with the normals (-0.177, -0.488) and (-0.167, -0.498),
      64 and 34 of 100 hand-overs, give 63 to 119 squish
      cancels in 500,000 shots, 20 to 30 of them by the dive recover (4.11). Three
      settings of the floor at a tilt of 0.685 give 0, 0 and 1. At 0.705 the final
      oscillation finds no crossing. Still to do: a way to run
      the pipeline over a list of cells and collect, for each, the hand-overs (how many,
      their speed, the run's peak) and the ending's squish cancels by approach. Today
      that is a config copied and edited by hand for each cell, about 13 minutes a cell
      on 16 threads (35 s for `dr`, 5 minutes for `dr-final`, 7 for the ending). The
      other settings 4.12 left unmeasured vary the same way where they matter: the moves'
      weights, `maxOscillations`, the rest's tilt, the speed rule. Two things to know
      when reading a cell. A dive recover's squish cancels are one lineage a run (4.11).
      And the ending's count differs by more than twice between two runs of the same
      binary on the same hand-overs (121 and 46), so a cell wants several seeds, or a
      count of lineages in place of squish cancels.
      One cell a run (`oneCell`), since 2026-11-23. The maintainer asked for hand-overs
      that are alike, and then whether the cell had to be picked at all. It does not.
      The tilt window holds the sum of the two axes. Along one tilt the cells' differences
      lie 0.02 apart. So the hand-over's cell is the first whose difference is
      `minCrossingAxisDiff` or more. A solution of the last pass must be in it, as it
      must have the window's tilt, and the rewind hands on only such solutions. At the
      committed 0.3 the cell is (-0.177, -0.488); 0.32 gives (-0.167, -0.498). In a run
      every crossing in a cell has the same two floats, so that is one exact normal. The
      rule is on in the committed final oscillation stage. A run of it found 200
      crossings in the cell and handed on the 100 fastest, and the ending from them
      found 47 squish cancels, 28 by the dive recover and 19 by the brake. It is on as
      well in the final oscillation stage of the ending off the +x edge (4.27), whose
      cell is the same one with the two axes swapped, (-0.487, -0.177). It is off in
      the `dr` stage: the final oscillation starts from its crossings, whatever
      their cell. The rule replaced a check on four windows, two for
      each axis, which the 2023 code had and no committed config had used since February
      2024. Its values had to be set by hand for each cell, and the ones in the config
      fitted none of this setup's crossings. The two one-cell runs below were made with
      it, the windows set to each cell.
      Without the rule the committed setup's final oscillation found 417 crossings
      (one run): 199 at (-0.177, -0.488), 146 at (-0.167, -0.498) and 72 at (-0.157,
      -0.508). Its 100 fastest were 64, 34 and 2 of them (63, 36 and 1 on 2026-11-21),
      40 with a probed run of 37 or more. Most squish cancels come from the smaller
      group, the 34 at (-0.167, -0.498). Over four runs with `landingBand` off, 380 of
      482 came from them: 234 of the brake's 269, 133 of the dive recover's 199 and 13
      of the run-off's 14.
      Held to one cell (the final oscillation and the ending from the same `dr`
      solutions, one run a cell, the runs sharing the machine): at (-0.177, -0.488)
      the stage found 195 crossings and handed on 100, 30 of them with a run of 37 or
      more, and the ending found 82 squish cancels, 6 by the brake from 5 lineages and
      76 by the dive recover from 25. At (-0.167, -0.498) it found 153 and handed on
      100, 8 of them with a run of 37 or more, and the ending found 163: 72 by the
      brake from 39 lineages and 91 by the dive recover from 30. Every solution
      replayed on the game. So each cell alone gives squish cancels by the brake and
      by the dive recover. Neither cell covers what the two
      do together. Over the 14 runs counted in 4.11 (1,861 squish cancels) the squish
      cancels have 13 different normals at the squish: 6 reached from both crossings,
      4 from (-0.167, -0.498) only and 3 from (-0.177, -0.488) only. One of the 4 is
      the brake's second most frequent, (-0.307, -0.218), with 416 of its 1,457 squish
      cancels. So the whole range needs a run for each cell, or the mix the stage
      hands on without the rule. The two counts above are one run each, and a count
      differs by more than twice between runs.
- [ ] **4.7 A solutions database.** Store the input files (or compressed versions) with
      numerical data about each, queryable and filterable. Nothing exists yet; the per-stage
      solution files from 1.4 (`solutions/<stage>.json`: diffs plus named metrics) are the
      nearest thing and a natural import format.
      Taken up 2026-12-03 on the maintainer's word: a cloud store shared with a few named
      people, free or cheap with no way for the bill to grow, every sweep and targeted run
      published, each row with its run's seed and commit, publishing only from a binary
      whose checksum is its commit's, and the movie of any row fetchable. The design is in
      [docs/solutions-database.md](docs/solutions-database.md). All five of its pull
      requests are built: the round trip on a local folder, the database viewer, the
      official build with the rerun, the store on R2, and the bully pushes (below). What is
      left is the check of a reader's key, which comes last.
      The maintainer's decisions, the same day:
      - A row leads back to its movie in two ways, and both are supported: its inputs
        stored in the run's tree, or a rerun of a deterministic run from its seed.
        `deterministic` is a column. He does not take it as given that inputs stay as
        cheap as measured below, since the runs to come start from other source movies
        and scenarios; so a run's input cost is measured when it is published.
      - No host that puts a hard limit on the size. That rules out the free tiers; what
        is left is storage billed by the gigabyte.
      - Only CI's build of a pushed commit may publish, its checksum on a GitHub release:
        agreed as proposed.
      - No kind of filter is assumed. A reader has the whole of SQL, and the answer for a
        filter the rows' order does not help is a local copy of the files.
      - The bully pushes that cancel each squish are stored too: a small table of the
        pushes the probe can make, and in each squish cancel's row the list of the rows
        whose push cancels its squish. They are worked out when a run's solutions are
        exported, not in the search. The ending's probe stays as it is, and the stage's
        CSV gets none of it for now (4.31).
      - The host is Cloudflare R2. Sixteen hosts were compared for him that day, with
        what users say about them, and the comparison recommended Backblaze B2 for its
        price. He chose R2: he can afford it ($7.80 a month at the planning size as
        planned then, downloads free) and judged it the more reliable. A week's test from two Windows
        home machines comes before the first real upload.
      - The export places the bully through a metric script derived from the ending's,
        used by the export only, that plays every placement through the probe's own
        step for one placement and leaves the probe's loop as it is. He extended hard
        rule 1's exception to it.
      - The list stays and no bit masks go beside it: queries have to join the pushes to
        the table, to filter on the push's distance and the bully's angle.
      - The angle is the angle of collision, the game's `pushAngle`, by its actual
        number. The knockback reads only its HAU, so 4096 angles are all it tells apart,
        and the table has a row for each of the 26 distances at each of them: 106,496
        rows. A squish cancel's list holds the row numbers of its pushes, and the probe
        stays as it is. On made-up angles the list is 19 bytes a squish cancel where the
        list of placements was 6.6: a row is 65 bytes where it was 53, $9.60 a month at
        the planning size where it was $7.80. The real pushes took 11.9 bytes a row, with
        their summary columns (2026-12-04; below).
      - What reads the store: DuckDB, on the plain Parquet files that the store's
        manifest names, told that the files never change. A DuckLake catalog built from
        the manifest at every publish is planned as an index a reader downloads. He had
        asked what there is besides DuckDB, and took this recommendation.
      - Which DuckDB: 2.0, with `async_threads = 8` among the settings `sc_db.py sql`
        prints, his choice of 2.0.1 over 1.5.6 after the week's first evening. The
        catalog needs 2.0, and the setting lets several heavy queries share a home
        connection. `sc_db.py` therefore needs Python 3.11 or later.
      - Counting and filtering over terabytes of rows has to be fast (the maintainer,
        2026-12-05), past the planning size of 10 billion rows (520 GB): a few seconds at
        best, under a minute at most, for any filter. As the design has it ("Filtering"),
        that is a mirror's: a reader who wants the speed keeps a mirror of the store on an
        SSD and reads it with `--store`, and one without reads R2, which slows as the
        store grows (his decision the same day). A publish stays small, the viewer's
        binning keeps a result small, and a mirror downloads the store once and then what
        is new.

      The account on R2 is set up (2026-12-03): the bucket `sm64-bitfs-squish-cancels`
      and the publisher's key (docs/solutions-database.md, "Setting up the store on
      R2"). The week's test ran its first evening that day on his machine alone, with
      four files of 1 GB under `weektest/` in the bucket (the design, "Before the first
      real upload"). A narrow filter took 0.5 to 1.5 s on a first query and a repeat 1 to
      260 ms. A scan ran as fast as his connection downloads, 37 MB/s. rclone copied the
      store back and the copy checked. DuckLake on DuckDB 2.0.1 skips files properly, and
      serves a mirror once its paths are relative. DuckDB 2.0.1 needed `async_threads =
      8` for four heavy queries at once, and it fetches more than 1.5.6 for whole rows
      and for the pushes question.
      Still to run: the daytime and the other days, a reader's key on a second machine,
      and the reads billed against the bucket's metrics.

      He gave the go for the building the same evening, in five pull requests, each ending
      at a check of its own (the design, "Build order"): the round trip on a local folder,
      the database viewer, the official build and the rerun, the store on R2, and the
      pushes.

      The first is built (2026-12-03; the design, "Built"): the run manifest beside every
      stage's solutions, `bitfs-turn --export-row` with its test, and `scripts/sc_db.py`
      with `publish`, `sql` and `m64` on a store in a folder. Ending runs on the committed
      config were published to a folder, filtered with SQL, and rows' movies were made on
      the game and checked bit for bit. `sc_db.py` has no test in CI yet: the round trip
      was run by hand, and the input tree was checked on made-up rows from a script that
      is not in the repository. `publish` takes runs made on bitfs-sbb's build, the one CI
      runs and readers get, or on wafel v0.8.1, the JP build every test and run on the
      maintainer's machine uses (the maintainer, 2026-12-04; the design, "Which game
      builds a run may be made on").

      The second is built (2026-12-04; the design, "Built"): the database viewer,
      `analysis/db_viewer.py`, on a store in a folder. Its plot draws an arrow for each row
      of a result, 200,000 at the most, as the viewer does. A result with more rows is
      binned by a query that the app writes into the query box, where its bin sizes can be
      read and changed, and the table lists the bins with their counts; zooming only
      magnifies (the maintainer, 2026-12-04). Three lines above the plot give the base
      query's rows, the binned result's bins and the bin size (the maintainer, the same
      day). Both viewers' plots are square to their units unless an Equal scale box is
      unticked, and redraw once a resize has ended (the maintainer, the same day). The
      viewer's filter panel and its arrows moved into `analysis/viewer_shared.py`, which
      both import; docs/viewers.md is the spec of the two viewers and of that module. The
      move left the viewer's images the same byte for byte, and a CSV is read as fast. The
      equal scale, added later, changes the images of a tab without a fixed view: a unit
      is now as long across the plot as up it. The database viewer was checked against
      plain SQL by a script, and driven through every step of its window, on the 100,000
      squish cancels the first pull request published and on results of 300,000 and a
      million rows made from them. Neither it nor `sc_db.py` has a test in CI yet: those
      checks ran from scripts outside the repository, and making them tests that CI runs
      is still to do.
      Two things were left for the store on R2, the fourth pull request, and it did both
      (below): the panel's counts were measured over R2 and made to skip what a filter
      cannot pass, and the viewer takes `--store`, R2 by default, a mirror among the
      stores it opens.

      The third is built (2026-12-04; the design, "Built"): the official build and the
      rerun. A workflow of its own, `.github/workflows/official-build.yml`, builds
      `bitfs-turn` with the instruction set fixed at AVX2 and the commit and the branch
      built in, on every push to `master` and by hand for a branch. It releases the binary
      as `bitfs-turn-<commit>`, never replaced, then makes one deterministic run on two
      runners of different Windows images and compares the two. The maintainer's decision
      (2026-12-04): that check runs with every official build, and not in PR CI, since the
      framework does not depend on the official build. `sc_db.py publish` takes only the
      official build's runs, checked against the commit's release by SHA-256.
      `bitfs-turn --export-solution` runs an ending stage again and makes the movie of
      one of its squish cancels. `sc_db.py m64` uses it for a run that stores no inputs,
      and keeps the rerun for the run's other movies. All of it was checked on the
      maintainer's machine. A release was served from that machine in GitHub's place, and
      the checks ran from a script outside the repository, as the first two pull
      requests' did. The workflow first ran the same day, from the pull request's branch:
      for that run it was set to run on pushes to the branch too, and it was set back
      before the merge. It released the official build of the branch's commit and made
      the determinism check's run on two GitHub runners, and the maintainer's desktop
      made it a third time with the same release. The three runs were the same in every
      value compared, on two kinds of processor and three versions of Windows. So a
      deterministic run is shown to repeat on another machine, for this run of 5,000
      shots, and every official build checks it again.

      The fourth is built (2026-12-04; the design, "Built"): the store on R2. `sc_db.py`
      works on the bucket by default, `r2://sm64-bitfs-squish-cancels`, with a reader's or
      the publisher's key from the environment, which it never prints. Its writes are
      conditional, so two publishes at once both get their runs in when they go to
      different setups. Of two to the same setup, the second is refused and has to be run
      again, since its check for duplicates did not see the other run's rows (below). DuckDB writes the
      store's files now, 12% smaller than pyarrow's. `mirror`, `retract` and `merge` are
      built. The maintainer's decisions that day: an upload that leaves R2's price over $20
      a month is asked about even with `--yes`, and a mirror is opened with `--store`, by
      `sc_db.py` and the viewer alike, with no `--mirror`. Over R2 the viewer's panel now
      counts under a `WHERE`, lists a column's values once a session, and takes a range
      over every row from the files' statistics. On the week's test files, 68 million
      rows, its counts and ranges fetched 25 to 62 MB where they had fetched 561 to 1,939,
      with the same answers, except under a wide filter (docs/viewers.md, "What it
      costs"). A script outside the repository checked it all on a folder and on a test
      folder of the bucket, which it deleted after: the third pull request's round trip
      again, the conditional writes, two publishes at once, a retract and a merge, and a
      mirror; 35 checks passed. The first runs are published to the bucket: two full runs
      of the pipeline on the committed config by master's official build (1a74e7b), with
      only the viewer and the movie export off, 81,907 and 86,319 squish cancels with their
      inputs, 38.7 and 39.0 bytes a row. A mirror of the store answered as R2 did and made
      the same movies. Open:
      - A reader's key. This pull request was to end with that check; it comes last
        instead, after the fifth pull request, and until then everything uses the
        publisher's key (the maintainer, 2026-12-04). It needs an "Object Read only" token
        on the bucket, which only the maintainer can make (the design, "Setting up the
        store on R2", step 6). The check will also show two answers of R2 that are so far
        only expected, each of which `sc_db.py` turns into a message: a 401 for the key of
        a deleted token, and a 403 when a key that may only read tries to write.
      - Under a wide filter the panel's ranges still read the columns no filter names
        wherever rows pass. For a filter that a fifth of the 68 million rows pass, they
        took 18.9 s and 693 MB of a first Run's 26.7 s, where the plot took 6.6 s and 238
        MB. The ranges are exact by design: each column's least and greatest over the rows
        the other filters pass. A cheaper range changes what the panel shows: the whole
        store's range from the statistics while a filter is in force, or ranges only on
        request, or only on a mirror. Which is his to decide and open. It matters most to
        a reader without a mirror. The viewer's binning keeps a result small, but not what
        is read: DuckDB fetches the columns a query uses for every block of rows it cannot
        skip. Reading R2 on his line, a Run with the panel's exact ranges stays under a
        minute up to about 150 million rows for a filter on the columns the store is
        sorted by, and up to about 65 million for a filter on any other column, which can
        skip no block; a binned plot alone, up to about 600 and 190 million; a count on
        one such column, up to about 700 million. The store held 168,226 rows on
        2026-12-05. On a mirror on his SSD every query of the week's test stays under a
        minute up to about 5 billion rows, scaled up from that test. At 1 TB the processor
        sets the pace there, and the panel's exact ranges and a plot of every row take
        about 2 minutes (the design, "Filtering", has the measurement). Set aside that
        day, for his decision on the mirror: a rented server that runs the queries for
        readers, at 99 to 259 euros a month for 8 to 16 cores at Hetzner; Basin SQL,
        Cloudflare's engine next to R2, at $2.50 per TB read billed to the owner with no
        cap, on Iceberg tables, for which the store's files would have to be rewritten,
        since they hold no setup columns, which only their folders' names carry; and
        counts per cell of a grid written with each publish, which serve only the grid's
        columns at its bounds.
      - Neither `sc_db.py` nor the viewer has a test in CI yet, as before: part 4 was
        checked from scripts outside the repository too, and so was part 5. One case for
        such a test: a store none of whose files has a column of the table. The store on
        R2 was one after part 5, and a query that named the new column failed there
        (below).

      The fifth is built (2026-12-04; the design, "Built"): the bully pushes (4.31). After
      an ending's search, and a corner stage's replay check on the game, the pipeline
      replays the solutions once more on the stage's own resources, a thread for each: on
      the corner for the committed config (the maintainer, 2026-12-04). On the frame
      before the squish it plays every placement of the bully, through the export's
      metric script, `BitfsScEndingPushes`. Each solution then lists the pushes that
      cancel its squish, by their numbers in the table of pushes, with their count, the
      shortest and the longest, and the placements played. A squish that the replay
      cancels another way than the search recorded is a desync, and the run stops (hard
      rule 1); none has. The maintainer made the replay check optional the same day, for
      the time it takes: a stage with `"replayOnGame": false` skips it, and each row
      records whether its squish cancel was played on the game (`checkedOnGame`).
      `publish` writes that column where it refused such a run before. `sc_db.py` stores
      the list in the row, `pushes`, and writes the table of pushes, `bully_pushes`, with
      a store's first publish. It refuses a run whose lists are not as `bitfs-turn` writes
      them, and `m64 --push` plays one push of a row through `bitfs-turn --export-row
      --push`. `scripts/ending_coverage.py` counts a run's squish cancels by their pushes.
      Measured on an ending of the committed config from the `dr-final` hand-overs of
      2026-12-02, which kept 100,000 squish cancels in 365,272 shots on 16 threads: 55.4
      placements played a squish cancel, 31.4 pushes that cancel it, every squish cancel
      kept, in 101.5 s on 16 copies of the game against the search's 377 s. Made again
      with the pushes on 16 corners, the same ending's pushes took 11.3 s and its
      replay check 668.4 s. Published to a folder, the pushes took 11.9 bytes a row
      with their summary columns, where the design had planned 20, and `m64 --push`
      played a push of a row. Two tests in `bitfs-turn --test` check it against the game.
      On the maintainer's example the export's probe leaves the game as a plain replay
      does, its first push that cancels is the ending probe's, and each of the 63 pushes
      that cancel gives the game's facing and speed bit for bit through the knockback
      rebuilt from the decomp. On an ending run's 12 squish cancels nothing is dropped,
      the pushes worked out on the corner are the same as on three copies of the game,
      and each row plays the same pushes. A deterministic ending of 920 squish cancels
      wrote the same solutions file, byte for byte, with its pushes worked out on the
      game and on the corner. Found after the merge: a query that named `checkedOnGame`
      failed on the store on R2, whose files all came before the column. DuckDB gives a
      view only the columns its files have. Each view now has every column of its
      table, empty where no file has it, and the queries read what they read before (the
      design, "Built"). Open: the reader's key, as above.

      The database viewer starts with a double click and no argument (the maintainer,
      2026-12-05; the design, "Built"). He found starting it from a console with the
      store's path awkward. A launcher beside it, `analysis/db_viewer.cmd` on Windows and
      `analysis/db_viewer.sh` on Linux, starts it, with no console window on Windows. The
      store is chosen in a window of the app, which lists this machine's mirrors and the
      store on R2 and takes any store. It is the app's first window and waits for the
      reader, with the store chosen last in its box, which a settings file of the user's
      keeps. A store that cannot be opened is refused in that window, with the reason. A
      publish goes to the store and to its mirrors (his ask the same day): `mirror` puts
      its folder on a list of this machine's mirrors in that file, and `publish` brings
      the mirrors of the store it published to up to date, each with the setups and
      tables it was made with. Scripts outside the repository checked it on folders, with
      a full mirror and a partial one (27 checks), and drove the app through its start
      and its store window and started it by its launcher (16 checks). Open:
      - Updating a mirror from the app. He left it for later: he is thinking about how
        partial updates will work.
      - `retract` and `merge` do not bring the mirrors up to date; the next publish does,
        or `mirror`. Until then a mirror still shows a retracted run's rows. He asked for
        the publish; whether the other two changes should go to the mirrors as well is
        his to decide.
      - Nothing of it has run on Linux. No Linux machine was at hand, so the launcher's
        paths were checked under Git Bash only, and the app's window and its settings
        file's place on Linux are not checked.
      - A mirror removes the files a merge replaced as soon as it is brought up to date,
        where the store keeps them 24 hours for a reader that opened it before. A database
        viewer open on that mirror then fails on its next query until the store is opened
        again (Change…, Open).

      The store keeps one copy of each squish cancel (the maintainer, 2026-12-05; the
      design, "Duplicates"). Two squish cancels of one setup are duplicates when their
      state is the same, the ten values `--export-row` checks: the squish frame, Mario's
      position, speeds and facing, and the normal. Their inputs, how Mario left the
      platform, and the run with its seed may differ. `publish` leaves out a squish cancel
      whose state is in the store or earlier in the run, and refuses a run with nothing
      new. The maintainer's decisions the same day: the stored row stays, unless the new
      copy has a value in every column where the row has one and in at least one more, as
      when a column was added after the row was published. Then the new copy replaces it:
      the views leave the old row out, and the next `merge` deletes it. Retracting a run
      removes all its squish cancels from the store, also those another run found too,
      since that run's copy is not in the store. Of two publishes to one setup at the same
      time, the second is refused and has to be run again: `publish` does not check again
      and retry by itself, so a sweep (4.6) that runs several pipelines at once has to run
      a refused publish again. `merge` also removes repeats published before
      the check existed, among the files it merges together, and keeps the earliest run's
      copy; on R2 the first merge takes both runs' files. Measured before it was built:
      the store on R2 had 5 states twice in 168,226 rows, each pair inside one run; four
      runs in the normal mode from the same hand-overs shared 3 states in 10,083; one
      deterministic run made on both game builds gave the same 46 twice. A script outside
      the repository checked it on stores in folders (43 checks). On the store on R2 the
      check of a run of 6,602 new squish cancels took 1.3 to 1.5 s, about 1 s of it
      opening the store. Open:
      - At the planning size, 625 million rows for a setup, the check reads about 6 GB of
        the store's state columns for every publish: about 3 minutes from R2 on the
        maintainer's internet connection, seconds from a mirror on an SSD. Reading the check from an
        up-to-date mirror on the publishing machine is not built. Done when a publish from
        a machine with a current mirror of the setup reads the check from the mirror, and
        says when it cannot.
      - The view `squish_cancels` leaves replaced rows out by a list of their numbers,
        written into its SQL until the next merge. A run that replaces many rows makes that list
        long, and how much a long list slows a query is not measured. Done when a query
        on a store whose `replacedRows` lists 100,000 rows is timed against the same
        store without them, and the design has the result.
      - `merge` rewrites every file that holds a replaced row, whatever its size, as it
        does for a retracted run's rows. Merged files are about 1 GB, so a run that
        replaces a few rows spread over many files makes the next merge rewrite all of
        them. Not measured. Done when such a merge is timed at the planning size, and the
        design says whether a replaced row waits for its file's own merge instead.
      - Both runs on R2 were published before `checkedOnGame` existed. So a copy of one
        of their squish cancels published now, with its inputs, replaces their row. That
        follows from the maintainer's rule, and is noted here because it applies to every
        row on R2 today.
      - Neither `sc_db.py` nor the viewer has a test in CI, as above; this change too was
        checked only with a script outside the repository.

      The pipeline publishes each ending stage's run itself (the maintainer, 2026-12-05;
      README.md, "Publishing from the pipeline"). With `"publish"` in the config, the
      official build runs `sc_db.py publish <run manifest> --yes` as soon as an ending
      stage ends, with nothing sent to its input, and says whether the run is in the
      store. A local build skips it and says why. The maintainer's choice that day: the
      entry is on in the committed config, so every ending run of the official build
      publishes. `publish` now exits 1 when it adds nothing, so the pipeline can tell. A
      publish refused because another publish to the same setup ran at the same time is
      not tried again: the run prints the command that publishes it by hand. The step starts
      `python` on Windows and `python3` on Linux; the config cannot name another. It was
      checked on the determinism check's ending, with a build made as the official build
      is and a made-up commit built in (the design, "Built"). Nothing of it has run on
      Linux. Open:
      - No official build has published from the pipeline yet: the first release with this
        change is the first that can. Done when an official build's run of the committed
        config publishes its ending to the store on R2 as the stage ends, and the run's
        output says so.

      Mario's velocity over the ground is in the rows, and the pipeline writes no movies
      (the maintainer, 2026-12-07; the design, "Built"). A row has four more columns at
      its end, `xSpeed`, `zSpeed`, `xzSpeed` and `xzYaw`: the velocity's x and z parts on
      the frame before the squish, its size and its direction. The database viewer draws
      its arrows from the last two, where it drew them from the facing and the forward
      speed, and its panel's ranges are over the rows the whole filter passes (4.4). The
      pipeline's movie export is removed, the `export` stage type and a stage's `"export"`
      key: movies are made in the database viewer. It was checked on stores in a scratch
      folder with a local build's run of 517 squish cancels, published once without the
      four values and once with them. The second run's copies replaced the first's rows.
      The four columns add 11.8 bytes to a row, measured on a run of 13,302 squish
      cancels (docs/performance-changelog.md).
      Open:
      - The rows published before have none of the four columns, and the database viewer
        does not draw them. On R2 that is every row today. A run that finds one of those
        squish cancels again replaces its row, but few of them are found again. Whether to fill
        the columns in for the others, and how, is the maintainer's to decide. One way:
        `sc_db.py` plays each stored row's inputs on the game, as `m64` does for one row,
        and publishes the row again with the four values. Another: the viewer draws such
        rows by facing and forward speed in a colour of their own, so that the two kinds
        of arrow can be told apart. Until then the viewer's status line gives a query
        that draws them by facing and forward speed.
      - A squish cancel of a run that is not published has no one-step way to a movie,
        and a solution of a stage before the ending has none (4.44).
      - Not run: a publish by a real official build, the store on R2, the database
        viewer's window on a store with the columns, a rerun of a run published before
        the export was removed, and Linux.

      He asked the same evening for a light app like the viewer, over the store: filters
      that make the query, SQL written by hand as well, the result drawn, and movies
      exported from it. His decisions: an app of its own, sharing the viewer's code where
      that makes sense, and the viewer's plot of positions with arrows, with no colours for
      now; the next day, a result with more rows than the plot draws binned by its query,
      so that every result can be drawn. It is in the design ("The database viewer"; step 7
      of the build order). The
      input tree's own table was agreed the same evening. The design had had the idea, the
      row's two columns (`inputsParent`, `inputsTail`) and the numbers measured on one run,
      but not the columns of `inputs/`, how its nodes are numbered, or how a row's inputs
      are put back together. It has them now ("The input tree's table").

      What was measured for the design that day, on the ending run of 2026-12-02 (68,264
      squish cancels):
      - The squish cancels of a run are nearly the same movie. Each has 329 to 350 frames
        of input from frame 3279, and at the median only 5 of them are shared with no
        other. Stored as a tree of shared inputs, every squish cancel's exact inputs cost
        11.2 bytes a row, and all 68,264 were rebuilt from it the same. The request was to
        store no movies because of their size. That holds for whole movies (about 15,000
        bytes each), not for this.
      - A whole row, its 35 numbers and its inputs, is 45 bytes as sorted Parquet. One
        machine running the pipeline for a year makes about 2.5 billion rows, 115 GB.
      - A run can be made again from its seed only in the deterministic mode. That mode
        took 7 times as long: 28.7 s against 4.1 s for 3,000 shots of the ending on 16
        threads. Two normal runs of the same binary, config and seed found 207 and 87.
      - On 102 million rows, sorted so that the normal, the place along the edge, the
        speed and the facing each have a share of the order, a filter over the network
        fetches 10 to 180 MB where the rows as found need 350 to 780. On a local disk
        every filter took under a second in any order.
      - Bully pushes as a row each, on 317 million made-up ones for 20.5 million squish
        cancels: a push is 12 bytes, so 15 a squish cancel are four times the row
        itself. As a table of their own, in the squish cancels' order and joined on
        their place in it, a narrow filter's pushes cost a reader over the network 3 MB
        more than the squish cancels alone. Kept inside the row they cost 4 to 19 MB
        more, and as a table sorted by run 116 MB more. This was measured through a
        local HTTP server that counted the bytes.
      - Bully pushes as a list in the squish cancel's row, the shape the maintainer
        chose, measured first with the 130 placements as its table: 6.6 bytes a squish
        cancel at 20 pushes each, where a row each would be about 235. A question about
        one placement took 164 to 315 ms over 20.5 million squish cancels, and 13 to 15
        ms through the summary columns beside the list. The same list as text is no
        smaller and ten times slower to filter. As five bit masks it is 3.1 bytes and 13
        ms.
      - The angle of each push, made up from `CatchPlacements`' geometry for the same
        20.5 million squish cancels. In that data one placement's angle spreads over 5 to
        9 degrees from one squish cancel to the next, so the five kinds of push are not
        angles. As rows of the table of every distance and angle the list is 19.0 bytes
        a squish cancel; a second list of angles beside the list of placements would add
        21.2, or 12.4 in HAU. A filter on a push's distance took 368 ms on a local disk
        where the placements took 232, and one on its distance and angle 240 ms.
      - A filter that can skip nothing reads its columns for every row. On a local disk
        that took 1 to 6 billionths of a second a row: 16 to 129 ms for 20.5 million
        squish cancels, with expressions, a join to the runs and a grouping among the
        filters.
      - What keeps the list of files, on 68 million rows in 33 files read in DuckDB 1.5.6
        through a local server that answered each request after 80 ms and shared 50 MB/s.
        A filter run first in a session took 1.0 to 1.4 s on plain Parquet named by the
        manifest, 1.2 to 1.5 s on an Iceberg table over the same files, and 2.4 to 2.7 s
        on a DuckLake whose catalog DuckDB read over the network. With that catalog
        downloaded first it took 0.8 to 1.1 s. A later query in the session took 2 to 166
        ms on plain Parquet once DuckDB is told the files never change. Over 528 files,
        about four fifths of what all 16 setups have at the planning size, a count
        fetched 69 MB of footers and took 3.5 s. DuckDB 2.0 was not measured. He took the
        plain files and the manifest, with a DuckLake catalog built from the manifest
        planned as an index.
- [ ] **4.8 Fine-tuned targeting.** A squish-cancel brute forcer that hits floating-point
      precise target values when given a sufficiently close starting m64 (the ARE machinery
      in `TiltTargetShot` is the seed of this). Progress exists. Assessed 2026-09-21, the
      first of the Phase 4 items taken up; the maintainer's verdict on the current fixer:
      flaky and inefficient after an enormous amount of time. What it searches: `tilt-target`
      draws random inputs from the start frame, evaluates every script by running the game to
      the pyramid's equilibrium (95% of the Tier D run's frame advances, 297 per pellet), bins
      Mario's position at 10 units and scores `-|ARE|`. What it is looking for, by
      `scripts/are_cell_model.py` (float32, the pyramid's own arithmetic): with Mario at rest
      the normal snaps to the goal his position defines (`approach_by_increment` within
      0.01), so the resting normal and with it the ARE are pure functions of the rest
      position. Along x the ARE moves 16 ULPs per float step of x (0.00012 units), along z 4
      per float step (0.00006 units); the rest positions inside the ±100 neighborhood on both
      axes are cells 0.0016 by 0.003 units, one every 5.1 units on each axis, half of them
      with the step parity the oscillation stage requires; the coupling through the distance
      moves the other axis's ARE by 0.06 ULP per float step, which is what puts the exact
      values in between. The stage chain then asks `tilt-z` to hold ARE_x at the integer
      `tilt-x` found while ARE_z lands within 100: one float position of x per 5 units, or
      none, on a 16-ULP lattice, which is the luck the million-shot budgets pay for, and
      nothing downstream asks for it (`dr` and `osc-final` conserve whatever ARE the
      equilibrium frame has; the box is `tilt-range`'s own). The maintainer's proposal
      (2026-09-21): dive onto the platform, cut the speed in the air, dive-recover near the
      center and land at rest, then tune the landing spot until the ARE is right, since air
      movement targets float-precise positions within a handful of frames. The model backs
      it: the ARE measured at one rest gives the correction outright (ARE_x/16 float steps
      of x, ARE_z/4 of z, or one band of 5.1 units on one axis when the parity is wrong), so
      after a first landing the target cell is known and the loop is a targeted landing (a
      nested sweep of the last air frames' sticks, the compare family's kind of work) and a
      re-measure, a few million frame advances per round rather than a stage. Scattershot has
      no place in that loop: its 10-unit bins are coarser than the cells' 5.1-unit period, so
      an ARE fitness is noise to it. Open before building: whether two or three air frames of
      stick input reach a cell in the game (one frame's stick lattice is 0.006 to 0.16 units
      of position; the prototype measures the landing density), whether ±100 ULPs is the real
      requirement, and where the rest position may be (the `tilt-range` box or anywhere the
      oscillations can start). Built the same day on the maintainer's answers (the rest
      position is free, the tolerance stays, aim well under a few million frame advances, no
      A press after the level entry since the run is an A-button challenge, and the next item
      is the first oscillation's flakiness): `BitFsAreFixer` in tasfw-scripts, the
      `are-fixer` stage type, the `are-fix` stage of config.json, and its test under
      `bitfs-turn --test` (the executable's own optional tests, `Tests.cpp`, which neither CI
      nor tasfw-tests runs). The landing that rests is the movie's own dive recover: the
      movie dives onto the platform shedding speed in the air (frames 3261 to 3268), lands in
      the dive slide at 3269 and rolls out to a rest at 3285; the stage starts at 3269 and
      owns the rollout, whose fifteen air frames are steered with B on the first frame and
      no other button, and Mario rests where it lands (`ACT_FREEFALL_LAND_STOP` is stationary
      at once). Two earlier landings are gone: a jump steered with A held and a ground pound
      pressed A, and a walk to the dive's 29 speed from the idle frame cannot reach it, since
      the platform's tilt follows Mario with a lag, so a straight run is uphill, circling
      wide stalls under 20 and the direction to the center turns as fast as his face can
      while he circles; an idle start needs the oscillation stage's way of building speed.
      One round: Newton on the steered frames' constant stick aims the landing at the wanted
      spot; the rest is measured; the correction to the nearest cell with the right parity
      comes from the model's Jacobian; the rest's response to the landing is measured from
      two probe landings, because the platform tilts from near flat to the resting normal
      after the landing and carries Mario tens of units with it, so the rest moves more than
      a landing shift, with cross terms; the last three air frames' sticks are measured one
      frame at a time (the 500 nearest the needed change per frame, a load and an advance
      each; the landing frame moves a quarter step or more of its velocity, measured from the
      current stick), combined with the forward speed each leaves behind, looked up in a
      grid for the combinations predicted inside the cell, and the nearest prediction is
      played out; where it rests re-targets the same lattices until one rests inside the
      tolerance. The script's cursor stays on the rollout's first frame throughout: every
      trial is an ad-hoc block that reverts, the lattices are one `TestAdhoc` per stick, the
      candidates are a `CompareAdhoc` whose terminator is the tolerance and whose comparator
      keeps the nearer rest, and the winner's diff is applied once (the maintainer,
      2026-09-21: a script's own `Rollback` and `Load` are a code smell; a Modify block
      returning false reverts, and the compare family fits where it fits). On the pinned
      movie from frame 3269 with the config's target and ±100 ULPs: solved in two rounds,
      ARE (-57, 21), steps (13, 49), equilibrium frame 3331 (the frame whose state the frame
      before already had; the diff ends before it), the rest 170 units from the center with
      the normal (-0.31, -0.10), for about 6,000 frame advances, 8 saves and 3,055 loads with
      the cost model on (the automatic saves are timing-dependent, so those vary by a few
      dozen between runs; 51,090 advances, 3,269 of them the seek to the start frame, 1 save and
      3,055 loads with it off, identical on both compilers), against the Tier D tilt-target
      run's 17.8 million frame advances for 52 solutions on one axis. Fixed on the way, in
      `Script.t.hpp`: the status-carrying `ExecuteAdhoc<T>` and `ModifyAdhoc<T>` handed the
      body the status object where their concept, the how-to and the compare family's
      candidates name a pointer, so no conforming lambda had ever compiled against them;
      `test_script_lifecycle.cpp` pins the pointer (`TestAdhoc<T>` is protected, so it
      cannot be exercised from a script). Wired in the same day at the maintainer's word:
      config.json's three tilt stages are gone, `are-fix` is the first stage and `dr`'s
      input, and every later stage starts at 3269, since the fixer's solutions do (a piped
      diff is applied from its first frame). A 300-shot smoke run of `dr` from that rest
      went through the plumbing (39,707 blocks, no base-block validation failure, no
      solution at that size against the configured 50,000); how the first oscillation
      behaves from it is the next item. 2026-10-04: the maintainer asked for an exact match
      (`tolerance` 0) and never got one. Assessed in the game's float32 arithmetic, in a
      two-dimensional extension of `scripts/are_cell_model.py` cross-checked against a
      compiled copy of `StepsReversibly` row for row: along x every float whose error to
      -0.17944f is 0 fails the reversibility walk at the 0.25 edge (-0.24944 + 0.01 - 0.01
      lands on another float), and within ±100 only the errors 1 mod 4 survive on x (1, -3,
      5, ...) and the even ones on z; one ULP more negative, -0.17944002f, 0 survives on x.
      Over the 770 cells of the admissible region (quadrant 4, tilt at least 0.5, within 330
      units of the home), 382 hold positions the fixer accepts at ±100 (about 106 float
      positions each), 12 hold one position each at ±1 (all (1, 0), at 253 to 328 units from
      the home, tilts 0.59 to 0.77), none at 0. So exactness is a property of the target
      float's residue class, not of search effort: a target taken from a state the game
      reached through the same tilts is a survivor by construction, a decimal need not be.
      Built the same day and the next at the maintainer's word: `tolerance` 0 is an exact
      match (the play's distance is in ULPs, which it only ever compares), and validation
      refuses what cannot be held before any frame: `LeastError` per axis (the 0.01 bands of
      the corner, the floats around each band's value, the least error that steps
      reversibly; milliseconds), then `Rests`, every lattice cell's box of float32 positions
      through `RestingNormal`, the game's goal arithmetic, kept where one passes every rule
      `Solved` applies (`Holds`), the cells bounded by the tilt Mario can idle on
      (`mario_floor_is_slippery`'s 0.7880108 on a default floor; without it the far cells,
      where z's floats are finer, held six times as many positions as the platform does);
      the pyramid for the home is the one the movie's own dive lands on, the movie's
      inputs played to the dive slide in a block that reverts, 19 frames (at frame 3250
      Mario stands 64 units from the other pyramid's home, running toward this one 922
      units away, so neither nearness nor heading tells them apart: the nearest once sent
      every landing a thousand units off, and the nearest ahead picked the one under his
      feet, which `Approach` silently corrected while validation's refusals and the
      near-rest filter were computed on the wrong pyramid). The
      status carries the least errors and the refusal, which the stage prints, and
      `bitfs-turn --test` pins the numbers (25 positions at ±1, 133,572 at ±100, 25 exact
      for the x target shifted one ULP; `RestingNormal` reproduces the game's resting
      normal from the solved rest). With a survivor target (-0.1792, 0.393, 21 exact
      positions) the search still failed, and the trace said why: the settle after a
      landing, some forty frames of the pyramid tilting to its rest and carrying Mario by a
      rounded amount each, maps landings onto a staircase of rests about seven times
      coarser than the floats (165 landings in one neighbourhood, 23 distinct rests; z
      offsets near the exact position -13, -8, -3, +1, +5, +9, never 0), so a given exact
      position is reached by about one landing attempt in ten, and the search had only ever
      aimed at the one nearest the asked rest, replaying it (9,521 plays, 157 distinct
      landings). The search is now position-driven: the positions that hold the error, the
      cells nearest the rest asked for first and a cell's most central position first, each
      tried with the three ways resting nearest it (`Correction`, the continuous zero of
      the error and its ±1 bands, is gone); candidates are played once per predicted
      landing; the prediction window is never finer than the prediction's own resolution
      (`NoiseX`, `NoiseZ`, the retarget thresholds of before, named); and a failed run
      reports the nearest rest it saw. The first exact match, at the third position, was
      89 units off the corner's diagonal (normal (-0.409, 0.183)), and the `dr` stage's
      first oscillation came but nothing after it, as 4.6 predicts for a rest off the
      diagonal; of the 26 exact positions of -0.1792 and 0.393 one lies within 10 units of
      it, the unreachable one. So the near-rest tolerance is back as a bound (`NearRest`, 20
      units, to the diagonal unless `restX`/`restZ` name a point; 8 at first, then measured
      at the maintainer's question whether 4.6's changes still need it that tight: from rests
      at tilt 0.57 at ±100, three `dr` runs each, the stage went through 4 of 4 on the
      diagonal, 6 of 6 at 10 to 13 units off, 7 of 8 at 18 to 21, 5 of 6 at 29 to 33 and
      slower, 2 of 8 at 37 to 41, 0 of 6 at 60 to 65): only such positions are
      tried or accepted (`Solved`), and validation refuses when none holds the error there.
      A survey of the survivor target pairs within 40 ULPs of those found 643 of 861 with an
      exact position within 10 units of the diagonal; over the whole region (x in 0.13 to
      0.25, z in 0.25 to 0.5), 13% of float pairs are survivors, of which 68% have an exact
      position within 20 units of the diagonal at a tilt of 0.50 to 0.70 (1.7 positions each
      on average; 99% with any tilt Mario can idle at; within 8 units it was 38% and 78%), and of the 24 such pairs nearest the
      targets the fixer reached the position for one. The fixer, run over the pairs nearest
      the targets, solved the second: -0.1792 with z four ULPs lower, 0.3929998875,
      rests exactly at (-2091.21, -561.29), normal (-0.2692, 0.2830), tilt 0.552, 5.3 units
      off the diagonal, in 76,837 frame advances with the cost model on, 2 s, identical on
      both compilers; ±100 takes 130,900, down from 198,046 (docs/performance-changelog.md).
      From that rest the `dr` stage goes through at the first try: the leg in 17 shots,
      oscillations 1 to 3 in 77, 37 and 448, and 236 solutions at oscillation 4 in 2,000,
      20 s in all, the error still exactly 0 on both axes at every solution's normal. Tried
      the same day, at the maintainer's wish for every survivor pair to yield a usable exact
      rest, and out again: measuring the error after the oscillations' own walk over the
      range, so that a rest off the surviving chains, which merges into one at its first
      binade crossing, counts on that chain's error (4.4 times the positions at ±100, 5
      near-diagonal candidates a pair instead of 1.2, 7 of the 24 pairs nearest the targets
      solving instead of 1, and the `dr` stage going through from such a rest with the
      walked error conserved). But the solutions' normals read (0, 1) by the plain measure:
      the axes peak at 0.49 to 0.54 in these runs, the chord's ends, so whether an axis
      crosses 0.5 at all is the run's, z had not, and the setup would have got one ULP. A
      merge is safe only at an edge the oscillation is sure to cross, and above a
      near-diagonal rest's own tilt there is none, so the measure stays the reversible one
      and the candidate count what it is. What remains toward every pair: a rest the
      oscillations can start from at higher tilts (unmeasured) and a second way to rest, the
      dive slide decelerating to a stop, whose settle samples another staircase. Built next
      at the maintainer's word (the second way, and "the min walk after landing and
      entering idle"), 2026-10-05: the walk after the landing, `Walks`, a stick held from
      the land at one of four yaws from Mario's facing for one or two frames, seven variants
      tried per way after the landing left idle, the landing still placed to the float by
      the fine frames and the settle starting from another state: 4 of the 24 pairs nearest
      the targets instead of 1, two of them by a walk. A walk from the rest itself (a probe:
      every one- and two-frame stick from the config's exact rest, 23,352 walks) moves
      Mario 0.37 units at the least on its first frame and comes to 14,289 distinct rests,
      none an exact position within 6 units: a re-roll of the staircase, not a nudge. The
      second way, the dive slide decelerating to a stop (a probe: every stick on the dive's
      last air frame lands in the slide, 89% come to idle on the pyramid in 50 to 55
      frames, and no two landings rest the same), was built as a mode of the search, the
      landing's velocity folded into an effective landing through the measured
      d(rest)/d(velocity) of 5 to 7 units per unit of speed, and taken out the same day on
      three measurements: the slide stops only under about 18 speed before the platform
      tilts past 15 degrees (`mario_floor_is_slope`), and the dive lands at 21 from the run,
      so the aim reaches a few units and of nine slide searches one came within a unit, the
      rest ending 7 to 59 units off or with a slide that did not stop; the velocity's share
      spreads the stick combinations some twenty times thinner over the effective landing,
      so a window that holds three candidates for a rollout held none for the slide even at
      2,000 sticks a frame; and where it had converged, plays whose effective landings
      differ by under 0.001 units rested 0.03 apart, hundreds to thousands of ULPs, the
      slide being chaotic at the float scale (the scan with it: 8 of 24, every one by a
      rollout). What the attempt left behind is the rollout's: the aim's stick was never
      what was asked, since `GetClosestInputByYawExact` and `...Hau` settle on one ray of
      raw sticks and its few magnitudes (straight back, the full stick whatever the
      magnitude, so the Newton's forward probe did nothing; docs/tasing.md), and `Stick`
      now picks the stick whose effect on the air movement is nearest the aim from a
      yaw-sorted table of the distinct sticks (`StickEffects`); the constant stick is aimed
      at the rest itself, a Newton with halved steps on the rollout and its settle, in place
      of the landing Newton and the response-driven attempts after it; and a way whose aim
      ends more than `NearAim` (4 units) off is given up before the fine frames. With these
      10 of the 24 pairs solve (851 s in all), the exact config's cost is
      unchanged at 77,000 frame advances and ±100's falls from 130,900 to 76,600
      (docs/performance-changelog.md).
      The maintainer notes (2026-10-05) that the oscillations need not start from a rest.
      What a rest does for the error is the pyramid's snap: `approach_by_increment` sets an
      axis's normal to the goal exactly whenever the goal is within 0.01 of it, and the error
      on that axis is the goal's float on the last such frame; from there the chain steps
      while the goal outruns the normal (the dr stage's conservation rule). A rest is the
      case where both axes snap at one position, and that position is the settle's, passive
      and rounded onto the staircase. A run sets them one axis at a time at positions of
      Mario's own: along z near the config's rest the x goal moves 0.0011 a frame at 8 speed,
      so the x normal tracks it, snapping every frame, while the z goal moves 0.0137 and z
      steps; the x error is then the goal's float on the last frame before the turn toward
      x, and the z error the same on the last frame of the run along x. The condition on
      each axis is one float curve of positions (every x float has a z float or two on it)
      in place of the lattice's one or two points per pair within the band, and no settle
      lies between the stick and the position. The arithmetic filter (13%) stays; the
      geometry and the staircase go. Not designed: the fine-frame search on ground movement
      (the walking speed, the slope, the carry), the frames at which each axis's tracking
      ends, the parity and the tilt at the hand-over, and the dr stage's start from a running
      state in place of its leg from idle.
      Measured the same day (a probe from the config's rest, a run of fourteen frames along
      one axis then the other, not committed): the tracking axis snaps every frame to the
      goal of Mario's position on the frame before (the pyramid reads his object's position,
      a frame behind his state), the other steps by exactly 0.01; along z from the rest at 8
      to 12 speed the x goal moves 0.001 to 0.003 a frame and the z goal 0.018 to 0.026;
      turning to x, the x normal still snaps for the first three frames while the speed
      along x builds and steps from the fourth, so the x error is the goal's float from the
      position at the end of the turn's second frame; along x first it is z that tracks, at
      0.001 to 0.005 a frame, and the run leaves the platform at 350 units from the home on
      the twelfth frame, the speed having built from 8 to 25, so the setting runs are short
      or slow. Built the same day, at the maintainer's word ("the old fixer fixed one axis
      at a time. Probably the way to go"; the old tilt-target chain did, but through an
      equilibrium each): the rest sets x alone (`SolvedRest`: the error within the
      tolerance, reversible, in the corner, near the rest asked for; the landing search
      aims each play's rest at the x curve's point nearest it, `CurvePoint`, the rest's x
      with its z moved by the error over the goal's slope in z), so the lattice of
      positions, `Rests`, its near-rest filter and the walk variants' reason go, and the
      walks stay as another staircase per way; then the turn sets z (`SearchTurn`): from
      the rest a run of two or three fine frames along x in the leg's direction (one more
      when x's step parity at the turn needs flipping), then the full stick at the chord's
      yaw until z has stepped twice after its last snap; the fine frames' sticks are those
      within the one-frame turn limit of the facing and at a magnitude above the speed, so
      every combination shares one speed and each stick turns Mario to its own yaw, and
      their effects on the position that sets z are measured end to end through the turn
      (`TurnLattice`, 240 to 340 distinct a frame), the combinations' errors predicted by
      the goal's slope (the error is the target less the value, so a movement that raises
      the goal lowers it), those within 64 ULPs of slack computed exactly on the predicted
      floats, which carries the goal's curvature (hundreds of ULPs over a movement of a few
      units, so the exact error is the rank and not a cut), and the nearest played
      (`MaxTurnPlays` 500, a play eight frames or so), re-ranked every twenty plays by the
      median of the plays' offsets from their predictions, since the actual errors scatter
      some hundred ULPs about a bias (the platform's carry, in the game's float matrices),
      the rounds closing in from the nearest played; any play that sets z, a lattice's as
      well as a candidate's, is kept (`_solvedTurn`), and a round whose nearest play set z
      without being accepted ends the search, the tilt, the corner or the band being the
      reason. The hand-over (`handoverFrame`, the dr stage's `equilibriumFrame` by its
      `input:handoverFrame`) is the last frame z snapped on, two frames of the chord
      verified stepping after it; `SolvedTurn` requires both errors, reversible, the
      parities equal, the corner, z the steeper axis (so the leg the dr stage runs from the
      hand-over, x toward the corner and z away, is the run's and the turn's own
      directions), the tilt floor and the diagonal band. The ask places the hand-over on
      the diagonal at the tilt floor plus 0.06 and 20 units toward z (`ZMargin`), since the
      run's drift takes 0.02 (z tracks a goal that shrinks as Mario runs out) and z must
      stay the steeper axis, and the rest 50 units inward along x (`RunShift`, the run's
      length); the step parities at the turn are reckoned from the ask's goals (x's flips
      once a frame to the turn) and, when they would differ, the rest is asked one x band
      toward the home (`ParityAsked`), the one extra run frame covering a turn a frame off
      the reckoning: extra frames alone ran the hand-over out of the band, and the drift and
      the band ate a 0.04 margin. The dr stage needed no change: it accepts a walking start,
      reads its rest's normal from the frame it is given, and conserves the error from that
      frame plus one. Measured on the config's targets: the rest at frame 3332, x exact, the
      hand-over at 3337, both exact, 98,549 frame advances with the cost model on and 2 s
      (433,568 through the test harness, which replays every load from the stage's start:
      the turn search's plays are short and many); the dr stage from it went through at the
      first try, the leg in 30 shots, oscillations 1 to 4 in 73, 17, 85 and 49, and 394
      solutions at oscillation 5 in 2,000, 31 s; ±100 79,282 advances. Of the 24 survivor
      pairs nearest the targets, 24 hand over (10 by the rest alone, before this), in
      117 s. The plays' bias was found by the traces: predicted exact, they landed 100 to
      300 ULPs under, fourteen of fifteen on one side, which is what the re-ranking by the
      median corrects. The config's other stages (dr, tilt-target, osc-final) now carry the
      fixer's targets too, the setup's normal being one value, which the every-corner test
      mirrors from the fixer's stage.
      The decomp's `bhv_tilting_inverted_pyramid_loop` does not reproduce the settle (it
      carries Mario's height along where the game resets him to the floor each frame; 1.8
      units off), so which positions a landing can reach is not predicted, only found by
      play.
      The regime, measured 2026-10-06 (the maintainer: "it would be good to lock down what
      that is") and locked by the regime case of `bitfs-turn --test`, a line per case
      (README, the are-fixer bullet, states it): every corner at the floor 0.5, exact and
      within 100; within 100 at 0.4 and 0.6 everywhere, exact there at 0.4 in corners 3 and
      4 and at 0.6 in corners 1, 3 and 4; from the run every corner, from the dive its own
      corner, from the slide corner 4; a hand-over named; two fine frames within 100; the
      former normal at tolerance 1. Found measuring it, and done: from the dive the fixer
      held the remaining air frames' stick straight back and reached no rest near a corner-4
      ask (its rests 45 to 190 units off, all in corner 3); it now varies that stick as from
      the run, 12 ways for 4, and reaches corner 3 exact from 3262 in 183,358 frame advances
      (corner 4 stays out of the dive's reach: its yaw is the movie's). And a landing round
      that rested where the round before did replayed itself to the round budget, the
      nearest prediction for the moved target being the play itself; such a round now ends
      the way (the config's stage 98,549 to 98,540 advances, docs/performance-changelog.md).
      Found and left, the boundary: at the far corners' floor ends the ways rest within 1
      to 4 units of the ask with x errors of 100,000 to 300,000 ULPs and the fine frames'
      plays jump the rest units for a landing moved a fraction (corner 2 at 0.4 and 0.6
      finds no rest on the x curve), and corner 1 at 0.4 exact leaves z one ULP off after
      the five turn rounds, the goal's slope steeper near the home; within 100 ULPs every
      corner hands over at every floor. Two fine frames find no rest at an exact match: a
      frame's 500 sticks give 250,000 combinations where three give 125 million, and the
      landing's cell is the prediction's noise, 0.0005 by 0.0003 units; within 100 they
      hand over (237,091 advances). A validation refusing two frames at an exact match
      would be a rule from one measurement; the header's comment says it instead.
      Changed 2026-12-07 (4.43 has the cause and the measurements): the landing search
      no longer asks for `CurvePoint`. The x curve is a line of landings, and the search
      asks for the nearest landing on it. Before that it moves the rest along the curve
      to a place from which the turn can set z (`AimForTurn`). The regime is wider since
      then: every corner at the floors 0.4, 0.5 and 0.6, exact and within 100 ULPs, on
      the pyramid movie and on the track movie. The boundary described above is gone
      (corner 2 at 0.4 and 0.6, corner 1 at 0.4 exact). With two fine frames an exact
      match is found in corners 3 and 4, in 9 of 12 runs, and in none of 12 in corners
      1 and 2: the landing sets x there, and the turn's two frames leave z 1 to 26 ULPs
      off.
      Counted 2026-10-13, at the maintainer's question how many error pairs the fixer can
      reach (a compiled copy of `StepsReversibly` and `AdjustedRemainderError`, not
      committed): each float within 0.005 of a target is one possible error on that axis,
      and for the config's targets 167,772 of x's 671,089 survive and 167,771 of z's
      335,545, so 28,147,276,212 of the 225,180,558,505 pairs: exactly an eighth, the 13%
      above rounded. Within ±100 of the targets, 5,151 of the 40,401 pairs survive. The
      count does not depend on the target; only the share does. The oscillations carry both
      axes above 0.5, where the floats are coarsest and one 0.01 step spans 167,772 of them,
      so about 167,772 chains survive on an axis wherever its target lies. Below 0.5 the
      floats are finer and the same chains are spread over more of them: half of the
      possible errors of a target between 0.25 and 0.5, a quarter of one between 0.125 and
      0.25, all of one above 0.5 (targets drawn across each of those ranges gave the same
      counts). z loses one chain more: the chain that touches both ends of its target's
      band, whose error depends on the side it is walked from, which the walk refuses. So
      the survey's 13% of float pairs, about 8.4 × 10^12 of them, is the same 2.8 × 10^10
      chain pairs 300 times over (a chain has 12 values of x and 25 of z in that region).
      That is what the arithmetic allows; the fixer itself has been run on the 24 above.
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
- [x] **4.10 The viewer's cost, gated.** Done 2026-09-19. The suite proved the search's side
      of 4.4 costs nothing (its Tier D runs had no viewer), and CI's `--once` that the viewer
      draws; nothing measured the viewer while it tailed a live run, which is the cost the
      maintainer cares about (2026-09-19: no compute taken from the brute forcer). Now the
      suite runs both Tier D workloads a second time with the viewer tailing them headless
      and gates the viewer's CPU, its longest redraw, the run's wall against the plain run
      and the deterministic counts (docs/performance.md, "Tier D"); two runs the same evening
      (performance-changelog.md): the viewer at 1.7% of one core on the deterministic
      workload and 4.1% then 5.5% on the throughput one, redraws of 118 and 274 ms at most,
      the walls within 2% of the plain runs and the deterministic counts identical to the
      frame advance. The window shows the same cost next to its refresh rate, its own CPU
      over the last 30 seconds (the maintainer, 2026-09-19: the measured figure alone, no
      estimate, since the process clock resolves to 0.05% of one core over the window). Done
      as planned: the viewer has a headless follow mode
      (`TASFW_VISUALIZER_HEADLESS=1`, so the search's launch command needs nothing new): the
      same polling loop and newest-per-bin table, the Agg backend redrawing on the same
      schedule with no window, one PNG at the end and a summary JSON beside the parameters
      file with its CPU seconds, ticks, rows, redraws and the longest redraw; and the perf
      suite runs the throughput workload once more with a CSV every tenth novel block and
      the viewer attached headless, interleaved with the plain run like the reference and
      current binaries are, gating the viewer's CPU at 10% of one core over the run (the
      maintainer's choice, 2026-09-19, over the 5% first planned: the viewer stretches its
      interval so that a redraw is at most 5% of the wait before it, and parsing the rows
      and starting the interpreter are the rest, a third of a one-minute run's share) and
      its longest redraw at one second, the run's wall against the plain run under the
      existing 10% gate, and, on the deterministic workload with the viewer attached, every
      count identical. docs/performance.md gets the row and the gates.
- [ ] **4.11 The ending.** Taken up 2026-10-05 on the maintainer's word: the earlier stages
      target an ARE and build the oscillations reliably, and the ending is to explore the
      full space of valid squish-cancel scenarios rather than optimize one. The scenarios,
      as described: with enough speed a pause-buffered dive recover that stays within 4
      units of the platform, so the pyramid keeps tilting through the air, landing at the
      edge with the speed killed at once; or a run to the edge braked by holding back,
      valid, with less tilt. At the edge: a slow run off with air strain into the squish
      spot; a turn of about 90 degrees to fall off parallel, which allows more speed; a
      quickturn (a minimum-magnitude walk for one frame at zero speed, into idle at once)
      and a fall at any angle; a C-up deceleration under one unit of speed onto a NUT spot,
      displaced into freefall without a step (running past one does nothing: a NUT spot
      needs an action that cancels to freefall); a frame or two of straining back over the
      platform after the slide-off for more tilt; landings on NUT spots along the edge
      after it, for the same. Built the same day as one stage, `sc-ending`
      (`Scattershot_BitfsScEnding` and `BitfsScEndingMetrics`, tasfw-scripts), replacing
      `osc-final`, `dr-approach`, `dr-recover` and `dr-nut`, which never ran to completion
      (4.1) and carried the defects of 4.9; `DetectEdge` moved to its own header. Every
      option is a weighted move (`moves` in the config, 0 leaving one out), the phases are
      the run, the dive, the brake, the edge and the air, and a solution records the
      approach, Mario's action, speed, yaw and C-up at the leave, the quickturn, the
      strain-back frames, the NUT landings and the probe's placement, so the solutions file
      says which ways through exist. The rules (the maintainer, 2026-10-05): the departure
      is the first frame at whose end the pyramid is not Mario's platform (every later
      frame has a lower tilt unless he lands back on it); and the solution is a frame within
      `probeWindow` of it from which the squish probe succeeds: the lowest of the level's
      four bullies (slot 27, verified by the layout check) hacked next to Mario in its
      knockback action, at `bullySpeed` along the push, the game played `probeFrames`,
      leaves Mario idle with at least `squishMinSpeed` and `squishMinClearance` above the
      lava, which is how a successful squish cancel ends (idle with the knockback's speed),
      with the pyramid's normal the target's two floats exactly on that frame (the
      maintainer's correction of 2026-10-06: the day before, the rule was the frame before
      the departure, which left the strain-back's and the NUT landings' tilt uncounted). The
      error is conserved exactly on every frame, through the departure, so the target stays
      on the lattice, and the probe runs only where it is within `probeFrames` steps on
      both axes, which off the platform means both counts equal and falling one a frame. Only the bully's position matters, for the
      displacement: roughly parallel to the ledge, downhill, so that Mario ends up inside it
      and can snap up and slide off on the squish's push. The probe tries nine placements
      (along the edge toward its lower end and 5 and 10 degrees in over the platform, each at
      0.3, 0.4 and 0.5 of the push distance `interact_bully` sets, the bully moving along the
      push; the set the example movies settled, below) and records the one that succeeded,
      else the one whose knockback took (the game sets Mario's invincibility timer with it; a
      knockback's speed is capped at 16, under a run's, so the fastest placement hid it for a
      while). The hacked bully needs its
      position, action, speed and yaw, a zero interaction status and intangible timer, and
      nothing else: the far-away flag an object beyond its drawing distance carries does not
      stop the collision pass (tried and dropped). The probe writes game memory inside the metric
      script's sandbox, the one write hard rule 1 now allows (its wording amended with the
      maintainer's approval the same day): a save of the frame first, then only written
      frame advances and reads until the sandbox ends, since a plain advance takes no
      savestate and the revert loads the clean save, and the fixed slices cover the object
      pool, so the bully comes back with it. `bitfs-turn --test` pins it: a walk off the
      platform from frame 3330 toward -z, probed on the frames whose normal is within a step
      of the target (the normal a frame after the departure), is byte for byte the plain
      replay, advanced to and loaded back to, two runs read the same from the probe, and
      the first probe's knockback takes (Mario in the air knockback at 16, the
      invincibility timer set); a walk toward +z instead steps onto the lava, and its probed
      frame is a lava boost, invulnerable, which is one thing the search's lineages will meet. What the departure rule makes of a dive from a run: its 20 of vertical speed
      takes Mario over 4 units unless the slope rises under him, so only a dive steep enough
      uphill keeps the pyramid his platform, the rollout's 30 the same, and the pause buffer
      (`pauseBuffer`, on by default) is what lets a dive that lands on its own frame roll out
      on the slide's first frame, B released during the pause: a TAS needs the pause for
      exactly that case. The maintainer's first run (2026-10-06, the build before the
      target's frame was corrected, so only a departure whose previous frame already had
      the exact target was probed): 1,730 shots, 416,000 blocks, no solution, with lineages
      that had run across the platform to its far side, where no squish cancel is. Two
      changes from it: `edgeSide` refuses a state on the far side of the pyramid's home
      from the edge the run follows (0, the edge's half, by default), and speed left the
      state bin for the fitness alone, since the bins were a block apart in speed and the
      run would have hit the block cap before the leave was explored. The maintainer's
      second run, under the corrected rule, read from its CSV at 66,013 rows: 43,784 were
      departed, their median height the lava's and their actions walking, turning around,
      decelerating and braking, so Mario walking off the dipped edge onto the lava floor
      and lava-boosting a frame later, one-frame dead ends the validation let through and
      the forced CSV rows drew; 2,689 were dives leaving the band on their first frame,
      recorded as no approach because the departure was handled before the approach; 41
      had equal step counts, which an off-platform leave needs since both fall one a frame;
      and 27 were within a step of the target, among them the target itself exactly, so the
      lattice does pass through it. Three changes from that: a ground action on the lava
      is refused unless the probe judged the frame (below), the approach is named on a
      departing frame too, and the fitness after the run counts the difference of the two
      step counts twice on top of their sum. The third run's rows then showed no freefall at
      all (the maintainer, 2026-10-06), and the rows say why: along the +z edge Mario's
      height on the platform is 4 to 30 units above the lava at the ending's tilts, under
      the 100 the game needs to leave the ground, so a step past that edge is never a fall
      but a step onto the lava floor, still walking, with the lava boost a frame later;
      every one of that run's 3,723 departed rows was a dive, a dive slide or a rollout,
      the dive's 20 of vertical speed against a slope of about 0.2 along the edge taking it
      out of the band at once. So the leaves described as falls are, from this edge, steps
      onto the lava, and the lava rule now keeps exactly the lava-floor frames the probe
      judged (the normal within its frames of the target) and drops the rest. The
      maintainer then placed the squish spot (2026-10-06): past the far edge of the target
      corner, the +x edge here, the high side at the target's tilt (90 to 250 units above
      the lava, by the same arithmetic), so the leave is a real fall after all. The stage
      takes it as `targetEdge`, `x` or `z`, the axis the squish ledge runs along (the
      maintainer's uscx and uscz; the committed +x edge is z-aligned, so `z`), its outward
      side from the corner's sign on the other axis, and derives the oscillation corner across
      the run's edge; it refuses a departure over any other edge (the nearest outer edge of the top,
      from `DetectEdge`, and Mario past its line), points the walk-off, the parallel run,
      the strain-back and the probe's placements at that edge, and checks at the config
      that the input's last crossing has Mario running toward it, since the orientation is
      otherwise easy to get wrong. What that heading is took a trace to settle: the dr
      solutions' `roughTargetAngle` is the chord end the normal steps toward after the
      reversal, and Mario runs toward the other, so the check takes its opposite (the
      committed hand-off, traced from an exported solution: `roughTargetAngle` -24576,
      Mario at (-235, +209) from the home at yaw 6699, toward +x and +z, the +z edge's
      middle, then along it to corner 1). With that the stage ran its first shots from the
      saved dr solutions (2 shots, 362 blocks, no refusal). The maintainer's fourth run
      (2026-10-06) showed no freefall either, and his example movies settled what the search
      was missing (`movies/pyramid_*.m64`, eight hand-made setups played to the squish spot
      with the bully left out, one per pyramid and corner; `movies/uscx_5.m64`, a brake
      approach that needs Mario placed before frame 3020 at x -2180, z -745, yaw 30008; all
      replayed through the DLL with a ctypes driver outside the framework, since the tools
      refuse to poke the game). What a squish cancel is in the game: the leave is over the
      high edge of the small-tilt axis, next to the low corner, where the drop to the lava is
      over 100 (a step or a landing stop leaves the ground) and the face's underside is under
      160 above the lava at the landing spot; Mario falls 7 to 8 frames onto the lava, the
      untilting face sweeps over him, and he is squished with the ceiling 135 to 142 above
      the lava. Both axes step toward flat on every fall frame, so the squish normal is the
      leave normal less 0.07 to 0.08 on both, and the lattice pins the leave: on the platform
      the run takes the squish axis a step toward flat a frame and the run's axis a step away
      from it, so the leave must come where the two counts meet, with the fall's length left
      on both. Two approaches seen: a run around the low corner along the low edge (4 to 13
      units above the lava) and a dive uphill toward the high edge (the dive lands on its own
      frame, the pause freezes three frames, B on the fourth gives the rollout, and the
      pyramid stays Mario's platform through both), a landing stop at the edge, a slow walk
      off, air strain; or a run along the low edge, the stick held back to about 7 speed, a
      step off, two frames of straining back (the pyramid Mario's platform again mid-air, the
      lagging axis stepping the other way those frames, a two-step correction each), the
      fall, the squish. The maintainer's bully hack reproduced (a bully launched 49 frames
      earlier arriving as Mario lands: idle at 206 speed, 114 above the lava), and the probe's
      own recipe with it: the bully 0.4 of the push-out distance behind Mario, the push along
      the ledge downhill turned about 5 degrees in, the bully moving along the push at 100,
      leaves Mario idle at 413 speed (negative in one example, so the speed is read either
      way) 110 to 114 above the lava; exactly along the ledge he lands on the lava and stays
      squished, 20 degrees in he is squished on the face with no speed, along Mario's facing
      nothing transfers, and at 0.6 of the distance and over the bully never touches him
      (its hurtbox reaches 63 units, 4.30). The
      DLL's collision data gives the top face: a square of half-width 307 whose center the
      tilt carries 307 units along the normal's horizontal part toward the low side, so the
      far edge stands about 230 out at the ending's tilts and the +z side dips under the
      lava in the low corner (the lava-floor rows were Mario walking into that, not off an
      edge). Changes from all this (the maintainer's go, 2026-10-06): the dive's pause buffer
      is four frames (the rollout's press came a frame early and was lost, so no run had ever
      rolled out); the squish action passes the validation (the squish frame itself was
      refused, so no solution could have been recorded); the probe's bully moves along the
      push, the placements are the nine above, and the speed test is absolute; the lattice
      prunes a state whose squish axis is nearer flat than the run's axis or than the target,
      or has fewer than seven steps left before a leave (the shortest fall), which were two
      thirds of the table; the dive is offered only where the floor rises under it 16 or more
      a frame (uphill, toward the high side), the stick held back and the brake only within
      160 of the squish edge (the random held-back stick had made half the rows turnarounds
      and stops mid-platform), and a run toward the squish edge veering up to 40 degrees to
      the high side, held one to six frames, is a move of its own, offered from 27 speed.
      Four runs of 50,000 shots on the saved dr solutions then found no departure at all,
      and a census of the 107 hand-offs says why: every one is in the submerged low corner,
      218 to 278 units short of center in x and 0 to 32 above the lava, at 13 to 20 speed,
      with 15 to 22 frames to its lattice deadline, so the far edge needs 23 to 31 units of x
      a frame on average, where the run straight at it is uphill at a dead 13.7, cannot pass
      about 27 along the lava line (the diagonal that keeps him out of the lava), and never
      reaches the dive's 29 facing the edge; the northeast example at the same lattice point
      (18 frames left) was at the same spot at 33.9 speed, out of a 17-frame downhill run
      from a turnaround near the center. The ending is therefore not reachable from the dr
      stage's hand-over, and the fix is upstream, the maintainer's call: a hand-over with the
      downhill run still ahead (the last turnaround), or a lattice with more frames left at
      it. The driver and the census scripts stayed in the session's scratchpad; a replay with
      hacks for hand-made movies is a tool to add if the examples keep being read
      (`dllcheck`, or a script). The target normal is optional since the same day (the
      maintainer's ask): without `targetNx` and `targetNz` the stage conserves the
      hand-over's own lattice, measuring the error against the normal of the frame after
      `initialFrame` and carrying that reference, accepts a squish cancel at any normal on
      it (the solution records it), probes every frame of the window, and leaves the
      lattice's frame pins and the step-count fitness aside, speed standing in; a
      `bitfs-turn --test` case pins the reference and the window. Its first run on the
      saved hand-offs (50,000 shots) went where the pins had not let the targeted runs go:
      396,000 departed rows, falls from up to 192 above the lava over the +x edge, 1,658
      frames with Mario squished, no cancel. The CSV now carries what the probe made of a
      probed frame (`ProbeAction`, `ProbeSpeed`, `ProbeHeight`), and those said why: the
      leaves were run-offs at 25 to 30, landing 100 to 250 units outside the face, where the
      bully can only knock Mario about in the air; the squishes were at frames 3477 and
      later, the x tilt flattened to 0.01 to 0.1 and the face's edge 78 above the lava, so
      the probe's few idles had no speed and stood under the 100 the cancel needs (the
      examples squish under an edge 135 to 142 above the lava, with 0.2 of tilt left on
      the small axis). A cap on a departed state's outward speed, `maxLeaveSpeed` (12 in
      the config; the examples leave at 6.5 and 7.2, and the edge recedes about 3 a frame
      while widening as the tilt flattens, so a faster leave cannot land under it), brought
      the leaves to 2.5 to 10, and the landings still fell 60 to 190 units outside, from
      edges 150 to 190 high reached too late: the same hand-off finding, from the far side.
      One
      asymmetry to expect there (the maintainer, 2026-10-06): `uscz`, along a z edge with the
      normal's x crossing the origin, is much more lenient, where `uscx`, along an x edge,
      generally needs the movement to the squish spot optimized, Mario having to reach it
      before the normal's y gets too low; the committed setup is `uscz`, so the stage's moves
      are only really judged on an `uscx` corner, and the fitness, speed on the run and the
      frame after it since 2026-10-10, is where that would show first. Left for
      later: the step helpers (`PyramidGoal`, `Steps`, `StepFrame`, the one-frame downhill
      and uphill moves) are copies of `Scattershot_BitfsDr`'s, the third and fourth copies
      having gone with the removed searches; a shared home for them is a tasfw-scripts
      design question. Found building the test: `TopLevelScriptBuilder::ConfigureMetricScript`
      on an unconfigured builder declares the unconfigured builder as its return type and
      cannot be instantiated, so a metric script is configured after `ImportResource` (the
      imported builder's is right); a one-line fix in tasfw-core with its mock-resource
      test, for its own turn. Found 2026-10-08, running the stage apart from the pipeline:
      (a) from the northeast example movie's own last crossing (frame 4418 of
      `pyramid_-1945_northeast.m64`, the example's geometry: `targetQuadrant` 2,
      `targetEdge` x, the x-aligned -z edge, no target normal; a one-record input set with
      the direction and `equilibriumFrame` as metrics), 50,000 shots: 975,000 blocks,
      365,000 sampled rows, 259,000 of them departed, Mario squished in 8,900 at the
      example's own spot (300 to 350 from the home along x, -250 along z), and no squish
      cancel: on a squished Mario the probe's bully leaves him squished (7,540 rows) or idle
      at speed 0 on the lava (1,382), where the maintainer's hack gave idle at 413 and 110
      above the lava; probed in the air he is knocked back (air knockback, 150,000 rows); so
      the probe's placement or its frame does not reproduce the hack, and that is the
      ending's binding piece before any hand-over question. (b) From the oscillation stage's
      hand-over (the 712 roots of 4.12's run) under the committed config, 50,000 shots: the
      search runs (13 percent futility, 33 discovery), 129,000 departed rows sampled, Mario
      squished in 1,080, no squish cancel, the leaves at 0 to 12 off the edge landing 275 to
      425 from the home along x against a face edge at 252 to 381 at those tilts; the run
      then dies at the block cap (4.14) before writing anything. (c) Every ending run of the
      scratch configs of 2026-10-06 to 08 was dead on arrival: those configs carried
      `targetEdge` x from before the semantics were settled, under which the edge-side
      rule (`edgeSide`, the run's edge from the oscillation and target corners) refused
      every hand-over state at its first frame, 100 percent futility and as many blocks as
      roots, with no word from the stage; the stage should refuse to start when the
      hand-over itself fails its rules, naming the rule. (d) `VerifyLayout`'s home check on
      slot 85, the track platform, fails for a start frame after the platform has moved,
      since its home follows it (seen at frame 4418 of the example movie: home (-3684,
      -3131, 0) against the spawn's (-5744, -3072, 0)); a stage starting late in a movie
      needs that slot's `checkHome` off or the check to compare the spawn position (2.4).
      Narrowed 2026-10-10: the probe is right. Run by the metric script itself over the
      example's own landing (a scratch test case driving `BitfsScEndingMetrics` with the
      movie's inputs from frame 4440), on the frame before the squish, Mario in free fall
      62.5 above the lava at (244, -234) at 7.9, it records its placement 3 (5 degrees in,
      0.3 of the distance) as idle at 413 and 110 above the lava: a squish cancel by the
      stage's own test. The push must go downhill along the edge (+x there): the other
      way, at 0.3 or 0.4, Mario is squished on the lava and boosted. What the search lacks
      is that frame: its nearest states from the example's crossing (288 free-fall rows
      within 50 of the spot and 45 to 80 above the lava) sit at 261 to 275 along x and -251
      to -253 along z, 15 to 20 past the face's -z edge, at 4 to 6.5 with the normal at
      (0.42, 0.19) against the example's (0.37, 0.22), five frames of steps later, and every
      probe on them is an air knockback: pushed +x from there Mario is not under the face.
      Target mode does not reach it either: from the dr hand-over under the committed
      targets 265,000 departed rows, 34,500 of them at the target normal, none squished;
      from the example's crossing with its own squish-frame normal as the target 7,720
      departed rows, none squished. So the ending's search leaves a few frames late and a
      few units far for the push to land Mario on the face, and nothing in its rules or
      fitness aims at the spot, whose tolerance the example puts at about 15 units and 0.03
      of normal; a rule or fitness on the pre-squish geometry (where the push lands him
      against the face's sweeping edge, from the normal's lattice) is the next piece. The
      maintainer's direction (2026-10-10): once anything decelerates, speed is no fitness;
      time instead, and validation rules to prune. Built the same day: the fitness after the
      run (the dive, the brake, the edge, the air) is the frame, the earlier the better, in
      place of speed and of target mode's step term; and a departed state must stay on the
      platform's side of the squish edge's line until the squish, the line 307 from the home
      along the edge's outward direction less 307 times the normal's component that way,
      which the untilting face sweeps outward 3 a frame (the example leaves 17 inside it and
      meets it on the squish's frame; the search's nearest states were 2 to 4 outside it).
      Under that rule alone the example run's squishes sat on the line but 300 to 350 along
      the edge, where the probe's push, about 70 along it, carries Mario off the face's far
      edge at 420 into a knockback on the lava (the example's 244 lands at 311), and only
      two of 52,892 departed rows were a fall from the face's top; so a departed Mario must
      also have `PushReach` (90) of face ahead of him in the push's direction. Measured with
      both rules: from the example's crossing 43,502 departed rows, 7,607 squished, still at
      300 to 325 along the edge (the face's far edge there is at 417 to 436, so the reach
      admits them), four of them a fall from the top, and no cancel; from the dr hand-over
      under the line rule alone 47,122 departed rows and under both 69,499, no squish at all
      either way, the departures
      15 to 45 frames after the hand-over with the normal's x already flattened from -0.45
      to -0.2 and 0, where the example leaves 24 frames after its crossing with its normal
      still deep in its corner, (0.43, 0.28). That is the geometry, not the rules: the
      committed setup is `uscz`, the squish over the +x edge, the high edge of the large
      axis, reached by a run across the tilt that flattens it on the way, and every example
      movie is `uscx`, the squish over the high edge of the small axis next to the low
      corner, reached by a run deeper into the low side that keeps the tilt. The rules and
      the probe here were calibrated on the `uscx` examples; no `uscz` movie exists to
      calibrate against, and the maintainer's own word is that `uscz` differs (the lenient
      kind, the normal's x crossing the origin). The one setup the ending has reproduced a
      cancel for by its own probe is the example's; the pipeline's own corner in that
      geometry is `targetQuadrant` 3 with `targetEdge` x, the -z edge next to the low corner
      (-x, +z), with the hand-over heading there, which the ending's direction check names.
      The `uscz` movie (the maintainer, 2026-10-10:
      `movies/uscz_pyramid_-1945_southeast_-p15259_p82917_p41379.m64.m64`, the normal at its
      squish in the name) replayed through the game outside the framework (the scratchpad's
      `dll_play.py`, `edge_probe.py` and `point_probe.py`, the last two calling the DLL's own
      `find_floor` and `find_ceil`): crossings at 3336, 3365, 3397, 3422 and 3452 (11.6,
      24.1, 28.8, 27.2 and 29.0; the hand-over's normal (-0.42, 0.26), sum 0.68, Mario
      heading +x and +z, like the dr stage's own hand-overs at 26 to 28), a 12-frame run to
      (51, 389), a dive and rollout to a landing stop at (234, 307) on the +x edge, a walk
      off at 5 (frame 3474, 106 above the lava, the normal (-0.23, 0.45)), eight frames of
      fall beside the edge, the squish at 3482 at (273, 288) with the normal (-0.153,
      0.414), and no bully in the movie. What the game's own geometry says against the
      rules of the morning: the face's edge is not where the line rule put it. The face is
      the square (+-307, 307, +-307) of the object's frame, placed by
      `mtxf_align_terrain_normal` from the normalized normal (the game normalizes all three
      stored components, y included, so nX and nZ alone are not the tilt): its x-aligned
      edges lie at z = +-307 s + 307 uz with s the length of (ux, uy), its z-aligned edges
      are skewed, x = +-307 uy / s + 307 ux - Z ux uz / s along the edge's own Z. That
      matches `find_floor` within a unit on every frame of both movies, where the line rule
      (307 + 307 n.out from the raw components) sits 6 to 9 inside the real +x edge on the
      `uscz` movie and 7 to 11 outside the real -z edge on the `uscx` one. And both movies
      fall outside the edge, not inside it: `uscz` 0 to 3.6 out (two frames 0.4 in, where
      the face is his floor again), `uscx` 4.5 to 6.5 out, each riding beside the edge as
      the untilting face sweeps out 3 to 4 a frame; the squish comes on the frame whose new
      edge first covers Mario's position at the frame's start (the flag is set from that
      position against the frame's transform, before his step). So the line rule refused
      every frame of the `uscz` fall and passed the `uscx` one only by its own error. The
      cancel, read in the decompilation (`act_squished`, `interact_bully`,
      `perform_ground_quarter_step`) and confirmed by the numbers: at the frame's start
      Mario's x, z are under the side face with the top more than 78 above him, so his floor
      is the lava and the side face a ceiling 150 or less above it (`INPUT_SQUISHED`); the
      bully's `push_mario_out_of_object` sets him 115 from the bully along their line and
      `bully_knock_back_mario` hands him the bully's speed times 4.13 (413 at 100); the
      airborne action cancels to `ACT_SQUISHED` before any knockback step, and
      `act_squished`, with the frame's stale 150 of space, pancakes him and then, the
      ceiling's normal y being above -0.5 ("steep"), walks him 10 along the ceiling's
      horizontal normal in four ground quarter steps: a step whose floor is the top face
      within 78 above him snaps him up onto it, and a step whose floor is the lava with him
      more than 100 above it is `GROUND_STEP_LEFT_GROUND`, the instant un-squish to idle with
      the speed intact (the `uscx` probe's idle at -413, 110 above, is Mario at the face's
      height one step past its edge). Hence the conditions, with E the face's height at the
      squish spot, F at the pushed spot, g the face's slope along the edge (the along
      component over uy) and P the push (57 to 80 by the fraction): E at most 150 (the
      ceiling), 100 < F = E - gP <= y + 78 (the pushed spot's face his floor and over 100),
      y < E - 78, the pushed spot within the walk's 10 of the edge, and the side face steep,
      -0.707 (uy + ux / s) > -0.5 for the +x edge, which at nZ 0.41 needs |nX| of 0.15 or
      more: the movie's -0.15259 is the least that does (the game's normal there -0.4959,
      the `uscx` movie's -0.4988). The push is downhill because F must lie under E. The
      `uscz` movie's own squish cannot be cancelled by any push (measured: every placement
      a pancake at 0 speed, the frame before a knockback): caught 13.7 above the lava where
      the +x edge stands 99, the pushed spot's face is 59 downhill, or over 100 but more
      than 78 above him uphill. Set at (254, 202) at the start of the squish frame, 37.7
      up where the edge stands 146, the push straight down the edge at 0.3 to 0.5 gives
      idle at -413.2, 105 to 116 above, and free fall at -413 the frame after: for this
      setup the catch is 60 to 100 up the edge from the corner (E 130 to 150, z 195 to 230
      at this normal) between 27 and 68 above the lava, and the placement straight along the
      skewed edge (which recedes outward 0.08 a unit along +z, so the pushed spot is 5 to 6
      inside by itself); the `uscx` edge's 5 degrees in puts him too deep for the walk
      (squished on the face at 0 speed) and 5 out on the lava. Consequences: the line rule
      and `PushReach` are wrong and go; their replacements are the exact edge, a departed
      Mario on or within a few units outside it until the catch, and the catch frame's E, F
      and y window above; the probe's placements should come from the geometry (the pushed
      spot 2 to 9 inside the exact edge) rather than three fixed angles; and the run must
      leave up the edge from the corner, not at it, which is the stage's aim (`PyramidGoal`,
      the edge moves) and the maintainer's decision. The dr side needs nothing for `uscz`:
      the movie's hand-over crossing is the stage's own. The maintainer's word on the movie (2026-10-10):
      its cancel was never verified with his bully hack, and it may well be too close to
      the corner; so the only verified `uscz` cancel is the moved catch above, and the
      movie stands as the example of the oscillations, the run and the leave, not of the
      squish spot. Built 2026-10-11 on the maintainer's go (the four pieces, the corner
      distance computed and allowed a little less): `BitfsScEndingMetrics::Face`, the top
      face as the game places it, from the normalized stored normal with the skew of the
      z-aligned edges and the collision data's extents (307 on the positive sides, 306 on the
      negative), with the top's and the sides' planes, the edges, the corners and the sides'
      normals, pinned by `test_bitfs_ending_geometry.cpp` against the game's own `find_floor`
      and `find_ceil` on both movies (the edges within 1.5, the top within 1.5, a side within
      3: the game truncates its vertices to shorts toward zero, which puts an edge on a
      negative side up to a unit nearer the apex); `CatchPlacements`, the catch and its
      cancel in the decompilation's constants (the frame's face covering Mario, the top over
      78 above him, the side within 150 of the lava; the side steep; three pushes, downhill
      along the edge at the fractions 0.3 to 0.5 of the push-out distance, each landing him
      on the top where it stands over 100 and within 78 above him, short of the top's end,
      and inside the edge by the middle of the squished walk's reach, 2.5 a quarter step
      over the lava and 2.5 uy over the top; every bound with its slack, `CatchSlack` 3 on
      the heights, `DepthSlack` 1 on the edge, `SteepSlack` 0.003 on the side's normal, the
      measured errors of the geometry, see below), pinned by the same test on the uscz movie's own catch (none),
      the moved catch (three) and the uscx movie's (three); the probe gated on it and placing
      its bully from it, three placements where it had nine, on the catch's frame alone
      where it had every frame of the window (`catchPlacements` on the metric, `Catch` in
      the CSV); `OverSquishEdge` and `EdgeDistance` by the face, in place of the `DetectEdge`
      runs on the stand-in (the ending no longer includes it; the midpoint's coordinate those
      used was up to 14 off the skewed edge at the corner, enough to refuse the uscz movie's
      own departure); the rules: the line rule and `PushReach` gone, a departed Mario at
      most `SweepReach` (26, eight sweeps) outside the exact edge, the edge at his position
      standing at least `LeastEdgeHeight` (100 plus the top's fall over the shortest push)
      less `CornerSlack` (5), and a catch with no cancelling push refused; and the run to the
      edge aiming at `AimPoint`, where the edge stands at the middle of the catch's window
      of heights, within 15 degrees, in place of the veer toward the high side. The probe
      tests run on the uscx movie now (`pyramid_-1945_northeast.m64` beside the config's
      movie): from its crossing at 4418 the probe runs on one frame, 4449, and finds the
      cancel there (idle at -413, 109 above the lava), leaves the game as it found it, and
      with the cancel frame's normal as the target runs there and nowhere else, with a
      normal two steps on nowhere at all. The walk off the committed movie's frame 3330 the
      tests used before stands where the +x edge is 189 high and tilts lower as he walks,
      so no catch comes of it; the example movie is the honest setting. The first run on the
      dr hand-over under these rules (8,000 shots asked, 50,000 before) hit the block cap at
      4 million blocks after 85 seconds (4.14 ended the process): 2.5 million departed rows,
      all but one never caught, states falling further outside the edge than any sweep could
      reach in the window's remaining frames, kept alive by `SweepReach` alone and binned to
      the unit. So the bound is now the sweep's travel over the frames the window has left
      (the edge's move over the next frame, read from the stepped normal), within
      `SweepReach`, plus the slack; and the CSV's forced rows are the departure, the frames
      with a catch, the squish cancels and, since 2026-10-13 at the maintainer's ask, every
      dive recover landing that validates (40 forced beside 8 sampled in an 8,000-shot
      run), the sampled rows keeping the rest. The 8,000-shot runs under
      that bound (27 and 37 seconds, 1.1 and 1.2 million blocks, 57,000 and 47,000 departed
      rows) caught nothing: 10,000 and 4,900 of their leaves stood where the edge is 125 to
      150 high, but with the normal's x spent, 0.0 to -0.1, where the edge no longer sweeps
      and the side is no longer steep (the movie leaves at -0.23 and is caught at -0.16), the
      aim having been read off this frame's face, whose edge at the hand-over's -0.42 stands
      far too high everywhere. So the aim is read off the catch's face instead
      (`CatchFace`): the target's normal when one is given, else the normal's component
      across the squish edge flattened to the last value at which the side is still steep,
      the latest catch the cancel allows. Measured with that aim (8,000 shots: 26 and 36
      seconds, 1.27 and 1.31 million blocks, 6.5 and 9.7 million frame advances, 62,000 and
      123,000 saves, 1.4 and 1.9 million loads; 89,000 and 57,000 departed rows): still no
      catch. The leaves come too late for the tilt: from the uscz movie's crossing at 3452
      they fall at 3476 to 3503, the median 38 frames after it, with the normal's x at -0.01
      to -0.08, where the movie leaves 22 frames after it at -0.23 and is caught at -0.16;
      from the dr hand-over at 3457 to 3489, the median 21 frames, at -0.06 to -0.14, under
      the 0.15 the side needs at that tilt. The brake is the approach of half the leaves,
      the dive of none. So the next piece is the run's timing, a moves question: the edge
      reached and left within about 20 frames of the crossing, while the component across
      the squish edge still stands at 0.15 or more (the lattice rule above already pins the
      steps left on the platform in target mode; without a target nothing does), the dive
      offered where the movie dives, and the brake sooner. The maintainer decides the form.
      The block cap (4.14) stays the limiter of any longer run: 4 million blocks in 85
      seconds before the sweep bound, 1.3 million in 30 under it. Built the same day on the
      maintainer's go, with his old approach logic as the model (`BitFsScApproach_AttemptDr`,
      and the deleted `Scattershot_BitfsDrRecover`, which refused a landing stop over 2 from
      an edge): the dive recover is one move, the dive straight ahead with the pause buffer,
      then the rollout a frame at a time with the stick, among the yaws within a quarter turn
      toward uphill, that keeps it lowest within 4 of the platform (the compare family, as
      his script), until it lands; the move is reverted when the rollout leaves the platform
      or the band, or lands over `DrLandingReach` (30 now, 10 at first; see below) inside the
      squish edge, and the gate on the floor's rise under the dive is gone. The brake and the held-back stick are
      offered within `BrakeReach` (80) of the squish edge, not 160, and the run's
      exploration keeps the stick full. Measured (8,000 shots: 23 and 26 seconds, 1.35 million
      blocks each, 6.0 and 7.9 million frame advances, 48,000 and 69,000 saves, 1.3 million
      loads each): from the uscz movie's crossing still no catch; from the dr hand-over the
      first catches of any run, 41 rows at the normal (-0.19, 0.36), 45 to 53 above the
      lava, at 254 to 286 along the +x edge, the probe tried on all of them (36 knockbacks,
      where the frame's new edge had not quite reached him, 5 squishes with no un-squish)
      and no cancel: the edge stands 128 at those catches, the bottom of the window, so the
      pushed spot's top is 94 to 104 where it must exceed 100 and stay within 78 above him.
      The tilt is right now and the height is right; the landing is 50 units too near the
      corner (the aim's window at that normal is 200 to 230 along the edge). The next piece
      is the pull toward the aim: the dive recover lands where the dive's arc ends, about
      200 ahead of the dive, so the run must turn to +x sooner or the landing's reach must be
      judged against the aim's window along the edge, not the edge alone. Built the same day
      on the maintainer's go, with the time budget he asked about (nothing on the platform
      refused a state that could no longer make it): on every platform frame the tilt across
      the squish edge has (|across| - the catch's) / 0.01 frames before the catch, less
      `FallFrames` (7, the movies' fall from the edge to the catch), and reaching the edge
      takes at the least the distance from the half's middle, or from Mario once he is on
      the edge's half, at his speed or `WalkOffSpeed` (4), so a state whose need exceeds what
      is left by more than `BudgetSlack` (2) is refused; and the dive recover's landing is
      kept only where the edge, on the catch's face, stands in the catch's window of heights
      at that position (`InCatchWindow`), the window's bounds with their slack. Measured (8,000
      shots): from the dr hand-over the first squish cancels of the pipeline, three solutions
      in 20 seconds and 453,000 blocks (6.3 million frame advances, 72,000 saves, 1.2 million
      loads; 303 catch rows, the probe on all of them, 104 squishes, 196 knockbacks, 3 idles
      at -413 speed 115 above the lava), the budget having cut the table by two thirds; all
      three the same leave, a brake at 3455 from 17 to 12, a walk off the +x edge at 3458 at
      12 (`maxLeaveSpeed`), a fall drifting up the edge 12 a frame, the catch at 3465 at
      (248, 206) 68 above the lava with the normal (-0.189, 0.383), the push 0.3 behind down
      the edge; `scratchpad/dll_play.py` replays the exported movie with that placement and
      reads idle at -413.3, 117.7 above the lava, on the face the frame after. The three
      movies and `ending.json` are in `analysis/m64/ending-real/` (gitignored). From the
      uscz movie's own crossing still nothing: 167,000 blocks, 7,000 departed rows, no catch;
      its leaves stand at the window's height with the normal's x at -0.1 to -0.2, so the
      budget lets them through, and why the sweep does not reach them is the next thing to
      read off that run. Then a full run on the pipeline's own hand-overs, which the block cap
      (4.14) must not end first. Read off it the same night: its falls reached the catch's
      height with the normal's x at -0.10 to -0.12, past steep, the top within 78 of Mario;
      the leaves had come at -0.18, let through by the budget's slack (the steep slack in
      the catch's tilt, a fall of 7 where the catch waits 8 or 9 frames for the top to stand
      78 over him, the two frames' slack). Tightened (the catch's tilt without its slack, the
      fall at 8) the 8,000-shot runs found nothing where they had found three cancels, with
      a fifth of the departures left, so the budget stands as it was and only a departed
      state whose tilt across the edge is no longer a step over the catch's is refused at
      once: the leaves the budget lets through late no longer hold the window's ten frames.
      The uscz crossing's leaves are late because its run is, five frames behind the movie's
      22 to the edge, and no rule makes a run faster: that is the moves again, or more shots. A 50,000-shot run from the dr hand-over under the budget as it stands (80 seconds,
      1.03 million blocks, 24.7 million frame advances, 255,000 saves, 4.0 million loads):
      1,105 catches, the probe on all of them, 405 squished to a pancake, 700 knockbacks, no
      cancel, every catch near the corner, 270 to 285 along the edge, where the edge stands
      128 at the catch; the three cancels had left at 278 and drifted up the edge to 206
      during the fall, 12 a frame. So the window along the edge is now judged on every
      departed state, at the position the fall will carry him to (his position along the
      edge plus his drift along it over the frames the fall has left), on the catch's face:
      the edge there must stand between `LeastEdgeHeight` less `CornerSlack` and
      `SquishSpace` plus `SweepDepthSlack` (11, two sweeps' depth lowering the side), in
      place of the corner rule on this frame's face. Measured (50,000 shots, 76 seconds, 677,000
      blocks, 24.1 million frame advances, 245,000 saves, 4.1 million loads): one cancel, a
      run off the edge at 20 with no brake, caught at (249, 206) 68 above the lava at the
      normal (-0.189, 0.403), the push straight down the edge at 0.3, idle at -413 at 113
      above (replayed outside the framework the same way; its movie is beside the first
      three in `analysis/m64/ending-real/`); 265 catches at 170 to 230 along the edge, all
      in the window now, and among them 99 pancakes whose side the geometry had as -0.508,
      steep within the 0.01 slack and not in the game, and 165 knockbacks fired a frame early,
      the frame's edge 0.3 to 2.4 short of Mario within the 3 of slack. So the slacks are
      the geometry's measured errors and no more: the edge's `DepthSlack` 1, the side's
      normal `SteepSlack` 0.003, the heights' `CatchSlack` 3 as before. Both movies' cancels
      stand under them (the uscx movie's side is -0.5017 by the geometry, -0.4988 in the game). Measured under them (50,000 shots, 76 seconds, 566,000 blocks, 23.7 million
      frame advances, 265,000 saves, 4.1 million loads): 54 catches, all at 196 to 210 along
      the edge and 49 above the lava with the normal at (-0.18, 0.39), 45 of them probed a
      frame early still (the frame's edge a unit short of him, the sweep 3.3), 9 pancakes,
      no cancel; from the uscz crossing 764 departures and no catch. Four cancels in all so
      far, from four runs of 8,000 to 50,000 shots that found 3, 0, 1 and 0: the rules now
      keep the search in the window (the catches are where the cancels were) and the rate is
      the search's, a cancel in tens of thousands of shots, so what comes next is the
      exploration rather than another rule: longer runs, which the block cap (4.14, 1
      million in the committed config, 4 million in the scratch runs) must not end, and a
      look at which leaves cancel (the four were a brake to 12 and a run off at 20, none a
      dive) to weight the moves. The uscz crossing's run is the other thread: five frames
      slower to the edge than the movie's, its leaves come at -0.18 and are never caught. The dive recover itself landed in none of the night's runs (no row of any run carries
      its approach): the dive needs 29, the run holds 29 to 30 for the first six frames
      after the hand-over, 300 from the edge, and bleeds to 25 as the turn toward the aim
      takes it uphill, while the movie runs along the low side at 28 and dives at 31 some
      190 from the edge; and a dive taken 300 out lands 100 short of the edge, which the
      landing's reach of 10 refused. So (the maintainer's go, 2026-10-11) the turn toward
      the aim is offered only once the aim is within `DrReach` (200, the movie's dive and
      rollout), the dive only where the edge is between the recover's reach and the
      landing's, and the landing stop counts within `DrLandingReach` 30 of the edge, close
      enough to walk off in a frame or two. Under that gating alone (50,000 shots, 56 seconds, 547,000
      blocks) still no dive landed and, the run bleeding to 25 before the edge was within the
      dive's reach, no catch either: the run's exploration move, a random stick within a
      quarter turn, took it uphill. So until the edge is within the recover's reach the run
      draws the minimum downhill angle toward the target corner six times in nine (the
      deviation three, the random stick two), which at the hand-over's tilt is the uscz
      movie's own heading, up the low edge toward the far corner, where it runs 12 frames
      from 28 to 31 and dives; the approach, with the turn toward the aim, begins at the
      edge's distance (`DrReach` plus the landing's), not the aim's. Measured (50,000 shots, 54
      seconds, 487,000 blocks, 19.3 million frame advances, 152,000 saves, 2.7 million
      loads): still no dive landed, 29 catches at 195 along the edge and 57 above, 21
      pancakes, no cancel. The run's speed by frame, the median of the sampled rows: 26 to
      29 for the first eight frames after the hand-over, 25 at the tenth, 22 at the
      twentieth, 19 at the twenty-fourth; the dive's 29 is never there where the edge is
      within its reach. The movie's run gains from 28 to 31 on the same heading, so the
      difference is in the hand-over states or in how the stage's downhill angle is taken,
      and reading that is where the dive recover stands: no dive recover has landed in any
      run of 2026-10-11. The brake and the run off the edge remain the stage's leaves. Read
      2026-10-12 with a scratch script on the game from the uscz movie's crossing, four runs
      of twelve frames beside each other: the stage's minimum downhill angle, exact, gains
      exactly as the movie does (27.7 to 35.9 by the ninth frame against the movie's 35.4 by
      the eighth), the margin inside the range the same, the movie's heading held the same
      until it runs off the low edge; so the angle was never at fault, the search's other
      draws were (a random stick, a neutral frame, the uphill turn), and the movie's run is
      eight frames at that angle, then five frames of turning toward +x at the walking
      rate's 2048, from 35 down to 31, then the dive at 31 some 190 from the edge. The dive
      recover from the movie's own dive point, run with the stage's steering, showed the
      rollout landing at once: the steering took a landing over the flight wherever it came.
      It now follows the maintainer's script in full: a landing counts only within
      `DrLandingReach` of the squish edge where the edge will stand in the window, else the
      rollout flies on, its first two frames the lowest, then the highest within the band of
      4 over the platform and the lowest where none is; from the movie's dive point it then
      flies at 3 to 6 over the platform for four frames to 23 inside the edge, one frame
      and one turn step short of the movie's landing at 3 inside because the script dove a
      frame earlier than the movie (the movie's dive input is the frame after its last turn
      step; the frozen frames, the rollout's press and its heights over the floor, 3 to 4,
      match the movie's). And the approach begins early enough for the turn: `approaching`
      is the edge within `DrReach` plus the landing's reach plus the turn's distance, the
      frames the turn from the run's heading to the aim's takes at 2048 a frame, at the
      run's speed. The corner run that followed (50,000 shots in 23 seconds, 550,000 blocks,
      from the day's 736 dr roots at their fifth oscillation, 23 at the crossing) still
      landed no dive, with 818 sampled run frames at 29 or more in the dive's window; a
      scratch trace of the move's attempts showed every one taken on the run's heading up
      the low edge, 5,000 to 9,000, before the turn, the dive flying over that edge and
      still in the air 75 to 90 above the lava four frames on, no rollout step possible. So the dive
      is offered facing the aim, within an eighth of a turn of it, as the movie dives after
      its turn. Traced again under that gate, the dives faced the squish edge and their
      rollouts flew to 10 to 25 from it, 20 to 36 above the floor, where neither a landing
      nor a step over the platform was left: a rollout rises about 26 a frame of its own,
      and stays within 4 of the platform only where the floor rises under it nearly as fast,
      which it does under the movie's dive (24 a frame, uphill on both axes at 46) and not
      under a dive straight at the squish edge (13). So the dive is offered only where the
      floor rises along the facing, at the dive's speed, by at least `DiveRise` (16) a
      frame. That was the dive's condition before 2026-10-11 and was removed then so that
      the search would judge each dive by its outcome; it cannot, because the stick in the
      rollout's air only bends its path a little and never lowers its arc. Traced under
      that condition (8,000 shots on the corner from the day's 736 dr roots, which cross at
      23): no dive was offered at all; every frame in the dive's window at 29 or more had
      Mario heading up the low edge, 4,000 to 10,500, with the floor falling along his
      facing, 0 to 15 a frame, where the aim lay at 23,000 to 26,000. The turn toward the
      aim costs about a unit of speed a frame for four or five frames, so the run has to
      reach the turn at 33 or more for the dive's 29 after it; the movie reaches it at 35
      from a crossing at 28, these roots reach the window at 29 to 31 from their 23. So
      until the approach the run draws the minimum downhill angle eight times in eleven and
      its deviation twice, the random stick not at all. What that cannot make up is the
      speed of the hand-over itself, which the dr stage decides (the day's config keeps a
      hundred roots a pass where it kept ten, so slower roots reach the ending).
      Measured next (50,000 shots on the corner, 2026-10-12): the runs reach 34 at most,
      seven frames after the crossing, and then lose half a unit a frame; in the dive's
      window every frame at 29 or more still heads up the low edge. The turn drawn a
      frame at a time (`RUN_TO_EDGE`, one to six frames, against the run's other draws
      and a fitness that is the speed) is never completed, so the turn is now the dive
      recover's own: `Dive` turns toward the aim with a full stick each frame, the aim
      drawn across the catch's window of heights (`AimPoint` takes the fraction; nearer
      the corner the turn is shorter), and dives as soon as the facing is within one turn
      step of it and the edge within the recover's reach; the move is offered where the
      speed the turn would leave, `TurnSpeedCost` (0.5) a frame of it, is still the dive's
      29, and the run keeps the minimum downhill angle at eight draws in fourteen
      throughout. Traced on the corner (8,000 shots, the move's outcomes): the turn costs
      0.5 a frame and takes a frame or two more than the direction to the aim at its start
      says, since that direction turns as Mario nears the edge; of 478 attempts 12 dived, at 29.0 from
      starts of 32.4 to 33.3, and every rollout then climbed to 36 to 39 over the floor at
      27 of speed with the edge 9 to 18 away: **the corner resource does not model the
      pause**, its `Frame` runs the level on every frame whatever the buttons
      (`BitfsCornerGame::Frame`, `tasfw-resources/src/BitfsCorner.cpp`), so the three
      frames the pause buffer means to freeze are three frames of the dive slide, uphill,
      44 down to 27 and 86 units on. On the game, where the pause freezes them (the
      movie's replica of 2026-10-12 showed it: the rollout's first frame moves from the
      dive's spot), the same build and roots in 8,000 shots: 18 dives, 7 landed within 0.1
      to 7.3 of the squish edge in the catch's window, the rollouts 2.6 to 6.1 over the
      floor at 41 to 43 for four to five frames, as the movie's. So the dive recover works
      as a move; on the corner it cannot until the resource freezes the level through a
      pause as the game does (`play_mode_normal` enters the pause on the frame START is
      pressed, after that frame's update; the pause menu's first frame opens, its second
      takes the START or A that closes it, the third returns to play, none of the three
      updating the level or the camera, the controller read and the global timer going
      on: level_update.c's `play_mode_paused`, ingame_menu.c's
      `render_pause_courses_and_castle`), which is the resource's design and the
      maintainer's call (the ending on the game meanwhile, or the dive recover without the
      pause: one slide frame, about six of speed and forty units, the rollout then landing
      seven frames out). Measured (50,000 shots on the game, 256 seconds, 398,000 blocks):
      63 dives, 20 landing stops 1.4 to 21.7 inside the squish edge in the catch's
      window, and not one became a block: every rollout that landed had flown 4.8 to
      6.1 over the platform for three frames, which is a departure by the rule of
      2026-10-05 (the pyramid not his platform at a frame's end: the game's
      `update_mario_platform` asks for under 4 over the floor), in the middle of the
      platform, which `ValidateState` refuses; the rollouts that kept under 4 flew past
      the edge without landing. The arithmetic: a rollout climbs 30 on its first frame
      and 4 less each frame after, so the band holds only where the floor rises 26 or
      more under it, the dive's speed times the top's slope along the heading. The uscz
      movie, replayed frame by frame (`dll_play.py`): it turns one step past +x to
      19,910, dives at 30.7 for 45.9, and its rollout stays at 3.3, 4.0 and 3.9 over the
      platform, the platform kept, because its top slopes 0.58 along that heading (the
      normal (-0.293, 0.787, 0.394), its y low since the oscillations swing Mario far
      from the centre) and 45.9 times 0.58 is 26.5. Ours dive at 29.0 for 44.2 on a top
      whose normal is (-0.37, 0.85, 0.32), slope 0.56 at best along the steepest
      heading: 24.8 a frame, so the first rollout frame is 5 over the platform whatever
      the heading. The dive recover is short at every step from these roots: 23 at the
      crossing against the movie's 27.7, 29 at the dive against 30.7, and the top less
      steep. What could change that, for the maintainer: the hand-over (two more units of speed, or
      a normal whose y is nearer 0.79, from the dr stage), or the rule (a rollout that
      lands back on the platform within its reach counted as the approach it is, not a
      departure: off the platform the run's axis steps toward flat for those frames,
      0.03 of it, which the catch's rules would then judge). The maintainer chose the
      rule and the pause (2026-10-12): a dive recover's flight over the platform, above
      the band with the pyramid still the floor under Mario, is the approach, not a
      departure (`BitfsScEndingMetrics`; past the platform's edge it is one like any),
      and a landing further than `DrLandingReach` inside the squish edge is refused
      (`ValidateState`); the corner freezes the pause's frames (4.22). Measured (50,000
      shots on the corner, 23 seconds, 432,000 blocks): the recover lands and goes on,
      93 sampled landing stops 0 to 16 inside the edge, 372 rows on the edge after one,
      2,218 departed rows from one, and none of them caught, nor any of the brake's
      8,777 (the day's roots catch nothing on the corner, where the roots of the day
      before caught 1,105 states on the game). The recover's leaves go the way Mario
      faces at the landing, 45 to 65 degrees outward from the edge's line (a walk from a
      landing stop starts in the facing; from idle it starts in the stick's direction),
      1 to 7 units a frame outward, and the falls end at 83 above the lava at the
      lowest: the catch needs Mario 78 below the top, six or seven frames of fall, by
      which the drift has carried him past what the sweep covers, and the sweep rule
      ends the lineage. In the four squish cancels of 2026-10-11 Mario stepped off the edge moving nearly along it, toward the far corner. Next: the
      leave after a recover's landing along the edge (the quickturn to idle, then a walk
      whose stick lies near the edge's line), and the day's roots against the day
      before's. Done 2026-10-13 (the maintainer: proceed, and no pause outside the dive
      recover): the walk off the edge is drawn from straight off to the edge's own line;
      a new move, `LEAVE_ALONG`, from a stop is the squish cancels' leave as one move (the
      quickturn to idle, then a stick along the edge toward the catch window turned
      outward by up to an eighth of a turn, a full or half stick); the recover's aim and
      landing are judged on the catch it is heading for (`ExpectedCatchFace`: the
      component across the edge stepped toward flat for `FramesToCatch` frames, no further
      than the latest catch) where the run to the edge keeps the latest (on half its
      draws since 2026-11-23, 4.27); the CSV gains
      `LeaveAction`, the action Mario left the platform from; and `ValidateState` refuses
      a frame that pressed START with Mario not on the dive slide (no move draws START,
      the dive recover's pause buffer is the one place it is written, in every stage).
      Measured on the corner, 50,000 shots in 14 to 16 seconds, the day before's roots
      (28 at the crossing) cut from their squish cancel movies a few frames before the crossing's
      end, three seeds: 108, 62 and 75 squish cancels, then 43 and 17 with the recover's aim
      drawn past the window; every squish cancel the brake's or a run-off's, Mario stepping off the edge
      moving nearly along it, toward the far corner (895 of 1,582 such falls caught on their sixth frame at 48 to 74 above the lava,
      185 to 240 along the edge; of the falls straight off, none); the same roots on the
      game, 8,000 shots, 0 to 84 squish cancels by the cut and the seed, so a run of 8,000 says
      little. The day's roots (23 at the crossing): no catch by any route, in 50,000 shots
      on either resource. The dive recover: it lands (90 to 467 landing stops sampled in
      50,000 shots from the fast roots) and leaves, 356 to 20,754 departed rows, and not
      one of its falls is caught: its landings come 240 to 306 along the edge, 30 to 80
      nearer the corner than the catches whose squish cancels, where the edge is too low for the
      window, and the window's rule ends the fall on its sixth frame (the aim does not
      move the landing: it is where the rollout comes down, set by the dive point at the
      end of the run up the low edge and the heading the turn can afford). A recover that
      ends in a squish cancel needs its dive from further up the edge or a heading further toward the far
      corner, which these roots have not the speed for, or a walk up the edge after the
      landing, which the time budget has not the frames for. So the brake's leave is the
      pipeline's ending from the roots it has, and the roots are what decides the yield:
      the hand-over's speed and tilt (4.12). The maintainer's note on the falls straight
      off the edge (2026-10-13): he has had them caught by hand, stepping off at a low
      speed and managing the drift with the stick in the air. So the strain in the air
      (`STRAIN_BACK`) is now that management: among seven sticks on the line in and out of
      the platform, from a full stick back to a full stick out, the one that holds Mario a
      sweep clear of the edge as it will stand a frame on while the top is within
      `FloorReach` above him (covered there he lands on the top, the game's floor search
      reaching that far up) and `StrainTarget` (1) outside it once he is deeper, for the
      next sweep to cover him; a hold just outside the edge at every depth landed the
      falls on the top and the yield fell to 22, 16 and 37 on the three seeds. With the
      hold by depth: 93, 64 and 36, then 33, 82 and 104 with the stick out among the
      choices, the yield of the falls along the edge as before, and still none of the
      3,981 falls straight off caught: those left at 2 to 16 a frame (median 12), the
      slow ones overtaken by the sweep within a frame or two and landed on the top, the
      fast ones 6 to 17 outside the edge on the sixth frame, where the stick's 1.5 a
      frame cannot bring them back before the sweep rule ends them. A fall straight off
      that is caught needs its leave at about the sweep's pace, 3 to 4 a frame, which the
      walk off from idle at the stick's magnitude 2 to 4 gives; what the maintainer's
      hand-made fall did exactly (its leave speed, its frames, where it was caught) would
      pin the rule, as the uscz movie pinned the oscillations.
      The dive recover's route, measured (2026-10-13; the maintainer: plenty of squish
      cancels by the brake, none by the dive recover). First a move for the landing's
      wait, `WAIT_FOR_TILT`: neutral frames from a stop until the tilt across the edge has
      just the steps the leave and the fall need (the recover lands with 0.30 across where
      the squish cancels leave at 0.26, and the sampled waits never strung the frames
      together); its leaves came at -0.27 to -0.19, none caught. Then three scratch traces on his ten
      `dr-final` roots at 29.6 to 29.8 (the corner, 50,000 shots a run): which rule
      refuses each departed state and on which frame of its fall, what each dive attempt
      ends in, and the speed before and after every minimum-downhill step of the run.
      What they say. (1) The dive is rare. Of the 575 to 700 attempts a run that complete
      their turn toward the aim, all but 1 to 14 end the turn at 28.0 to 28.9, under the
      29 the game's dive needs (`check_ground_dive_or_punch`): the turn starts from 31 to
      33 and costs 0.6 to 0.7 a frame over 6 or 7 frames, where the uscz movie starts it
      at 35.4. Half of the run's minimum-downhill steps were uphill, 0.5 lost where 1.3 is
      gained: the top face is two triangles whose normals the game's vertex rounding sets
      up to 15 angle units apart, and `GetMinimumDownhillWalkingAngle` reported a facing
      1 unit inside the downhill half of the look-ahead's triangle, which the triangle
      under the step put outside it. Fixed with `DownhillMargin` (64 units) in the
      look-ahead (docs/tasing.md, "Pitfalls"): the uphill steps from a given state went
      from 150 of 295 to none. The run still peaks at 34 on these roots and loses speed
      from there: it runs along the low edge 0 to 8 above the lava where the movie's run
      is 7 to 14 above it (the hand-over's normal is (-0.47, 0.22) against the movie's
      (-0.42, 0.26), which puts the low corner 12 units lower), so the fastest heading
      steps into the lava and the
      lineages that live have turned uphill. The margin changes the oscillation stage's
      swings too, the same look-ahead (4.12); no perf tier runs it (Tier D's stages are
      tilt-target ones, and Tier C runs frozen copies), so no baseline moves. (2) The
      landings came 254 to 307 along the edge, 30
      to 80 nearer the corner than the catches that cancel (194 to 225), because the aim
      was read with this frame's tilt along the run's axis, 0.27 at the dive, where the
      catch comes at 0.40: on the platform the normal approaches the goal Mario's position
      sets ((dx, 500, dz) normalized) a step a frame. `ExpectedCatchFace` now steps that
      axis too, toward the goal for the frames on the platform and toward flat for the
      fall's; the landings moved to 257 to 272. (3) The window rule judged a leave on the
      latest face the cancel allows, where a dive recover's leave, with 0.06 more tilt
      across than a brake's, has its edge 20 higher at the catch; it refused 194 of 243
      such leaves. The rule now judges the face expected once the fall's frames have passed
      (`ExpectedCatchFace` with the frames left), for the brake the same face as before.
      With the three: 1, 3 and 0 landings in three runs and 68, 37 and 94 squish cancels,
      all the brake's. Where the dive recover's falls end now, from the run with 3
      landings and 5,080 departed rows: the leaves come at -0.27 to -0.17 across (median
      -0.24), 121 to 143 above the lava, 233 to 281 along the edge; on the sixth frame of
      the fall Mario is 70 to 82 above the lava with the top 45 to 70 above him, short of
      the 78 the squish needs, and on that frame the tilt-spent rule ends 4,846 of the
      lineages. The side's steepness limit is not a fixed 0.15 across: it rises as the
      normal's y and the run's axis flatten in the air, 0.14 at the leave and 0.18 to
      0.20 on the sixth frame, so a fall loses 0.02 of its margin each frame, not the 0.01
      the budget counts, and a seventh frame is never there. The brake's catches are at the
      same limit on their sixth frame and are deep enough because they left from 138 to
      154 above the lava at 194 to 225 along the edge, where the top stands 145 to 160.
      So a dive recover that cancels needs its fall 30 to 40 further up the edge than it
      lands, which a leave along the edge gives (`LEAVE_ALONG`, 8 a frame over the stop
      and six frames of fall) or a landing there, which the turn cannot afford at 33.
      Open: the roots' tilt direction (the movie's hand-over keeps the run's edge out of
      the lava; a `dr-final` crossing with less tilt across and more along, its
      `minCrossingAxisDiff` nearer the movie's 0.16 than these roots' 0.25), and the
      recover's leave as part of its move. The example movie's own recover, replayed
      (`dll_play.py`): the dive at 3465 from 30.7, a three-frame rollout within the band,
      the landing stop at (234, 307) 116 above the lava, two frames of stop, a walk off at
      5.2 straight out at 106 above the lava, two frames with the top under him again as
      the edge swept out, the platform's displacement carrying him 7 out and 8 down, and
      the squish on the lava at 3482, 0 above it, with the edge at 99: a pancake, as 4.11
      measured before.
      Why the viewer showed no dive recover (the maintainer, 2026-10-13: not one dive
      recover action in the viewer, over many configurations). The recover runs. His
      newest ending run (31,729 shots, roots whose run reaches 35.7) has 1,140 landing
      stops by it, and 218,000 of its 315,000 rows are its lineages. One of its squish
      cancels is a dive recover's, replayed on the game like every saved solution: the
      dive at 3441, the pause at 3442 to 3444, the rollout's press at 3445, the departure
      at 3453 from a landing stop, and the push's -413 at 3461. The viewer could not show
      it, for two reasons. First, the recover was one move, from its turn to its landing
      stop, and the search writes a row only where a move ends: no row held the dive's,
      the slide's or the rollout's action, or the phase `DIVE`. Second, the viewer skipped
      the forced rows (a `sampledOnly` switch, true by default): 925 of the 1,140 landing
      rows were forced, and so was the row of the dive recover's squish cancel. Unreachable
      then, since no move ended on the slide or in the recover's flight: the `DIVE` phase's
      draw, the `ROLLOUT` move and the random B press on the slide. The maintainer's choices, the
      same day. First, `Sampled` is a checkbox column like any categorical one, in every
      tab, and the viewer reads every row: the `sampledOnly` switch is gone from
      `Visualization`, the pipeline's keys and the viewer, and CI filters the text sample's
      one forced row by it. Second, the recover is three moves, so that the viewer shows
      it: `Dive` (the turn, the dive and the pause, ending on the slide), `Rollout` (the
      press and the rollout's first frame) and `Landing` (the rest of the flight, to a
      landing stop in reach). Every frame after the pause is steered by the same compare
      as before; the dive phase draws only those two moves, and no random frame presses
      B, so the unreachable code is gone. Each of the three moves' rows is forced, so a
      new dive recover shows as `ACT_DIVE_SLIDE`, `ACT_FORWARD_ROLLOUT` and
      `ACT_FREEFALL_LAND_STOP` rows, and the dive phase's position is binned to the unit,
      so that two dives a few units apart stay two blocks. What it costs: a shot that
      starts from a slide or rollout block replays the steered rollout in each of its
      pellets, about 230 frames where an average pellet runs about 6, and a dive whose
      rollout cannot land in reach leaves its slide in the table. Measured on his
      `dr-final` roots, on the corner, deterministic, 30,000 shots, seeds 6 to 9, the
      build before against this one (docs/performance-changelog.md): solutions 400 and
      396 in all, landing stops 1,498 and 1,526, frame advances 3% more, loads 11% more,
      blocks 9% more, and 424 against 405 seconds over seeds 6 to 8; each run of the split
      wrote 249 to 278 slide rows and 311 to 359 rollout rows. The seeds' own spread, 58
      to 147 solutions with the same code, is wider than any difference the split makes.
      Squish cancels by both approaches, the same day. The maintainer's ending run of
      10:42 saved one dive recover squish cancel among its 621 solutions (number 560,
      replayed on the game like every saved solution: the dive at 3441, the departure at
      3453, the bully tried at 3461). His run of 13:32, with the split, saved 257: 245 by
      the brake and 12 by the dive recover. Of the dive recover's, all but one fell off
      from the landing stop itself, with no step of Mario's own: a NUT spot. The bully was
      tried at 3461 (one at 3462), with Mario 53 to 64 above the lava at x 249 and z 245
      to 261 from the pyramid's home, and the push left each idle at 413 on the frame
      after. The normal on that frame, the squish cancel's, against the setup's target
      (-0.1792, 0.393), in 0.01 steps toward flat: the brake's 244 at (-0.1692, 0.383), one
      step past the target on both axes, so a frame late, the normal having been the
      target's exactly on the frame before; the dive recover's 11 at (-0.1892, 0.323), one
      step short of the target on x and seven past it on z; one of each at x -0.1792, the
      target's, with z two (the brake's) and four (the dive recover's) steps past it. The
      stage ran without a target (`targetNx` is left out of its config), so it took every
      normal; with one, the probe would have refused them all.
      Pruning the corner, tried and dropped (the maintainer, 2026-10-13). Many of the ending's
      blocks are states in the corner of the squish edge, where the edge stands too low for a
      squish cancel. He asked for a rule that prunes them without ever cutting a legitimate
      option. His run of 16:51 (323,176 rows, 379 squish cancels) shows what they are: most
      of the corner's EDGE states move at 4 to 16 speed, many still heading into the corner,
      with 5 to 11 frames left before the side under the edge is too flat. Every solution
      that passes through the corner does it running at 25 to 28 back up the edge. The rule
      tried was a bound that proves a state hopeless from the game's own limits. Per facing,
      it tracked the most speed the walk allows: a turn of 2048 a frame, a gain of up to 1.1
      plus the slope's pull when facing downhill, the same pull lost when facing uphill, and a
      walk entered at up to 8. It added the platform's carry, and after the departure the
      air's speed and the stick's sideways push of up to 10. A state was kept if some
      departure could pass the departed window rule and some catch after it, within the
      probe's window and while the side is steep, could find Mario in the catch window. Every
      solution on disk was replayed through the game and checked against it (4,153 solutions
      from 18 runs, 7,420 frames on the platform), and no version refused any of them. How
      much it refuses depends on what Mario may do between the departure and the catch. In
      the run's EDGE rows: if he may land back on the platform and walk again, 0%; if he only
      falls, staying off the platform, 16% (48% if a catch cannot come within two frames of
      the departure, which holds at these speeds but is not proven). The third case is a
      hover over the platform: the edge's sweep covering him again, or the NUT cycle, in which
      he lands on a NUT spot, leaves the ground again at once, and moves down with the top
      while his falling speed keeps growing and the normal steps toward him. With hovers
      allowed and every part of the bound made sound, it refuses 0.4%. A first prototype said
      5%, because it took the carry after the departure from the departure frame's own
      normals and positions. The maintainer chose to drop it at 0.4%. Why the corner cannot
      be proven hopeless: a Mario who stays deep in the corner near the platform's centre line
      makes the pyramid tilt further toward the corner, which keeps the side steep down to
      almost no tilt across the edge, so a catch can still come late. The sideways push in
      the air moves him up to 10 a frame along the edge, and a hover keeps the side steep for
      its frames. The push's own limit does not help either. The bully pushes Mario at least
      54 along the edge toward the corner, and `CatchPlacements` refuses a push that would
      carry him past the top's end. But near this corner the pushed spot must also stand over
      100 above the lava, and the edge drops below that first: 140 units (median over the
      run's EDGE rows) before the push would overrun the corner. With that limit added to the
      bound's catch check, it still refused the same 96 of 22,142 rows. The push's limit is
      the nearer one only where the edge is nearly level along its length (the normal's z
      part about 0.2 to 0.3), which is not where the corner states are. Two ways to prune
      more were left untried: a rule that accepts one of the assumptions above, or an
      empirical rule, backed by a search for a squish cancel that starts from deep-corner
      states (cheap on the corner resource) and finds none. Facts
      verified on the way, for later rules: the pyramid's six triangles are the default floor
      class, so the slope's pull is 1.7 times the floor's steepness at any speed, and the
      brake takes 4 a frame but only begins from 16 speed. A walk entered from a slower action
      starts at up to 8 on any frame (`set_mario_action_moving`). Freefall's first frame does
      not move Mario down, since gravity is applied after the step; after 2 to 7 frames he
      has fallen 4, 12, 24, 40, 60 and 84. Before the departure Mario is always on the ground:
      stationary actions snap him to the floor, and freefall needs him 100 above it, which is
      already a departure. The pyramid's carry, how far it moves Mario with its tilt each
      frame, is the change of its transform applied to his offset from the home,
      `(T_new - T_old) . dist` (bhv_tilting_inverted_pyramid_loop). Over |nx| 0.02 to 0.7, ny
      0.5 to 1 and |nz| up to 0.85 it is at most 13.2 a frame across the edge, and there the
      top reaches 532 across and 434 along from the home.
      The NUT spot measured (2026-10-17), on the maintainer's northeast example at its
      landing stop (frame 4442, 4 units inside the -z edge, speed 0), with the carry
      modelled from the game's own matrix and checked against it to a hundredth of a unit a
      frame. A standing Mario is carried with the platform, but the squish edge sweeps
      outward faster: where he stood he drifted inward 0.6 to 1.1 a frame over 28 neutral
      frames and never left. Which way he drifts depends on where he is along the edge. On
      our +x edge at the setup's normal the carry takes him outward, up to 0.9 a frame, on
      the half away from corner 1; about nowhere at the middle; and inward 0.3 to 0.9 a
      frame on the corner's half, where the catch window is. So the carry alone cannot take
      a stopped Mario off the edge where a squish cancel is possible. The game's floor test
      runs on his position and the face's vertices truncated to shorts, exactly (the
      maintainer): by the face's float model he stood 0.45 outside the edge and was on it,
      and a NUT spot is a position inside the edge whose truncated point is outside the
      truncated triangle, a band under a unit wide that acts on the frame right after he
      stops in it, since the next frame carries him inward, and that some tilts do not have
      (the maintainer). A leave slower than about 4.5 a frame is caught by the sweep on the
      next frame while he is a few units under the top: he lands, the landing zeroes his
      vertical speed and keeps his forward speed, and that speed steps him off again after
      one to three landing frames. At 3 he touched down twice and was left inside when the
      landing stop zeroed his speed; at 8 he touched down twice, escaped on the third
      cycle, fell seven frames to 113 under the top and landed on the lava 11 outside the
      edge, too far out for the squish. Each frame of a touch steps the run's axis toward
      him instead of toward flat (the x axis alternated between 0.4178 and 0.4278 over the
      touches), which is what the scenario list calls "for more tilt", and each touch
      restarts the fall from the top; a frame over the top within the band of 4 above it
      does the same without a landing, at a low vertical speed only (the maintainer; the
      metrics' strain-back frame). What makes a NUT fall usable is the stick on its first
      air frame: a full stick across Mario's facing moves him 10 sideways in that frame
      (update_air_without_turn), where one along it adds 1.5 (the maintainer: a NUT spot
      needs significant straining on the next frame). The run of 2026-10-17 has no touch
      and no strain-back frame among its 379 solutions, since from the hand-over's tilt the
      fall alone takes six of the nine frames the squish axis allows. Two moves aim at
      these (the maintainer's choice, 2026-10-17): `NUT_STOP`, from a stop within 40 of the
      squish edge, bisects the magnitude of a one-frame stick toward the edge between a stop
      that stays and a walk that steps off, tries the stops just short of the edge a fifth
      of a unit apart, keeps the first whose next neutral frame, played and reverted, is a
      fall, and plays that frame with `StrainBack`'s stick; `NUT_LAND`, in the air with the
      top within `FloorReach` above him and the edge within a sideways stick's reach, takes
      the gentlest of the strain's seven sticks that gives a platform frame, a hover first,
      else a touch down that steps off again on its first landing frame. Both are weighted
      in the config's `moves` (`nutStop`, `nutLand`), and `bitfs-turn --test` pins the
      measured mechanics on the example movie. A move that fails ends its pellet, so
      `NUT_STOP`, which fails wherever the tilt has no NUT spot, is drawn at the random
      frame's weight, and `NUT_LAND` is offered only where the next face covers Mario or
      nearly does. Measured on the corner, one deterministic seed, 20,000 shots from the
      saved hand-overs: with the moves 7 squish cancels in 236,837 blocks and 405 seconds,
      without them 23 in 236,239 blocks and 545 seconds (with `NUT_STOP` at twice the
      weight and `NUT_LAND` offered within a sideways stick of the edge, 15 in 194,044
      blocks: the failed draws cut the pellets short). No solution of any of these runs has
      a touch or a hover, and no stop fell with no step in 20,000 shots, where the
      maintainer's 323,000-row run had one. One seed says nothing about the yield
      (docs/tasing.md, "Pitfalls"): the seven-seed comparison against the search without
      the moves is still to run.
      The fine bin after the departure (the maintainer, 2026-10-17). A squish cancel is
      kept once per block, and a block is one per state bin. Until now a frame the probe
      succeeded from was binned like any air frame, the position to the unit and the
      facing in 32 regions, so two squish cancels a fraction of a unit or a few angle
      units apart were one solution. Every departed frame now has a finer bin in
      `GetStateBin`: the position across to the quarter unit and up to the unit, the speed
      to the unit, the facing to the HAU, and the pyramid's normal as the tilt |nX| + |nZ|
      and the axes' difference |nX| - |nZ|, each rounded to the hundredth (the step the
      components move by), and its y rounded to the ten-thousandth; 121 of the bin's 128
      bits at most. Speed is in the bin after the departure only; on the run it stays the
      fitness, as above. Measured on the committed settings (500,000 shots, 16 threads,
      not deterministic, one run each, 2026-10-17): the maintainer's run with the old bin
      wrote 57 squish cancels to its CSV and kept 54 (a squish cancel whose bin already
      held a faster one never reached the CSV, so how many it found is unknown). A first
      version, the fine bin on the squish-cancel frames alone, found 166 and kept 166 in
      160 seconds and 1,939,368 blocks, from 39 distinct input sequences up to the
      departure; by their positions and facings the old bin would have merged up to 45 of
      them. The fine bin on every departed frame found and kept 337 in 297 seconds and
      3,549,495 blocks, from 31 such sequences, so the extra solutions are falls from the
      same leaves that the finer bin keeps apart; the maintainer took the growth in blocks
      as reasonable. Every solution of both runs replayed exact on the game. On the
      deterministic seed 6 at 20,000 shots the old bin and the first version find the
      same single squish cancel in the same 229,471 blocks, and the fine bin on every
      departed frame finds 3 in 255,990 blocks, 12% more, in 470 seconds against 428
      with builds running beside it.
      The dive recover's range of inputs (the maintainer, 2026-10-21: the dive recover is
      sensitive and hard to thread the needle; compute the range of inputs that keep a
      dive or rollout frame from departing, and select from it where any exist). Measured
      first, three ways. First, a frame of Mario's air over the pyramid is exactly
      computable from the decomp copies, in the game's own float arithmetic: the
      pyramid's tilt step and the carry of a Mario on its platform, the top's two
      triangles (the collision's square A (307, 307, -306), B (-306, 307, 307), C (307,
      307, 307), D (-306, 307, -306), the triangles A B C and A D B, the vertices
      transformed by the normal's matrix and truncated to shorts, the normals and origin
      offsets as the game loads them), find_floor's test on the truncated position,
      update_air_without_turn, the four quarter steps, gravity and the platform's band of
      4; the dive from a walk (20 up, 15 more speed), the slide's B press into the
      rollout (30 up) and the rollout's frames. A scratch model in Python, checked with a
      scratch doctest in bitfs-turn (reverted) that played 321 sticks, 64 yaws at 5
      magnitudes and neutral, on the game at every dive recover frame of both example
      movies (the uscz movie's 3465 to 3472, the northeast's 4433 to 4440): position,
      speed, landing and platform flag the game's for every stick at every frame. The
      walking frame is not modelled. Second, the funnel of the current moves, from a
      traced build on 100,000 shots of the committed settings (16 threads, 41 seconds):
      5,656 dive attempts at 29.4 to 34.1 of speed, median 32.4; 2,511 end their turn
      toward the aim at 27.4 to 29.0, under the dive's 29; about 2,785 end on the turn's
      first frame with Mario no longer walking (untraced; a stick more than 0x471C from
      the facing is a turnaround, which the move does not guard against); 28 arrive too
      late; 332 dive, at 29.06 to 29.37, 320 of them facing 19174 and 7 facing 20930;
      every dive lands on its own frame, and 321 of the 332 rollouts land in reach and in
      the window, at 259 to 277 along the edge with the normal (-0.27, 0.38), the rollout
      4.2, 3.9 and 3.7 over the floor on its frames. So the steering after the dive
      nearly never fails; the dive itself is rare, for the turn's cost; and the landing
      comes down where the flight ends. In the maintainer's 500,000-shot run of
      2026-10-20 those landings gave 472 landing-stop rows, 29,907 departed rows, 5
      catches (at 256 to 266 along the edge, 53 above the lava; the probe's push left
      Mario in a ground knockback) and no squish cancel, where the brake's 280 squish
      cancels are caught at 213 to 236 along the edge, 42 to 43 above the lava, at the
      normal (-0.1692, 0.423). Third, what the rollout can reach, by the model: a
      breadth-first search over its frames with 33 sticks a frame (16 yaws at full and
      at half magnitude, and neutral), flights that leave the pyramid's floor dropped,
      states merged on a bin of 2 units. From the slide the dives mostly come from (facing
      19174, 3.7 and 359 from the home) every landing within 30 of the squish edge is at
      245 to 300 along it, none in the brake's zone. From the steepest slide the run
      produces (facing 20930, 19.9 and 348) the landings span 207 to 282, and 22,242 of
      the 112,973 binned landings in reach are at 195 to 235: on the sixth flight frame
      (10,735) or the seventh (11,450), the band kept two frames (13,414), three (7,441)
      or four (272) of them, with the normal (-0.26 to -0.28, 0.33 to 0.40) at the
      landing, its z 0.36 at the median, and 28.6 to 40.1 of speed; the furthest up the
      edge, 207, straining back and left for seven frames (yaws 45056 to 49152). The
      landings that keep the band on every frame are at 242 or nearer the corner, and
      those keeping it three frames or more reach 215. So the current comparator, the
      lowest frame and then the highest within the band, can never land in the zone; a
      choice by the landing spot can, from the steeper heading, which the aim's fraction
      draws once in fifty. Built the same day on the
      maintainer's choice of the selection, about half at random within the range and
      half aimed. The model is `BitfsScEndingMetrics::AirStep`, a nested class beside
      `Face` (the decomp copies' arithmetic float by float; `Face` now also keeps the
      stored normal it was made from, so the catch helpers judge a model's landing as
      they judge Mario's). `Rollout` and `Landing` draw their steering where they begin
      (`StartRecover`: aimed, with probability `landingTargeted`, 0.5 in the config, at a
      spot of the catch window drawn across it as the run's aim is; else at random) and
      play each frame by the model (`RecoverFrame`): the recover's sticks, 16 yaws at full
      and half magnitude and neutral, each held in the model to the end of the flight,
      the dive's own air and the slide's press included (`HeldLanding`); those whose
      flight lands within the zone inside the squish edge are the frame's range, the
      one landing nearest the spot or one drawn from the range is written, and the game's
      frame is the check; an empty range, a frame off the pyramid's floor or a landing out
      of reach ends the move. `Dive` dives only where some held stick lands the rollout in
      reach from the dive's own frame in the model (`RecoverReachable`), in place of the
      gate on the floor's rise (`DiveRise`, gone), and its turn's stick stays within a
      quarter turn of the facing, inside the game's turnaround threshold of 0x471C. The
      compare of 33 yaws per air frame is gone with its loads and saves; the model plays
      about 33 sticks for up to twelve frames each instead, in microseconds. Two tests:
      `test_bitfs_ending_geometry.cpp` pins the top's triangle, a floor, a rollout frame
      and a landing to the game's floats without the game, and `bitfs-turn --test` plays
      321 sticks at each of the ten frames on the game. (On all ten Mario had been on the
      platform the frame before. On his first frame back on it the model carried him with
      the tilt and the game does not: found and fixed 2026-11-30, 4.27, "The air model's
      carry".) Measured on the committed
      settings from the maintainer's `dr-final` hand-over of 2026-10-20 (500,000 shots,
      16 threads, not deterministic, one run each, no export): before, 55 squish cancels,
      all the brake's, 222 seconds, 663.7 million frame advances, 66.8 million saves, 85.5
      million loads, 17 dive recover landing stops at 243 to 284 along the edge, none
      within 240, no dive recover catch; after, 35 squish cancels, all the brake's (the
      seeds' spread: the maintainer's run of the day before kept 280), 238 seconds, 673.2
      million advances, 69.3 million saves, 91.5 million loads, 227 landing stops at 219
      to 284 along the edge, 52 within 240, the dive recover's departed rows 77,530
      against 12,291, and still no dive recover catch. The landings moved as the reach
      said they would; what the falls from them show is the next piece: the dive recover's
      leaves go off the edge at 5 to 6 a frame where the brake's go at 10 to 11, so at 100
      to 120 above the lava its falls are 5 to 8 outside the edge where the brake's are 12
      to 14, and its freefall rows thin out there 16 to 1 (16,126 at 120 to 140 above the
      lava, 5,041 at 100 to 120, 314 at 80 to 100; the brake's 17,197, 13,838, 7,014) and
      bottom out at 69 above the lava, where the brake's catches are at 40 to 64: a fall
      that slow is overtaken by the sweep while the top is still within 78 above Mario,
      which lands him back on it, the catch needing him deeper. The maintainer's answer
      (2026-10-21): the quickturn and a walk off parallel to the ledge, so that the strain
      in the air is sideways to the facing, 10 a frame against the ledge's 3, where a
      stick along the facing gives 1.5. The code had that path (`LEAVE_ALONG`, then
      `STRAIN_BACK`) and the dive recover's falls were not taking it: 70% of its freefall
      rows face 60 to 90 degrees off the ledge's line, the landing's own facing, so a full
      stick on the in-and-out line moves them 3.8 a frame at the median, where the brake's
      falls face 30 to 45 degrees and get 6.8. The cause is one frame of the game: a landing
      stop's first frame still carries the landing's speed, which stationary_ground_step
      zeroes on that frame after check_common_landing_cancels has read the stick, so the
      quickturn's stick there cancelled the stop into a walk at the landing's speed, in its
      facing, and `Quickturn` failed, and `LEAVE_ALONG` with it, from every landing stop;
      the braking stop, where the brake's leaves come from, has no such frame. `Quickturn`
      now gives a stop that still has speed its frame first, then the smallest stick and the
      release, three frames from a landing stop; `bitfs-turn --test` pins the frame on the
      northeast movie's landing (a stick on the first frame keeps the 46 and runs off the
      edge in that frame; from the second the smallest stick walks under a unit of speed and
      the release goes to idle). Measured again on the same settings (500,000 shots, one
      run): 15 squish cancels, all the brake's, 207 seconds, 674.5 million frame advances,
      69.0 million saves, 93.4 million loads, 358 dive recover landing stops at 218 to 286
      along the edge, 85 within 240, 83,919 departed rows; the leaves through idle, the
      quickturn's path, 8,456 freefall rows against 3,760, facing 44 degrees off the ledge's
      line at the median like the brake's walking leaves; and still no dive recover catch.
      Those falls end between 100 and 80 above the lava with the tilt across at 0.18 to
      0.19, where the brake's falls go on to a catch at 0.17: the dive recover's rollout flew
      out of the band and the run's axis flattened to about 0.36 by the landing, against
      the brake's 0.42, and a flatter run's axis makes the side under the squish edge less
      steep, so the catch needs more tilt across than the fall has left (the side's
      steepness limit rises as the other components flatten, as measured on 2026-10-13).
      So the dive recover's catch needs a landing that keeps the band longer (the reach
      search found landings within 240 with the band kept up to five frames and the run's
      axis up to 0.41; the frame's selection does not weigh the band, by the maintainer's
      choice of the random and aimed halves), or a leave that costs fewer platform frames
      than the stop, the quickturn and the walk. The maintainer's options (2026-10-21): the
      landing zone adjusted to what comes after the landing; a punch or a punch cancel to
      run off at a higher speed where the angle is not to change; or a landing further
      from the edge and a braking approach from it. What the game does with a punch from
      a landing stop, played on the northeast movie's landing (B on the stop's first frame,
      the landing's speed given up to the punch's own): the standing punch steps 10 in the
      facing, then 7, 5 and 3 (sPunchingForwardVelocities), and it never falls off the
      squish edge. A ground step past an edge more than 100 above the lava takes one
      quarter step past it and stops; the punch ignores that it left the ground; and the
      edge, sweeping outward about 3.5 a frame as the tilt flattens, is under him again by
      the next frame, so he moves 2 to 4 a frame beside the edge at the platform's height,
      still punching, the pyramid his platform again on the third frame. The walk falls
      at once because walking handles the leaving of the ground. So the punch alone is no
      leave here, and the punch cancel is: built as `PUNCH_CANCEL`, B on a landing stop
      (its first frame included) or on idle, then a full stick at the facing, which
      cancels the punch into a walk that keeps the 10 and gains about 0.9 a frame
      (check_common_action_exits), the facing kept, until the walk steps off; a weighted
      move of the stop (`punchCancel` in `moves`), two to three platform frames, within
      the budget. The landing zone: the dive recover draws, with its steering, how far
      inside the squish edge it may land (`LandingZones`: 10, 21 or the whole 30, what the
      punch's own step reaches outward at the dive's heading, the punch cancel's two
      frames, and the walk after a quickturn), and the rollout's range of inputs is judged
      against that zone. The
      landing further from the edge with a braking approach is parked, by the budget's
      arithmetic: a stick on the landing stop's first frame keeps the landing's 29 to 44
      and walks, braking takes 4 a frame off (apply_slope_decel at 2.0 on a default
      floor), so reaching the 10 to 12 the catches leave at takes 8 frames and the run to
      the edge more, where the budget after the landing is 1 to 4 frames; it needs a dive
      at about 0.40 across, which the turn does not give at these speeds. The test
      "sc-ending: a punch from a landing stop steps 10, then 7, and never falls off the
      sweeping edge; the punch cancel's walk does" pins both on the northeast movie's
      landing, about 7 inside the -z edge at the stop's first frame. Measured (500,000
      shots, one run): 158 squish cancels, all the brake's, 230 seconds, 157 dive recover
      landing stops, 63 within 240, and still no dive recover catch; the punch cancel's own
      leaves were 164 freefall rows at 8.3 a frame, with the tilt across at 0.199 at the
      median, the same tilt the quickturn's falls have. So the band is the piece left,
      and the maintainer's decision (2026-10-21): the rollout must keep the pyramid
      Mario's platform on every frame, within 4 units of the top, his rule of 2026-10-05
      (the band kept 3 to 5 frames leaves the run's axis at 0.38 to 0.41 instead of 0.36,
      2 to 3 steps more tilt for the catch). The range of inputs is now the sticks whose
      held flight does that and lands in the zone and in the window, and a dive from which
      no held stick does is not taken (`HeldLanding`); the metric script's reading of a
      flight above the band as the approach rather than a departure (2026-10-12) stands,
      and the moves no longer make one. Measured (500,000 shots, one run): no dive at all,
      no slide, rollout or landing row, 7 squish cancels, all the brake's, 211 seconds.
      The dive's gate refused every attempt: the rollout's first frame rises 30 and its
      second 26, where the top rises at most about 25 a frame under it at these roots'
      tilt (the normal's y 0.85; the example movies' tops are steeper, 0.79, and keep the
      band from the first frame, as measured on 2026-10-12), so no held stick keeps the
      band on the rollout's first frames and the requirement as stated takes the dive
      recover out. By the model, flights that keep the band from the rollout's third frame
      on exist from both headings the run dives at (5,758 landings in reach from the common
      heading, at 276 or further toward the corner, with the run's axis at 0.40; 19,094
      from the steepest, from 236, at 0.41), and from its fourth frame on more, nearer the
      window (from 266 and 228); a flight that keeps the band is lower and shorter, so it
      lands nearer the corner, and the band and the position along the edge pull against
      each other. The maintainer's choice (2026-10-21): no requirement, the band favored:
      half of the recover's moves (`landingBand`, 0.5 in the config) take only the sticks
      whose flight keeps the band on every frame and fail where there is none, the other
      half the plain range; the dive's gate asks for no band. Measured (500,000 shots,
      one run): 3 squish cancels, all the brake's, 222 seconds, 67 dive recover landing
      stops, 27 within 240, 52,541 departed rows, no dive recover catch; the landings' run's
      axis 0.33 to 0.40, one of the 67 at 0.40, since a band-only `Rollout` fails on the
      rollout's first two frames every time and a band-only `Landing` from the third frame
      on seldom lands in the window; the falls reached 55 above the lava, deeper than
      before. The maintainer's report the same evening: his pipeline run on fresh roots
      (the run reaching 36.7, 3,979 slides, 3,625 dive recover landings at 190 to 311
      along the edge, 239 at the median, 251,455 departed rows) kept 615 squish cancels,
      all the brake's, and had no dive recover catch at all, where the day before had 5
      from 29,907 such rows. A census of the validation's refusals of departed states by
      rule, on his roots (a scratch build, 100,000 shots): of the dive recover's 1,237,292
      states, 872,052 accepted, nearly all above 100 above the lava, and 309,715 refused
      by the tilt rule (the component across the edge under what the side needs to be
      steep), nearly all between 80 and 120 above the lava on the fall's fourth to seventh
      frame; the brake's states are accepted down to 40 above the lava and its tilt
      refusals come below the catch. The cause is where the landings are: the old
      steering, flying as low as it could, came down at 259 to 277 along the edge, and
      today's comes down at 239; while Mario stands at 270 the pyramid's goal holds the
      run's axis near 0.44, at 239 near 0.40, and the fall takes 0.01 a frame off it, so
      it reaches the catch's depth at 0.31 to 0.34 against the 0.36 to 0.37 the old falls
      had there, and the side under the ledge is then too shallow for the tilt across
      that is left. The dive recover's squish cancels of 2026-10-13 were caught at 245 to
      261 along the edge, nearer the corner than the brake's 213 to 236. Proposed to the
      maintainer: the band-only half asks for the band from the rollout's third frame on,
      where it can be kept (the model: landings from 236 with the run's axis at 0.41), and
      the aimed half draws its spot across the dive recover's own zone, 240 to 265 along
      the edge. The maintainer then added a third example, `movies/SingleBullyBlueprint2024.m64`
      (3,909 frames, BitFS from 3001, on the other pyramid, slot 83), with the hack that
      makes its squish a cancel: at the game's global timer 3002, which is the framework's
      frame 3001, the level's first frame, a bully is set to (-3104, -2950, -928) facing 648
      in its knockback action at 265,861,504 of forward speed. Replayed on the game
      (a scratch test, reverted): at that speed the bully leaves the level and returns to the
      same spot every other frame, so it stands there on frame 3589, where the plain movie
      has Mario squished on the lava, and the hacked one has him idle with 1,093,753,728 of
      speed 102 above the lava: the squish cancel. What the example does after its dive
      recover's landing: the landing stop (3579, 3580), the quickturn (3581 walking at 0.99,
      3582 idle), a walk off from idle at 8 that leaves the edge in its own frame (3583), one
      frame of fall, then B in the air: a dive (3585 to 3588) at 21.7 to 22.4 along the edge
      with the fall's own vertical speed, and the squish on the fifth frame. The dive in
      the air is a leave the ending does not have: B after the departure adds 15 to the
      forward speed and keeps the dive's air control, so the fall moves about 22 a frame
      along the edge against the ledge's sweep of 3.5, where the ending's leaves from a
      landing stop move 5 to 8. Built on the maintainer's go (2026-10-21): `AIR_DIVE`, in the
      air after the departure on a freefall frame, B with the strain's stick (the compare
      StrainBack makes, with B on its frames), a weighted move of the air (`airDive` in
      `moves`); the test "sc-ending: B on a fall is a dive at the fall's speed plus 15, the
      vertical speed kept" pins the dive on the third example's own frame, 3584. Measured
      on the maintainer's roots of that evening (500,000 shots, one run): 222 squish
      cancels, all the brake's, 244 seconds, 3,802 dive recover landing stops, 305,056
      departed rows from them, the dive in the air on 3,496 of them (and 868 of the
      brake's), 6 dive recover catches, all at the corner, 277 to 285 along the edge and
      29 above the lava, no dive recover squish cancel. The dive recover's falls still end
      between 120 and 80 above the lava (31,431 rows at 100 to 120, 1,293 at 80 to 100,
      68 at 60 to 80) by the tilt rule: the dive in the air adds speed to a fall, not
      tilt, and the tilt is what these falls lack, two to three steps of it, from the
      run's axis at 0.34 to 0.37 against the brake's 0.40 to 0.43 at the same heights.
      The third example's last crossing, read from its movie (pyramid 83, the oscillation
      corner +x -z, the run along the -z edge toward the -x -z corner, the squish off the
      -x edge: the committed setup's mirror): at 3557 the normal (0.495, 0.846, -0.222), the
      tilt 0.717, the axis difference 0.27, Mario at 284 and -137 from the home finishing
      his turnaround at 26.9, and 28.2 a frame later; the run then peaks at 35.8 (3565),
      turns six frames at 2048 to 30.7 and dives at 3571 from -1 and -382 from the home,
      about 18 inside the -z edge, where the pyramid's goal has lowered its normal's y to
      0.79. So this example's crossing fits the committed dr-final window (0.71 to 0.73,
      the axis difference at least 0.2) where the uscz movie's does not; against the
      hand-over of 2026-10-20 (tilt 0.692, difference 0.27, normal y 0.846, speed 25.3 at
      the median, the probed peak 34.8) it differs in the crossing's speed, 3 more, the
      run's peak, 1 more, and the run's line, 30 further out along the low edge at the
      dive. The example's landing, read the same way: the rollout lands 5 inside the
      squish edge, 65 from the corner the run heads for, at the edge's low end, where the
      edge stands about 105 above the lava, below the catch window; the dive in the air
      then carries him along the edge toward its high end, the edge rising under him
      about 9 a frame while he moves 22, and the squish comes 100 units further along, in
      the window. The ending's landing rule refused exactly that landing: since 2026-10-11
      a landing counted only where the edge would stand in the window at Mario's own
      position along it, a rule from before the dive in the air, when every leave fell
      about where it landed. Changed (2026-10-21): a landing is judged by its distance
      inside the edge alone (`LandedInReach`; `InCatchWindow` is gone), and the fall's
      rules judge where the catch will come, as they always have. Measured on the
      maintainer's roots of that evening (500,000 shots, one run): 6,256 dive recover
      landing stops against 3,802, from 173 to 302 along the edge against 189 to 301,
      321,011 departed rows, no dive recover catch, 126 squish cancels, all the brake's;
      the falls still end 100 above the lava and higher by the tilt rule, so the window
      was not what held the dive recover back on those roots. The maintainer's next
      hand-over, from dr-final settings matched to the third example's crossing (36
      roots, all at a tilt of 0.717 with the normal (-0.49, 0.84, 0.23), the example's
      mirrored), had no dive recover at all, in his run and in a run of this build: 15
      dive slides, no rollout, no landing. A census of the `Dive` move's exits on those
      roots (a scratch build, 100,000 shots): 3,549 attempts at 29 or more, of which 2,844
      lost the walk to a lava boost on the first to fourth frame of the turn toward the
      aim with 10,240 to 14,336 of the turn still to make, 672 finished the turn under 29,
      107 were too near the edge to turn, and one dived. The attempts come at 350 to 400
      along the low +z edge, 3 to 17 above the lava, facing 35 to 75 degrees from +z
      toward +x; the turn toward the aim carries Mario 50 to 100 further along +z while
      his facing comes round, and the top's +z edge is at about 410 there. The third
      example makes the same turn, six frames of 2048 from 36 degrees, from 334 along
      that edge (mirrored), 2 above the lava, and dives at 382, 35 above it: it has the
      room because it reaches dive speed early, 29.6 at 184 along the edge, from a
      crossing at 26.9. These roots cross at 12.7 to 27.2, 20.8 at the median, 6 slower
      than the example and than the evening's roots (26.5 at the median, which dive
      thousands of times from the example's own dive point, 336 to 360 along the edge);
      the run gains about 1.2 a frame, so 6 of speed is five frames and about 150 along
      the edge, the room the turn needs. The tilt at those attempts is the example's
      (across 0.34 to 0.39, along 0.32 to 0.37 at the peak, the example's 0.355 and 0.362
      at its dive), so what these roots lack is the crossing speed alone (4.12: a
      hand-over has no floor on its speed; the last pass's 36 were all it found in the
      tilt window, so `lastKeepTop` had nothing to choose from). Open: the dive's speed
      after the turn, a walking model's question (4.12), and the band from the rollout's
      third frame on as the band-only half's rule, which the maintainer has not decided.
      The maintainer added a fourth example on 2026-11-19,
      `movies/pyramid_-1945_southwest_-p35726_p87575_-p20781.m64` (4,606 frames): the uscx
      example turned half a turn. Its oscillations are in corner 3 (-x -z). The last
      crossing is at 4418 with the normal (-0.207, -0.498) at a speed of 29.5, the run goes
      along the -x edge toward corner 4, the dive is at 4433, the landing at 4441 half a
      unit from the +z edge, the leave at 4443 with the normal (-0.427, -0.278), and the
      squish at 4450 with the normal in the file's name, (-0.357, -0.208); there is no
      bully in the movie. A run of the ending on that corner (2026-11-20) wrote 159,000
      departed states to its CSV, and not one of them was caught. Two things in the
      ending were in the way. They were found by having the stage's own search replay the
      movie's inputs from the crossing, which the first test below does: every frame
      passed every rule but the leave. First, the rule on where the catch will come along
      the edge refused the leave. It carried Mario along the edge by his velocity alone.
      On the frame he steps off, that is the walk's velocity, about a unit a frame along
      the edge. The example leaves where the edge stands 116 above the lava, 20 under the
      catch's window, and moves 54 units up the edge as it falls: a stick across his
      facing moves him 10 a frame sideways. The rule now asks whether the window
      is anywhere in what the air's controls can still reach in the frames the fall has
      left (`ReachAlongEdge`: the forward speed's drift, a stick along the facing, a stick
      across it, and the dive in the air while he is in freefall). Second, no move made
      that fall. The squish needs the top more than 78 above Mario. A fall from the edge
      drops 60 in six air frames and 84 in seven; the example is squished after six,
      because the edge rises toward its high end and the top over him rises 20 as he
      moves up it. On this edge that frame decides it: the side's normal y is -0.499 on
      the example's squish frame and -0.511 a frame later, a pancake. `StrainBack`,
      `NutLand` and `AirDive` put their stick on the line in and out of the platform. And
      a fall like the example's needs the right stick on every frame from the first,
      which moves drawn one frame at a time almost never give. Built:
      `FALL_TO_CATCH` (`fallToCatch` in `moves`), the whole fall as one move. Each frame it
      plays sticks in eight directions from his facing at two magnitudes, and neutral, in
      the game, and keeps, in this order: one after which the game squishes him on the
      next frame where a push can cancel it, which ends the move; one that holds him
      beside the sweeping edge as `StrainBack` does, within a unit; one that leaves the
      edge at his position no higher than a height drawn across the catch's window; and
      the one that puts the top highest above him. Whether the next frame squishes is
      asked of the game, a neutral frame played and reverted: the face model's edge is
      good to a unit, the example's catch is 0.01 inside it, and a fall the model called
      caught 0.34 outside it was not squished. (That form stood until 2026-11-30. The
      move now searches the fall in the air model and plays one fall in the game: 4.27,
      "The searched fall, built".) Tests (`bitfs-turn --test`): "sc-ending:
      the stage's rules accept the southwest example and its probe finds the squish
      cancel" runs the stage's search with the movie's inputs for its moves and finds the
      squish cancel at 4449; "sc-ending: from the southwest example's leave, the fall to
      the catch finds a squish cancel" replays the movie to the leave and lets the
      stage's air moves take over, and the fall is caught six frames after the leave with
      the example's normal, where the one-frame air moves alone find none in 20 shots.
      Measured, the ending stage alone on the corner resource, 16 threads, one run each,
      before and after (docs/performance-changelog.md has the table). From the example's
      crossing, 100,000 shots: no squish cancel in 15.9 s, then 13 in 40.6 s. All 13
      replayed on the game. All came from the brake approach, leaving at a speed of 17 to
      22 on frame 4442 and squished five frames later with the normal (-0.387, -0.198).
      From the uscz
      hand-overs of 2026-10-20 (100 roots at a tilt of 0.69), 100,000 shots: 23 in 54.3 s,
      then 245 in 76.0 s. From hand-overs in corner 3 at a tilt of 0.685, (-0.217,
      -0.468) at 24 to 28, 40,000 shots: none before or after. And after only, from a
      `dr-final` window of 0.70 to 0.72 on the same corner's roots: 270 crossings in
      200,000 shots, 100 handed over, at (-0.23, -0.48) and (-0.22, -0.49), and the run
      the dr stage probes from each crossing peaks at 30 to 34 (`downhillPeak`). The
      ending found no squish cancel from them in 500,000 shots. They cross at the
      example's tilt, but one to two steps flatter across the squish edge, and slower:
      the example's run peaks at 37.5. Asked for the example's own split
      (`minCrossingAxisDiff` 0.29), or for a window of 0.72 to 0.74, `dr-final` found no
      crossing in 200,000 shots from those roots. So a hand-over good enough for this
      corner has to come from the oscillation stages (4.12). The fall costs about
      seventeen game frames for each frame it falls. Why this edge asks more than uscz:
      after the crossing each frame on the platform steepens the run's axis and flattens
      the axis across the squish edge by a step, so their sum stays the crossing's; in
      the fall both flatten and the normal's y rises. The +z side is steep while
      (nY / |n|) (1 + nZ / sqrt(nX^2 + nY^2)) is under 0.7071, with |n| the length of the
      stored normal. That is about |nX| 0.35 with |nZ| 0.21 on the squish frame, where
      the +x side of uscz is steep from |nX| 0.15. The example crosses at a tilt of 0.705
      and has no frame to spare. A crossing at 0.685 with z three steps flatter is about
      four frames short, and no fall makes that up. Open: the estimate of the last steep
      tilt (`CatchAcross`) keeps the normal's other two components at the frame's own
      values, though they flatten in the fall too. On the example's last frames it says
      -0.178 where the squish needs -0.208. So the time budget shows four to five frames
      left where there are none, and `WaitForTilt` waits for the tilt the estimate
      names. The estimate never refuses a state that could still work; it lets through
      leaves that come too late. Also open: the dive recover's own leave, the example's,
      was not found by the search in these runs. All 13 came from the brake approach.
      The dive recover's share on corner 3, counted (the maintainer's run of 2026-11-21 on
      the corner 3 config, 500,000 shots, from its CSV and `ending.json`): 121 squish
      cancels, 82 by the brake, 36 by a run straight off the edge with neither, and 3 by
      the dive recover. The dive recover itself is no longer rare: 5,974 dive slide rows
      and 2,547 landing stops, 4 units inside the squish edge at the median. What is rare
      is a catch after the landing: 26, against the brake's 716. The rows show why. The
      tilt is 0.67 on every dive slide. It stays the same while the pyramid is Mario's
      platform, and it drops 0.02 for each frame he is above the band. At the landing stop
      it is 0.57 or 0.59 on 94% of the landings, so the rollout spends four to five frames
      above the band. The brake's falls begin at 0.61 to 0.65, the dive recover's mostly
      at 0.53 to 0.57. All 26 catches have the tilt of a fall that left the edge at about
      0.63, which is a rollout above the band on two frames only; 125 of the 2,547 landing
      stops (5%) kept 0.61 or more. The fourth example's rollout keeps the band on every
      frame and leaves with its crossing's tilt, 0.705. So on this corner the dive
      recover's squish cancels need rollouts that keep the band. This is read from the
      tilt in the rows; no lineage was traced.
      What decides the band is the dive (the maintainer, 2026-11-21: the whole recover can
      stay in the band, depending on the normal; he has done it many times). The rollout
      rises 30 on its first air frame, 26 on its second and 22 on its third. To stay
      within 4 of the top, the floor under Mario has to rise about 26 a frame. The floor's
      rise is how far he moves in the frame times the top's slope that way, and a stick
      across his facing moves him up to 10 a frame sideways on top of his speed. The two
      examples that end in a dive recover, traced (`dllcheck --trace`): the fourth example
      runs from its crossing to 37.5, turns for seven frames at 0.9 of speed a frame and
      dives at 31.1; the uscz example turns from 35.4 and dives at 30.7. Their slides are
      at 46.1 and 45.9, and the top's steepest slope at the dive is 0.623 and 0.624. With
      the best stick the floor rises 28.1 and 26.6 a frame under the first air frame. The
      uscz example needs that stick: its rollout holds it 72 degrees off the facing, up
      the slope, for the first two frames. Both land after three air frames with the
      normal still stepping toward Mario. The run's 5,974 dives are at about 30 at the
      median, where the game's least is 29, their slides at 44.9. The top's steepest slope
      is 0.580 (0.568 to 0.591): the tilt is 0.665 where the examples have 0.705 and
      0.686, and the normal's y is 0.815 where they have 0.80 and 0.79. With the best
      stick the floor rises 25.3 at the median, and 26 or more on 463 dives (8%). Two air
      frames into the rollout Mario is about 8 above the top at the median, and 2 of the
      9,272 rollout rows are within the band. Played on with the best stick on each
      frame, about 2% of the dives keep the band for all three air frames. The figures for
      the run are arithmetic on the CSV's rows, good to about half a unit of height, not
      the stage's air model. The `Dive` move does not aim for the band. It is offered
      as soon as the turn could leave 29, counting half a unit of speed a frame for the
      turn (`TurnSpeedCost`). It turns to a point of the catch's window and dives at once,
      and on that day its gate asked only that some rollout lands in reach. `landingBand`
      was drawn after the dive, once by `Rollout` and again by `Landing`, and on each frame
      it took only a stick that, held to the landing, keeps the band and lands in the zone
      (the gate asks for the band itself since 2026-11-22; the end of this item). So
      the finding of 2026-10-21 above, that the rollout's first two frames cannot keep
      the band, was about that day's dives, not about the game. What each lever is worth,
      by the same arithmetic on the run's dives: as they are, 2% can keep the band; a
      unit faster, 16%; with a tilt of 0.685, 28%; with the fourth example's 0.705, 74%.
      Speed has little left to give on these roots. The hand-overs cross at 32.9 at the
      median, and the run the dr stage probes from the crossing peaks at 36.7, where the
      fourth example's peaks at 37.5. A turn of seven frames costs 6.3, which makes a dive
      at 30.4, and the run's dives are at about 30 already.
      The tilt raised by the config, measured (2026-11-22; scratch runs from the same
      fixer solution, the `dr` and `dr-final` tilt windows moved up together, the ending
      at its 500,000 shots, one run a setting; the maintainer's run above is the
      unshifted setting). The `dr` stage keeps its speed: its crossings are at 29.5 with
      the probed run peaking at 36.5 at a tilt of 0.625, at 29.4 and 36.3 at 0.645, at
      30.7 and 35.4 at 0.665. The final oscillation does not. With both windows 0.02
      higher it hands over 74 crossings at 0.685, all with the normal (-0.187, -0.498), at
      24.6 with the run peaking at 30.2, where the unshifted setting hands over 100 at
      32.9 and 36.7. The ending finds no squish cancel from them: 513 dive slides where
      there were 5,974, and 17 catches by the brake where there were 716. With both
      windows 0.04 higher the final oscillation finds no crossing at 0.705 in 200,000
      shots, with that stage's `minCrossingAxisDiff` at its 0.3 or at 0.29, which admits
      the fourth example's own crossing. At 0.685 the speed is lost to that rule, which
      asks that a crossing's axes differ by 0.3. With 0.27 there, at the 0.02 setting, it
      finds 421 crossings and hands over 100 at 30.7 with the run peaking at 35.5, most
      with the normal (-0.207, -0.478). But the ending finds one squish cancel from those,
      the brake's, with 37 catches by the brake and none by the dive recover. The reason
      is the normal's z at the crossing. From the crossing on, z only flattens, a step a
      frame, and the squish needs it at about 0.21, so the crossing's z is the number of
      frames the ending has. The unshifted hand-overs cross at -0.488, and the brake's
      falls are caught on their sixth frame with z at -0.218. These cross at -0.478, a
      frame less, and a little slower: their falls are caught on the fifth frame or not
      at all (57 rows reach a sixth). The 0.3 rule's crossings at 0.685 have a frame
      more, -0.498, and are 8 slower. With 0.29 the final oscillation finds 232 crossings
      and hands over 100, 82 of them with the normal (-0.197, -0.488), the unshifted z, at
      27.9 with the run peaking at 33.7 (32.2 to 36.0, where the unshifted hand-overs' run
      peaks at 35.7 to 38.4). The ending finds no squish cancel from those either: 9
      catches by the brake, 10 by the run straight off, and 46 by the dive recover, its
      most in any of these runs, of which the bully's push left 37 squished and knocked 9
      back. So on this corner a hand-over has to bring three
      things at once, the tilt, the z at the crossing and the speed, and at 0.685 the
      final oscillation as it is brings two of them. The fourth example has all three at
      0.705: (-0.207, -0.498) at 29.5, its run peaking at 37.5. The band did improve with
      the tilt, by less than the arithmetic above said: 9 to 10% of the dives at 0.685
      could keep it where the arithmetic said 28%, since the dives came out slower (the
      slides at 44.4 to 44.6 against 44.9). With the 0.27 rule 12 of 2,741 landing stops
      kept the whole tilt, the first in any of these runs. None was caught: that run's
      dive recover falls begin with z at -0.248 at the median, two to three frames short
      of a catch on the sixth or seventh frame.
      What the rollout's steering could keep at the committed windows, by the same
      arithmetic (2026-11-22). Played with the stick that keeps Mario lowest on each frame
      without landing before the fourth, 2% of the maintainer's run's dives have no frame
      above the band, 14% two or fewer, 83% three or fewer, and the rest four. The run's
      landing stops had two or fewer on 0.2%, three or fewer on 5%, and four or five on
      94%, and its 26 catches come from the 5%. No move steers for this. The `landingBand`
      share of the recovers takes only flights with no frame above the band, which nearly
      every dive rules out, and the rest choose the stick by where it lands or at random.
      The arithmetic does not ask that the landing ends within reach of the squish edge,
      so what the stage can reach is less.
      The recover steered for the fewest frames above the band: tried and taken out again
      (2026-11-22, on the maintainer's go). `HeldLanding` counted the frames of a held
      stick's flight that end above the band, and the `landingBand` share of the recover's
      moves took, of the sticks that land in the zone, those with the fewest, where they
      had taken only flights with none and failed. Measured as the ending stage alone on
      the corner resource from the maintainer's 100 hand-overs of 2026-11-21, 500,000
      shots, 16 threads, one run each (docs/performance-changelog.md has the table). The
      landings kept more tilt, as meant: three frames or fewer above the band on 5% of
      the landing stops before, on 15% with the share at 0.5, on 39% with it at 1. Two or
      fewer stayed rare, 0.2%, 0.2% and 0.7%, where the arithmetic above said 14%: the
      arithmetic is about a unit of height too generous, and it does not ask the landing
      to be near the edge. The squish cancels did not follow. The dive recover's were 3
      and 3 in two runs before, 0 and 1 after; the stage's 121 and 46 before, 70 and 26
      after; the time 9% more. What the runs show beside that. First, a dive recover's
      squish cancels come as one cluster from one lineage: one dive and one leave, with
      the fall's last frames a few units apart. The 3 of each run before are one such
      cluster, and so are the 11 of a run of the unchanged stage with `landingBand` at 0.
      So the stage finds about one dive recover lineage that cancels in 500,000 shots,
      and 3 against 11 means nothing. Second, what turns a dive recover's catch into a
      squish cancel is where it is caught, more than the tilt its landing kept. Over the
      five runs, with z at -0.218 it was never cancelled, at any height (0 of 21). With z
      at -0.228 or more, caught under 60 above the lava it was cancelled every time (14
      of 14). Caught 60 or more above the lava, it was never cancelled with the normal
      (-0.257, -0.228) (0 of 165), and 4 times of 8 with (-0.247, -0.238), a step of z
      sooner. The steering added catches of the kind that never cancels, 115 in one run.
      Third, the
      first two air frames stay above the band whatever the stick: with every move
      steering, 1 of 11,378 rollout rows was within the band two air frames in. The
      floor's rise under the best stick is 25.3 a frame at the median dive and 26.9 at
      the best, and the uscz example, which keeps the band, has 26.6 by the same
      arithmetic, a value 53 of the run's 5,974 dives reach. Fourth, the dive is taken
      further from the squish edge than a flight in the band reaches. The run's dive
      slides are 164 to 212 from the edge, 194 at the median, where the fourth example's
      is about 125, and its rollout, in the band, travels 150 toward the edge. From 194 a
      flight that low comes down about 45 short of the edge, outside every landing zone,
      so the recover has to take a higher, longer one. The `Dive` move dives as soon as
      its turn is done and the edge is within 230 (`DrReach` and the landing's reach),
      and it cannot wait: a frame run on toward the edge costs 0.9 of speed, and the
      dives are at about 30 where the game asks 29. (Since 2026-11-24 the dive is taken
      on the first frame from which the model lands a rollout in reach, from 300 of
      the edge in: 4.27, "The dive recover on both edges".)
      The dive taken only where its rollout keeps the band (2026-11-22, built on the
      maintainer's go). A rollout above the band costs a step of tilt a frame, and the
      falls after such landings were over half of a run's rows for a handful of catches
      (417,017 of the 768,203 CSV rows of the maintainer's run, for 26 catches).
      `landingBand` became the share of dives that are taken only where the stage's air
      model finds a stick that, held from the dive's own frame to the landing, keeps the
      pyramid Mario's platform on every frame and lands in reach. The committed config
      had it at 1 from that day until 2026-11-23, when the maintainer set it to 0 and
      then had it made a boolean (the item's end). The rollout's two moves no longer
      draw whether to ask for the band.
      Each takes only the band's flights wherever one exists from where it begins. The
      half of them that asked for the band, and failed where there was no such flight,
      is gone.
      From the committed setup's hand-overs no dive passes. A count inside the gate, taken
      out again after its run (500,000 shots from the maintainer's hand-overs of
      2026-11-21): the dive's move began 93,128 times and finished its turn with the
      dive's 29 and the edge in reach 56,401 times. For 16,661 of those some rollout
      lands in reach, which is all the gate asked before. For none does one keep the band
      as well. The band is lost on the rollout's first frame. Of the 41,184 dives that
      land on their own frame, that frame ends 4 to 10 units above the top with the stick
      that keeps it lowest, 5 to 7 for nine in ten, and the band is under 4. This is the
      stage's model, which is exact. The arithmetic on the CSV's rows above was about a
      unit of height too generous: it had 8% of the dives reaching the band's rise and
      2% keeping the band, and on it the maintainer was told that about 1% of the dives
      would be left. None is. So with the share at 1 the ending on this setup has no
      dive recover. Before, the dive recover's squish cancels were 3, 3, 0, 0, 4 and 0 in
      six runs, one or two lineages where there were any. The maintainer, shown this
      (2026-11-22): the filter can stay. That stood for a day, until the two moves at
      the item's end gave the dive recover its squish cancels.
      Measured as the ending alone on the corner resource, 16 threads, 500,000 shots, from
      those hand-overs, four runs before and four after in turn
      (docs/performance-changelog.md has the table). The stage does less work for the
      same result. A run takes 387 and 390 s where it took 444, with 1.14 billion frame
      advances where there were 1.30 and 2.1 million blocks where there were 4.0. The
      rows the dive recover wrote, 414,000 to 469,000 a run, are gone, and the brake's
      go from about 255,000 to about 370,000. The squish cancels are 120, 93, 53 and 98
      before and 74, 78, 139 and 80 after, with 188 in the run that carried the count:
      the same within what runs differ by. So are the brake's lineages that reach one:
      39, 40, 23 and 31 before, 32, 41, 59 and 43 after. Two runs of the binary before
      the change with the dive recover switched off by its weight (`"dive": 0`) gave 130
      and 70 with the same work as the runs after, so the dives that are tried and
      refused cost nothing that shows.
      On the fourth example's hand-over, at a tilt of 0.705, the same rule leaves the
      dive recover in. A case of `bitfs-turn --test` ("with the band asked of every dive,
      no dive recover's flight leaves it") runs the stage's search from the example's
      last crossing, 400 shots, the brake off, and reads every landing's flight from the
      game. With the setting off it lands 11 dive recovers, 8 of them from a flight
      with a frame above the band. With it on it lands 7, none of them (the counts as
      they stand since 4.30's change of 2026-11-29; the case ran 100 shots until then,
      which with the setting on gave 7 landings, then 0 after that change). So the dive recover
      comes back by itself once a hand-over is steep enough, and then only in the band.
      Not verified: a build with GCC; the pipeline's other stages with the change (the
      ending alone was run, from one set of hand-overs); the perf suite, which does not
      run this stage.
      Which catch is cancelled: the one under a steep side, and the stage tests that too
      loosely (2026-11-22, read from the catches of the runs above; nothing built). The
      game walks a squished Mario out from under the side face only while that face's
      normal has its y above -0.5 (the steep side). The stage allows 0.003 below that
      (`SteepSlack`), so that the game's rounding never makes it refuse a squish cancel
      the game would make. Nine of the runs above had 5,793 catches, each with a push the
      stage's own check expects to cancel. Take, for each, the side's normal y on the
      frame of the squish, by the formula without the game's rounding. 4,226 are between
      -0.503 and -0.5, and 1 of them was cancelled. Of the 1,567 above -0.5, 944 were:
      43 of the 577 within a thousandth of -0.5, 616 of the 690 in the next two
      thousandths, and 285 of the 300 beyond, the other 15 knocked back. So three
      catches in four are under a side that is too flat by 0.0003 to 0.003, where no
      push cancels, and the stage counts them as catches that can be cancelled.
      This explains the catch's height above, where a dive recover's catch was
      cancelled under 60 above the lava and not over it. At the normal with most of the
      brake's catches, (-0.327, -0.218), a catch at 40 to 46 above the lava was
      cancelled 445 times of 500, and one at 50 or more never (0 of 3,434). But the two
      groups differ in the normal's y: about 0.84 for the catches that are cancelled,
      0.85 or 0.86 for nearly all the others. A step of y moves the side's normal by
      0.0025, which is the whole difference: with the squish frame's normal (-0.317,
      0.85, -0.208) the side's normal y is -0.4978, and with 0.86 it is -0.5003. The
      normal's y moves toward a goal that is lower the further Mario is from the
      pyramid's center, and it rises a step a frame once he is off the platform. So the
      catches that are cancelled are those that left from further out along the edge,
      which is also where the edge is lower. The dive recover's catches are the same: 42
      of its 46 in these runs were under a side that is not steep, and the 4 under a
      steep one were all cancelled.
      The stage plans for the wrong step in two places. `CatchPlacements` counts a catch
      as one that can be cancelled down to -0.503. And `CatchAcross` gives the aim, the
      wait and the time budget the last tilt across the squish edge at which the side is
      still steep. It steps that one component with the same slack and holds the other
      two as they are. On a frame out of the band all three step toward flat, and each
      makes the side flatter: a step of the tilt across the edge moves the side's normal
      y by 0.0085, a step of y by 0.0025 and a step of the other axis by 0.0011. By the
      same formula, from a departure with the normal (-0.377, 0.79, -0.268) the plan puts
      the last steep tilt at -0.178, nine steps of the tilt away. With every frame out of
      the band the side stops being steep after six steps, at -0.208. So for such a fall
      the plan allows three to four steps more than the game does (the same for a y of
      0.78 to 0.81 and a tilt of -0.268 to -0.288). A squish cancel takes six or seven
      steps from the departure: the squish cancels of 13 of the runs above, 1,336 of
      them, were probed 5 frames after the departure 215 times and 6 frames 1,117 times,
      and the squish is the frame after the probe's.
      A fall can also come back over the platform (the maintainer, 2026-11-22): a frame
      within the band, or a touch on a NUT spot. On such a frame the pyramid steps toward
      Mario's goal, not toward flat. The tilt across the squish edge flattens just the
      same, since his goal at that edge has the other sign. But the other axis and the y
      move toward his goal, which near the corner is a steeper x and a y of about 0.80,
      so the frame costs the side 0.005 to 0.007 where a frame out of the band costs
      0.012. It gains no depth, since he is within 4 units of the top. The frames that
      must be out of the band are those of the last fall, from the last frame the
      pyramid was his platform down to the catch, where the top is more than 78 above
      him. Of the 1,336 squish cancels, 4 had frames back on the platform, one lineage:
      two frames in the band, and the squish on the seventh frame after the departure.
      None touched down on a NUT spot.
      The slack set to 0, as a scratch measurement that was not kept (two runs of the
      ending as above): 121 and 92 squish cancels. The stage then stops counting the
      catches that cannot be cancelled: the brake has 173 and 126 catches, 99 and 90 of
      them cancelled, where it had 463 to 999. It finds no more squish cancels, since
      the slack is a third of a step of the plan and the plan is off by three to four.
      So the test alone is not what holds a run back; the leave has to be timed for a
      catch under a steep side.
      The frames back over the platform, counted (2026-11-22; the maintainer: there
      should be more solutions, and these moves may not be drawn often enough or
      accurately enough). Scratch counts inside the moves and the validation, taken out
      after their runs; the ending alone as above, 500,000 shots a run.
      How often they come. After the departure the stage drew 14.1 million moves. A
      hover, a frame in the air with the pyramid Mario's platform again, came out of
      43,592 of them, 0.3%. `NUT_LAND`, the one move that asks for one, was drawn
      778,552 times and gave a hover 13,289 times; 482,591 times it gave a touch down
      and the step off it. `NUT_STOP` was drawn 14,222 times and found no NUT spot once,
      and 13,788 times with none in a second run; why is not looked into. The two moves
      that play most falls kept off the platform by their own rules when this was
      counted: `STRAIN_BACK` holds Mario a sweep clear of the edge, and `FALL_TO_CATCH`
      left out any stick that put the pyramid under him (its first frames take a hover
      now, below).
      What becomes of them. In the second run the validation passed 6.6 million states
      after the departure. 4.2 million of them had landed back on the platform, and not
      one was a catch. A landing starts the fall again from no vertical speed, and the
      tilt across the edge does not last a second fall. The same in the first run: 4.2
      million states back on the platform, no catch.
      The fall allowed to hover, as a scratch build that was not kept: for two falls in
      three, `FALL_TO_CATCH` takes on its first frame or two a stick that leaves Mario
      in the air over the platform, where one does. Four runs gave 102, 122, 63 and 72
      squish cancels, the same as without it, none of them from a fall that hovered.
      In the run that was counted, 2,405,198 falls asked for a hover and a stick gave
      one to 44,188, under 2%; 9 of those ended on a catch. The states that had hovered
      and not landed were 59,645, with 20 catches and 1 squish cancel among them. The
      reason is the leave. The stage's departures go off the edge at 8.9 a frame at the
      median (5.4 to 11.3 for eight in ten) and the edge sweeps 3.3, so the edge does
      not come back under him. Arithmetic on the rows had said a stick could bring 38%
      of the departures back; the game gives under 2%.
      When the stage leaves. One run's 174,357 departures, each with its normal stepped
      toward flat as a fall with no frame back on the platform steps it. 1% leave while
      a fall of six frames still ends under a steep side, and 10% while a fall of five
      does; the squish cancels found take five or six. Three departures in four have
      the tilt across the edge between -0.228 and -0.258. A fall of six frames needs it
      at -0.278 or -0.288 and one of five at -0.268 or -0.278, by the normal's y. That
      is the plan's deadline, three steps late: the search fills the time its budget
      allows, and nine departures in ten are too late when they leave.
      A landing after the departure ends the lineage unless it is on a NUT spot
      (2026-11-23, built on the maintainer's word of 2026-11-22: a landing that is not a
      hover or a NUT spot can be refused; he has found both by hand, and a hover is easy
      with the right strain and a low-speed departure). The stage's validation keeps a
      landing back on the platform on its first frame only, and only where a neutral
      frame from it, played and reverted, drops Mario with no step of his own
      (`OnNutSpot`). The game's own order of a frame tells the two apart. It reads his
      floor before his action. Where the frame's displacement has left him off the
      platform, his ground action is cancelled to freefall at once and the fall's first
      step runs on that same frame, so the frame ends with a vertical speed below zero.
      Where his own speed steps him off the edge, the frame also ends in freefall, but
      the fall's first step is the next frame's and the vertical speed is still zero
      (the fourth example's leave at frame 4443 is such a step). `NUT_LAND`'s touch down
      is held to the same test; until then it took any touch his speed stepped off
      again, 480,000 a run. A hover is not a landing and is kept.
      Measured as the ending alone as above, seven runs with the rule against six
      without it (docs/performance-changelog.md has the table). The states that pass
      the validation with a landing behind them fall from 4.2 million a run to 180, none
      of them a catch. A run takes 363 s where it took 387 and 390, with 1.02 billion
      frame advances where there were 1.14 and 1.5 million blocks where there were 2.15.
      The squish cancels are 118, 85, 126, 176, 227, 142 and 128 with the rule and 74,
      78, 139, 80, 188 and 118 without it: 143 a run against 113, with ranges that
      overlap. The brake's lineages that reach one are 61 a run against 49, and its
      catches 1,092 against 739. The shots the search spent on those landings go to
      falls that never came back to the platform. A first form of the rule kept any
      landing that a neutral frame left in the air again; 2.8 million landed states
      still passed, since near the edge his own speed steps him off most landings the
      frame after, and the stage did the same work as before.
      A case of `bitfs-turn --test` holds the rule ("after the departure a landing back
      on the platform ends the lineage unless it is on a NUT spot"): the stage's search
      from the fourth example's leave with a landing as its solution, under the death
      rule alone and under the stage's validation, and a neutral frame played after
      every landing found. Under the death rule alone it finds 9 landings, none on a NUT
      spot; under the stage's validation it keeps none.
      Not verified: a build with GCC; the whole pipeline; and a landing on a NUT spot
      that leads anywhere, since the 180 states are all there were and `NUT_LAND` found
      no such touch in 380,009 draws.
      The brake's and the run-off's slow departures are late (the same day; one run's
      191,268 departures with the filter on, so none of them a dive recover's;
      the speed off the edge against the frames of fall a steep side still allows).
      4,494 leave the edge slower than its sweep of 3.3 a frame, and 105 of those in
      time for a fall of five frames. Of the 18,337 that are in time, 15,404 leave at 8
      a frame or more. Slowing down takes frames: on this setup the brake's departures
      that are slow are late. The slow departure in time is the dive recover's, which
      the next paragraphs have.
      The dive recover lands in time, and the stage then leaves late (2026-11-23; the
      maintainer: the slow departure should be on time with a dive recover that lands
      close to the edge, and a brake should make it sometimes too, if not on the current
      configs). The ending alone as above with `landingBand` at 0, so that a dive is
      taken wherever its rollout lands in reach; scratch counts, taken out again.
      It lands close and early. One run's 7,957 landing stops are 4.4 units inside the
      squish edge at the median (0.5 to 11.8 for eight in ten), with the tilt across the
      edge at -0.308 (-0.328 to -0.288). From the stop's normal, a fall of five frames
      with every frame out of the band still ends under a steep side for 6,355 of them.
      The rollout above the band has flattened the other two components by then: the other
      axis is at -0.257 and the y at 0.863 at the median stop, where the brake's
      departures have about -0.38 and 0.79.
      Then the stage stands at the edge. Of the 1.75 million departures of the dive
      recover that the validation saw, three in four came 5 to 8 frames after the
      landing, and 3.6% within two; the fourth example leaves two frames after its
      landing. The stage's leaves from a stop take three frames or more (the quickturn,
      the leave along the edge, the punch cancel), and `WAIT_FOR_TILT` waits to the
      plan's deadline, three steps late (above).
      The late leaves are never caught. The falls of departures that were already too
      late were 4.4 million states, with no catch. The falls of departures in time were
      332,856 states, with no catch either, and the states that had hovered 1.24
      million, with 216 catches and one squish cancel. On the fall's fifth frame or
      later the top is 33 above Mario at the median, where the squish needs 78; the
      brake's falls have 50, and 84 for their best tenth. The brake shows the same
      split: its falls from departures in time were 155,341 states with 1,223 catches,
      and those from late departures 1.1 million states with 10 catches and no squish
      cancel.
      Every squish cancel the dive recover made in these runs has one shape: a leave
      one to three frames after the landing, at 8 a frame or less, then two hover
      frames (one, once), and the probe 7 frames after the departure. The brake's and
      the run-off's have another: a leave at 12 to 26 a frame, no hover, and the probe
      5 or 6 frames after the departure.
      The low-speed departure and the fall's hover, built (2026-11-23). Two moves for the
      shape above. `LEAVE_SLOW` starts from a stop within 8 units of the squish edge,
      which is as far as a walk's first frame goes. Where the stop still carries the
      landing's speed, the move first plays one frame with no input, the stop's own,
      which takes the speed to zero. Then it plays one frame of a walk off the edge. A
      walk from a stop starts at the stick's magnitude, so the move plays 35 small
      sticks in the game, from straight off the edge to 60 degrees either side, and
      keeps the one that leaves the platform slowest. It is drawn about as often as the
      other leaves from a stop together. And `FALL_TO_CATCH` takes its first frames,
      none, one or two as drawn, as a hover where a stick gives one; until then it left
      out every stick that put the pyramid under Mario. (Since 2026-11-30 the move
      searches the fall, and its hover frames with it: 4.27.)
      As scratch builds first, with `landingBand` at 0. The slow leave alone: the dive
      recover made 19, 24 and 24 squish cancels a run from 6, 4 and 4 lineages, where
      the runs before had 6 from 5 and 1 from 1. With the hover in the fall as well: 16,
      30 and 188 from 13, 19 and 34 lineages. As built: 24, 22 and 20 squish cancels by
      the dive recover from 12, 10 and 9 lineages, every one of the shape above. The
      stage's squish cancels in all are 96, 119 and 63 there, where the runs before the
      moves had 78 and 61. The brake's lineages are 21, 43 and 21, about half of what it
      has with the filter on: the search spends its shots on the dive recover's falls
      (10,000 landing stops a run), as it did before the filter.
      With the filter on, where no dive passes, the moves change nothing that
      shows: 149, 256, 98, 144, 223 and 216 squish cancels against 85 to 227 in the nine
      runs before them, 142 on average; the brake's lineages 55 to 87 against 42 to 100;
      and 1.02 billion frame advances either way. A run alone takes 366 to 382 s with the
      moves and 363 to 380 s without, three runs each.
      A case of `bitfs-turn --test` holds the two moves ("the slow leave from a landing
      stop is over in two frames and the fall after it hovers"): from the fourth
      example's landing stop, with the slow leave and the fall drawn, 19 falls in 20
      shots hovered twice by the game's own platform pointer, each having left within
      two frames of the landing at 8 a frame or less off the edge, the slowest at 1.99.
      Not verified: a build with GCC; the whole pipeline; and a brake's stop that leaves
      slowly in time, which the maintainer expects on other configs and these runs do
      not show (the brake's squish cancels all left at 12 a frame or more).
      The band filter off in the committed config (2026-11-23; the maintainer: the dive
      recover's solutions are crucial, and the goal is not to optimize for any
      particular solution but to explore the full range of states that are possible for
      squish cancels). `landingBand` is off in the config and by default, so a dive is
      taken wherever its rollout lands in reach. What that buys is the range. Take the
      normal on the frame of the probe, to three decimals. With the filter on, the
      squish cancels of eight runs have four normals between them, x from -0.337 to
      -0.307 with z at -0.208 or -0.218, all the brake's and the run-off's. With it
      off, the brake reaches the same four in five runs, and the dive recover six more
      that no other approach reaches: x from -0.287 to -0.217 with z from -0.218 to
      -0.238, three of them in every run. The dive recover reaches a squish cancel from
      9 to 17 lineages a run. The cost is the search's work: a run takes about 45% more
      time (481 s against 332 s, two runs of each in turn), with about 30% more frame
      advances and twice the blocks; the brake's lineages are about half (21 to 43
      against 55 to 87); and a run finds fewer squish cancels in all (63 to 119 against
      98 to 256). docs/performance-changelog.md has the table.
      The setting is a boolean since the same day (the maintainer: why is it not just a
      boolean config). It had been a share from 0 to 1, the part of the dives that were
      asked for the band, left over from the 50/50 draw of 2026-10-21. Once the dive's
      gate took the setting over, only 0 and 1 were measured, and they are its false
      and true: the paragraphs above keep the numbers they were measured with. The dive
      no longer draws a random number for the setting, so a deterministic run of the
      ending from a seed differs from one before the change, under the same rules.
      What the ending needs of a hand-over, measured (2026-11-23). The maintainer swept
      the two oscillation stages' settings in the working copy: the tilt windows 0.04
      higher (`dr` 0.65 to 0.67, `dr-final` 0.69 to 0.71) and `minCrossingAxisDiff`
      lower (by the last run 0.1 in `dr` and 0.17 in `dr-final`). Three runs of the
      pipeline found no squish cancel of any kind, and not one fall caught where a push
      could cancel it. The ending's code was not the cause. The build from before
      `landingBand` became a boolean finds none from those hand-overs either. The
      current build finds 199 from the hand-overs of 2026-11-21, 75 by the brake and 124
      by the dive recover (one run). And run from the `dr` stage on with the committed
      windows and rules, it hands over 64 crossings at (-0.177, -0.488) and 34 at
      (-0.167, -0.498), as on 2026-11-21, and the ending finds 87: 51 by the brake, 22
      by the dive recover and 14 by the run-off (one run), each with z at the departure
      in the ranges below.
      The hand-overs were the cause, on two counts. Both show in the line the final
      oscillation stage logs when it hands over: `n (x, z)`, the crossings' normal, and
      `run`, the speed their probed downhill run reaches.
      The first is the tilt across the squish edge at the crossing, the normal's z on
      this setup. It falls a step on every frame of the final run that the game plays,
      and the side under the squish edge is steep only while about 0.21 of it is left.
      The 659 squish cancels of five runs from the 2026-11-21 hand-overs came 27 to 30
      frames after the crossing: the brake's 27 or 28, the dive recover's 28 to 30,
      three of which its pause freezes. Every one came from a crossing with z at 0.488
      or 0.498. The brake's left the platform with 0.268 to 0.288 of it, and the dive
      recover's with 0.298 to 0.318, but for one at 0.288. The sweep's hand-overs had
      0.438 to 0.468 at the crossing. Their falls began with 0.258 at the most for the
      brake and 0.288 for the dive recover. So a fall ended on its fifth or sixth
      frame, under a side that was no longer steep, with the top about 50 above Mario
      where a squish needs 78: 206,753 rows after a departure in the last of the three
      runs, and no catch. At a tilt T a crossing has z at (T + the axis difference) / 2,
      so 0.488 of z asks a difference of 0.976 - T: 0.31 at 0.665, 0.27 at 0.705.
      The second is speed. Of the 100 hand-overs of 2026-11-21, 24 gave all 659 squish
      cancels. None of the 24 crossed under 30, and 657 of the squish cancels came from
      the 42 hand-overs whose probed downhill run reached 37. The other two came from a
      crossing with z at 0.498, which has a frame more than one at 0.488. That is the
      only kind of crossing a slower run has worked from, over all the runs looked at
      by the end of the day: 14 runs of the ending, on several builds of it, 1,861
      squish cancels. Each of the 256 from a crossing at 0.488 came from a hand-over
      whose run reached 37. Of the 1,605 from 0.498, 32 came from a slower run, down
      to 31.2, 27 of them in the one run held to that normal (4.6, one cell a run).
      The sweep's hand-overs
      crossed at 29.2 at the median, with a run of 35.0, 36.6 at the most.
      At the sweep's tilt the stage did not find the two together. Its 1,048 crossings
      at 0.705 included 211 with z at 0.478 or 0.488, and those were its slow ones: a
      run of 34.2 at the most. With the rule at 0.25 the stage handed on 100 crossings
      of that kind (86 at (-0.227, -0.478), 14 at (-0.217, -0.488), a run of 34.7 at
      the most), and the ending found nothing from them in 500,000 shots. Their falls
      began with the same 0.258 and 0.288: the slower run took the frames that the
      crossing had gained. So the difference rule alone does not bring the ending back
      at that tilt. A crossing there needs the speed as well, and the speed comes from
      the oscillations before it (4.12).
      Open: a hand-over with the tilt, the z and the speed together, which is what the
      dive's steepness, speed and distance all come from. The sweep is where to look
      (4.6), 4.12 has how far the stage's oscillations reach, and the paragraph above
      has what the ending needs of the hand-over in numbers. From such a hand-over
      the dive recover is tried again with no change, since its gate passes wherever the
      band can be kept. And, in the ending, the catch under a steep side, which three
      catches in four miss by a step or less. Two parts: the steepness judged as the game
      judges it, from the side's truncated vertices as the air model has the top's, in
      place of the slack; and the plan's last steep tilt (`CatchAcross`) taken with the
      normal's three components as they will stand at the catch, so that the leave is
      timed for it. That is all three stepped toward flat over the frames of the last
      fall only, and the other axis and the y stepped toward Mario's goal over any
      frames back on the platform before it, so that the rule never refuses a hover in
      the band or a NUT spot that the game would let through. The same deadline would
      end the stage's standing at the edge after a landing, five to eight frames where
      two are needed. With the filter off that is where the search's work goes: before
      the two moves the dive recover's falls from late departures were 4.4 million
      states a run with no catch, and its falls still take half of a run's blocks,
      which is what the brake's lineages are lost to. And why `NUT_STOP` finds no NUT
      spot on this edge. And a line in the ending's log at its start that gives, for
      each cell of its hand-overs, the frames of tilt the squish edge has left (the
      crossing's tilt across it down to the last steep one), beside the 27 to 30 the
      final run takes: on 2026-11-23 the stage played all its shots from hand-overs
      that had 23 to 26, and nothing in its log said why it found nothing.

- [x] **4.12 The hand-over's lag: speed against a normal further back.** Closed
      2026-11-22 on the maintainer's word: the lag is a setting to sweep, not a question
      the stage has to answer. `minCrossingAxisDiff` sets how far the normal is behind
      Mario at a crossing and the tilt windows set the tilt, so together they choose the
      crossing's normal, and the maintainer means to run the pipeline over many values of
      them (4.6). The item's own bar, below, is met at the committed settings: the stage
      hands over at a margin of 0.3, and the ending reaches the squish from those
      hand-overs, with 40 to 121 squish cancels in 500,000 shots. Where the points it
      left went is at the item's end. Opened 2026-10-07
      on the maintainer's word: the oscillation stage selects first of all for speed at the
      crossing, where the squish cancel is usually better served by giving up speed for a
      normal further back, behind Mario, so that he has the time to cross the platform to
      the squish spot before the face comes up under him; solving that dilemma is the
      stage's design question, and the one the ending waits on. What the measurements of
      2026-10-06 (4.6) say about it: the example's oscillation has both, since the
      crossing speed is itself made of the lag (the turn's 2 to 4 plus about 2 a frame
      until Mario's target normal catches the normal), so a normal 0.2 to 0.3 of sum
      behind what his position asks for gives the example its 30 at the crossing and its
      time at once; our lineages have spent the lag by the time they turn (a margin of
      0.02 to 0.07, the turn at the crest, the crossing 7 to 12 frames later), because
      the sum has to climb from the fixer's 0.55 to the regime, which only running outside
      the normal does, and because a pass keeps the fastest crossing of one oscillation,
      where turning inside pays two oscillations later; keeping the fastest per normal cell
      (4.6) widened what is carried without producing such a lineage, so the answer is in
      what the search tries and what it is judged by, not in what it keeps. Candidates: the
      hand-over judged by the margin, or by the frames from the turn to the crossing, in
      place of the crossing speed; the tilt set before the swings, the fixer handing over
      at the regime's sum or a rest between, so the swings have nothing to build; the
      turnaround offered and favoured up the slope, 6 to 8 frames into a climb of 0.3 or
      more, as the example takes it, and the swing's end steered up the face rather than
      along the edge. Done when the stage hands the ending roots at the regime's tilt with
      the normal behind Mario by a stated margin, the example's 0.2 or more, and the
      ending's run from them reaches the squish spot. The maintainer's sketch (2026-10-07),
      recalling `osc-final`: oscillate for speed to the regime and in it, the ten fastest
      carried each pass; from the third oscillation in the regime require the speed to
      improve on the oscillation two before; when no improvement is found, rewind to the
      last oscillation oriented away from the target quadrant and run one final oscillation
      without the speed restriction, for a variety of crossings. Against the stage as it
      stands: the first three steps are the passes, the keep and the regime speed rule as
      built (the rule compares two crossings in the regime, which is the third regime
      crossing on); the rewind is the fall-back, which today takes the last pass of the
      final pass's parity and hands its roots straight on; the new piece is the free final
      pass from the pass of the other parity. `osc-final` itself (the committed copy) was a
      brake-to-target search from the dr hand-over, its solution the normal within ten
      steps of the target after the brake, its fitness the speed on the run and the
      slowness in the brake, with no gate on the downhill peak; the downhill-peak
      comparison is the dr speed rule's own second condition. What the measurements say of
      the sketch: the last pass's solutions already span 12 to 24 at the crossing under the
      rule, the ending found nothing in them, and the lag is spent at the turn before any
      speed rule applies, so a free final pass widens the crossings without putting the
      normal behind Mario; the margin at the hand-over is the number to read it by. Built
      2026-10-07 as the maintainer asked: the per-cell keep removed (the fastest `keepTop`
      again), the final pass free of the speed rule and keeping every solution
      (`ValidateCrossingData`'s `speedRule`, false on the final pass; the unit test pins it),
      and the rewind running the final oscillation from the roots of the last pass whose
      crossing heads away from the squish-cancel quadrant (the parity of the final pass's
      roots), a free pass that finds nothing rewinding a pass pair further; the leg test's
      third part pins the rewind from the leg. The final oscillation starts from a crossing
      heading away from the squish-cancel quadrant and ends at one heading toward it, which
      is the committed parity (the last pass toward the far end). Measured the same day from
      the pass-1 roots, the speed rule on, 1,000 solutions a pass: at seven oscillations the
      rule never starved (passes 2 to 6 full or nearly, 28 to 30 at the second, 25 to 27 at
      the fifth, 5 roots at the sixth) and the free final pass found 116 at 12.7 to 21.5; at
      nine, the sixth pass found nothing, the stage rewound to the fourth pass's ten roots
      and the free final oscillation found 1,449 solutions in 53 cells at 9.9 to 27.1, in
      154 seconds; the ending's nothing from either hand-over is void (below). Five of
      the 1,449 replayed (the two fastest, the median, the two slowest; the ending's nothing in
      these scratch runs is void, their configs carrying `targetEdge` x, see below): the last turn before
      the hand-over ended 14 to 33 above the lava with a margin of -0.01 to +0.08, and at the
      hand-over the position asked for 0.72 to 0.78 of sum against the normal's 0.712, so
      the normal is not behind Mario in any of them: the free pass widens the crossings, as
      foreseen, without the lag the ending needs. The maintainer's second approach
      (2026-10-08) replaced the rewind: no rewinding; a pass under the speed rule that
      yields nothing drops the rule, runs again from the same roots without it, and the
      stage goes on without the rule to the final oscillation, which moves to the next
      oscillation after that pass whose crossing heads toward the squish-cancel quadrant,
      so two or three oscillations run without the rule (two when the failed pass's
      crossing heads away, three when it heads toward); only the final pass runs under the
      final pass's configuration and hands on every solution, the passes before it carrying
      their `keepTop` fastest (`speedRule` on `Scattershot_BitfsDr`, set by the stage; the
      leg test's third part pins the second attempt, with a pass made to refuse everything
      by a rule the speed rule has no part in, since a short run has no failure the speed
      rule alone causes). Measured the same day from the pass-1 roots at nine oscillations,
      the speed rule on: passes 2 to 6 under the rule (28 to 30 at the second, 27 at the
      fifth, 30 solutions at the sixth), the seventh found nothing, the rule dropped, the
      seventh again without it found 937 (its ten carried at 24.5 to 25.2), the eighth 833
      (24.1 to 24.9), and the final ninth 712 in 40 cells at 12.5 to 24.5, three oscillations
      without the rule since the seventh's crossing heads toward the squish-cancel quadrant;
      96 seconds; the ending's nothing from the 712 in that run is void, its scratch config
      carrying `targetEdge` x. What the ending does from them under the committed config, and
      what stands in its way, is 4.11's finding of 2026-10-08. The maintainer's third design
      (2026-10-10), replacing the second: no oscillations without the speed rule; a pass that
      yields nothing rewinds to the last crossing heading toward the squish-cancel quadrant and
      hands its roots on (the form of 2026-10-06); and a new rule for the lag itself, the
      crossing's normal at least `minCrossingAxisDiff` further along one axis than the
      other, from the second crossing on, set to the example's 0.26: at the example's
      crossings |nX| and |nZ| differ by 0.27 to 0.31 (0.21 at its first), the normal still
      pointing at the end Mario just left, where ours differ by 0.33, 0.29, 0.23 and 0.13
      after the -x end's turn and by 0.17 to 0.19 after the +z end's. Built the same day;
      the unit test pins the rule and the leg test's third part the rewind. Measured from
      the pass-1 roots at nine oscillations, the speed rule on: the second pass found 922,
      its ten carried at 29.0 to 30.2, the third 317, carried at 27.2 to 28.8, the fourth
      nothing in 2,000 shots, so the stage handed the third's ten on. Three of them replayed:
      crossings at 26.3, 30.0 to 31.7 and 28.1 to 29.8, the axes 0.27 to 0.37 apart at each,
      13 to 16 frames after the turn (where the lineages before the rule crossed 8 to 12
      frames after it at 21 to 27), the turns still past the edges (ending 35 to 56 above
      the lava at 308 to 384 from the home) and the margin at them still -0.06 to +0.06: the
      rule buys the later crossing and its speed without moving the turn inward. The ending
      from the ten under the committed config, the block cap raised to 4,000,000 so it could
      run on: 3,963,000 blocks, 1,647,000 rows sampled, 1,230,000 of them departed at 0 to
      16 off the edge, Mario squished in 17,370, no squish cancel (every probe a knockback
      or the lava boost), then the cap (4.14). The stage's own test cases pass; the hand-over
      is three oscillations now, since the fourth pass finds nothing under the rule. The
      maintainer's amendment (2026-10-10): the speed rule applies in the regime only, so the
      swings below it build tilt free of it and the stage reaches the regime before the rule
      can starve a pass; with a regime crossing never compared with one before it, the
      regime's first oscillation is free as well, and the rewind, holding its roots to the
      last pass's tilt floor, hands on an oscillation made in the regime or nothing. The
      `regimeSpeedRatchet` knob went with it. The `--test` case "the first oscillation comes
      from the fixer's hand-over in every corner" ran 100 minutes in its second corner on
      2026-10-11 and was stopped; on 2026-10-12 it ran through its four corners every
      time, in 22 minutes on master's code and about 55 on the branch, one thread, on the
      game, where the look-ahead's frame now costs a game frame per call (4.19). It
      crawls, it does not stall; its yields repeat run to run (the case is deterministic);
      the group is not CI's. Measured as before: the second pass 909 (ten
      carried at 29.0 to 30.2, their sum 0.672, in the regime already), the third 352 (28.0
      to 29.4 at 0.692), the fourth nothing, the third's ten handed on; the fourth dies on
      the speed rule itself, its crossing and the second's both in the regime (nothing either
      with the axis floor at 0.2 or off), the crossing speed not beating the second's 29 to
      30. So the regime's one free oscillation is the third pass, and the hand-over is the
      three-oscillation one at 28 to 29 until a crossing in the regime can beat the one two
      before it. Later the same day the maintainer had the rule apply below the regime as
      well, whatever the tilt did there too, the crossing across the regime's edge alone
      uncompared; measured once more from the same roots: the second pass 557 (ten carried
      at 28.8 to 30.2), the third 337 (28.2 to 28.7), the fourth nothing, the third's ten
      handed on, the same hand-over as under the regime-only form, since the second crossing
      beats the leg's end and the third the first crossing anyway.
      The uscz movie's crossings as the dr stage defines them (the first frame both
      components of the normal step toward the far corner), read 2026-10-13 from the game:
      frame 3336 toward +x+z at 11.6 of speed, the tilt 0.731 with the axes 0.049 apart;
      3369 toward -x-z at 29.7, 0.616, 0.394 apart; 3397 toward +x+z at 28.8, 0.688, 0.054
      apart; 3422 toward -x-z at 27.2, 0.636, 0.350 apart; and the hand-over, 3452 toward
      +x+z at 29.0, the tilt 0.687 with the normal (-0.423, 0.846, 0.264), 0.159 apart,
      Mario at (-229, 222) 20 above the lava. Its tilt over the last two oscillations runs
      from 0.616 to 0.688. Against the committed config: `minXzSum` 0.69 refuses the
      hand-over's 0.687; `startXzSum` 0.67 refuses the swings, which dip to 0.616;
      `minCrossingAxisDiff` 0.26 refuses every crossing toward +x+z (0.054 and 0.159;
      the 0.27 to 0.31 it was set from are the uscx movies'); and the gain-speed rule
      refuses the crossing at 3422, 27.2 after 29.7 at the one two before it. To admit
      the example's own oscillation: `minXzSum` 0.68, `startXzSum` 0.61,
      `minCrossingAxisDiff` 0.05 (0.15 admits the hand-over alone), and the gain-speed
      rule relaxed for the crossings toward the near corner.
      The maintainer's run with `startXzSum` 0.66, `minXzSum` 0.68, `minCrossingAxisDiff`
      0.15, `keepTop` 100 and 5,000 shots a pass (2026-10-13, 01:34): the crossings toward
      the squish-cancel corner hand on 24 to 28 at the first oscillation, 25.7 to 28.3 at
      the third and 24 to 26 at the fifth; the other way, 27 to 30 at the second and 25.8
      to 28.1 at the fourth; the sixth pass found 3 at 24.4 to 24.8, so the rewind handed
      the ending 1,333 hand-overs from the fifth and the third (speed 21.9 in the middle,
      28.3 at most, 4 of them at 28 or more with the axes within 0.2 and the tilt 0.67 to
      0.70), and the ending found 18 squish cancels, every one the brake's, squished at
      frame 3458, from the third oscillation's roots. The swings reach as far as the
      example's (x -442 to 54, z -170 to 412 against its -330 to 59, 30 to 317, in the
      sampled rows) and run as fast in them (30 to 33), so what the hand-over lacks is the
      speed at the crossing itself: the example's comes 14 frames after its turnaround at
      29, ours sooner, before the run has built it, which is this item's lag.
      The maintainer's thought (2026-10-13): oscillate at a lower tilt, where the swings
      keep their speed, and raise the tilt as fast as possible at the end; and the
      crossing need not be at 29, since the run builds speed after it (the ending's dives
      came from runs that began their turn at 32 to 33 five or six frames after a crossing
      at about 26). A scratch run of the dr stage toward that (the committed config with
      `startXzSum` 0.58, `maxXzSum` 0.68, `minXzSum` 0.68, `minCrossingAxisDiff` 0.15,
      `keepTop` 100, 20,000 shots a pass, from the fixer's solutions): the carried
      crossings held 28.2 to 29.9 at the first oscillation, 29.0 to 30.4 at the second and
      28.2 to 30.6 at the third, at tilts of 0.61 to 0.67, where the run of 01:34 at the
      floor 0.66 had 24 to 28, 27 to 30 and 25.7 to 28.3; then the fourth, pinned at the
      ceiling's last cell (0.672), fell to 20.8 to 24.0 with 370 found, and the fifth
      found nothing, the exit's 0.68 a step above the roots. So a low tilt does keep the
      crossing's speed, and the stage has no way yet to raise the tilt at the end: a
      ceiling under the exit tilt is refused by the config check (`maxXzSum` not below
      `minXzSum`, Stages.cpp), and a last pass from roots under the exit must climb in one
      swing, which 20,000 shots did not do for a step. The climb at the end is the
      stage's design question, the maintainer's.
      Built on the branch `osc-two-stages` (the maintainer's design, 2026-10-13): two
      oscillation stages. The first oscillates at a lower tilt and ends the near way
      (`lastCrossingDirection`: "far" is Mario leaving the last crossing toward the squish
      edge's corner, which the ending needs; "near" the other way); the second, `dr-final`,
      takes the first's output as its input and continues its lineages, beginning at the
      oscillation after the input's with the input's solutions as the roots the pass
      before carried, its `maxOscillations` the oscillations it adds, one here, which
      ends far; the count of oscillations is settled in one place (`settleLastPass`: the
      passes alternate, so one more where the last would cross the wrong way). The first
      run (the committed config with the first stage at `startXzSum` 0.58 and `minXzSum`
      0.62, from the fixer's solutions, 5,000 shots a pass; the final stage 20,000): the
      first stage's passes carried 25, 28, 27.5 and 27 at oscillations 1 to 4, its fifth
      found nothing and the rewind handed on 864 near crossings at tilts 0.63 to 0.71
      (speed 24.3 in the middle, 29.7 at most, 224 at 26 or more); the final oscillation
      found 353 far crossings at tilts 0.69 to 0.73, all 353 replayed on the game, at 12.7
      to 25.7 of speed, 21 in the middle: the swing that raises the tilt costs four to six
      of speed, and the ending found no squish cancel from them in 100,000 shots. The
      maintainer then asked for `keepTop` on the final stage's hand-over too: `lastKeepTop`
      (0, all, by default; the committed `dr-final` keeps 100) trims the last pass's
      solutions to the fastest, and the rewind's hand-over the same way. A second run of
      the same lineup: the first stage's fourth oscillation found nothing and the rewind
      handed on 912 near crossings from its second, the final oscillation from them found
      2,040 far crossings at tilts 0.69 to 0.71 and handed on its 100 fastest, 27.9 to
      29.6, the axes 0.17 to 0.29 apart, and the ending found 3 squish cancels in 50,000
      shots from them, the brake's, with 165 dive recover landings sampled and none of
      their falls caught (4.11). The final pass's yield swings between runs: from the
      first run's 864 roots it found 353 in the pipeline and then 0 three times when run
      alone from the same file at 20,000 and 50,000 shots, the stage not deterministic in
      the config. What to try next: a smaller climb (the first stage's exit tilt nearer
      the final's), more shots on the final pass, and the first stage's own settings,
      which the maintainer meant to lower further.
      The run after the hand-over, measured 2026-10-13 (4.11): half of its minimum-downhill
      steps were uphill until `GetMinimumDownhillWalkingAngle` kept its facing
      `DownhillMargin` inside the downhill half (the top face's two triangles), which the
      oscillation stage's swings draw from too. Measured once each way from his `are-fix`
      rest, the passes' crossing speeds were alike: 27.1 to 27.9, 30.2 to 30.7 and 28.1
      to 29.2 at the first three crossings with it, 27.1 to 27.9, 30.3 to 31.1 and 29.4 to
      29.8 without it, and the fourth found by neither, so no difference beyond one run's
      spread. No perf tier runs the look-ahead, so no baseline moves. On his `dr-final`
      roots the ending's run then goes along the low
      edge 0 to 8 above the lava and peaks at 34; the movie's hand-over, with less tilt
      across and more along, keeps that run 7 to 14 above the lava and reaches 35.4
      before its turn.
      A ceiling on the hand-overs' tilt, `maxExitXzSum` in `normalSpecs` (the maintainer,
      2026-10-17, so that the ending starts from hand-overs alike in tilt): the last pass's
      solutions must have at least `minXzSum` and at most this (2, none, in the committed
      config), in the script's solution test and in the stage's exit rules, which the
      hand-over and the rewind apply. `maxXzSum` is the other ceiling, on the roots a pass
      carries into a next pass, and exempts the last pass. The `dr-final` hand-overs of
      that day were 82 at 0.69 and 18 at 0.71.
      The hand-over frame (the maintainer's report of 2026-10-17: the final oscillation's
      solutions in both directions). A pass's solution was any block of a lineage from its
      target oscillation on. The final pass's tilt window lay above the tilt the lineages
      crossed at (0.69), and the first frame inside it came some 25 frames after the
      crossing: Mario past the chord's end and the turnaround, ten frames into the swing
      back at 24 to 25 of speed, facing the other way. A solution's `roughTargetAngle`
      describes the last counted crossing, and the pass parity (`settleLastPass`), the
      rewind and the ending's config check (which reads the first solution only) take it
      for his heading at the hand-over. Replayed through the game (`dllcheck --trace 1`
      at each exported movie's last frame): the day's second run handed over 100 whose
      `roughTargetAngle` said near, 99 of them facing +x+z, the far way, and the ending
      refused the set; the first run 96 saying far, all facing -x-z, the near way, and 4
      saying near facing far, and the ending searched from them. Fixed as the maintainer
      chose (of three: the crossing itself; a recorded facing per solution, checked by the
      stage and the ending; both): a pass's solution is the crossing that reached its
      oscillation, the frame on which the count rose to the target (`IsSolution`; the
      leg's rule is its own), so the final pass's window applies to the crossing's tilt
      and `roughTargetAngle` gives the heading (widened to the crossing's run-out after
      the fourth report below). The `--test` first-oscillation case
      replays every solution of the pass's pool and checks it: on the last frame the
      normal takes its first full step on both axes toward the end Mario faces, and he
      faces within a quarter turn of the opposite of `roughTargetAngle`. Measured from
      the same 1,221 `dr` roots (16 threads, not deterministic, 20,000 shots, 33 s either
      way): 1,554 solutions before, 12 after, all 12 saying near and facing near. Those
      12 had reversed again within `minOscillationFrames` of a crossing, a crossing the
      oscillation count skips but which flips the direction, so they are not the far
      crossing the pass is for. The pipeline from the fixer: the first stage's passes
      found 1,000, 784, 1,000, 76 and 0 (its passes no longer stop at `maxSolutions`,
      since only crossings count: 77 s against 25 s), the rewind handed on 874 from the
      second, and the final oscillation found none at 0.72 to 0.74 in 20,000 shots.
      Open: the stage must find a far crossing inside the window, and no lineage of the
      day's roots crossed there; the window, the climb rule and the roots' tilt are the
      levers.
      Then the maintainer's second report of the day: blocks heading both ways at every
      oscillation. Two causes. The first crossing comes about eleven frames after the leg's
      end, under `minOscillationFrames`, and crossingData[0], the leg's end, gated it like a
      crossing: lineages whose first crossing counted had the far crossing at oscillation 1
      and the others the near one, and the stage chose between them after the pass by the
      majority of its fastest ten, which the next pass's roots then disagreed with one run
      in two. And a crossing the count skipped, within `minOscillationFrames` of the one
      before, turned every crossing after it the other way (the 12 above). His rule: the
      direction is stated at the start and every pass holds to it, exploring neither way
      but its own. Built the same day: the first crossing counts whatever its distance
      from the leg's end (BitfsDrMetrics); the first crossing's direction is the leg's
      reversed, which the rest's normal sets (`Scattershot_BitfsDr::FirstCrossingAngle`:
      the leg runs along the rest's steeper axis, away from the lower edge; the committed
      rest is steeper on z, so the leg runs to the -x -z end and the first crossing heads
      far), the crossings alternate from it (`CrossingAngle`), and the stage settles the
      last pass's direction from that at its start, where it printed the choice of the
      majority before; `firstCrossingDirection` states it in the config, refused when the
      leg cannot give it. The script's validation ends a lineage at a crossing the count
      skipped, at a counted crossing heading the other way, and at any frame past the
      crossing that reached the pass's oscillation, so a pass explores one swing up to its
      crossing and the swing back is the next pass's; the leg's pass runs its first swing
      to the first crossing. Checked in `tasfw-tests` game-free (the two helpers in every
      corner) and in the `--test` every-corner case (every pool solution at its crossing,
      heading the opposite of its `roughTargetAngle`, all one direction: 80,095 assertions,
      the first oscillation 291, 264, 424 and 321 of the 200 asked within 2,000 shots in
      corners 1 to 4, 57 minutes on one thread; corner 1's leg finds 2 solutions in 3
      blocks in its 20,000 shots under the committed config, on the binary before this
      change too, which is 4.6's to look at). The pipeline from
      the fixer (16 threads, not deterministic, 20,000 shots a pass): the first stage's
      passes found 1,000, 1,000 (in 15,472 shots), 1,000 (452), 99 and 0, the rewind handed
      on 866 from the second, in 31 s and 75 million frame advances against 80 s and 188
      million without the end at the crossing (the pellets ran the swing back for nothing);
      each pass's CSV has its crossings one way (far at 1 and 3, near at 2) and its roots'
      swing the other way before the turn; the final oscillation found no far crossing at
      0.72 to 0.74 in 20,000 shots, 15 s. The window, the climb rule and the roots' tilt
      remain the levers. `minOscillations` (the maintainer, 2026-10-17): the oscillation
      the tilt regime begins at; the oscillations before it are outside the regime whatever
      the tilt, so the regime's floor, the speed rule's comparisons (never across the
      regime's edge) and the regime's bins begin there, and the climb rule and the
      sub-regime bins hold before it (0 in the committed config, none; counted like
      `maxOscillations` in a continuing stage). The metric script sets the regime after
      the frame's oscillation count, so the crossing that reaches that oscillation begins
      it. Not pinned by a test yet: the metric's regime flag is read through its specs,
      which only the stage builds from the config; a test needs that parse exposed.
      Why the passes before `minOscillations` still failed (the maintainer's question of
      2026-10-18): the speed rule compared crossings below the regime too, and the root
      rule (`minEndClearance`) refuses the fast ones, which cross most tilted toward the
      sinking end. Same config, 16 threads, 20,000 shots a pass: with the regime from the
      rest the passes found 1,000, 1,000, 99 and 0; from oscillation 3 (osc 3 and 4 spared,
      compared with pre-regime crossings) 1,000, 1,000, 1,000, 930 and 0; from oscillation
      7 (nothing spared) 1,000, 1,000, 27 and 0, the osc-3 crossings in that run all at 26.0
      or more, the top of the osc-1 crossings they had to beat, about 1,260 of them valid
      blocks and 27 roots. His rule: the speed rule in the regime only (both crossings in
      it; `ValidateCrossingData`, and the downhill peak is played out only when the rule
      compares the crossing), so the oscillations before `minOscillations` run at any speed
      and the regime's first is free as before. The game-free speed-rule test pins the
      form. Under it, with the maintainer's `minOscillations` 6 in the committed `dr`
      stage, the stage ran all its passes for the first time: 1,000 at oscillations 1 to
      5, 268 at 6, 181 at 7 and 4 at 8, the crossing speeds falling from 26 at the first
      to 19.5 at the seventh, 35 s. A regime that begins past a stage's last pass is said
      at the stage's start, not refused: a first stage may run wholly outside it, and the
      leg and every-corner `--test` cases, which derive their stages from the config's,
      run that way under that value. The every-corner case drops the config's
      `firstCrossingDirection` from the stages it derives, since the config's states the
      committed corner's and the corners it mirrors the setup into cross near first in 1
      and 3, far in 2 and 4. Under the committed config of 2026-10-18 (the regime from
      oscillation 6, so none of its passes in it, the speed rule off) it passed with the
      first oscillation 659, 320, 575 and 598 of the 200 asked in corners 1 to 4, every
      solution at its crossing and one direction, 18,520 assertions in 48 minutes.
      The maintainer's third report (2026-10-18, "the both sides bug is still present"):
      his `dr-final` tab had blocks over the whole chord. Its roots were the rewind's
      hand-over of three pools, 13 at oscillation 6, 811 at 4 and 144 at 2, and the one
      pass continued them all, so lineages from the old roots swung through oscillations
      3 to 7 inside it, each oscillation one way (the CSV: far at 3, 5 and 7, near at 2,
      4 and 6) but the tab both ways. A continuing stage now takes the input's solutions
      at its latest oscillation only and says what it leaves (`RunDrOscillations`); the
      rewind still hands on every eligible pool, which the ending can use as it is.
      With that, from his hand-over of the day (6 at oscillation 6, 512 at 4, 245 at 2),
      the stage's six roots died at their first frame, 6 blocks in 200,000 shots: his
      `dr-final` asked `minCrossingAxisDiff` 0.2 where `dr` had made the roots' crossing
      under 0.1, and the rule is read on every frame from the last crossing, the roots'
      own. At 0.05 the same six roots gave 396 far crossings at oscillation 7 in 20,000
      shots, 100 carried, 13 s. The maintainer's intent (2026-10-18): the main
      oscillations' axis difference is low to build speed, the final one's high so that
      the lag gives Mario the time to cross the platform. So a stage's crossing rules, the
      speed rule and the axis difference, judge the crossings it makes, from its first
      oscillation on (`NormalSpecsDto::firstOscillation`, the stage's start oscillation),
      and an input's crossings stand as their own stage judged them.
      The maintainer's fourth report (2026-10-18): since the crossing rule the lineages
      could not build the speed to reach the squish spot in time. The build from before
      the day's changes against the day's, same config: its roots 25 to 27 at oscillation
      1, 28 to 30 at 2, 27 to 30 at 3, passes alive to 5, and 21 squish cancels from its
      hand-over in 500,000 shots; the day's 23 to 26, 25 to 29, 24 to 28, dead at 4, and
      none. The hand-over frame itself is not what matters to the ending: the same roots handed
      over at the crossing and at the run-out's peak both gave it none. The roots between
      the passes are what mattered: the speed peaks three or four frames after the
      crossing, the old rule's pools held those frames and its roots were them, and the
      crossing rule's roots were the crossing, two units slower, compounding. A first form
      of the run-out ended at the first dip of speed and restored nothing: the peak
      often follows a dip of a tenth from a stick variant, and the end-of-run-out rule then
      ended those lineages before their peak. The run-out is now from the crossing while
      Mario walks facing its way, within a quarter turn, until his turnaround. With it:
      roots 25 to 28, 27 to 30 and 28 to 29 at oscillations 1 to 3, passes alive to 5,
      `dr-final` 466 at oscillation 5 handing over 25 to 28, and the ending 490 squish
      cancels in 500,000 shots. One cost stays: a lineage that ends after its run-out
      leaves blocks with no continuation, and a shot from one fails ten pellets and ends,
      so pass 4 ran 144 scripts a shot against the old build's 165 (and 264 with the end
      rule off); the search has no notion of a finished block, a known cost left as is.
      The every-corner `--test` case under the run-out rule: the first oscillation 566,
      625, 529 and 678 of the 200 asked in corners 1 to 4, every pool solution a run-out
      frame facing its crossing's way, 29,003 assertions in 32 minutes.
      The spread between runs (the maintainer's doubt of 2026-10-18 after a run of his
      gave one squish cancel): the same config and build, five runs of the run-out rule
      and three of the build before the day's changes, 500,000 ending shots each. The
      run-out rule: 490, 499, 80, 4 and 1 squish cancels; the old build: 21, 47 and 0. The
      count follows the `dr-final` hand-over: at oscillation 5 with a median speed of 24
      or more it gave hundreds (26.7: 490; 24.2: 499, and 133 on a re-run of the ending
      from the same hand-over), at 22.5 it gave one, twice, with the same cells of the
      normal, tilt and steps to the target; at oscillation 3, after `dr`'s fourth pass
      found nothing, it gave 4. What decides the hand-over's speed is how many fast roots
      survive `dr`'s fourth and fifth passes (101, 934, 0, 181 and 42 at the fourth in the
      five runs), the speed rule's comparisons from the regime on; the old build's two
      better runs handed over cells of both directions again. The levers are the config's;
      a root selection by lineage rather than by frame (`keepTop` takes the fastest
      frames, several of one run-out) would widen the next pass's roots and is not built.
      The maintainer's fifth report (2026-10-19): the `dr-final` tab still showed blocks
      past the crossing, out to the chord's far end. The run-out as first defined by the
      facing ended only at the turnaround, and Mario keeps walking the crossing's way to
      the end, uphill and slowing: of his tab's blocks at oscillation 3, 17,205 were that
      walk, in the uphill-turn phase at speeds down to 16, against 3,700 of crossing and
      run-out. A speed margin tried first (the run-out ending half a unit under its peak)
      left 2,178 such blocks: slow lineages whose speed never falls that far. The run-out
      now ends when `RunOutFramesPastPeak`, three, frames pass without a new speed peak,
      or at the turnaround; a dip of a tenth before the peak is outlived by the new peak
      after it. Then the maintainer's own design, which had been there all along (2026-10-19):
      at a crossing the metric script probes the minimum-downhill run in a sandbox and rolls
      it back, and the crossing itself is persisted as the solution. So the run-out's frames
      are no longer persisted or explored: a pass's solution is the crossing frame, the
      lineage ends there, the probe runs at every crossing (it ran only where the speed rule
      compared since 2026-10-18), its peak is the solution's `downhillPeak`, and `keepTop`
      and `lastKeepTop` rank by that peak (or the crossing's speed where none was probed),
      which is the quantity the run-out's frames were standing in for. Under it alone the
      oscillation stage ran every pass for the first time (1,000 at oscillations 1 to 4,
      then 60, 829, 7 and 1,305 at 8; `dr-final` 472 at 9) but the hand-over's crossings
      ran 16 to 26 and the ending found 41 and 0: the probe's run, 32 to 33, is not the
      run the search makes. So, as the maintainer foresaw, the probe's own run is a move
      after a crossing (`ProbeRun_1f`, one frame downhill at the minimum angle from the
      facing, drawn 4 times against the lead run's 9, a first setting). With it, two runs
      of the whole pipeline: the stage's passes 1,000 through oscillation 6, then 150 and
      828 (469 and 597), `dr-final` 610 and 577 at oscillation 9 handing over crossings of
      19 to 28.6, and the ending 1,000 squish cancels, its cap, and 907 in 500,000 shots,
      against 490 at best from any day's run before. No block past a crossing is
      explored: the oscillation-3 tab under this design holds crossing frames only. The
      every-corner `--test` case under it: the first oscillation 352, 250, 352 and 436 of
      the 200 asked in corners 1 to 4, every pool solution at its crossing and one
      direction, 13,201 assertions in 38 minutes.
      The move weights (the maintainer's ask of 2026-10-19: which give the most squish
      cancels in the least time), now the stage's `moves` in the config: the whole
      pipeline on the committed config, two runs a setting, the weights of the lead run,
      the probe's run, the uphill turn and the turnaround after a crossing. Without the
      probe's run (9, 0, 1, 1): 0 and 0 squish cancels, the stage in 61 and 76 s. Probe run
      2: 366 and 1,000, in 74 and 80 s. Probe run 4, the committed setting: 1,000 and 1,000
      (and 1,000 and 907 in the two runs before the study), in 87 and 90 s. Probe run 9:
      1,000 and 333. Probe run 18: 1,000 and one run whose ending died on the movie's junk
      frames below, in 97 to 104 s. The lead run cut to 4 with the probe run at 9: 402 and
      395. The turnaround raised to 3 at the committed setting: 481 and 268. So the
      committed weights stay: the most and the steadiest, at about 15 s more on the
      oscillation stage than without the probe's run, and the ending's 200 s or so is the
      same for all. In one run the ending died at frame 3648: both committed movies carry
      eight junk frames after their content (`bitfs-pyramid-jp.m64` 3648 to 3655,
      `bitfs-pyramid-us.m64` 3715 to 3722: A, B, START and C buttons at once, sticks
      centered), and `GetMinimumDownhillWalkingAngle` advanced its one frame with the
      movie's input, which the corner resource refuses for the C buttons; a lineage that
      reaches 3647 ended the stage, which the hand-over at oscillation 9 now lets happen.
      The maintainer's choice (2026-10-19): the script, not the movies. Its frame now takes
      a neutral input of its own and never reads the movie, so it runs on whatever a movie
      holds; the movies keep their junk frames. The downhill test runs it on the corner
      with a movie whose every frame presses those buttons and checks the answer is the
      empty movie's. A run of the whole pipeline on it: every `dr` pass alive, `dr-final`
      660 at oscillation 9, the ending 764 squish cancels; its cost is in
      docs/performance-changelog.md (2026-10-19).
      The speed rule's wider scope, the maintainer's original form, tried again at his ask
      (2026-10-19; the exported movie's third and fourth oscillations looked slower than
      its first two): a crossing must be faster than the one two before it, and the run
      the probe measures from it must beat the peak that earlier swing reached, below the
      regime and in it alike, never across the regime's edge. Since 2026-10-18 the rule
      has compared crossings in the regime only, and the oscillations before the regime
      run at any speed. Three runs of the whole pipeline on the committed config under
      the wider form, against the regime-only form's 1,000, 907, 1,000 and 1,000 squish
      cancels (and 407 in a run made after the trial, so a run of either form can give
      about 500): 508, 472 and 0. The first two ran every pass (`dr` 1,000 through
      oscillation 5, then 924, 569, 101 and 732, and 1,000 through 6, then 229 and 713;
      `dr-final` 511 and 472 at oscillation 9, handing over crossings of 17.5 to 28.5
      with medians of 24.3 and 24.2, against the regime-only runs' 19 to 28.6 with
      medians of 24.3 to 25.2); the third found nothing at `dr`'s fourth pass, the
      failure the wider form showed on 2026-10-18, and `dr-final` handed over
      oscillation 3 at 15 to 27. The fastest crossing of each pass is the same under both
      forms, and so is the slowest root carried (13 to 21 at oscillations 2 to 6 in both):
      the wider rule does not make a pass's crossings faster, it only ends more lineages,
      and in one run of three that ended the stage at its fourth pass, which no run of the
      regime-only form has done in the seventeen made that day. So the regime-only form
      stays, and the scope is the stage's `speedRule` since the maintainer asked for a
      setting (2026-10-19): `"regime"`, `"everywhere"` (the wider form) or `"off"`, read
      by the rule and by the metric script's probe alike (`SpeedRuleCompares`), and which
      of its two comparisons apply is `speedGates`: `"both"`, `"run"` (the probed downhill
      run's peak only) or `"crossing"` (the crossing's speed only), the probe never skipped
      under `"run"` since nothing fails before it; the game-free test checks every
      setting. What the maintainer saw is a difference by
      direction, not by order: under
      both forms the oscillations that head far (the odd ones) cross slower than those
      that head near (the even ones), about 26 against 27 to 30 for a pass's fastest
      crossing and 35 against 37.5 for its fastest probed run.
      The oscillation stages' settings against the hand-over (the maintainer's ask of
      2026-10-20: which of shots, maxSolutions, keepTop, the speed rule and
      maxOscillations give the ending the best roots, most steadily and most cheaply,
      where an oscillation is a cost in itself). The base is the config of the
      1,000-cancel runs (20,000 shots a pass, 1,000 solutions a pass, keepTop 100, nine
      oscillations, the regime-only rule with both gates, the final window 0.70 to 0.72),
      one setting changed at a time, three runs each, the stage's time and the 100 roots
      dr-final hands the ending: their crossing speed (the median, the slowest), the
      probed run and the cells of the normal. The base: every run through, 66 to 77 s,
      medians 24.3, 24.3 and 25.2, slowest 16 to 17.5, runs 33.3 to 34.1, four cells.
      Shots 10,000: two runs of three died at the fourth pass (hand-overs from
      oscillation 3 at 20 to 22). Shots 50,000: the same hand-over as the base (24.7 to
      25.2) in 76 to 131 s. maxSolutions 10,000: every run died at the eighth pass,
      hand-overs from oscillation 7 at 23.5 to 23.9 with weaker runs (30 to 33), 124 to
      131 s. keepTop 10: two of three died by the sixth pass. keepTop 1,000: the base's
      hand-over (24.1 to 24.3) in 68 to 109 s. The speed rule off: every pass full, 52 to
      62 s, the hand-over half a unit slower (23.6 to 24.3); everywhere: 91 to 97 s for
      the base's hand-over; the run gate alone: as off (23.9 to 24.3, 61 to 69 s); the
      crossing gate alone: the base's (24.4 to 24.8, 69 to 95 s). Six oscillations at the
      same window: the base's hand-over to the unit (24.4, 24.3, 25.2) from oscillation 7
      in 43 to 53 s; four oscillations: 23.8 to 25.1 with slower stragglers (14 to 19)
      from oscillation 5 in 37 to 54 s, six runs; twelve: no run past the eleventh pass.
      Under the rule a surviving lineage's crossings only get faster, so more oscillations
      cannot worsen the roots; what thins is the passes, and a run that dies hands on a
      thin pool. The ending on the six-oscillation hand-overs: 165, 578 and 408 squish
      cancels against the base's 1,000, 907, 1,000, 1,000, 407 and 764, so the hand-over's
      speed and tilt are not all the ending reads; where it crosses at oscillation 7
      against 9 is a difference these numbers do not show, left open. So among the
      settings asked about: 20,000 shots, 1,000 solutions a pass and keepTop 100 stay;
      the speed rule and its gates cost time and thin passes for a hand-over at most half
      a unit faster; six oscillations hand over what nine do and the ending has not yet
      been shown to agree. (A six-oscillation run with the window moved to 0.68 to 0.70
      handed over medians of 26.7 with no root under 22, which compares nothing: a
      window is not a setting to vary against the others.)
      A continuing stage's roots (the maintainer's design, 2026-10-20, after the
      twelve-oscillation runs: dr-final had started from the one solution at oscillation 8
      a rewind handed on and left 1,456 at 6, 4 and 2): every input solution at the
      input's latest oscillation and, when those are fewer than the stage's `keepTop`, the
      fastest of the pool two oscillations before, then four before, until `keepTop` is
      reached; and a root from an earlier pool makes one crossing in the pass like the
      rest, to its own next oscillation, never the extra crossings that swung lineages
      both ways on 2026-10-18. The mechanism needs no root bookkeeping: a lineage ends at
      its first crossing, so no block holds a crossing beyond its root's, and the roots
      all have the parity before the target's, so a count of the target's parity at or
      under the target is always a crossing this pass made
      (`Scattershot_BitfsDr::PassCrossing`: the solution rule, the end-of-lineage rule and
      the scope of the crossing rules, which replaced `firstOscillation`). The stage
      refuses an input pool of the other parity, prints what it took from each pool and
      what it left, and its hand-over then holds solutions at more than one oscillation,
      all heading one way. Checked on the twelve-oscillation run's output with a
      `keepTop` of 10: the stage took the 1 solution at oscillation 8 and the 9 fastest of
      209 at 6, left 843 at 4 and 404 at 2, and its pass found 549 crossings, every one at
      oscillation 7 and heading far. A `--test` case that hands a continuing stage such a
      thin latest pool and checks the fill is not written.
      The maintainer's idea (2026-10-21, after the census of 4.11 showed his roots from the
      third example's crossing settings 6 slower than the example): the oscillation has a
      hard time threading the needle between the crossing point and the lava; if the
      crossing could be predicted, a move could target it on the turnaround. What the
      movies and the run say about that needle. The third example's last oscillation (mirrored
      to the committed corner): the run before the turnaround goes uphill along the
      previous oscillation's axis for eleven frames, 26 down to 21, while the normal lags 0.32
      behind on that axis; the turnaround begins at 16, 123 above the lava, sheds 4.8 a
      frame to a stop in four frames, and the run back gains 1.5 a frame downhill for
      twelve frames to the crossing at 26.9, 7 above the lava, where the normal catches
      Mario's goal on both axes within a frame of each other (0.495 and 0.222). The
      maintainer's dr-final run of that evening: its last oscillations cross at the same spot
      (x -274, z 148 from the home against the example's -284 and 137), but their run
      back to the crossing is 0 to 46 above the lava, 17 at the median, and the 36
      hand-overs cross at 12.7 to 27.2. The turnaround is drawn (`TurnAround`, from any
      walking frame over 16) and the crossing is whatever follows. Predicting it is
      possible: the pyramid's normal steps 0.01 an axis a frame toward the goal Mario's
      position sets (`TurnaroundClearance` already steps it through the turnaround to
      judge the floor at the stop), and Mario's frames are the game's, through a
      reverted child, which the metric script already does for the run after a crossing
      (`downhillPeak`), or a walking model like the ending's air model, which does not
      exist yet. The maintainer's decision (2026-10-21): the move targets the position; the
      path is possible but a random draw seldom finds it, and a move with real odds of
      targeting it on a given frame should raise the odds of eligible paths substantially;
      nothing more complex than that. What the crossing is, in positions (read off the
      third example's frames): the equilibrium point, 500 times the normal's x and z
      over its y from the home, is where Mario's goal equals the normal, and the metric's
      crossing, both axes stepping a full 0.01 toward the chord end `roughTargetAngle`
      names, is the frame Mario is about six units past that point on both axes toward
      that end. The crossing's normal is therefore the point's position, and a crossing in
      the window is one at the window's point: tilt 0.717 with the axis difference 0.27
      puts it 293 out on the major axis and 134 on the minor. The example's oscillation: after
      the previous crossing it runs uphill along the minor axis, toward the center, for
      eleven frames, 26 down to 21, while the normal falls 0.32 behind on that axis; the
      turnaround at 16 sheds 4.8 a frame to a stop in four frames, the stop faces the
      stick (begin_walking_action) and the finish runs in the same frame; the run back
      curves from the major axis's outward side round to the chord end, gaining 1.5 a
      frame downhill, and crosses on the twelfth frame at 26.9 with the same tilt it
      turned at: the oscillation moves the tilt from one axis to the other, and the lag on the
      minor axis is the frames the speed comes from. Our oscillations run downhill along the
      major axis after the crossing (the lead run, the probe's run), turn at the lava's
      edge with the lag on that axis, and cross slow. A game-free oscillation model of this
      (the scratch `crossing_sim.py`: the game's walking gains and the turnaround's
      deceleration with the slope, the facing 2048 a frame toward the stick, the pyramid's
      step and its exact carry from the air model, the lava under the top as death) tracks
      the example's speed and normal exactly and its position within 10 to 25 units, and
      says, from the walking states of the maintainer's own dr-final run: no run back
      aimed at a point (the chord end, the window's point, the equilibrium point)
      crosses fast in the window from where our oscillations turn, since the lag is not there;
      the example's whole oscillation, six to ten frames uphill along the minor axis, the
      turnaround and the run back aimed at the window's point, crosses in the window from
      6% of the states near the previous crossing at 25.8 at the median (29.6 at most),
      from 1.5% of all the run's states, and aimed at the chord end from none. Built
      (2026-10-21): `Scattershot_BitfsDr::TargetCrossing`, the config's `targetCrossing`
      weight: the equilibrium point with the tilt 0.015 over the window's floor,
      within its ceiling, and the axis difference 0.05 over the rule's, the larger
      component on the major axis (the one the crossing's steps reduce, where the step's
      sign is against the corner's); the stick toward the center along the minor axis
      until Mario is within 60 of the center on it, or the speed is under 16.5, or 16
      frames; the turnaround with the stick at the point (the game turns only while the
      stick is held back from the facing); the run back at the point until Mario is past
      the equilibrium point on the minor axis, then at the chord end, up to 24
      frames; the move keeps what it played, as `TurnAround` does. It is offered on the
      later oscillations' walking frames over 16 in the run and uphill-turn phases. Measured as
      the dr-final stage alone on the maintainer's dr roots of 21:49 (50,000 shots, five
      seeds each, the same binary with the weight 0 and 4): without the move 19 hand-overs
      (3, 1, 6, 9, 0 by seed) at 22.2 at the median, 26.5 s and 71.6 million frame
      advances a run; the move's first form (six to ten uphill frames, drawn; the run back
      at the point; false on any failure) 8 hand-overs at 17.8; its second (uphill to the
      center) 4 at 22.1; its third, the committed form, 5 at 21.0, 19 s and 52 million
      advances a run. A census of the third form's draws in one run (56,633 draws, a scratch
      build): the turnaround not taken on 13% (the stick within the game's held-back angle
      of the facing) and Mario dying on 7%; of the runs back, 48% died in the lava on their
      tenth to fourteenth frame, 30% reached a frame no stick keeps the pyramid stepping
      on (their sixth to ninth, near the major axis's equilibrium), and 1.9% of the draws
      crossed, at 20 to 26 of speed, in the quadrant, with the axis difference 0.20 to
      0.30, but at a tilt of 0.67 to 0.69 all but seven of 1,049: the oscillation crosses at the
      tilt it turned at, as the example does (0.717 at its turnaround and at its crossing),
      and our oscillations turn at 0.66 to 0.68. The first form's census said the same of the
      point itself: at the window's tilt it stands 4 above the lava, and a run aimed at it
      to the end arrives before the normal does. So the move is in the code with its
      weight 0 in the config: a targeted oscillation keeps the hand-over's tilt, and raising the
      tilt to the window within the oscillation is what the random draw does better. The
      maintainer's reading (2026-10-21): the aim was wrong because the sum is not at the
      window's throughout the oscillation; so the move got a fourth form, a tilt-raising
      run in front of the rest. The sum rises only on frames Mario is beyond the
      equilibrium point on both axes at once, toward the corner, so the move first runs
      toward the corner, a third of the speed on the major axis (the steeper one) and the
      rest on the minor, while the sum is under the target tilt and the top under Mario is
      35 above the lava, eight frames at most; the deficit from 0.67 is about three
      frames at 0.02 a frame, and the equilibrium point stands about 40 above the lava at
      that sum and 5 at the window's, so the room is about three frames too. The run back
      then aims at the equilibrium point as it will stand when Mario arrives, the point
      now moved toward him by six units a frame on each axis for the frames the distance
      takes, instead of the window's fixed point. The three constants and the target tilt
      are in the move's body for now, since the editor held the header when they were
      written; they belong beside the other Target constants. Measured, the run in front
      of the uphill run (the fourth form; a census of 61,109 draws, then five seeds): at a
      drawn frame of the run toward the chord's far end Mario runs away from the corner,
      so the stick toward it turned him around on the first frame on 58% of the draws,
      32% had no room above the lava at the draw, and the frames that ran raised the sum
      on none; 7 hand-overs at 15.7 against the 19 at 22.2. The run moved to the start of
      the run back, after the turnaround, where Mario already heads the corner's way, with
      half the speed on the major axis (the fifth form, the code's form now; 35,560 draws,
      then five seeds): it ran four to eight frames on most draws, and raised the sum on
      105 of them, by two steps, since Mario leaves the turnaround at 8 and the
      equilibrium point's six a frame on the minor axis matches his pace there, so he does
      not get beyond it on both axes within the frames; the crossings came sooner and
      higher, 3,695 of them (10% of the draws) at 20 to 28, 2,878 at a tilt of 0.69 and
      144 in the window; 5 hand-overs at 20.8 against the 19. So the five forms of the
      move all hand over fewer crossings than the draw alone on these roots, and the
      reason holds through all of them: the sum is raised only beyond the equilibrium
      point on both axes, that region is at the lava's edge at these tilts, and Mario
      reaches it, if at all, slow. What the draw does better is spend many pellets there;
      the move spends its frames on one line and takes them from the rest of the search
      (about 50 million frame advances a run against 72). The move stays in the code at
      weight 0. The lever this leaves is the hand-over's tilt (the dr stage's), or a
      move that spends its frames beyond the equilibrium point on both axes while the
      room lasts and nothing else, which the draw already approximates.
      The oscillation model overstates the tilt an oscillation gains by one to three steps (its Mario
      is 10 to 25 units behind the game's), so its in-window shares are not to be trusted
      at the window's 4-unit margin over the lava; the game's census is the judge.
      Beside it, settled 2026-11-21 when the corner 3 configuration became the committed
      one: the cases of `bitfs-turn --test` that hold measurements of the uscz setup run
      on that setup whatever the config carries (`MeasuredFixerSetup` and
      `MeasuredOscillationSetup` in `Tests.cpp`: the fixer's regime, its refusals and the
      first oscillation in every corner). Before, "are-fixer: the regime" took its target
      from the config, and it failed two corners (corners 1 and 3 at tolerance 100 and the
      floor 0.40, not solved) with the target the config carried from 2026-10-21, the
      third example's normal mirrored, (-0.222, 0.495), where the uscz target (-0.1792,
      0.393), which its expectations were measured against (4.8), solves them.
      The fourth example read against the stage (2026-11-21; the maintainer asked for the
      root cause of hand-overs that stay behind the examples, and for a fix that comes from
      movement decisions, not from more shots). Its oscillations were traced frame by
      frame, replayed through this stage's metric script and rules, and our moves were
      started from its own crossings; the harness was scratch code and is not in the
      repository. What the example does: it rests at a tilt of 0.677, its first leg takes
      the tilt to 0.72, and its eight crossings then come 28 to 33 frames apart, at speeds
      of 19.9, 25.9, 26.6, 31.0, 30.3, 31.1, 28.8 and 30.8. The first is at a tilt of
      0.728 with an axis difference of 0.19, the other seven at 0.705 to 0.713 with 0.27
      to 0.29. Each crossing is 0.2 to 12.8 units above the
      lava: the crossing happens at the equilibrium point, and at this tilt and axis
      difference that point is at the lava's surface, so the example runs at the highest
      tilt the lava allows. One oscillation of it is about 30 frames. It runs 10 to 13
      frames out along one axis, uphill, to a spot 30 to 45 units past the pyramid's
      center line on that axis. Its turnaround takes 4 or 5 frames and turns it by 107 to
      125 degrees, not 180, so that it faces straight down the other axis's slope. It then
      runs 13 to 16 frames downhill: three straight, then turning 2048 a frame, and it
      meets the equilibrium point at the minimum downhill angle on the frame the normal
      gets there. The speed at a crossing is the 9.7 after the turnaround plus about 1.45
      for each downhill frame after it (11 frames give 25.9, 13 give 27, 15 give 31); the
      speed of the crossing before is spent in the turnaround. What the stage makes of
      the example: it counts all eight crossings in the right directions, and the rule
      that a turnaround begins from an uphill frame passes. Four rules refuse it. The
      exact 0.01 steps: at every crossing one axis takes a step short of 0.01, which the
      moves never write and the conservation rule refuses. The gain in speed each
      crossing: its seventh and eighth are slower than the fifth and sixth, since it
      repeats one loop. `minEndClearance` 20: one of the eight would be kept as a root.
      `minCrossingAxisDiff` 0.3, the final stage's setting in the corner 3 config: all
      eight are under it. The probed run does not tell the example from our hand-overs:
      28.6 to 35.0 at the six of its crossings the speed rule let the stage probe, 30 to
      34 at ours. Our moves from the example's fifth
      crossing (frame 4326, on the game, one thread, 2,000 shots, the tilt window 0.70 to
      0.72, the axis difference 0.25, the speed rule off, the conservation check off,
      the moves still writing full steps only): 4,361 crossings, of which 3,757 came at
      least three frames before the example's, with an axis difference under 0.25, and
      were refused; the fastest that passed had 27.3 where the example has 31.06. From its seventh
      crossing (4389): 4,179 crossings and none passed. With steps short of 0.01
      allowed the search makes six times the crossings (25,463 from the seventh, 17
      passing; from the fifth 396 solutions, the fastest at 29.7). The targeted move
      alone plays the same oscillation every time from the fifth crossing: it crosses on
      its 27th frame at 28.25, ahead of the example on that frame (26.95), and three
      frames before the example crosses, so its axis difference is 0.23 and the rule
      refuses it; from the seventh it runs into the lava on its 28th frame. Our fastest
      oscillation against the example's, frame for frame from 4326: both run ten frames
      out; ours runs downhill first, to 33.8, and begins the turnaround at 29.4 where the
      example has 26.05, so its turnaround lasts six frames against five (the turnaround
      takes 4.8 of speed a frame, and ours had 0.01 left after the sixth); one frame
      after it gains nothing, the facing being on the edge of the downhill half; and it
      crosses a frame sooner. That is 13 frames back with one lost, against 15. Our own
      lineage, the fastest hand-over of a scratch run with the final window at 0.70 to
      0.72: the rest at 0.529, crossings at 18.5, 21.3, 21.5, 23.3, 20.3, 26.8 and
      30.9, the tilt taken from 0.565 to 0.705 by nine frames on which both axes steepen
      (and two on which both flatten), which happens at the crossings, the two axes
      reversing one or two frames apart.
      Where the frames between two crossings go (the maintainer asked whether the example
      mostly runs out further before it turns; the same two runs were made again with
      every crossing's path logged). The run out is the frames Mario keeps running after
      a crossing before his turnaround begins; the way back is the frames from the
      turnaround's end to the next crossing. Every crossing our moves made had one
      turnaround, and the longer the run out, the later the crossing. From the fifth
      crossing, with frames counted from it: the 2,965 crossings whose run out was 3 to 7
      frames came on frames 17 to 26, the 1,008 with 8 or 9 on frames 25 to 29, and the
      388 with ten, the example's number, on frames 29 and 30. The example crosses on
      frame 30. From the seventh, where the example's run out is eleven frames: 3,788 of
      4,179 had a run out of 7 frames or fewer, none had more than nine, and none
      crossed on the example's frame. A turnaround that begins one frame sooner brings
      the crossing about a frame and a half sooner: Mario is then less far ahead of the
      equilibrium point, so his way back is shorter too. Nothing in the moves chooses
      the turnaround's frame. It begins on the frame the search happens to draw the
      turnaround's move, and the targeted move begins it once Mario is within 60 units
      of the pyramid's center line. Many of these crossings share their first frames,
      because the search branches from saved states. The counts therefore show how the
      shots were divided; they are not independent trials.
      The second difference is the direction of the run out. The example runs straight
      up the slope. It is 3 units above the lava at its fifth crossing, 103 above when
      the turnaround begins and 114 when it ends. Its way back is a curve 264 units
      long that descends 114 units and faces downhill on every frame. Over its last
      five oscillations the way back is 260 to 294 units long and descends 105 to 116.
      Our 388 ran out along the level, at the minimum downhill angle (the heading
      nearest to level that the game still counts as downhill), and were 33 above the
      lava when the turnaround ended. From there the way back runs at or near the
      minimum downhill angle too. It is about 190 units long for the fastest and takes
      13 or 14 frames, and one to six of those frames gain no speed (in the fastest it
      is one frame, on which Mario faces slightly uphill). In our own lineage the ways
      back are 126 to 225 units long and descend 6 to 48. The targeted move climbs as
      the example does, to 102 above the lava. But it begins its turnaround a frame
      sooner, after nine frames, and on its way back it turns toward the equilibrium
      point sooner: 13 frames back against 15.
      Why the search does not make the example's oscillation (the maintainer's questions,
      2026-11-21: is the search not trying what the example does, does a gate or the
      fitness select for the wrong thing, or are the better oscillations never reached;
      scratch runs as above, 2,000 shots each). It is the first, and the third in part.
      All 4,361 crossings from the fifth crossing came from 17 different turnarounds,
      and the 4,179 from the seventh from 20. One of the 37 climbs as the example does,
      the targeted move's. That move plays a whole oscillation, and the search checks
      and saves a state only at the end of a move. So when its crossing is refused
      nothing of it is kept, and the search never tries another way back from its
      turnaround. Of the 228,622 moves the search applied from the fifth
      crossing, 91.3% were on the way back, 8.7% on the run out, and 1.3% began a
      turnaround. No gate cuts the run out short: no state was refused during one. The
      refusals are all on the way back: crossings that come early (3,730, by the axis
      difference), the tilt under the window's floor (2,030) and the lava (2,192). The
      fitness does not decide the run out either. With every state given the same
      fitness the search made 18 different turnarounds, and with the fitness of the run
      out and of the turn reversed it made 20, of the same lengths as before; the
      fastest kept crossings were 25.8 and 27.3. The reason is how the search selects.
      It draws its next start evenly from all saved states, and the fitness only
      chooses between two states that fall in one bin. So what is tried follows the
      moves and their weights. And the result of a run out is known only at the
      crossing, some twenty frames later, and is not passed back to the states it came
      from. The moves follow another plan than the example's. After a crossing the
      stage runs on downhill: the probe run and the lead run are 96% of the moves drawn
      before the speed first falls, the uphill turn 2%. And the turnaround's move ends
      facing the minimum downhill angle toward the chord's far end. The example turns
      uphill on its first frame and ends its turnaround facing down the slope.
      The example's three choices given to the search as moves it draws frame by frame
      (scratch, not kept; the same gates, fitness and shots). The three are: a frame
      uphill along the axis whose tilt has to flatten, offered through the whole run
      out; the turnaround's last frame with the stick just past 100 degrees from the
      facing on the downhill side (the game takes the stick as held back from 100
      degrees on, and the turnaround ends facing the stick), so that Mario ends facing
      down the slope, one time in four; and a frame that keeps the facing on the way
      back, one time in six. The weights were 6 for the lead run, 12 for the uphill frame and 2 for the
      turnaround, with the targeted move off. From the fifth crossing the fastest kept
      crossing rose from 27.30 to 29.93, where the example has 31.06. The search
      reached it after 74,470 moves; the run with our moves applied 228,622 in all.
      From the seventh, where our moves kept nothing, it kept 66 solutions, the fastest
      at 29.92, where the example has 30.83. The search then made 33 and 76 different
      turnarounds, most after 7 to 11 frames, and ran 2.9 and 5.6 times the scripts of
      the runs with our moves for the same shots. Its fastest ways back are 14 frames
      where the example's are 15.
      The turnaround is not always uphill (the maintainer, 2026-11-21: it must be, so
      that it takes speed as fast as the game allows, which is 4.9 a frame while Mario
      faces uphill and 3.1 while he faces downhill). From the fifth crossing all 17
      turnarounds lost 4.8 to 4.9 a frame. From the seventh, 7 of the 20 lost 3.1 a
      frame on some or all of their frames and took 6 to 8 frames where 5 would do;
      they made 1,003 of the 4,179 crossings. Two of the seven began after a frame
      that gained speed. The rule that a turnaround begins from an uphill frame is
      checked on the last frame of a move, and the turnaround's move plays the whole
      turnaround, so the rule does not see the frame it began on; it fired 16 times in
      the two runs. And in the uphill-turn phase the move is offered without that check. The other five began from
      an uphill frame and came to face downhill as the pyramid tilted under Mario,
      whose facing does not change during a turnaround.
      The reading: the example's oscillation is planned back from its crossing, and ours
      is not. The frame the crossing must come on is known beforehand; it is the number
      of 0.01 steps the normal needs to reach the wanted shape. The speed at the
      crossing comes only from the frames after the turnaround. So the example uses the
      frames this way: ten out, five turning, fifteen back. It runs up the slope until
      the way back down will take all the frames that remain. Running uphill also slows
      Mario, so the turnaround has less speed to remove and is a frame shorter. On the
      way back it runs down the slope first and turns toward the equilibrium point
      last. Our moves begin the turnaround on the frame its move is drawn, most often
      after 3 to 7 frames, and they run out along the level. So they cross early and
      the rules refuse the crossing. The few that cross late enough to pass are slow:
      27.3 at best against the example's 31.06. And where the example brings its tilt
      from its rest, our oscillations have to build it. The height the example reaches
      is not an aim of its own (the maintainer, 2026-11-21): the crossing's window has
      to stay clear of the lava, and that is all the lava asks. The height is where a
      run out up the slope ends.
      The three choices are built as moves (2026-11-21, on the maintainer's word to try
      them). His intention is that the scattershot tries the approaches and selects the
      best ones, efficiently. So they are one-frame moves the search draws, in place of
      the one-move oscillation proposed before the test. `RunUpAxis_1f` is a frame of
      the run out up the axis whose tilt has to flatten, `FaceDownSlope_1f` the frame a
      turnaround stops on with the stick 103 to 125 degrees from the facing on the
      downhill side, and `KeepFacing_1f` a frame of the way back that does not turn; the
      config's weights are `runUpAxis`, `faceDownSlope` and `keepFacing` (README.md,
      the oscillation stage). With `runUpAxis` over 0 the uphill-turn phase draws by the
      config's weights, and its turnaround begins only after a frame that ran uphill.
      At 0, their default, the stage is unchanged: the corner 3 configuration run
      deterministically, cost model off, by the binary before and after gave the same
      solutions, blocks, scripts, frame advances, saves and loads in every pass of both
      oscillation stages, and solution files that are byte for byte the same. A case of
      `bitfs-turn --test` plays the three in the example's order from its fifth crossing
      and lets the stage draw the rest of the way back: in 100 shots the fastest
      crossing is on frame 4355 at 29.74, where the example crosses on 4356 at 31.06.
      Measured on the corner 3 configuration, the committed one from this change on (the
      maintainer, 2026-11-21: commit it as it is; the uscz configuration it replaces is
      git 065470c's `config.json`) (oscillations in corner 3,
      the `dr` window 0.61 to 0.63, the `dr-final` window 0.65 to 0.67 with an axis
      difference of 0.3, the ending over the +z edge with no target normal), seeds 6
      to 8, the weights that configuration had (lead run 18, probe run 4, uphill turn
      1, turnaround 1, targeted oscillation 4) against lead run 6, turnaround 2, run up
      the axis 12, face down slope 0.67 and keep facing 0.4, the others 0. The `dr`
      stage's last pass went from 1, 0 and 0 solutions in 20,000 shots to its cap of
      1,000 within 7,111 on every seed. The `dr-final` hand-overs' median crossing
      speed went from 24.9, 24.9 and 23.3 to 33.4, 33.0 and 33.0, and their fastest
      from 29.4, 29.4 and 28.2 to 35.8, 36.3 and 35.8. The ending, 500,000 shots from
      each set of 100 hand-overs, went from no squish cancel on any seed to 40, 43
      and 50. Every hand-over and every squish cancel replayed on the game and matched.
      The cost: the two oscillation stages together take about 385 s where they took
      180, and the ending 505 to 530 s where it took 280 to 350
      (docs/performance-changelog.md, 2026-11-21, has the table). The crossings are
      faster than the example's 31 because this setup's tilt is lower, and at a lower
      tilt a wider oscillation fits above the lava: the hand-overs' normals differ by
      0.31 to 0.35 between the axes, the example's by 0.27 to 0.29. Not verified for
      this change: GCC was not built locally (MSVC and clang-cl build clean). The two
      older dr cases of `bitfs-turn --test`, the leg and the first oscillation in every
      corner, did not finish on the corner 3 configuration, and the cause was the cases,
      not the moves: both read their setup from the config. With a first crossing that
      heads near, as corner 3's does, the stage adds a pass, so the leg's case ran the
      first oscillation's 20,000 shots on one thread. And the first oscillation's bar,
      200 solutions in 2,000 shots, is the uscz setup's; with corner 3's settings the
      first oscillation finds 17 to 29 in 20,000. The leg's case now asks for the leg alone
      whichever way the first crossing heads (on corner 3: 20 solutions in 20 shots, 9
      s), and the first oscillation's case runs on the uscz setup (the note on the
      fixer's regime above). There it gives what master gives, with corner 2 under its
      bar (4.20).
      The moves against the other example movies (2026-11-21, the maintainer's question:
      parity or better?). The examples hold three oscillations, not twelve. The eight
      corner movies and the fourth example are one oscillation, mirrored into each corner
      of both pyramids: Mario has the same speed on the same frames up to the sixth
      crossing (three of the movies a frame later), and the stage's metric script counts
      the same eight crossings in each: 19.9, 25.9, 26.6, 31.0, 30.3, 31.1, then 28.7 to
      29.3 and 30.8 to 32.1, the last five at a tilt of 0.70 to 0.71 with 0.25 to 0.31
      between the axes. The uscz example, in corner 4, has four crossings: 29.2, 28.8,
      28.5 and 29.0, at tilts of 0.62, 0.69, 0.64 and 0.69. Its oscillation is not
      centered on the corner's diagonal: the normal's x runs between -0.12 and -0.42 and
      its z between 0.26 and 0.50. The single-bully example, on the other pyramid in
      corner 2, has eight: 20.2, 16.4, 17.4, 17.9, 23.5, 23.5, 26.1 and 28.2, from the
      second on at a tilt of 0.71 to 0.73. `movies/uscx_5.m64` has no oscillation: played
      without its position hack it never reaches a pyramid.
      Speed and tilt trade against each other, and that decides the answer. A faster
      crossing needs more frames on the way back, so a wider oscillation, and a wider
      oscillation stays above the lava only at a lower tilt (the corner movies cross 0
      to 13 units above the lava, so their tilt has no room for a wider one). The corner
      movies are at the high-tilt end of that trade: 31 at 0.71. Measured two ways.
      First, one oscillation from an example's own crossing: the stage's search started
      there with its own draw, of its rules only the death rule kept, the first crossing
      after the start ending the pellet (a scratch case of `bitfs-turn --test`, removed
      after the runs; 500 shots, one thread, deterministic, on the game). From each of
      the southwest corner movie's first seven crossings, the new weights' fastest
      crossing at the example's tilt is 24.5, 28.5, 29.8, 29.8, 29.7, 29.8 and 29.7,
      where the example's next crossing has 25.9, 26.6, 31.0, 30.3, 31.1, 28.8 and 30.8:
      ahead of two, 0.6 to 1.4 behind the other five. At 0.02 to 0.04 less tilt the same
      searches have 22.8, 29.8, 31.4, 31.2, 31.2, 31.3 and 32.6, ahead of six. The
      weights the uscz config had (lead run 9, probe run 4, uphill turn 1, turnaround 1;
      the old weights below) have 21.4 to 27.3 at the example's tilt, behind all seven.
      But they keep the tilt and the new ones give it up: of the next crossings made
      from the second to the seventh, 48 to 81 in 100 still have a tilt of 0.70 or more
      with the old weights (the median crossing 0.69 to 0.73), and 3 to 11 in 100 with
      the new ones (the median 0.58 to 0.65). The other seven corner movies, searched from their fifth and seventh
      crossings, give the same: 28.4 to 29.9 at the example's
      tilt against its 30.8 to 32.1, and 31.3 to 32.8 at 0.02 to 0.04 less, so the moves
      work alike in every corner of both pyramids. From the uscz example's three
      crossings the new weights have 32.6, 24.4 and 31.5 against its 28.8, 28.5 and 29.0
      (the old weights 30.1, 22.8 and 30.5); from its second crossing, where its
      normal is 0.05 from the diagonal, neither set makes more than 86 crossings in 500
      shots. From the single-bully example's seven the new weights are ahead of five by
      0.3 to 12.8; the two others are its early oscillations of 12 and 24 frames, where
      the search makes one crossing or none.
      Second, the pipeline on the uscz setup, the config.json git had until this change
      (065470c: oscillations in corner 4, the `dr` stage's last pass at a tilt of 0.59 or
      more, `dr-final` at 0.71 to 0.73 with 0.2 between the axes and 20,000 shots), with
      this change's ending settings, seeds 6 to 8, the old weights against the new ones.
      In `dr`, the fastest crossing a pass of oscillations 2 to 6 carries on is 27.6 to
      31.6 with the old weights and 31.0 to 35.9 with the new ones. The 1,000 hand-overs'
      median went from 23.2, 24.1 and 23.5 to 28.7, 29.1 and 29.0, and the stage took 27
      to 33 s where it took 38 to 58. But the hand-overs come at a lower tilt: 0.59 to
      0.67, with 10, 0 and 29 of the 1,000 at 0.69 and none at 0.71, where the old
      weights have 104 to 345 at 0.69 and 3 to 42 at 0.71. By tilt, the fastest hand-over
      with the new weights is 35.1 to 35.9 at 0.63, 33.7 to 34.3 at 0.67, and 32.8 and
      30.5 at 0.69 on the two seeds that have any; with the old weights 23.6 to 28.5,
      28.1 to 31.6 and 29.3 to 29.6. `dr-final` then has to raise the tilt to 0.71 in its
      one oscillation, and with the new weights it finds 60, 31 and 40 crossings there in
      20,000 shots, the fastest 30.6, 29.4 and 28.1, where the old weights find 453, 394
      and 461, the fastest 28.5, 28.3 and 28.2. Every hand-over replayed on the game and
      matched.
      So: at tilts up to 0.69 the stage's crossings are faster than every example's, the
      uscz example's 28.5 to 29.2 included. At 0.71 they are level with the single-bully
      example's last crossing (28.2) and mostly 1 to 3 behind the corner movies' (30.3
      to 32.1), and the new weights make about a tenth of the crossings the old ones
      make there. Nothing in the stage asks a lineage to hold its tilt, the search
      ranks by speed, and the faster crossings are the lower ones.
      The uscz ending follows the hand-overs' tilt. From each `dr-final` above on seeds 6
      and 7, and from a `dr-final` with its window lowered to 0.67 to 0.69 on the same
      `dr` hand-overs, the ending ran to 1,000 squish cancels or 500,000 shots (the runs
      shared the machine, so shots are compared and not time). At 0.71 to 0.73 the old
      weights give 1,000 squish cancels in 482,524 shots and 233 in 500,000, the new
      weights 677 and 30 in 500,000. At 0.67 to 0.69 both weights reach `dr-final`'s
      1,000 crossings within its 20,000 shots, but the new weights' 100 hand-overs have a
      median speed of 30.1 and 29.2 where the old weights' have 26.6 on both seeds. From
      the new weights' hand-overs the ending reaches 1,000 squish cancels in 53,328 and
      76,377 shots; from the old weights' it finds 148 and 216 in 500,000. So the gain is
      the new moves at the tilt where they are fast, and not the window alone. Every
      squish cancel replayed on the game and matched. Two things come with the lower
      window. The squish cancels are at a lower normal, (-0.18, 0.35) and (-0.19, 0.32 to
      0.34), where the window of 0.71 to 0.73 gives (-0.16, 0.41) and (-0.17, 0.40), the
      uscz example's (-0.15, 0.41) beside them; whether that normal suits the setup is
      the maintainer's to judge. And they are later in the movie: the squish cancel's
      frame is 3617 and 3619 at the median, where the old weights at 0.71 to 0.73 have
      3575 and 3569.
      What keeps the stage under the corner movies at their tilt is its full-step rule
      (2026-11-21, the maintainer's question: is there an example whose oscillations no
      setting matches?). The stage refuses every frame on which the pyramid takes less
      than a full 0.01 step on an axis (`Steps`); that is what conserves the adjusted
      remainder error. The corner movies take a short step on an axis on the one to four
      frames before every crossing (the southwest movie: z on 4229 to 4232, 4262, 4293,
      4355, 4388 and 4418, x on 4232, 4262, 4294, 4325 and 4387), and the uscz example
      does on eight frames. A scratch switch, removed after the runs, made `Steps` accept
      any step. Without the switch the scratch build repeats the earlier search exactly
      (from the fifth crossing, the same 1,755 crossings). With it, the one-oscillation
      searches from the southwest movie's seven crossings (500 shots, the new weights)
      have, at the example's tilt, 25.9, 29.8, 31.3, 31.0, 31.1, 31.2 and 32.1. The
      example has 25.9, 26.6, 31.0, 30.3, 31.1, 28.8 and 30.8, and full steps gave 24.5,
      28.5, 29.8, 29.8, 29.7, 29.8 and 29.7. So with short steps the search is level
      with the example or ahead on all seven, where with full steps it is behind on five.
      From the fifth crossing it makes the example's own crossing: 31.09 on frame 4356 at
      a tilt of 0.712, the example's 31.06 on the same frame at the same tilt. It makes
      27,000 to 35,000 crossings in a search where full steps make 73 to 1,755. From the
      uscz example's three crossings the switch gives 31.3, 33.2 and 33.0 against its
      28.8, 28.5 and 29.0; from the second, full steps made 86 crossings and short steps
      make 22,124. The committed test, the example's order from its fifth crossing, goes
      from 66 crossings and 29.74 on frame 4355 to 535 crossings and 32.26 on frame 4357.
      So no example's oscillation is beyond the moves. The corner movies' is beyond the
      stage only while the stage keeps full steps, and full steps are what an exact
      target normal costs. The maintainer keeps the full steps (2026-11-21), so the
      switch was a measurement only and is not in the code. It covered `Steps` alone, in
      a search that kept only the death rule; the pipeline's conservation check, the
      fixer's rest and the ending's lattice all still assume full steps.
      Not built, for the maintainer's decision. First, a turnaround that is uphill
      throughout. The new draw of the uphill-turn phase asks for an uphill frame before it.
      The phase's older draw does not, and the validation's rule still does not see the
      turnaround's move. The run phase's own check reads the metric of the frame before
      the last one (read from the code, not measured). And nothing keeps the facing far
      enough inside the uphill half to stay there while the pyramid tilts. Second, the weights: 6, 2, 12, 0.67 and 0.4 are the
      scratch test's first guess, unmeasured against others, and the three moves were
      never measured one at a time. They are in `config.json` for both oscillation
      stages, and the maintainer keeps them in general, for other corners too
      (2026-11-21). On the uscz setup they go with a `dr-final` window of 0.67 to 0.69
      and not with that setup's 0.71 to 0.73 (measured above, after he said so). The
      committed config is corner 3's, so nothing is decided for uscz yet: a return to it
      changes its window or goes back to the old weights.
      Third, the share of the search's work that goes to
      the run out, the way back's fifteenth frame from the example's crossings, and
      `dr-final`'s 200,000 shots, which now run on ten to twenty times the blocks.
      Fourth, the speed rule, `minEndClearance` and the roots' ranking by speed judged
      again against such oscillations. Fifth, a rest at the example's tilt. Sixth,
      steps short of 0.01: decided against (the maintainer, 2026-11-21: the full steps
      stay). Measured above on one oscillation at a time, they are the whole gap to the
      corner movies, so the stage stays about 1 of speed behind them at a tilt of 0.71.
      Seventh, an oscillation
      that holds its tilt: at 0.71 the new moves are mostly 1 to 3 behind the corner
      movies and make a tenth of the crossings, since each of their oscillations gives
      up tilt for speed and no rule or ranking asks otherwise. Eighth, fewer
      oscillations: the new moves have 31 by the second oscillation, and each of their
      oscillations is about five frames longer, so the hand-over and the squish cancel
      come 30 to 50 frames later in the movie than with the old weights. A
      `maxOscillations` under 6 may give the same hand-overs sooner; not measured.
      Ninth, what the ending on corner 3 needs of the hand-over, measured 2026-11-22
      (4.11, "The tilt raised by the config"): the tilt, for the dive recover's band;
      the normal's z at the crossing, which is the number of frames the ending has; and
      the speed. Raising the tilt windows by 0.02 gives two of the three at each value of
      `minCrossingAxisDiff` tried, 0.27, 0.29 and 0.3, and the ending then finds one
      squish cancel or none where the committed windows give 121. By 0.04, at the fourth
      example's 0.705, the final oscillation finds no crossing with the rule at 0.3 or at
      0.29. The
      rule and the tilt window together choose the crossing's normal: at a tilt T the
      rule's value D admits the crossings with z at (T + D) / 2 or more, and the stage
      hands on the fastest, which are those nearest that floor.
      Closed (2026-11-22): where the nine points went. The turnaround that is uphill
      throughout is 4.26, the one of them that is a change to the code. The weights, the
      number of oscillations, the rest's tilt, the speed rule and `minEndClearance` are
      settings like the lag: the sweep (4.6) varies them where they matter, and nothing
      asks for them on their own. An oscillation that holds its tilt is the tilt window's
      doing as far as the stage goes: on 2026-11-22 the `dr` stage kept its speed at each
      window it was given, its crossings at 29.5, 29.4 and 30.7 at tilts of 0.625, 0.645
      and 0.665. Past that the stage falls behind the corner movies. On corner 3 the
      final oscillation found no crossing at the fourth example's 0.705 (4.11); on the
      uscz setup at 0.71 the new weights make a tenth of the old weights' crossings, 1 to
      3 slower than the corner movies'. That gap is the full steps, which stay (the sixth
      point). The share of the search's work and `dr-final`'s shots are observations
      with nothing to do. One decision is left for the day the uscz setup comes back:
      its `dr-final` window at 0.67 to 0.69 with the new weights, or the old weights.
- [x] **4.13 A BitFS resource: the pyramid corner of the game reimplemented from the decomp.**
      Opened 2026-10-11 on the maintainer's word: a resource that runs only what the
      squish-cancel search needs of the game (Mario's physics, the lava, the two tilting
      pyramids, the track platform), so that the stages can run on it or on `LibSm64`,
      the one for the search and the other to compare and to check. Decided the same day:
      **same structs, same symbols.** The resource owns the decomp's own types from
      `sm64/` (`MarioState`, `Object` with its `rawData`, `Surface`, `Camera`) and serves
      the symbols the scripts already read, `gMarioStates`, `gObjectPool` with the same
      slots (84, 83, 85, 27, Mario's 89), `gCamera`, the `bhv*` sentinels; so
      `(MarioState*)ReadState("gMarioStates")` is the same line on either resource,
      `VerifyLayout` and `BitFsExpectedObjects` run on it unchanged, and hard rule 2 holds
      by construction. Not the shape of `PyramidUpdate`, whose `PyramidUpdateMem` is a
      parallel model (its own `Sm64MarioState` and `Sm64Surface`, and an empty
      `UpdateMario`), which is why every user of it converts through
      `ExportSave<PyramidUpdateMem>` and no `LibSm64` script can run on it.
      Why (docs/performance.md): in `fixed` mode a frame advance is 14.9 us, a save 42.7
      and a load 41.2 (Tier B); the game is 62% of the measured run's CPU and loads 13%,
      and 95% of the frame advances replay known inputs because saves are rationed by
      their cost. A state of ten to fifteen kilobytes (one `MarioState`, the modelled
      objects, the camera, the transformed dynamic surfaces) makes a save or load a memcpy,
      about a hundred times cheaper, and a frame Mario's quarter steps over the cell's
      surfaces plus the pyramid loop, five to ten times cheaper; and with saves that cheap
      the agnostic cost model saves nearly everywhere, so most of the replay share goes,
      the gain no change to the DLL path reaches (ARCHITECTURE.md, "Resource and
      savestates": the ratio of a load to an advance is what decides which algorithms are
      affordable). Expected: five to ten times on the throughput runs, about two on the
      deterministic run, whose CPU is 56% outside the resource already (the ticket queue,
      3.15); the per-frame framework cost on the mock is 0.2 us
      (`BM_Script_ExecuteAdhoc_OneFrame`) and is not the limit. Kilobyte states also reopen
      4.3's per-block savestate cache, closed on gigabytes.
      What the stages read of the game, measured in the ending, dr and approach scripts
      (2026-10-11), and so what the port must carry beyond the pyramid loop (bit-exact
      already, 3.3): the actions walking, turning around and finishing it, braking and its
      stop, decelerating, idle, dive, dive slide, the forward and backward rollouts,
      freefall and its landings, squished, and backward air knockback; the bully of slot 27
      (`oBullyPrevX/Y/Z`, `oBullyKBTimerAndMinionKOCounter`, `oIntangibleTimer`,
      `oInteractStatus`, `oAction`, `hitboxRadius`), so its behavior and Mario's collision
      with objects are not optional for the ending; ceilings and walls (the squish's
      steep-ceiling walk, the pushes at the edge), found in the game's cell order, since a
      tie takes the cell's first surface; Mario's animation table, since the turn's finish,
      the landing stops and the rollouts end on `is_anim_at_end`; the camera's yaw, which
      Mario's intended yaw adds: mode 14 (8 directions) at -16384 through the frames
      traced (3319 to 3330), a mode that turns only on a C press, which no BitFS script
      makes, so the resource holds the constant and refuses a C press; both pyramids (the
      `pyramid_-2866_*` movies are solutions on slot 83's); `gGlobalTimer` once. Imported
      from the DLL at construction, never written by hand: the static surfaces with their
      partition, the animation headers, the objects' collision data. The object set,
      settled the same day from `dllcheck --objects` through `scripts/dll_symbols.py` (89
      live objects at 3330): at the pyramids' height nothing but the two pyramids and, 725
      units from slot 84's home, a `bhvStaticObject` (one of 23, a model with no behavior
      and no collision); every other object is on the level's upper floor, 3,500 units and
      more above (the red coins, the amps, the flamethrowers, the sinking platforms, the
      other three small bullies at y 410 to 1,331), or across the lava (the track platform
      3,866 units away; slot 27's bully 4,694, at (2598, -2764, 465), which only the
      ending's probe brings to the pyramid). So the resource models Mario, the two pyramids
      and the bully the probe places, and the track platform only if a stage turns out to
      read it (one read today). The trace's RNG seed stays 0 over the frames traced, so no
      object seems to draw from it; the harness below says, rather than the assumption.
      The scripts: class templates on the resource with explicit instantiations at the
      bottom of their `.cpp` (`template class Scattershot_BitfsScEnding<LibSm64>;` and the
      other), so the header split and the compile times stay, and a stage picks its
      resource from `config.json`; `Script`, `TopLevelScript` and `ScattershotThread` are
      templates on the resource already, so the framework does not change. Two things do
      want rule 10's word before they are written: `ImportSave` of a `LibSm64Mem` state
      into the resource (the constructor-from-`Resource<Sm64Mem>` shape `PyramidUpdateMem`
      has), and what a state's surface pointers (`m->floor` into the resource's pool) do
      when a save crosses resources between threads. A consolidation falls out: the
      physics reimplemented twice (`tasfw-core/src/decomp` and `PyramidUpdate`, Phase 5's
      "One declared source") has this resource as its one home, and both retire into it.
      Two nets, the first built before the physics (2026-10-11): the parity harness,
      `test_libsm64_parity.cpp`, in the drift test's shape: two resources from the same
      state under the same inputs, and after every frame everything the search reads
      compared bit for bit (every value field of `gMarioStates`, Mario's object, his
      platform and the surfaces under, over and beside him, the corner's four objects with
      their transforms, the camera, the timer and the RNG seed; pointers as what they point
      at). The fuzz: segments of up to 150 frames from a save at the anchor, the stick on a
      random walk, B and the odd Z, never A or a C button, each segment ending on the frame
      Mario touches the lava, the search's own boundary; 6,000 frames in the suite (under a
      second), `TASFW_PARITY_FRAMES` for a long run. The game against a second copy of
      itself first, since the comparator must find nothing there: a million frames
      identical. Then the whole game against the cut one: a million frames identical in the
      corner (931,812 of them on the pyramid, 45,091 airborne, 17,827 of 18,667 segments
      ended in the lava), after a first run without the boundary found the whole game with
      a floor at -3058.7 where the cut had the lava at -3071, 132 frames into a segment:
      the boosts had carried Mario across the lava sea onto a sinking platform the cut
      unloads, 3,000 units from the corner, which is why the boundary is where it is. A
      port is one decomp function at a time, its fields turned on in the diff as it lands,
      and a mismatch is a bug, never a rate (hard rule 1). The solution movies are the
      second input set since 2026-10-12: every movie the pipeline exported under
      `analysis/m64` (the fixer's dives and rollouts, the oscillations, the ending's
      leaves with their C-up) is played from the frame the movies leave the source, 3250,
      on the corner and on the game cut to the corner's objects, compared after every
      frame; 40 of them in a test run, all with `TASFW_PARITY_MOVIE_LIMIT` 0. (Since
      2026-12-07 the pipeline writes no movies, so a run adds none to that folder. The
      harness plays what is there, and movies made from the solutions database when they
      are put there; 4.44.) Since
      2026-11-24 the movies are sorted by the source movie each was made from, the tests'
      movie or the track movie beside it (4.28): a movie follows its own source longest,
      and the two sources part at the track platform, long before any stage's start. The
      track movie's are played without the platform among the objects, on the corner and
      on the cut game, because it moves there and the corner refuses that. The whole
      game is not the reference there because the way onto the pyramid passes a yellow
      coin (slot 23, on the pyramid's top; frame 3277 of the fixer's movies) that the
      corner has not got and Mario never meets on it: it changes his coin count and
      heals him, nothing the search reads, and the first run found exactly that
      (`mario.numCoins: 2 vs 1`). Against the cut: all 86,441 movies to their end with
      no difference, 16,810,738 frames, 13,881,459 of them on the pyramid, in 8 minutes.
      That the coin is all the whole game adds along those paths is its own case: the
      whole game with that coin unloaded against the cut game, everything compared (the
      camera, the particles and the other objects' effects on Mario included), the same
      86,441 movies and 16,810,738 frames with no difference. So the corner differs from
      the whole game along the solutions in the coin count and the heal, and in nothing
      else. The second net: every solution found on the
      resource is replayed on the DLL before it is exported, a few hundred frames each, so
      the resource can miss a solution and never invent one. Floating point: contraction off on every compiler (clang's default is
      on), under the flags the pyramid's bit-exact port already runs on.
      Measured first, before any physics (2026-10-11, `dllcheck --keep-objects`, the
      neutral-input frame at 3330 of the JP movie, 2,000 frames timed and the pages
      written the median of 30, `fixed` mode on tyler-desktop; docs/libsm64.md): all 89
      objects, 15.5 us and 52 pages a frame; every object but 84, 83, 85, 27 and Mario
      deactivated the way `obj_mark_for_deletion` does it and unloaded by the next frame,
      6.3 us and 17 pages; the pyramid and Mario alone 5.5 us and 14, each of the other
      three about 0.3 us. So the rest of the level is 60% of the frame, and the floor the
      resource has to beat on an advance is the 5.5 us of the game loop, Mario and one
      pyramid with its collision reload, against which its saves are the hundredfold and
      its advances two to five times. The same cut is a 2.4x on every advance of the DLL
      path for a write before the start save, which keeps hard rule 1's function of (start
      save, inputs) and replays; whether the search's outcome survives it was the harness's
      first question, answered for the corner (a million frames identical, below); the
      pipeline's use of it, a write into the game before the start save, is a rule 1
      question for the maintainer, open. Then the resource's own Tier B row. Port order, by what the
      ending exercises: surface collision, the ground and air steps, the actions, the
      interactions (lava, bully), the bully, the track platform last (one read, slot 85
      at -5744). The dr stage needs the first half and benefits first.
      The resource's skeleton, 2026-10-11: `BitfsCorner` (`tasfw-resources/inc/BitfsCorner.hpp`;
      the name is the maintainer's to change), three parts. `BitfsCornerLevel` is the level
      as data, read once from the running game at a frame inside it and shared by every
      resource in the process, so a run loads the game once rather than a copy per thread:
      the static surfaces with their partition node for node in the game's cell order (a
      tie between floors goes to the first in a cell's list, so the order is physics), the
      four behaviors' scripts to their loop's end, the three surface objects' collision
      data. `BitfsCornerMem` is a state, 41,504 bytes: Mario, the five objects by their
      game slots, the sixteen object list heads, the camera, the controller, the timer,
      the RNG seed, the time stop, the dynamic surfaces with their nodes and partition
      (112 and 300 at 3330, every surface object in Mario's tangible range, modelled or
      not; 160 and 640 is the room), the frame and the next inputs; a state records the
      addresses its pointers were valid at and a load elsewhere relocates them, which is
      how a state crosses threads and how one converts from the game
      (`BitfsCornerMem(game, level)`, the shape `ExportSave<Sm64Mem>(level)` takes).
      `BitfsCorner` owns the live globals and a full 240-slot pool on the heap, serves the
      scripts' symbols from them (`gMarioState` and the other pointer-to-pointer symbols
      as the game has them, the behaviors by name as the identity an object's `behavior`
      carries), refuses any other name, and `advance` refuses until the frame is ported.
      `test_bitfs_corner.cpp` checks the level against the game's own counts (1,215 static
      surfaces, 3,649 nodes, 377 non-empty lists identical), the imported state against
      Mario and the pyramid in the game, a save and a load, and a state moved to a second
      resource with every pointer landed in its memory. Two new copied headers carry it,
      `sm64/SurfaceLoad.hpp` and `sm64/Controller.hpp`, pinned like the rest
      (docs/decomp.md); the structs they add, `SurfaceNode` and `Controller`, are read out
      of the game and are in the layout table `test_sm64_layout.cpp` checks since
      2026-10-12, with the camera's four (`PlayerCameraState` and the C-up mode's three):
      13 structs, 851 fields, and `scripts/dll_layout.py` sizes a struct the game only
      embeds from its embedding, or checks its fields alone (docs/libsm64.md, "Struct
      layouts"). Found on the way and owed by the frame's port: the game nulls an
      object's `throwMatrix` in its geo pass after drawing it (`geo_process_object`), and
      that pass is where an animation's frame advances, so a frame boundary has the
      matrix null and the corner's frame has to run that part of the pass for its objects
      (the pyramid's behavior sets the matrix again before its collision loads); and
      `gObjectListArray` has sixteen heads of which the game initializes `NUM_OBJ_LISTS`,
      13, the rest null.
      The frame, ported 2026-10-11 (the maintainer's go on the shape the same day): the
      decomp's files for it (surface_load and surface_collision, math_util,
      behavior_script's `cur_obj_update` with the four commands the corner's loops use,
      object_helpers and obj_behaviors as far as the bully reaches, object_list_processor's
      update order, platform_displacement, object_collision, interaction's path to the
      lava, the death barrier and the bully, mario and mario_step with the stationary,
      moving, airborne, object and automatic action files whole and `act_squished` of the
      cutscene one, the pyramid's and the bully's behaviors, game_init's
      `adjust_analog_stick`, graph_node's animation frame and rendering_graph_node's
      animation step) copied at Refresh 13 into `tasfw-resources/src/bitfs-corner/decomp/`
      and included into the body of one class, `BitfsCornerGame`, whose base is the
      state's globals under the decomp's names and whose other members are the pool, the
      level and the transients: 45 copies, each pinned with its residual
      (scripts/decomp_pin.json; docs/decomp.md, "The BitFS corner's copies"). The four
      objects (the two pyramids, the track platform and the bully) are each optional and
      off unless asked for (the maintainer, 2026-10-11: `BitfsCornerObjects`, the state
      import's parameter, so `ExportSave<Sm64Mem>(level, objects)` names what a run
      has; the default is Mario alone); an object left out has an empty slot, its surfaces
      are gone after the first frame, and a pointer the game had to it is null. The track
      platform's path (40 waypoints) is the level's, read from the object's start waypoint
      and re-pointed at import like the collision data; its init native, which chose path
      and collision from the game's tables, is a refusal. Its moving was a refusal too,
      because the game's code for it can spawn track balls. Since 2026-12-06 the corner
      moves the platform, and only that spawn is a refusal, which BitFS's platform never
      reaches (4.28). What a copy reaches that the
      corner has not got is a refusal (a spawn, a warp, a camera mode, a cutscene action, a
      behavior command or interaction type outside the four and the one the corner's
      scripts use); sound, the scene graph and the debug text are no-ops. Settled on the
      way: a CALL_NATIVE resolves by its position in the script it is run from, since the
      game exports not every native (`bhv_mario_update` is not one) and the scripts'
      definitions in `data/behavior_data.c` name them in order; an object's behavior stack
      is relocated with its command pointer (END_LOOP pops it); `AVOID_UB` is defined for
      the copies, which is the game's build's own choice and which makes sm64.h's
      `GET_HIGH_S16_OF_32` the shift rather than the big-endian pointer trick, the one
      wrong-half read that cost an afternoon; Mario's animations are the level's, all 209
      resolved once, and the one load in `set_mario_animation` is a pointer; a pointer to an
      object outside the model (Mario's `interactObj`, the coins he took) is compared as
      absent; and the particles are not modelled, so `oActiveParticleFlags` is not compared.
      Measured by the harness, 2026-10-11, the corner with all four objects against the
      game from the anchor: under neutral inputs 1,000,000 frames identical; under the fuzz
      1,000,000 frames identical (931,812 on the pyramid, 45,091 airborne, 17,827 of 18,667
      segments ended in the lava: standing, walking, turning, braking, the dive and the
      rollouts, freefall and the landings, the lava touch), on MSVC and on clang-cl; and
      the corner with the pyramid alone against the game cut to the pyramid, 1,000,000
      fuzz frames identical (against the whole game they diverge where the boosts carry
      Mario to the other pyramid, which is the option doing what it says). The bully's
      interaction, the same day: the harness places it on both sides at every segment's
      start the way the ending's probe does (`PlaceBullyAtRandom`: 40 to 200 units from
      Mario, up to a quarter turn off his facing, at up to the probe's speed, pushing or
      chasing), and the bully's death, which spawns smoke and a coin the corner refuses,
      ends the segment rather than the run (`Options::refusalEndsSegment`, the one refusal
      accepted by design, since the search reads the probe's frame and never the death).
      Under neutral inputs 1,000,000 frames identical (26,198 segments, 3,609 ended by the
      death), under the fuzz 1,000,000 identical (43,383 segments, 2,768 by the death):
      the push, the knockback, the chase, Mario's attacks on it. The track platform
      stands 3,866 units away through all of it; its behavior runs, and its moving (which
      Mario riding it would start) was a refusal then, one the search never met (the
      corner moves it since 2026-12-06, 4.28). Tier B, the same
      evening: `^BM_BitfsCorner_` and `^BM_BitfsCornerScaling` in `bench_libsm64.cpp`
      (docs/performance.md, "Tier B"), the game's rows on a corner imported from the game
      at the rows' anchor, the frame-advance rows in the 193-frame window before Mario's
      death there (the game's row plays through the death and the level's reload;
      `windowFrames`, exact). Measured (MSVC, tyler-desktop): a frame 1.82 us against the
      game's 14.5 to 15, a save 1.9 against 42.7, a load 0.68 against 41.2, `addr` 7.7 ns
      against 12.5, the state 41,784 bytes; the frame scales 99% to 8 threads and 77% at
      16, the save 82 / 76 / 41 / 8%. The save's cost and its scaling are the state's
      shape: the slot manager's pool moves a state into a map node per save and back per
      erase, which `LibSm64Mem`, its buffers behind pointers, pays as a swap and the
      corner's flat 41 KB state as a copy each way plus a 41 KB node, three copies and an
      allocation per save where a load is one copy, so sixteen threads meet in the process
      heap. The maintainer's rule and decision (2026-10-11): a state is copied when it is
      saved to or loaded from a resource and never inside the framework, so the slot
      manager, not the corner, changed: it pools the map's own nodes (`std::map::extract`),
      a save into a recycled slot is that one copy and no allocation, and no state type has
      to know about it (`test_slots.cpp`, "A recycled state is the same object"). Found on
      the way: `addr`
      compared through a `std::string`, an allocation for every behavior name a script
      asks for (a `std::string_view` now). The suite against the 2026-09-15 baseline: no
      count, allocation or efficiency regression, Tier D unchanged, the corner rows NEW;
      four Tier A rows read +11 to +16% against that reference and the same against a
      build of HEAD itself, a shift in the merged history, not here
      (docs/performance-changelog.md). The two families' baselines were added to both
      compilers' directories by a filtered `-SaveBaseline`, which adds or replaces just
      the run's families and leaves the other families and the reference binaries alone
      (`perf_compare.py baseline --add`, written for this on the maintainer's ask, since a
      whole save would have re-measured thirteen families and replaced the reference for
      two new files); the corner rows gate absolute until the next whole save. The slot
      manager change, measured the same evening (docs/performance-changelog.md): the
      corner's save 1.9 to 0.7 us, its load's cost, and 0.7 us at sixteen threads where it
      was 19.6 (efficiency 10 to 94%); one allocation fewer per save on every resource;
      the slot manager's own rows 6 to 19% faster; Tier D's counts unchanged.
      How a script runs on either resource, decided 2026-10-12 after the template form
      was shown and found ugly (every child-script call `this->template Modify<X<TResource>>`
      on Clang and GCC): the two resources are kinds of one, `Sm64Resource`, an abstract
      class over `Resource<Sm64Mem>` that adds nothing, and `Sm64Mem` is the one state type
      they share, holding either's savestate (the corner's behind a pointer, so a game
      slot's node stays small) or nothing until a save fills it, and refusing to hand one
      resource the other's; a script is `Script<Sm64Resource>` and pays nothing per frame
      for not knowing which it has, the operations it reaches being `Resource`'s virtuals
      already. Done the same day in tasfw-resources alone (`Sm64Resource.hpp`, `Sm64Mem.hpp`,
      the state types in `LibSm64Mem.hpp` and `BitfsCornerMem.hpp`), no framework file
      touched, the suite's table in docs/performance-changelog.md: every steady-state row
      and Tier D within noise, one allocation more per fresh corner slot (the block behind
      the pointer, which the pool then recycles). The scripts' one-line change to
      `Script<Sm64Resource>` is done (every script in tasfw-scripts and the pipeline's, the
      two test scripts on the game, the examples in docs/tasing.md; `VerifyLayout` keeps
      the DLL's header for `LibSm64ObjectPoolCapacity`; the frozen perf workloads stay
      `Script<LibSm64>`, which is still valid): built and tested on both compilers, the
      dry run passing, Tier D within 1% of the reference with every count unchanged
      (docs/performance-changelog.md). Until the resource switch, `StageContext` still
      holds the `LibSm64` vector and the scattershot stages hand the builder
      `static_cast<Sm64Resource*>` pointers into it. The pipeline's switch, the same day:
      a stage's `"resource"` (`game` or `corner`, with `"objects"` and `"lead"`; README.md,
      "Configuration"), `StageContext` holding `Sm64Resource*` per thread and the game
      beside them, the corners imported by a script (`CornerImport`, `ExportSave` of the
      level and of a state) `lead` frames before the start frame, and every corner
      solution replayed on the game and on a corner (`ReplayProbe`, `VerifyOnGame`) before
      it counts. The deterministic Tier D stage on the corner
      (`perf/tierd-deterministic-corner.json`, the row `TierD_DeterministicCorner`) is the
      game's search bit for bit: 52 solutions in 600 shots, 111,860 blocks, 524,380
      scripts, every solution's inputs and metrics identical, all 52 reproduced on the
      game, in 18.4 s against 94.6 (docs/performance.md, "Tier D"). Found on the way: the
      framework's stack overflow on a frame before the start save (4.17), and that the
      ending's C-up leave presses a C button, which the corner refuses because its camera
      is held: an exact C-up needs the camera's first-person mode from camera.c (the
      `CAM_MOVE_C_UP_MODE` flag that sets Mario's `INPUT_FIRST_PERSON`, the mode's entry
      and exit, and the yaw his stick is read against while it lasts; the ending's random
      button draw weights C-up 0.1 as well, so the move cannot be left out by config), the
      corner's next port (the maintainer's decision, 2026-10-12: port it). And that a
      death ended a corner script where the game plays on: the ARE fixer's dive trials
      reached the lava, Mario died, the game plays 48 frames of death and reloads the
      level, and the corner refused the warp (`level_trigger_warp`), which ended the
      whole fixer rather than the one trial. The maintainer's rule (2026-10-12): any
      death action simply fails validation, and the reload is never reached, on either
      resource; `MarioDeath::IsDying` (tasfw-scripts/inc/MarioDeath.hpp: a lava boost,
      health below a segment, a death action, no floor) fails the three searches' state
      validation and the fixer's trials at the first dying frame, and the corner's
      refusal at the warp stays as the backstop a script must never reach. With it the
      fixer runs on the corner: the same hand-over as on the game to the float, in 0.3 s
      against 1.8, and a quarter fewer frames on both (docs/performance-changelog.md); a
      short dr pass reproduces 1,000 of 1,000 solutions on the game. The camera's C-up
      mode followed the same day: `decomp/camera.inc`, the game's own text for the mode
      (its entry on a C-up press in the 8-direction mode, the zoom in, Mario's head on
      the stick, the exit on A, B or another C button, and `set_camera_mode` for his
      first-person action), the rest of the camera held as before (Lakitu's flight and
      the other modes are not modelled; C-left, C-right and C-down, which would turn or
      zoom it, stay refusals), the mode's four statics in the state and read out of the
      game at the import (the DLL exports them), its three structs in `sm64/Camera.hpp`
      beside `Camera` and in the layout table. The harness's fuzz presses C-up one frame
      in fifty and compares `gCameraMovementFlags`: exact over a million frames in each
      of the five corner cases, the camera's yaw never turned by it (the 8-direction
      mode's yaw holds through C-up, since the game runs no Lakitu transition on the way
      in or out of it from that mode). The pause followed (4.22), the same harness exact
      with it. The ending stage runs on the corner: deterministic,
      seed 6, 300 shots from the dr solutions, 20,253 blocks and 118,508 scripts on the
      corner and on the game alike (no solution at that length on either; the game found
      3 in 8,000 on 2026-10-11), 1.3 s against 5.8 (docs/performance-changelog.md). Found
      on the way: with the CSV off, a stage whose `ForceAddToCsv` says yes writes to a
      file that was never opened (4.18). The solution movies followed the same day (above,
      with the harness), and then the last condition, `PyramidUpdate` and
      `tasfw-core/src/decomp` gone (the maintainer's word, 2026-10-12: the stand-in is
      deprecated, what it was made for the corner now does, and the calculation belongs in
      the same script hierarchy). `GetMinimumDownhillWalkingAngle` is one script on
      `Sm64Resource` now: a frame of its own, reverted with it, after which it reads the
      normal of the floor under Mario (the surface objects update before the player in a
      frame, so that normal is the one his next step walks on whatever the frame's
      inputs); its 14 callers, the frozen Tier C copies among them, run it as
      `Test<GetMinimumDownhillWalkingAngle>`. Its first version kept the `Surface*` of
      Mario's floor across the frame and read the normal there, and the dr stage's
      second oscillation then failed in six runs of seven (the maintainer, 2026-10-12:
      the first oscillation used to always succeed). The cause, traced on a deterministic
      run: the game rebuilds its surface pool every frame, and the pyramid's six surfaces
      move down six slots whenever the other pyramid's collision unloads, at 1000 units
      from Mario, which is right where the oscillations turn around; the kept pointer then
      points at a slot nothing reloaded, still holding the old normal, so the script answered
      the tilt before the step where the stand-in had answered the tilt after it (169 of
      196 stale answers in 1,000 shots; 6 more were Mario crossing to the top face's other
      triangle, 21 the surface's own rounding). The script now reads Mario's floor again
      after the frame (docs/tasing.md, "Pitfalls": a `Surface*` is good for one frame);
      on seed 6 the dr stage reaches the same passes as it did on the stand-in, 1,000
      solutions at the second oscillation where the kept pointer gave none
      (docs/performance-changelog.md). With that the three files
      of `tasfw-core/src/decomp` and their headers, the stand-in's three files, its drift
      test and the `DownhillAngle_PyramidUpdate` row were removed; the dr metric's 0.01 step is
      its own helper; `test_libsm64_downhill.cpp` runs Mario from the anchor's rest until
      the normal is moving, then checks the script's frame is reverted, its angle is
      Mario's floor read after that frame and nearer the normal after the tilt than
      before it, and the game and the corner answer alike.
      The dr stage, deterministic, 150 shots from the fixer's solutions, before and after:
      the same 1,000 solutions, 3,385 blocks and 20,981 scripts on the corner and on the
      game, the corner's frame advances 139,675 to 139,696, the game's 89,747 to 89,659
      (docs/performance-changelog.md). The whole dr stage on seed 6, deterministic, is
      the same search to the block on either resource and takes 84.3 s on the corner to
      438.6 s on the game, about five times faster in every pass; a Debug build hides
      that, since the corner's frame is this repository's own code (README.md, "Running
      the pipeline"). Every condition below is met.
      Done when: the harness is exact over its fuzz and the solution corpus; every stage
      runs on either resource from the config; a Tier D run on the resource reports its
      delta table and work counts beside `LibSm64`'s; every solution the resource finds
      reproduces on the DLL; `PyramidUpdate` and `tasfw-core/src/decomp` are gone.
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
- [ ] **4.18 A forced CSV row is written with the CSV off.** Found 2026-10-12 running the
      ending stage with `csvSamplePeriod` 0 (the scratch configs of 4.13; the committed
      config samples every tenth block, so it never showed). `ScattershotThread::AddCsvRow`
      runs the stage's `ForceAddToCsv` whether or not the CSV was opened (`OpenCsv`
      returns at once when the period is 0), so a stage that forces rows, the ending for
      its departures, writes each one to a stream that was never opened, prints "Error
      writing to CSV row -1: 6" and "Retrying CSV row -1" per forced row (40 of them in a
      300-shot run, on the game and on the corner alike) and goes on. The search is
      unharmed; the frames the forced check spends are wasted. Fix: `AddCsvRow` returns
      before the forced check when `CsvEnabled` is false, a bug fix behind an unchanged
      interface in tasfw-scattershot; the frame-advance and script counts of a run with
      the CSV off go down by the forced checks (the Tier D workloads force nothing, their
      counts stay), with the suite's delta table (rule 8) and a case in
      `test_scattershot_mock.cpp` whose thread forces a row with the CSV off.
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
      on, where the `PyramidUpdate` stand-in answered 6 to 30 angle units off it. The
      every-corner case of `bitfs-turn --test` finds fewer first-oscillation solutions
      within its 2,000 shots with the exact answer than with the stand-in's (768, 530,
      1,000 and 772 against 1,000, 680, 1,000 and 1,000 in corners 1 to 4, at the cap of
      1,000; both pass the case's bar of 200), and the seed-6 dr stage reaches its first
      oscillation in 1,975 shots against the stand-in's 1,269. The oscillation scripts
      compare Mario's facing with the look-ahead's `angleFacing` to the unit
      (`BitFsPyramidOscillation_RunDownhill.cpp`) and round it to a HAU, so an answer on
      the exact boundary of the downhill range may be a worse search target than one a
      little inside it. Done when: the yields are measured with a margin inside the range
      (and with the pyramid's own normal after the frame, the other exact reading) on the
      same seeds, and the better rule is in the script with its numbers in
      docs/performance-changelog.md, or the exact answer is kept with the reason written
      down. Measured 2026-10-13 with the facing 64 units inside the range
      (`DownhillMargin`, added for the ending's run, 4.11): the every-corner case finds
      1,000, 478, 749 and 804 in corners 1 to 4, against the exact edge's 768, 530, 1,000
      and 772, a difference within one run's spread. Still to measure: the seed-6 dr stage
      with the margin, and the pyramid's own normal after the frame.
      Found 2026-11-21: the every-corner case fails one check, and has since #110
      (065470c). It finds 271, 142, 289 and 329 first-oscillation solutions in corners 1
      to 4, so corner 2 is under the case's bar of 200; every other check passes (61,514
      assertions, about 50 minutes). The code and config of 065470c give these four
      numbers, and so does #111's code on the same uscz setup, on MSVC and on clang-cl,
      so #111 did not change them. The last yields recorded before were 352, 250, 352 and
      436 on 2026-10-19 (4.12). A change made between that measurement and #110's merge
      lowered them; which one is not established. Still to do: find it (the case is
      deterministic, so a build on each side of a change settles it), then either restore
      the yield or set the bar from what the first oscillation has to hand on.
      Measured 2026-11-24 on the code with 4.26's, 4.27's and 4.28's changes: 253, 174,
      292 and 265 in corners 1 to 4, so corner 2 is still under the bar. The track
      platform rule of 4.28 is not what moved them: with it on and with it off
      (`trackPlatformClearance` 50 and 0) the four numbers are the same.
      Found 2026-11-24 (4.28): the first oscillation has a deadline, the frames the
      axis its leg runs against has above `minAxis`, and the config's `legExitSpeed` of
      27.5 left most hand-overs too few of them. Of eleven hand-overs in corner 3, three
      gave a first oscillation at 27.5 (1 to 50 solutions in 20,000 shots) and eight
      none; at 17.5 all eleven do (180 to 1,000). This case runs at 17.5 already, so the
      deadline is not what holds its corner 2 under the bar. For comparison, a run of
      the same kind from the committed hand-over in corner 3 (one thread, deterministic,
      on the corner resource; 4.28's test case) finds 342 within 2,000 shots and 570
      within 4,000, and from four other hand-overs 150 to 724 within 2,000. In corner 1
      the leg finds 2 solutions, for the reason in 4.29.
      Measured 2026-11-24 on the track movie, which the config names since that day:
      149, 223, 284 and 264 in corners 1 to 4. There corner 1 is under the bar and
      corner 2 is over it. The numbers above are the pyramid movie's. The fixer hands
      over differently on the two movies in three corners, and the yield follows the
      hand-over. Corner 1: a normal of (0.2292, 0.3230) taken 5 frames after the rest on
      the track movie, against (0.2392, 0.3130) taken 6 after, where the leg found 2.
      Corner 2: z at -0.2830 against -0.3230. Corner 4: taken 6 frames after the rest,
      where the leg finds 2, against 5. Corner 3 has the same normal on both and gives
      284 and 292. Each corner runs the same passes on both movies. So the hand-over
      decides which corner is under the bar, not the corner itself, and the bar of 200
      within 2,000 shots is near what a hand-over of this kind gives.
      Measured 2026-12-07 on the committed config, with the fixer of 4.43: 12, 28, 14
      and 25 in corners 1 to 4, so every corner is under the bar (45 minutes). The
      config moved these, not the scripts. The case puts the measured setup over the
      config's, but that setup does not name the fixer's tilt floor (`minXzSum` of the
      `are-fix` stage), so the case takes the config's. The floor was 0.5 when the
      numbers above were measured. It has been 0.63 since 2026-12-01 (the maintainer's
      setting). The hand-overs are then at a tilt of 0.652 in corners 1, 2 and 4 and
      0.672 in corner 3, where they were near 0.55, and the first oscillation finds
      fewer the higher the hand-over's tilt (README.md, "The first oscillation's
      deadline"). With the floor put back to 0.5 on a scratch config, corner 1 gave
      261 from a hand-over at 0.532, where it gave 12; the run was stopped there, and
      corners 2 to 4 were not run. The fixer before 4.43 did not finish the case on
      the committed config at all: it gave 1 in corner 1 and no hand-over in corner 2,
      where the case stops. Still to do, besides the above: run corners 2 to 4 with
      the floor at 0.5, and then either name the floor in the measured setup
      (`MeasuredFixerSetup` in `Tests.cpp`), so that the case holds whatever floor the
      config carries, as its comment says it does, or let the bar follow the floor.
- [x] **4.21 The dr stage's rewind under mixed tilts.** Done 2026-10-12, the maintainer's
      decision ("not a bad idea, and it should be minXzSum"): eligibility is the
      solution's (the exit tilt `minXzSum` and the step parity), the direction the pass's;
      every pass writes its whole pool beside its pass file
      (`<stage>.oscillation<n>.pool.json`), and a pass that finds nothing hands on every
      solution meeting the exit rules from every earlier right-direction pass's pool,
      instead of the carried roots of the nearest such pass (README.md, "Configuration").
      The rules are the rewinding run's, applied when it rewinds, so a run resumed at a
      later oscillation under other rules reads the pool files right; a pass file without
      a pool file, from a run before this, is filtered as before. The record of the
      problem: the rewind (`Stages.cpp`, the maintainer's rule of 2026-10-06) handed the
      ending the roots of the nearest earlier
      pass whose crossing heads the right way, keeping only those at the exit tilt
      (`minXzSum`, 0.69) with the step parity. The carried sets are mixed from the second
      oscillation on (lineages climb from the rest's 0.53 at different rates, and the
      hand-over keeps the ten fastest whatever their tilt), so a pass that fails right
      after its lineage reached the regime has nothing behind it at the exit tilt and the
      run ends with no solutions (the maintainer saw one end at a failed fourth
      oscillation, 2026-10-12; in the 16:46 run that day the rewind handed on 99 of
      oscillation 3's 100 roots at 0.69). Eligible roots in a pass the rewind skips, or
      in the part of a pool the hand-over dropped, were lost. The maintainer's view: the
      behavior is hard to define while a set mixes regime and sub-regime tilts; the
      definition above keeps the two apart, and the exit tilt stays `minXzSum`, the
      ending's requirement, not the regime's floor.

- [x] **4.22 The corner resource and the pause.** Done 2026-10-12, the maintainer's word
      ("fix the pause as well"). The problem: `BitfsCornerGame::Frame` ran the level on
      every frame whatever the buttons, so a pause did nothing on the corner, where in the
      game START enters the pause after that frame's update and the next three frames
      update neither the level nor the camera (the pause menu opens, takes the START or
      A that closes it, and returns to play; the controller is read, the scene behind the
      menu is still drawn, so animations advance, and the global timer runs on). The
      pause-buffered dive recover (`pauseBuffer`, the example movies' recipe) is made of
      those frozen frames: on the corner they were three frames of the dive slide uphill,
      44 down to 27 of speed, and no rollout landed, where the game landed 7 of 18 dives
      in 8,000 shots. Built: the play mode and the pause menu's state in
      `BitfsCornerMem::Globals` (`sCurrPlayMode`, `sTransitionTimer`, `gPauseScreenMode`,
      `gMenuMode`, `gDialogBoxState`, `gDialogLineNum`, the cursor's hold-key pair);
      level_update.c's pause entry and `play_mode_paused` as members of
      `BitfsCornerGame` (the menu's exit from the course, a warp, is a refusal, as is a
      transition timer still running); ingame_menu.c's pause menu as a pinned copy
      (`decomp/ingame_menu.inc` with `ingame_menu.h`: the menu's state machine, its
      cursor with the stick, the course's menu; the camera options on the cursor's third
      line, which pick a camera selection the corner has not got, a refusal); the menu's
      render after the geo pass, as `render_game` orders it; the pause screen's zoom of
      the drawn camera left out (it moves the scene graph's camera, not the game's). The
      import reads the play mode and the menu from a build that exports them, normal play
      otherwise. The parity harness's fuzz presses a pause one frame in fifty (START, then
      neutral, START, neutral, the stick neutral through them: a stick pushed on the
      menu's frame moves its cursor when Mario stands idle) and starts its generator
      fresh each segment, so a pause cut by a segment's end is not carried into the next
      (its closing press would open one): the corner is exact against the game over a
      million frames with 37,522 START presses, and with the bully on Mario with 36,728.
      The ending's dive recover then lands on the corner (4.11).
- [ ] **4.23 The replay check on the game runs on one copy of it.** Found 2026-10-13
      timing the dr stage's rewind, which the maintainer found slow next to the
      oscillation passes. Gathering the rewind's solutions is not the cost: 0.004 s for
      about 910 of them with the pools in memory, 0.23 s read back from the pool files.
      The cost is what follows every corner stage with many solutions. `VerifyOnGame`
      replays each one on the game and on a corner, one solution after another on one
      copy of each, and the game's replay takes 2.2 s for 912 solutions (about 210
      frames each at about 11 µs a frame), where the four oscillation passes before it
      took about 7 s together. The export used to replay them on the game a second time
      (3.0 s) and now replays them on the corner (1.2 s;
      docs/performance-changelog.md). Still to do: split the game's replay check across
      several copies of the game, which would take about 0.15 s with 16. An all-corner run
      loads one copy (`main.cpp`, `BuildResources`).
      Since 2026-12-04 a stage can turn the check off, `"replayOnGame": false` (the
      maintainer, for the time it takes), and the solutions database records which
      squish cancels were played on the game (`checkedOnGame`). The committed config
      leaves it on. On an ending that kept 100,000 squish cancels the check took
      668.4 s on one copy of the game and one corner, where the search took 352 s
      and the bully pushes after the check 11.3 s on 16 corners (4.31). The pushes
      were first worked out on a copy of the game for each thread, and those copies were
      measured for this item: on 16 threads the 15 extra copies took about 106 MB of
      memory, 7 MB each, and a small run started no slower with them (5.4 to 5.6 s,
      against 5.1 to 5.7 s with one copy). The pushes now run on the stage's own
      resources, so an all-corner run loads one copy again.
- [ ] **4.24 A row forced into the CSV while the CSV is off prints a write error.** Found
      2026-11-20 running the ending with `csvSamplePeriod` 0. A script can force a row
      into the CSV (`ForceAddToCsv`; the ending forces its departures, its catches and
      the dive recover's rows). With sampling at 0 no CSV is opened, but
      `ScattershotThread::AddCsvRow` still goes on to write the forced row, and prints
      "Error writing to CSV row -1" for each one: thousands of lines in a run of the
      ending. Nothing is lost, since there is no file. Still to do: return from
      `AddCsvRow` before the forced-row check when the CSV is off. That is a change in
      `tasfw-scattershot`, so it waits for the maintainer's go (hard rule 10). Until then
      the ending's tests ask for a CSV of the forced rows alone, a large
      `csvSamplePeriod`, in the test directory.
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
      4.12 when it closed. The maintainer, 2026-11-21: a turnaround must be uphill, so
      that it takes speed as fast as the game allows, which is 4.9 a frame while Mario
      faces uphill and 3.1 while he faces downhill. Measured then, in one-oscillation
      searches from the fourth example's crossings (4.12): from its seventh crossing, 7
      of 20 turnarounds lost 3.1 a frame on some or all of their frames and took 6 to 8
      frames where 5 would do; they made 1,003 of the 4,179 crossings. From its fifth,
      all 17 were uphill.
      Why the rule did not hold. A turnaround takes 4 of speed a frame. The slope takes
      about 0.9 more while Mario faces uphill and gives 0.9 back while he faces
      downhill. His facing is fixed while he slows, and the pyramid keeps tilting under
      him, so the downhill direction changes. A turnaround that began uphill can come
      to face downhill two or three frames in. Five of the seven did; the other two began
      after a frame that gained speed. The stage had a rule against the second kind
      only, and that rule almost never applied. The search checks a state only where a
      move ends. The turnaround's move plays the whole turnaround, and the rule read the one
      frame before the state it was checking, so it saw the frame a turnaround began
      from only when the move stopped after a single frame. The draw, the weighted
      choice of a state's next move, had two gaps as well. In the run phase
      (`RUN_DOWNHILL`, from a crossing until the speed first falls) its check read the
      frame before the last one. In the uphill-turn phase (`TURN_UPHILL`, from there to
      the turnaround) the turnaround was offered with no check, unless the run up the
      axis was on.
      What was built. The stage's metric script has a new field, `turnaroundUphill`.
      While Mario is in a turnaround it says whether the frame before the turnaround
      ran uphill and every frame he has slowed on since did too. Each frame works it out
      from the frame before, so the last frame of the turnaround's move carries the
      answer for all of them. The stage refuses a state in a turnaround where the field
      is false. The first oscillation stays free of the rule, as before (4.6). The
      targeted oscillation's move plays on past its turnaround, so it reads the field
      itself after the turnaround and refuses. The draw offers a later oscillation's
      turnaround only after a frame that ran uphill, in both phases and whatever the
      weights. The margin on the facing that this item had planned was not built. The
      rule reads what the game did on each frame, so there is no margin to guess. A
      margin in the draw would only spare the search the turnarounds the rule refuses,
      and those are few: 2.5 to 2.9% of the turnarounds the search plays with the
      committed weights.
      Measured on the searches of 2026-11-21, run again before and after: one
      oscillation from the example's fifth crossing (frame 4326) and from its seventh
      (4389), 2,000 shots, one thread, deterministic, on the game, the conservation
      check off. The binary before the change gave that day's numbers again exactly,
      the 7 of 20 included. With the committed weights (lead run 6, turnaround 2, run
      up the axis 12, face down slope 0.67, keep facing 0.4), seeds 6 to 8 together:
      before, 8 of the 113 turnarounds from the fifth crossing had a downhill frame and
      made 210 of the 2,297 crossings; from the seventh, 19 of 253 and 246 of 4,051.
      After, none of 101 and none of 247. The crossings that such a turnaround leads to
      are slow: 28.4 at best, where the uphill ones reach 29.8 to 31.1. What the search
      finds is the same within what seeds differ by: 166 solutions before and 173 after
      from the fifth crossing, 276 and 281 from the seventh. The fastest crossing that
      passes the rules is 29.91 before and 29.95 after from the fifth. From the seventh
      it is 31.06 and 29.94: the crossings over 31, in two of the three seeds before,
      came from turnarounds that were uphill throughout, so the rule would keep them,
      and the runs after did not find them. With the weights the stage had before the
      example movies' moves (lead run 18, probe run 4, uphill turn 1, turnaround 1,
      targeted oscillation 4), from the seventh crossing: 21 of 63 turnarounds had a
      downhill frame or began after one, and made 4,880 of 14,052 crossings; after,
      none of 44. Hardly anything from there passes the stage's rules either way: two
      crossings at 14 before, from a downhill turnaround, and none after. From the
      fifth crossing, where every turnaround was uphill before too, eleven seeds gave
      370 solutions before and 429 after. The first three seeds alone had said 143 and
      63. The crossings that pass come from two or three turnarounds in a run, and a
      seed's count ran from 22 to 737 before and from 0 to 621 after, so three seeds
      say nothing here. The stricter draw is part of the change for these weights; a
      build with the rule and the old draw gave 466, the same within that spread.
      Measured on the pipeline: the committed configuration, the `dr` and `dr-final`
      stages from the same fixer solution, 16 threads, not deterministic, four runs
      before and four after (seeds 6, 7, 8 and 6 again; docs/performance-changelog.md
      has the table). Every solution was replayed on the game and its last turnaround
      read frame by frame. Before, 629 of the 16,000 solutions of the `dr` stage's
      second to fifth oscillations came from a turnaround with a downhill frame, and
      216 of the 1,592 crossings the final oscillation found; 3 of the 400 hand-overs
      to the ending did. The maintainer's run of 2026-11-21 shows the same: 134 of
      4,000, 55 of 457, and 1 of its 100 hand-overs. After, none in any pass. The final
      oscillation finds as many crossings in its 200,000 shots: 385, 410, 385 and 412
      before, 353, 373, 374 and 454 after. The hand-overs are the same. The median
      crossing speed of the 100 is 33.0 to 33.2 before and 33.1 to 33.5 after; the
      fastest is 35.8 to 36.3 before and 35.7 to 36.5 after. The work is the same too.
      The final oscillation advanced 886 million frames on average before and 881
      million after, in 337 s and 346 s. The runs before took 324 to 346 s and the runs
      after 342 to 350 s, and two of the four pairs are half a second apart, so the 3%
      between the averages is within what runs of one binary differ by. The first
      oscillation is unchanged: the leg and the first oscillation's pass, run
      deterministically with the cost model off by both binaries, gave the same
      solutions, blocks, scripts, frame advances, saves and loads, and solution files
      that are byte for byte the same, in 125.1 s and 124.4 s.
      A case of `bitfs-turn --test` holds the rule ("a turnaround is uphill on every
      frame Mario slows on"): the stage's search from the example's seventh crossing
      with the weights before the example movies' moves, 100 shots, without the rule
      and with it. Without it, 22 of 158 crossings come from a turnaround with a frame
      that took under 4 of speed, and the metric marks every one of them. With it, none
      of 100 does. On every frame Mario slows on, the metric's reading of the slope
      agrees with the speed the frame took. Of the stage's rules the case keeps the
      death rule and this one, as the example's other case keeps the death rule, since
      the example's normal is off the 0.01 grid the others conserve. The stage's own
      check is what the pipeline runs above exercise.
      Not verified: GCC was not built locally (MSVC and clang-cl build clean with
      warnings as errors, and the framework's tests pass on both). The ending was not
      run: its count differs between 46 and 121 on one binary and the same hand-overs
      (4.11), and the hand-overs did not change. Of `bitfs-turn --test`, the three quick
      oscillation cases were run; the every-corner case (50 minutes) searches the leg
      and the first oscillation, which are unchanged, and was not run again. The perf
      suite was not run: none of its tiers runs this stage.
- [ ] **4.27 What the squish cancels cover.** Taken up 2026-11-23 on the maintainer's
      word: the ending is to reach a wide range of the states a squish cancel is possible
      from. That means Mario facing either way along the edge and every angle between,
      speeds from 0 to over 20, every unit square of the area beside the edge and most
      heights. Listing every one of them is 4.8's work, not this stage's. Runs of the
      same compute are also to give much the same result. This item measures what the
      ending covers, says why it is so little, and records what was built and what is
      left.

      **Reading what a run covers.** Each squish cancel now records Mario on the frame
      before the squish: his position, facing and vertical speed, and the same in the
      squish edge's own terms, which mean the same on every corner. `edgeFacing` is his
      facing from straight off the edge, positive turned away from the target corner.
      `edgeAlong` is his distance from the pyramid's home along the edge, positive away
      from that corner. `edgeOutside` is how far past the edge he is, and
      `heightAboveLava` his height. `scripts/ending_coverage.py` prints what a set of
      solution files covers of each. It stays a script of its own: the pipeline is not
      to print it (the maintainer, 2026-11-24: "I don't want to get too complex with
      our flowchart"). It also counts cells: one cell for each combination
      of the normal at the squish and of facing, speed, place along the edge and height,
      in steps of 10 degrees, 2, 10 and 8. Given several files it says what share of
      all their cells each file has, which is how alike the runs are.

      **What the committed ending covered** (the +z edge, uscx), over the 55 runs kept
      from 2026-11-22 and 23: 7,008 squish cancels, on several builds of the stage.
      Facing: from about 40 degrees on the corner's side of straight off the edge to 70
      on the other. None faced along the edge either way, and none faced the platform.
      Speed: up to 22.5, and exactly 0 twice. Four of the runs kept their CSV, so the
      place of their 531 squish cancels is known: 117 units along the edge, 104 of them
      reached; up to 6 units outside it; 27 to 74 above the lava, 34 of those 48 units
      reached. The runs are not alike: the four have 191 cells between them, and each
      has 42 to 88 of them, a quarter to a half.

      **Why so little: no frame to spare.** The side face under the squish edge must be
      steep on the frame of the squish (its normal's y above -0.5), and it loses
      steepness on every frame from the hand-over's crossing on. `framesToSpare`,
      recorded with each solution, is the number of frames after the squish's own on
      which the side would still have been steep. Of the 7,008 squish cancels, 6,967
      have 0: the squish came on the last frame the tilt allowed. The other 41 have 1.
      They all come from the day's fastest hand-overs (a crossing at 34.8 to 35.7, a
      probed run of 37.4 to 38.4, z at 0.498) by a leave at 17 to 26 of speed, the kind
      with the shortest fall. So a squish cancel is whatever gets Mario under the face
      soonest. A leave that takes two frames more, a quickturn to another facing, a
      slower fall: each fits only where something else gives its frames back. The
      dive recover is the approach that can (the maintainer, 2026-11-23): it reaches
      the edge sooner than a run that has to brake, and it stops within a frame of
      landing. "The dive recover on both edges" below has what it does with them.

      One brake solution, frame by frame, from the maintainer's run of 2026-11-23 (the
      fastest hand-over, crossing at frame 3575 at 35.7 with the normal (-0.167, -0.498)).
      One frame downhill. Five frames turning toward the edge, about 50 degrees at the
      walk's 2,048 a frame. Twelve frames up to the edge, uphill, from 31.4 to 26.7 of
      speed.
      Two frames of turnaround and the leave at 12, on frame 3596. Seven frames of fall,
      and the squish on frame 3603, 28 frames after the crossing. The side's normal y
      over those frames: -0.250 at the crossing, -0.411 at the leave, -0.496 on the
      squish's frame, -0.508 a frame later. A frame on the platform costs about 0.008 of
      it, a frame in the air 0.012. The other kinds take as long. A dive recover leaves
      21 to 24 frames after the crossing, three of them the pause's, on which nothing
      tilts, and is squished 8 frames after the leave. A run-off leaves after 22 or 23
      and is squished 6 later.

      The hand-overs cannot give much more. The pool's 72 crossings with z at 0.508
      are slower: a median probed run of 31.5, against 33.6 and 34.3 in the other two
      cells. The ending from them alone found 18 squish cancels, from crossings at 31.9
      to 32.9, each 30 frames after its crossing: the frame the tilt gained went to the
      slower run. The maintainer's southwest example is at
      the same limit: its side's normal y is -0.499 on the squish's frame and -0.511 a
      frame later.

      **The fall is not what limits it.** A check outside the game took 2,500 of one
      run's 695,000 departures and tried every stick sequence of the fall from each, in
      a copy of the air's arithmetic with the stage's catch test (the copy's catch test
      agrees with the stage's on all 355 of the run's catches). It found no catch from
      any of them. The run's own 355 catches are 1 in 2,000 departures, so a sample
      this size should hold one or two; what the check rules out is a large number of
      falls that better steering would have caught. The departures come too late, not
      the sticks. The search's table shows the same. 70% of a run's blocks are states in
      the air after the departure. For 40% of those, the tilt across the edge will be
      under 0.208, the least any squish cancel had, by the first frame the fall could be
      deep enough. Counted by the rule that refused them, most falls end because the
      tilt across the edge is used up, on their seventh to ninth frame.

      **The other edge has more.** The dr stage's own crossings, one oscillation before
      the final one, run the other way along the chord, toward corner 2, with the larger
      tilt on x: 0.427 to 0.527, at a tilt of 0.625. The same search from them, toward
      corner 2 with the z-aligned +x edge as the squish edge (uscz), found 4,380 and
      3,654 squish cancels in two runs of 500,000 shots, 473 and 438 seconds, every one
      replayed on the game. The committed ending finds 87 to 199. The second of the two
      runs was the config's stage `ending-uscz` as it stood on 2026-11-23, from these
      crossings. No stage starts from them any more ("The same route for both edges"
      below), so what follows is a measurement of those hand-overs. What its
      3,654 cover: facing from 23 degrees on the corner's side to 72 on the other;
      speed from -1.6 to 18.5, 49 at exactly 0 and 154 backward; every one of 99 units
      along the edge; 51 of 53 units of height; 8 normals at the squish, with x at 0.177
      to 0.207. The two runs have 822 cells between them, and each has 67% and 76% of
      them, where four runs of the committed ending have 175 between them and 28% to 49%
      each. Two things make the difference. The side under a z-aligned edge stays steep
      about a frame longer: the brake solution above, its two components swapped, would
      have the side's normal y at -0.492 a frame after its squish, where it has -0.508.
      And these crossings carry up to 0.527 across the edge. So many more hand-overs
      reach the edge in time, the slower leaves among them. They still have no frame to
      spare: 79 of the 3,654 have one. Only the hand-overs with 0.487 or more across
      the edge give anything, 27 of the stage's 1,000 in one run. The dive recover is
      not caught from these hand-overs at all: a run's CSV has 97,000 rows of its falls
      and no catch. The next part has why.

      **The dive recover on both edges** (2026-11-24). The maintainer's points of
      2026-11-23: the ending is to have the same logic for uscx and uscz, uscx being
      the harder of the two; and the dive recover that lands close to the edge is the
      approach with the most room for the precise kinds. It covers the distance fast
      and stops within a frame of landing, so a quickturn and a leave along the edge
      still fit. On the +z edge the dive recover gave a few squish cancels, on the +x
      edge none. Two settings were the cause. Both had been tuned on the +z edge, and
      both were found by counting where the rollouts land.

      The aim assumed too much tilt. The run and the dive aim at the catch window, the
      stretch of the squish edge that will stand at the right height when the squish
      comes. Where that stretch lies depends on the tilt along the edge at that time.
      The aim took that tilt to grow on every frame up to the fall. But a rollout flies
      above the band for about five frames, and on those the pyramid steps toward flat.
      Measured from the slide to the landing, the tilt along the edge fell from 0.304
      to 0.266 on the +z edge and from 0.286 to 0.243 on the +x edge, where the aim
      had it about 0.05 higher. So the recover landed where the edge would stand over
      150 at the catch, too high for a squish cancel: 49% of its landings on the +z
      edge, 75% on the +x edge. Now the aim counts the flight's frames as frames in
      the air (`RecoverFlightFrames`). And a steered rollout picks its landing by the
      height the edge will have there at the catch, drawn across the window, where it
      used to pick by a place along the edge.

      The dive came at a fixed distance. It was taken on the first frame within 230 of
      the squish edge. How far a dive and its rollout carry depends on the slope under
      them: about 215 on the +z edge, about 240 on the +x edge, where the top rises
      more gently toward the squish edge. On the +x edge every rollout from 230 flew
      past the edge: in 100,000 shots the model refused 77,293 dives for having no
      stick that lands on the top, and 439 were taken. Now the dive is taken on the
      first frame of the turned run from which the model lands a rollout in reach,
      tried from 300 of the edge in (`DrDiveFrom`).

      What the two changed on the +z edge, from the same hand-overs (the committed
      setup's, three cells mixed; 500,000 shots a run). The dive recover's squish
      cancels were 22, 85, 25, 16 and 30 in five runs before, from 6, 34, 14, 8 and 13
      lineages. After, they were 80, 112 and 43, from 32, 33 and 27. Landings where the
      edge stands at 150 or less at the catch went from 49% to between 83% and 94%.
      The whole count of a run stayed within what it differs by between runs: 121 in
      the last of them, 73 by the brake.

      On the +x edge the dive recover now lands, 16,060 landings in a run from the dr
      stage's crossings, and from those it is still never caught. Their tilt along the
      edge is too small: 0.098 to 0.138 at the crossing, 0.14 to 0.25 at the landing.
      Where the recover lands the edge stands 160 to 200 above the lava, and still 150
      to 170 when the squish would come, where a squish cancel allows 150 at most. Its
      falls fill the table as well: from the same hand-overs a run found 1,363 squish
      cancels in 330 cells with the dive drawn, and 4,523 in 578 cells with it off.

      **The same route for both edges** (2026-11-24). No script is specific to an
      edge: the oscillation script and the ending script serve both, and the corner
      and the edge are their arguments. That is how it is to stay (the maintainer,
      2026-11-24: ideally the same scripts for both axes). What differed was the route
      in the config. The ending off the +z edge
      starts from the final oscillation stage. The ending off the +x edge started from
      the dr stage's crossings, which are another kind of hand-over: a lower tilt,
      every cell, no ranking by the probed run. For a day the config gave it a final
      oscillation of its own, `dr-final-uscz` (taken out again, below): one more
      oscillation from the final oscillation stage's hand-overs, so that the last
      crossing ran toward corner 2 (`lastCrossingDirection` `near`). Every other
      setting was `dr-final`'s, the tilt and the one-cell rule among them, so its cell
      was `dr-final`'s with the two axes swapped, (-0.487, -0.177). A run found 85
      crossings in that cell in 200,000 shots and about two and a half minutes, at 18.2
      to 32.1 of speed, the probed run 19.6 to 39.4. `ending-uscz` took them. Two runs
      of it from those 85
      found 600 and 233 squish cancels, every one replayed on the game: 516 and 171 by
      the brake, 77 and 52 by the dive recover, from 32 and 21 lineages, and 7 and 10
      by a run-off. These are the first dive recover squish cancels off the +x edge.
      The two runs have 207 cells between them, and each has 74% and 49% of them.

      The ending from the dr stage's crossings is no longer a stage (the maintainer,
      2026-11-24: not necessary in the context of the sweep). It differed from
      `ending-uscz` only in its hand-overs: a tilt of 0.625 where the final
      oscillation's is 0.665, and up to 0.527 of it across the squish edge where the
      committed cell has 0.487. The tilt, and how it is split between the two axes,
      are what the sweep varies (4.6), one cell a run. What those hand-overs showed
      is useful for the sweep. More tilt across the squish edge is frames for the
      brake: a run from them found 4,523 squish cancels with the dive recover not
      drawn, and that run and a run of `ending-uscz` have 722 cells between them and
      share 10. A larger `minCrossingAxisDiff` in a final oscillation stage gives the
      same tilt across at the committed tilt: 0.38 gives the cell with 0.527 across
      and 0.138 along, where those crossings had 0.098 along with it. Whether
      crossings at such a difference come fast enough is for the sweep to show.

      **The two stages for the +x edge are out of the config** (2026-11-24). The
      maintainer, that day: the same scripts for uscx and uscz, an oscillation pipeline
      that works whichever edge is targeted, and no stage for the +x edge running after
      an ending that targets uscx. `dr-final-uscz` and `ending-uscz` were the same two
      scripts under other settings, placed after the uscx ending so that one run gave
      both edges. So the config ran stages for an edge it does not target. The config
      is four stages again. The other edge is the same four stages with four settings
      changed (README.md, "Targeting the other edge"): the oscillation stage ends its
      last pass far, the final oscillation stage near, and the ending names corner 2 and
      the z-aligned edge. Run that way (seed 6, the track movie, four minutes): 1,000
      oscillation solutions at the sixth oscillation; 145 final hand-overs in 50,000
      shots in the cell (-0.49, -0.18); and the ending's cap of 1,000 squish cancels in
      126,000 shots, all replayed on the game, 980 by the brake, 11 by the dive recover
      and 9 by a run-off. That is more than the two stages gave (87 hand-overs in
      200,000 shots, and 233 to 600 squish cancels in 500,000). The final oscillation
      there starts from the oscillation stage's 1,000 crossings, where `dr-final-uscz`
      started from the 100 that `dr-final` hands on.

      **The edge is one setting** (2026-11-24, the maintainer's go). The four settings
      had to agree, and two of them were directions named by corner: `"far"` was one
      fixed end of the chord in each corner, so it meant the squish edge's side for one
      edge and the other side for the other. Now `targetEdge` is stated once at the
      config's top level, `"x"` or `"z"`, as the corner's objects are. The oscillation
      stages call a crossing that runs toward the squish edge's corner `"far"` and take
      from the setting which end of the chord that is
      (`Scattershot_BitfsDr::SquishCornerCrossingAngle`, `FarCrossingAngle`). The ending
      takes its edge from the setting and its corner from the corner its input's
      oscillations ran in. The ending's own `targetEdge` and `targetQuadrant` are out of
      the config, and so is the dr stage's `firstCrossingDirection`, an optional check
      that would have had to change with the edge; the stage prints the first crossing's
      direction either way. A config without the setting behaves as before: the
      every-corner case of `bitfs-turn --test`, which sets the edge aside, gives the same
      counts pass for pass on the pyramid movie's config as before the change (253, 174,
      292 and 265 first oscillations; 4.20). Run both
      ways with that one line the only difference (seed 6, `dr-final` at 50,000 shots,
      every solution replayed on the game): for `"x"`, `dr` ended at its fifth
      oscillation toward corner 2, `dr-final` found 159 crossings in (-0.18, -0.49),
      and the ending found 56 squish cancels in its 500,000 shots; for `"z"`, `dr` ended at its sixth
      oscillation toward corner 4, `dr-final` found 137 crossings in (-0.49, -0.18),
      and the ending reached its cap of 1,000 squish cancels, five minutes in all.

      **The target normal is one setting too** (2026-12-01, the maintainer's ask). The
      fixer and both oscillation stages each named the same `targetNx` and `targetNz`.
      Now the two are stated once at the config's top level, as the edge is. A stage
      whose args name their own has those instead, so the perf suite's configs and the
      tests, which name them per stage, are unchanged. The ending does not read the top
      level's. Its own target is optional and means something else: it pins the normal
      on the squish frame, and without it a squish cancel at any normal on the
      hand-over's lattice counts, which is how the committed config runs it. Checked on
      the fixer stage alone, from a copy of the config with its output elsewhere: with
      the top level's target it solves on that target's lattice; with a target of its
      own it takes its own; with none in either place the config is refused, and the
      message names both places.

      **The tilt's floor below the rest is a setting** (2026-12-01, the maintainer's
      ask). An oscillation stage refused any tilt more than 0.05 below the rest's own,
      the tilt at the fixer's hand-over (4.6). That number is now `maxDropBelowRest` in
      `normalSpecs`, 0.05 when absent. The rule also changed: where `startXzSum` is
      lower than the rest's tilt less that number, the tilt may fall as far as
      `startXzSum`. The floor is the lower of the two
      (`Scattershot_BitfsDr::TiltFloor`, with a test). So a rest handed over well above
      the regime's floor no longer keeps the oscillations up at its own tilt. A config
      whose `startXzSum` is at or above the rest's tilt less 0.05 runs as before. One
      case of `bitfs-turn --test` sets `startXzSum` to 0, the leg's, and so has no floor
      below the rest any more. It passes. Its rewind check failed on a config whose
      fixer rests above the `dr` stage's exit ceiling (a rest at 0.675 over a ceiling of
      0.62), because the leg's solutions were then outside the exit window. The case now
      lifts that ceiling itself, as it already lowered the floor. The long cases, the
      first oscillation in every corner and from five hand-overs, were not run again.
      For some hours that evening the setting and `TiltFloor` were gone, while one
      rule held the tilt in every oscillation stage (4.35). They are back since
      2026-12-02 as part of the `dr` stage's floors.

      **Facing along the edge is at the limit.** The kind the maintainer's third
      example shows (4.11): after the recover's landing a quickturn, a walk from idle
      along the edge that leaves it in its own frame, and a dive in the air up the
      edge. The quickturn takes two frames more than a plain leave. The dive up the
      edge gives them back. The edge rises toward its high end, so the top rises over
      a Mario who moves up it, and he is deep enough for the squish sooner. In the
      example the edge rises 9 under him a frame, and the squish comes five frames
      after the leave.

      Counted on the +x edge from the `dr-final-uscz` hand-overs, where the dive
      recover has the most tilt left. Most of its landings have 0.29 to 0.32 across
      the edge. A leave from idle that faces 60 degrees or more from straight off, up
      the edge, comes four frames after the landing at the soonest, with 0.25 to 0.28
      across; a run's CSV has 1,150 of them. Their dives move 16 to 22 a frame up the
      edge, and the edge rises about 6 a frame under them, since the tilt along the
      edge is 0.26 to 0.29 after the recover's flight. After five frames in the air
      the top is mostly 50 to 70 above them, where a squish needs 78. A frame later
      most would be deep enough, with the tilt across then at 0.19 to 0.21, where the
      least any squish cancel had on this edge is 0.197. So only the earliest
      landings have this kind, and only on their last frame. No run has found one by
      the dive recover. One run found one by the brake: 22.8 of speed, facing 65
      degrees from straight off. Its tilt along the edge was 0.38, so the edge rose 8
      a frame under it.

      What gives the kind room is tilt along the squish edge at the hand-over. The
      third example crosses at a tilt of 0.717, with 0.495 across and 0.222 along.
      The committed final oscillation hands over at 0.665, with 0.487 across and
      0.177 along. On the +z edge the side loses steepness a frame sooner, so the
      kind is further off there.

      Two things were tried and taken out again (2026-11-24). `LEAVE_ALONG` was made
      to take the walk that leaves in its own frame and then, in two draws of three,
      to dive up the edge on the fall's first or second frame. A run of each ending
      found no squish cancel facing along the edge, and the dive recover's counts
      were the lowest of any run since the two fixes: 20 off the +x edge, against 77
      and 52, and 24 off the +z edge, against 80, 112 and 43. And a final oscillation
      toward corner 2 at a tilt of 0.695 to 0.715, one oscillation on from the 0.665
      hand-overs, found no crossing in its cell in 200,000 shots: the crossings it
      made were at tilts of 0.65 to 0.69, most of them at 0.65 to 0.67.

      **The slide to the edge: a dive held on its slide** (2026-11-24; the
      maintainer's idea, offered with his own doubt, and built the same day). The idea: dive
      and stay on the slide until it carries Mario off the squish edge, with no
      rollout, no landing stop and no leave. The slide runs up the slope there, so it
      slows down by itself. The hope was something between the brake and the dive
      recover: some of the dive's speed on the way to the edge, without the precision
      the recover's landing needs. The dive's frames in the air were to be flown
      within the band, where they cost no tilt along the edge.

      Measured in the game before anything was built, on the southwest example's own
      run. 19 dives were tried: at the example's frames 4432 to 4435 (its own dive is
      at 4433), facing up to two frames of turning either side of its facing, at 30.1
      to 32.0 of speed, 104 to 170 units inside the squish edge. From each dive every
      sequence of five sticks was played over the slide's frames: neutral, and a full
      stick toward each of the four edges. States within 4 units and 2 of speed of
      each other were merged. The slides are compared with the example's own dive
      recover, which leaves the edge at 5.4 of speed and whose fall uses every frame
      of tilt it has left.

      When the slides leave the edge, against the frame the example leaves it. On the
      same frame: 73 slides, the slowest at 18.6 of speed. One frame later: 544, the
      slowest at 14.3. Two frames later: 333, the slowest at 8.9. Three: 270, at 8.5.
      Four: 60, at 6.2. Five: 50, at 5.2.

      A slide leaves facing 9 to 29 degrees from straight off, so nearly all of its
      speed takes Mario away from the edge, and the stage refuses a leave that moves
      away from the edge at more than 12 a frame (`maxLeaveSpeed`): the sweep moves
      3.3. So a slide the sweep can still catch leaves two frames after the dive
      recover does, on a setup that has no frame to spare. The cause is how each gets
      rid of the dive's 46 of speed. The slide loses about 7 a frame at first and
      about 4 near the end, seven frames to come under 10. The rollout keeps its 46
      through four frames of air, and the landing stop takes all of it in one frame.

      The brake was measured the same way, from the same run. From the example's
      frame 4432 every sequence of six sticks was played to frame 4446: neutral, a
      full stick at the facing, a full stick a frame of turning either side of it, a
      full stick against the facing, and a small stick straight off the squish edge.
      That is 2.2 million states after merging and 83,699 leaves over the squish
      edge. The two are compared on leaves where the edge stands 110 or more above
      the lava, by the speed away from the edge, with the brake's leaves facing
      within 30 degrees of straight off, as the slide's do. The slowest leave on each
      frame after the example's: one frame later, the slide 17.2 and the brake 16.5;
      two, 11.8 and 11.9; three, 7.6 and 7.5; four, 5.7 and 3.3. So the slide leaves
      on the same frame as the brake, at the same speed. The 15 of speed the dive
      adds is gone again by the time Mario is slow enough to leave. A run off the
      edge at an angle, with no brake at all, is a frame ahead of both: facing 57 to
      80 degrees from straight off, it moves away from the edge at 8.3 two frames
      after the example and at 4.0 three frames after.

      The slide's leaves are also a narrow part of the brake's. They face 17 to 29
      degrees from straight off, up the edge, where the edge stands 111 to 135 above
      the lava. The brake's and the run-off's face from 22 degrees toward the corner
      to 80 degrees up the edge, with the edge at 110 to 204. What the slide has is
      that it arrives slow by itself: three frames after the example all 210 of its
      leaves move away from the edge at 12 or less, against 196 of the brake's 3,066.
      That turned out to matter most: the search reaches such leaves far more often
      through the slide than through the brake (below).

      Two more things showed. First, the slide curves down the slope, and that is
      toward the low end of the squish edge. Where the edge stands under 100 above
      the lava Mario does not fall off it. He steps down onto the lava, and is
      squished there at once or thrown up by the lava (the lava boost): 1,547 of the
      slides ended that way, and 1,330 left the edge into a fall. A squish there is
      under an edge 79 to 101 above the lava, which is below the catch window.
      Second, the dive does have frames in the air within the band, one or two of
      them, when it heads straight at the squish edge, an eighth of a turn off the
      steepest way up the top. Those dives reach the edge
      one frame before the example leaves it. But from the run's line along the low
      edge that heading ends at the squish edge's low end: all 82 of them stepped down
      onto the lava, with the edge 70 to 93 above it. The example's own heading, and
      every heading further up the edge, lands on the dive's own frame. To use the
      frames in the band the run would have to turn toward the squish edge 60 to 80
      units sooner, away from the low edge where it gains its speed.

      Those measurements were scratch cases of `bitfs-turn --test`, removed again: one
      setup, a grid of five sticks for the slide and six for the brake. On those
      measurements alone the advice was not to build it. The runs of the built move
      (below) show that advice was wrong.

      **Built** (2026-11-24, on the maintainer's go). Two moves of the ending.
      `DIVE_SLIDE` turns toward an aim on the squish edge, as the dive recover's dive
      turns, and dives on the first frame from which a slide leaves the edge. It
      finds that frame by playing: the dive and then the slide with one stick held
      are played in the game and reverted, for each of nine sticks. A slide is
      accepted when it carries Mario off the
      squish edge into a fall, no faster off the edge than `maxLeaveSpeed`, with the
      pyramid stepping fully on every frame. A dive from further out stops short of
      the edge and a dive a frame later arrives faster, so the first frame that
      leaves has the slowest leave its line has. There is no pause and no rollout.
      `SLIDE` then plays the slide to the departure with one stick held: the first of
      the nine, tried in their order from a drawn one on, whose slide leaves. The aim
      is drawn across the catch window and as far again past its high end, since the
      slide curves toward the edge's low end. The metric script names the approach
      `DIVE_SLIDE`: a dive whose frame did not press the pause buffer's START and
      which no rollout follows. The config's `moves.diveSlide` is its weight; it is
      drawn half as often as the dive recover.

      What it does on the committed edge: the ending alone, twice with each build,
      from the same hand-overs, 500,000 shots, 16 threads, the corner resource, each
      run alone, the two builds alternating. The hand-overs are the 100 of 2026-11-21 on
      the pyramid movie, in the cells (-0.18, -0.49) and (-0.17, -0.50). Every squish
      cancel was replayed on the game.

      | | Before | With the slide |
      |---|---|---|
      | Squish cancels | 71, 136 | 853, 690 |
      | Lineages | 44, 70 | 104, 101 |
      | The slide's squish cancels, and their lineages | none | 743 from 40, 553 from 38 |
      | The brake's | 41 from 27, 85 from 41 | 65 from 36, 115 from 51 |
      | The dive recover's | 24 from 11, 51 from 29 | 32 from 24, 16 from 9 |
      | A run-off's | 6 from 6, none | 13 from 4, 6 from 3 |
      | Normals at the squish | 6, 7 | 10, 8 |
      | Cells of the coverage | 46, 76 | 125, 113 |
      | Frame advances | 1.042, 1.037 billion | 1.102, 1.118 billion |
      | Blocks | 1.98, 2.02 million | 2.21, 2.31 million |
      | Time | 373, 379 s | 410, 417 s |

      Why so many, when a brake can leave on the same frame: in the stage it does not.
      The stage's brakes leave most often with 0.248 to 0.238 of tilt left across the
      edge, the slides with 0.278 to 0.268, three frames sooner. The slide's squish
      cancels are all alike. The slide leaves with 0.308 or 0.298 across, at 10
      to 14 of speed on its last frame. The fall takes seven frames with no hover.
      Mario is squished at 0.228 or 0.218 across, at a speed of -1 to 5, facing 3 to
      19 degrees toward the corner. Their two normals, (-0.277, -0.228) and
      (-0.287, -0.218), came from no other approach in these runs. The two runs
      before had one squish cancel slower than 1 and none moving backward; the runs
      with the slide have 114 and 80 slower than 1, 19 and 23 of them moving
      backward. The other approaches' counts are within what two runs of one build
      differ by. The stage does 6% to 8% more frame advances and takes
      10% longer.

      On the +x edge the slide finds nothing yet. Measured the same way with
      `"targetEdge": "z"`, from the 84 hand-overs of the two stages that were taken
      out, in the cell (-0.49, -0.18), on the track movie: 575 and 594 squish cancels
      before, 730 and 568 with the slide, none of them the slide's, for the same
      amount of work (1.43 billion frame advances before, 1.40 and 1.46 billion
      after). The slide
      dives, slides and leaves there too, 6,022 leaves in a run, about a frame before
      the brake's. But no fall after it is caught. Its falls need seven frames, as on
      the +z edge. The brake's are caught after four or five there: the brake leaves
      facing 23 degrees up the edge and moves 50 units up the rising edge as it
      falls, so the top is far enough above it sooner. The slide leaves facing straight off,
      14 units nearer the corner, and moves 20. On the +x edge the tilt along the
      edge is larger (0.43 at the slide's leave), which pulls the slide further down
      the edge and makes the edge rise faster along it.

      Verified: MSVC and clang-cl build clean with warnings as errors. The
      framework's tests pass on both, 123 cases and the 5 on the US game. The 14
      `sc-ending` cases of `bitfs-turn --test` pass on MSVC, among them a new one:
      from the southwest example's final run the stage's run and slide moves make
      slide leaves the stage's validation keeps, the first two frames after the
      example's dive recover leaves. The case on the band now runs the dive recover
      alone, the slide's weight at 0, since both begin with a dive. Not verified: GCC
      was not built locally. The perf suite was not run: none of its tiers runs this
      stage. The full pipeline was not run; the stage ran alone from saved hand-overs,
      on the pyramid movie for the committed edge, not on the track movie the config
      names, whose current hand-overs give the ending nothing either way.

      **Falls that cannot be squished in time** (2026-11-24). The maintainer wants the
      single runs made good before any sweep, and found a rule that drops such falls
      promising, as long as nothing is ruled out early. Most of a run's states are
      falls: states in the air after the departure, four in five of them the fall's
      first frame. Nearly all come to nothing, because the side under the squish edge
      stops being steep before Mario is low enough.

      The rule. A squish cancel has Mario at most 89 above the lava: with the catch's
      slack the edge may stand 164 there at the most, and the top must be over 75
      above him. Free fall is
      the soonest he gets that low, and the squish is the frame after. Across the
      squish edge the normal steps 0.01 toward flat on every frame whatever he does,
      since a Mario at that edge pulls it the way flat does. So the tilt across the
      edge on that frame is known, and a state is refused when the side under the edge
      cannot be steep by then.

      What decides the rule's worth is the hover. On a hover frame the tilt along the
      edge and the normal's y step away from flat instead of toward it, and that keeps
      the side steep for about 0.4 of a frame longer. The falls that fail are short by
      little. Measured on a run of each ending, the rule would refuse 84% and 88% of
      the states in the air if no more hover frames could come, 69% and 70% with one
      more allowed for, 46% and 41% with two, 22% and 19% with three, 8% and 6% with
      four, and 1% with as many as the fall has frames left.

      An audit settled how many to allow for. In a scratch build nothing was refused.
      Every state in the air was judged by each form of the rule, and the verdict was
      carried along its lineage, so that each squish cancel said which forms would
      have refused a state on its way. The fall's move sought up to four hover frames
      where it seeks two. Two runs, one of each ending, found 90 and 482 squish
      cancels.
      - With no hover allowed for, 23 of each run's squish cancels would have been
        lost, all of them the dive recover's, of its 61 and 42. Its squish cancels
        have two hover frames, and a third to a half of them exist only through those.
      - With two more allowed for at every state none was lost, and with three none.
      - Forms that allow hovers only on the fall's first frames lost some. The hovers
        come anywhere in its first four frames.
      - 22,415 and 19,241 states had three hover frames. None had four. No squish
        cancel had three.

      Built: the rule with three hover frames, less those the fall has had
      (`MaxHoverFrames` and `FallInTime` in the search, `SideSteepAfter` in the metric
      script, with a case for the last in `tasfw-tests`). A landing on a NUT spot
      starts the fall again, a frame later at the least and with two platform frames
      more; the rule asks that case as well, so it refuses nothing a NUT spot could
      save.

      What it does, from two runs of 500,000 shots before and after on each edge, the
      same hand-overs for both (the performance changelog has the table). On the +z
      edge 15% fewer blocks and 7% fewer frame advances; on the +x edge 8% and 6%. The
      squish cancels were 110 and 28 before and 50 and 86 after on the +z edge, 600
      and 233 before and 526 and 564 after on the +x edge. So the counts do not move
      by more than they differ between two runs of one build, which on the +z edge is
      four times. The two runs before the rule are also the first from one-cell
      hand-overs since the dive recover's fixes: 78 and 19 of their squish cancels are
      the dive recover's, where the one run before the fixes had 28 of 47.

      **Built** (2026-11-23). The solution's fields above and the script. The air model
      plays a fall, with B the dive in the air, exact against the game on 3,852 sticks
      over the six frames of the southwest example's fall (a case of
      `bitfs-turn --test`). The stage `ending-uscz` in the committed config, beside the
      ending (the maintainer, the same day: both uscx and uscz are to be supported). It
      started from the dr stage's crossings then, and the +x edge's counts in this
      paragraph are from those hand-overs.
      And the run's aim (`RUN_TO_EDGE`). The run aims at the catch window, the
      stretch of the squish edge that stands at the right height. While Mario is on the
      platform the edge sinks at its corner end, so that stretch lies nearer the corner
      the sooner the catch comes. Every draw used to aim at the middle of the window as
      it will lie at the latest catch the squish cancel allows. Half the draws now aim
      at a spot drawn across the window as it will lie at the first catch Mario can
      reach, if he goes to the edge at once. On
      the +x edge the stage reached 1,000 squish cancels in 77,000 and 98,000 shots with
      it, against 184,000 and 206,000 without. On the +z edge two runs with it found 89
      and 104, three without it 87, 104 and 192: no difference these can show.

      **Built** (2026-11-24). The one-cell rule of the final oscillation stages (4.6).
      The dive recover's two fixes above. The stage `dr-final-uscz`, and
      `ending-uscz` on it (both taken out the same day, above). The rule for falls that
      cannot be squished in time. Verified: MSVC and
      clang-cl build clean with warnings as errors. The framework's tests pass on
      both, 118 cases, among them the new ones for the one-cell rule and for the
      side's steepness. The 13
      `sc-ending` cases of `bitfs-turn --test` pass on MSVC. `--list` and `--dry-run`
      take the new config, and both stages were run from a copy of it. Not verified:
      GCC was not built locally. The perf suite was not run: none of its tiers runs
      these stages. The full pipeline was not run from its first stage; the new
      stages ran from saved hand-overs.

      **Open**, the first the most likely to matter. The single runs come first, the
      sweeps after (the maintainer, 2026-11-24).
      - The dive in the fall, built (2026-12-06). What was asked (the maintainer,
        2026-11-24): the fall's move is to choose the frame it dives on as well, drawn
        across the whole fall, since a late dive keeps Mario inside the squish
        cancel's stretch of the edge for longer. And on 2026-12-05, after a run of
        61,957 squish cancels in which Mario was falling on the frame before the
        squish in every one: one of the approaches is a dive recover to the edge, a
        quickturn, a run off somewhat parallel to the edge and a dive at some point
        in the air. The dives are to come both ways along the edge. The leave need
        not be parallel, and the strain matters. A late dive is good where room is
        short.

        Why no squish cancel ended in a dive. Three causes, read from that run's
        CSV and from the code.
        - The fall's search never pressed B. `FALL_TO_CATCH` makes nearly all the
          squish cancels, and it played every stick with B up. The only dive was
          `AIR_DIVE`, a move of one frame, with a stick that points in or out of
          the platform. A catch after it needed the right stick on every later
          frame, from moves of one frame each. The run had 77,910 rows of a
          departed Mario in a dive. Four of them were on the frame before a squish
          as the stage's geometry has it. None was a squish a push could cancel:
          the game did not squish Mario on two, and on the other two it squished
          him a frame after the side had stopped being steep.
        - The leaves faced the wrong way for it. 99.4% of those rows face down the
          edge, toward corner 4, the edge's low end. A landing stop keeps the
          rollout's facing, which is toward that corner, and the dive recover
          lands 25 to 65 units from it. An early dive from there runs past the low
          end, where no push fits. Facing up the edge takes a quickturn.
          `LEAVE_ALONG` was the one move that made a quickturn and then walked
          along the edge. It walked toward the aim, which from those landings is
          toward the corner as well: 3,099 of its leaves faced down the edge and
          391 up it.
        - The stage did not know the game's two rules for a dive. At 26 of speed
          or more a dive is an attack: the bully does not knock Mario back, so the
          squish is not cancelled (`determine_interaction`, `interact_bully`).
          Under 26 the bully knocks a diving Mario back as it does a falling one:
          the third example's dive at 22 is a squish cancel in the game. And a
          side face that stops a dive makes it a bonk, where it only takes a
          fall's speed. So a diving Mario is never under the edge. He has to be
          beside it when the sweep comes over him.

        What is built.
        - The dive is searched with the fall. `FallSearch` plays every stick with
          B as well, on every frame of a fall that has not dived yet, and the
          dive's frames after it. So the frame of the dive, the sticks before it
          and the strain after it are found together, on the fall's first frame
          and its last alike. A catch at 26 of speed or more is not kept, and a
          dive that a side face stops ends that fall. The test of whether a catch
          can still come of a state asks about a dive on each later frame as well
          (`CanCatch`, `DiveCanCatch`).
        - The fall's move draws the dive first. Where a fall has catches with a
          dive and without, it dives on `airDive / (1 + airDive)` of the calls:
          one in two in the committed config. Then the frame of the dive: every
          frame that has a catch is as likely as another, the last as likely as
          the first. Then the place along the edge and the speed, as before
          ("The searched fall, built", below). No place is preferred.
        - A leave along the edge has the fall as its next move. A departure that
          walks off the squish edge from idle or from a walk, facing 45 degrees or
          more from straight off it, either way, is offered `FALL_TO_CATCH` and
          nothing else, as a run off's departure is (4.34). A move of one frame
          drawn first takes the fall's first frame from the search. One run of
          100,000 shots with the rule had 165 dive recover squish cancels that
          end in a dive. Two without it had 20 and 3.
        - `LEAVE_ALONG` is now the leave a dive needs. From a stop or from idle
          within 24 units of the squish edge: the quickturn, then one stick held
          until Mario is in the air, four frames at the most. The stick is drawn
          from 45 to 90 degrees off straight off the edge, toward either end of
          the edge, each end as likely as the other. Its magnitude is drawn from
          2, 3, 4, 5, 6, 7, 8 and a full stick. A walk from idle starts at the
          stick's magnitude, 8 at the most, and the dive adds 15 to that, so a
          slow leave keeps the dive under 26. The leave is kept where its fall has
          a catch, with a dive or without. Its weight is `walkOff`'s, as it was.
        - The validation keeps a state whose next frame is a squish that a push
          can cancel, unless Mario dives at 26 or more. Until now it also asked
          how far along the edge the rest of a seven-frame fall could take him.
          For a catch that comes sooner, as a dive up the edge's does, that rule
          looked further along the edge than the catch is.

        What it cost, and what was done about that. With the dive in the search
        and the fall next after a leave along the edge, a run took 42% more CPU
        time than the old build for the same shots: 1,799 s against 1,264, one
        run each of 100,000 shots. Counted in a scratch build, over half of the
        search's time went to falls it had just searched: 624 s of 1,149 s, in
        67,954 searches from the very state of the call before. A shot fires its
        pellets from one block, so the fall of one departure is asked for by
        pellet after pellet. Each time it was a different search, because the
        sticks' directions were turned by an angle drawn for each fall. Two
        changes:
        - The turn is taken from where the fall begins: the bits of Mario's x and
          z, mixed (`FallTurn`). Every search of one departure's fall then plays
          the same 33 sticks. Two departures seldom play the same ones.
        - The ending's metric script holds a departure's falls. On a departure
          that the fall is the next move from, it searches the falls once
          (`SearchFall`), and the frame's status carries what it found
          (`fallNext`, `fall`). The framework keeps the metrics of a block's
          frames for every pellet of a shot, so the pellets that begin on such
          a departure read one search between them. `RUN_OFF` and
          `LEAVE_ALONG` keep a leave only where its fall has a catch, and they
          read the same status. On any other frame the fall's move searches
          for itself. The stage's script keeps nothing from one move to the
          next, and nothing from one pellet to the next (hard rule 3). That is
          the maintainer's decision of 2026-12-06: the search's result is a
          metric, computed under a condition where that pays, and no script
          keeps state across pellets. The first form kept the last search in
          the stage's script (under "Tried and taken out").

        The condition the metric script searches under. The framework runs
        the metric script after every frame a script advances, the frames of
        a move's trials among them. A search with no condition would be made
        on every frame in the air, far more often than a move reads it. So
        the script searches a frame only where all of this holds. Mario left
        the platform on it. The fall is the only move offered there: he left
        by a run off, or by a walk off that faces 45 degrees or more from
        straight off the squish edge, and the fall's move is on. And the
        leave is one the stage's validation keeps: off the squish edge, and
        no faster off it than `maxLeaveSpeed`. Three changes took more work
        out, and none changes a result:
        - The leave's own rules are part of the condition. A move's trial
          leaves end by the thousand on departures the validation refuses,
          and without those rules the script searched them.
        - The metric script tries the slow leave from idle. `LEAVE_SLOW`
          tried 35 walks of one frame in the game and kept the slowest that
          leaves. From idle a walk faces where its stick points, so the
          widest of those walks leave along the edge. The metric script
          searched the falls of each of them, though only the slowest walk
          is kept. Now the metric script plays the 35 walks itself, on a
          frame with Mario idle at the squish edge, and the status carries
          the slowest walk's stick (`slowLeaveX`, `slowLeaveY`). The
          framework does not run the metric script on the frames the metric
          script plays, so a walk costs its one frame. The move plays the
          stick from the status. From a stop it tries its walks as before.
        - A search asks for its memory only after its first bounds have let
          the state through. Most frames are refused there.

        Before those three changes, with the rest of the condition in place,
        three runs of 100,000 shots took 2,211, 2,320 and 2,376 s of CPU
        time, about 1.9 times the first form's. As built a run takes 1.24
        times the first form's ("Against the old build, and against the
        first form", below).

        Where the rest goes. Counted in a scratch build of the built code
        over one run of 100,000 shots, which took 1,665 s of CPU time with
        the counting: the fall's searches take 924 s. The metric script
        makes 595 s of them, and the fall's move 329 s, on frames that are
        not such a departure. 248 s go to a search the same thread made on
        its call before. The first form answered those from its kept
        result, and they are most of the difference between the two forms.
        They are pellets of one shot that make the same departure again: by
        a frame with no stick, by the slow leave, by a stick that turns
        Mario as far as a walk turns. Each such departure is a new frame of
        its own pellet. The framework's table shares a frame among pellets
        only when the frame is the block's or one before it, so it has
        nothing to share there. 386 s go to searches that find no catch.
        What was assessed and not built is under "Still open".

        What a turn that never changes leaves out. Which catches a fall has
        depends on the turn, through the fall's first frame. A slow leave's
        catches all have hover frames, and at one turn they all begin with the
        same one or two sticks. From the tests' slow leave up the edge the
        sticks find 1,651 catches, every one with the dive on the fall's third
        frame, over 31 units of the edge. Turned by 1024, a quarter of the way to
        the next stick, they find 10,310, with the dive on frames 3 to 7, over
        67 units. A turn drawn for each call reaches both over many calls. The
        turn taken from the place gives that departure one of them for good,
        and other departures other turns. On 92 leaves along the edge sampled
        from a run, 14 up it and 78 down, one turn was compared with 16 turns
        together. A place here is 2 units of the edge and a number of frames.
        Up the edge one turn found 220 of the 305 places with a dive and 83 of
        the 112 without. Down it, 88 of 111 and 546 of 632. It played one
        sixteenth of the states. Of the leaves with a dive on the fall's fifth
        frame or later at some turn, one turn had such a dive from 7 of 10 up
        the edge and 20 of 24 down it.

        In runs the turn from the place does better for the same CPU time. One
        scratch build with a switch for the turn, the maintainer's 35
        hand-overs of 2026-12-05, no replay on the game, each run alone. These
        runs were made with the first form, which kept the last search in the
        stage's script: "kept" in the table is that form.

        | | Kept, the turn from the place, 100,000 shots | The turn drawn for each fall, 100,000 shots | Kept, 158,000 shots |
        |---|---|---|---|
        | CPU time, s | 1,362, 1,449, 1,398 | 2,153, 2,716, 2,628 | 2,111, 2,070 |
        | Squish cancels | 26,067, 24,905, 17,885 | 33,538, 33,074, 33,242 | 34,199, 28,128 |
        | Lineages | 1,625, 1,826, 1,832 | 1,833, 1,933, 1,709 | 2,220, 2,051 |
        | Cells of the coverage (`ending_coverage.py`) | 1,228, 1,397, 1,466 | 1,418, 1,532, 1,320 | 1,564, 1,559 |
        | Lineages that end in a dive | 51, 63, 47 | 38, 125, 77 | 65, 98 |
        | Of them a dive recover's, facing up the edge | 28, 35, 19 | 7, 85, 13 | 34, 38 |
        | Of them a dive recover's, facing down the edge | 14, 5, 21 | 9, 20, 39 | 15, 31 |
        | A dive recover's squish cancels | 897, 1,416, 2,771 | 1,448, 3,217, 3,478 | 3,043, 3,299 |
        | A dive recover's lineages | 279, 450, 679 | 340, 612, 471 | 639, 612 |

        For the same shots the drawn turn takes 1.8 times the CPU time and has
        more squish cancels from each lineage. With 158,000 shots the kept
        search still takes less CPU time than the drawn turn's 100,000, and has
        more lineages, more cells and as many lineages that end in a dive. The
        dive recover alone shows the same: as many squish cancels and more
        lineages. So the turn from the place is what is built. The built code
        finds what the kept search found, shot for shot, and takes 24% more
        CPU time for it (below). Against it the drawn turn takes about 1.4
        times the CPU time for the same shots, not 1.8 times.

        One departure in numbers. From the fourth example's landing stop the
        slowest leave (`LEAVE_SLOW`) makes one departure, and a fall that is
        caught is rare from it. Its search was made at 32 turns. At 15 of them
        it has 1 to 22 catches. At the other 17 it has none, and the turn that
        departure's place gives it is one of those. So with a turn drawn for
        each call, about one call in two drew a turn with a catch there. With
        the turn from the place, no call ever has one. A case of
        `bitfs-turn --test` plays that departure, and shows it (under "Tests"
        below). In a run the departures are many, and what one loses another
        has (the full-size runs, under "Against the old build" below).

        Tried and taken out.
        - The search's last result kept by the stage's script. The search
          compared what it was given with what it was given the call before,
          bit for bit, and where the two were the same it played nothing. It
          is the cheapest form measured ("Against the old build, and against
          the first form", below), and it changed no answer. But the kept
          result is state of a script that lasts from one pellet to the next,
          and from one shot to the next, which hard rule 3 forbids. The
          maintainer ruled it out (2026-12-06): no rule 3 violations, and the
          result is to be a metric.
        - `LEAVE_ALONG` as a search of ten leaves, on the run off's pattern:
          every leave played in the game, one kept whose fall has a catch. On
          top of the parts above it took 81% more CPU time and added no squish
          cancel that ends in a dive. Its searches kept no leave up the edge
          and 919 down it, from 117,418 searches of a fall. One drawn leave a
          call replaced it.
        - A full or a half stick for the leave, as the move had before. One run
          had a single dive recover lineage that dives up the edge. With the
          magnitude drawn from 2 up, the next had 28. Of the dive recover's
          lineages that end in a dive, 72 of 74 in three runs left at 5 of
          speed or under.
        - More directions on the fall's first frame, since that frame decides
          so much. Played as 126 searches, one from each first stick, it
          reached what 16 turns reach together, at 33 to 54 times the states
          of one search. Put into one search it found less than the search
          had before: from 10, 5 and 3 of 14 leaves up the edge at 32, 64 and
          126 first directions, where the plain search has a catch from all
          14. Each hover state on the first frame has a pyramid of its own,
          and the search keeps 512 pyramids.

        Against the old build, and against the first form. The ending alone,
        100,000 shots, 16 threads, the corner resource, the maintainer's 35
        hand-overs of 2026-12-05 and that day's config, no replay on the game.
        Three builds by clang-cl, taken in turn, three runs of each. Each run
        was alone, with nothing else at work on the machine. The old build is
        the commit before the change. The first form kept the last search in
        the stage's script.

        | | The old build | The first form | As built |
        |---|---|---|---|
        | Search, s | 83, 77, 83 | 82, 74, 76 | 118, 97, 97 |
        | CPU time, s | 1,246, 1,215, 1,253 | 1,290, 1,183, 1,195 | 1,492, 1,539, 1,525 |
        | Frame advances, millions | 178.2, 169.8, 175.5 | 168.7, 166.6, 166.8 | 171.4, 172.5, 173.7 |
        | Saves, millions | 16.0, 17.1, 17.0 | 17.1, 17.4, 18.0 | 15.5, 14.9, 15.5 |
        | Loads, millions | 35.1, 33.3, 34.3 | 29.7, 28.0, 28.9 | 32.1, 31.2, 31.2 |
        | Squish cancels | 24,639, 19,041, 22,050 | 20,465, 18,122, 18,716 | 17,708, 25,968, 26,436 |
        | Lineages | 1,296, 1,472, 1,397 | 1,754, 1,908, 1,571 | 1,895, 1,750, 1,785 |
        | Of them a dive recover's | 185, 398, 271 | 464, 458, 282 | 546, 590, 427 |
        | Cells of the coverage (`ending_coverage.py`) | 1,059, 1,117, 1,219 | 1,351, 1,325, 1,188 | 1,351, 1,181, 1,335 |
        | Squish cancels that end in a dive | 0, 0, 0 | 358, 241, 326 | 1,030, 274, 202 |
        | Lineages that end in a dive | 0, 0, 0 | 99, 62, 63 | 101, 69, 47 |
        | Of them a dive recover's, facing up the edge | | 81, 12, 7 | 47, 19, 15 |
        | Of them a dive recover's, facing down the edge | | 9, 30, 15 | 34, 32, 11 |
        | Of them a brake's or a run off's | | 9, 20, 41 | 20, 18, 21 |

        On average the built code takes 23% more CPU time than the old build
        for the same shots, and its search takes 28% longer. The first form
        took 1% less CPU time than the old build. So the built code's 24%
        over the first form is what holding the falls in the metric script
        costs. The game's work is no more than the old build's: 1% fewer
        frame advances, 8% fewer saves and 8% fewer loads. For that time a
        run has 30% more lineages and 14% more cells, and 47 to 101 lineages
        whose squish cancel ends in a dive, where the old build has none.
        The first form and the built code find the same squish cancels shot
        for shot ("The metric script's falls in whole runs", below). So the
        two columns differ in time. In what a run finds, they differ no more
        than two runs of one build do.

        More runs of that day, each alone. Seven of the built code took
        1,410 to 1,537 s of CPU time, and three of the first form 1,150 to
        1,244 s. One set of runs is left out: files were being edited on the
        machine while it ran, and its three runs of the built code took
        1,596 to 1,676 s. On MSVC, the official build's compiler, two runs
        of each: the old build took 1,208 and 1,265 s, and the built code
        1,522 and 1,387 s, 18% more. A set measured before these had the
        first form at 7% over the old build: 1,449, 1,398 and 1,344 s
        against 1,264, 1,374 and 1,279 s.

        At full size the search costs more than that. 500,000 shots with the
        replay on the game and the pushes, the same hand-overs and config,
        `maxSolutions` raised to 1,000,000 so that no run stops at the cap.
        One run of each build, by clang-cl, each alone.

        | | The old build | As built |
        |---|---|---|
        | Search, s | 330 | 454 |
        | The stage, s | 690 | 1,018 |
        | CPU time of the stage, s | 5,115 | 6,980 |
        | Frame advances, millions | 819.4 | 810.7 |
        | Saves, millions | 55.1 | 47.0 |
        | Loads, millions | 157.9 | 140.8 |
        | Blocks, millions | 5.35 | 3.87 |
        | Squish cancels, each the same state in the game | 52,320 | 82,053 |
        | Lineages | 3,490 | 4,729 |
        | Of them a dive recover's | 1,787 | 2,418 |
        | Of them a run off's | 942 | 1,174 |
        | Of them a brake's | 423 | 701 |
        | Of them a slide's | 329 | 421 |
        | Cells of the coverage | 1,946 | 2,724 |
        | Squish cancels with a frame of tilt to spare, or two | 2,918 | 2,879 |
        | Squish cancels that end in a dive | 0 | 2,285 |
        | Lineages that end in a dive | 0 | 425 |

        The built code's search takes 38% longer for the same shots, where
        it takes 28% longer at 100,000. Five times the shots take the old
        build 4.1 times as long and the built code 4.4 times. Where the
        later shots' time goes has not been measured (under "Still open").
        The game's work is no more: 1% fewer frame advances, 15% fewer saves
        and 11% fewer loads. The stage takes 48% longer. Part of that is the
        replay on the game, which plays every squish cancel on one thread,
        6.6 ms each: 543 s for the built code's 82,053 and 346 s for the old
        build's 52,320. For that time the run has 36% more lineages, 57% more
        squish cancels and 40% more cells. A lineage takes 96 ms of search,
        against 95.

        The first form at full size. Two runs of the old build and two of
        the first form, measured before the runs above. The second run of
        each had the cap raised. The built code finds what the first form
        found, shot for shot, so what these runs found is what the built
        code finds. Their times are the first form's.

        | | The old build | The first form |
        |---|---|---|
        | Search, s | 312, 335 | 397, 373 |
        | The stage, s | 730, 923 | 1,033, 1,060 |
        | CPU time of the stage, s | 4,929, 5,505 | 6,640, 6,355 |
        | Frame advances, millions | 815.6, 848.9 | 806.2, 815.0 |
        | Saves, millions | 52.8, 53.6 | 52.2, 54.7 |
        | Loads, millions | 153.2, 165.2 | 143.2, 138.0 |
        | Blocks, millions | 4.97, 5.27 | 3.91, 3.71 |
        | Squish cancels, each the same state in the game | 60,400, 87,106 | 93,461, 100,377 |
        | Lineages | 2,869, 3,705 | 4,775, 4,873 |
        | Of them a dive recover's | 1,164, 1,336 | 2,372, 2,276 |
        | Of them a run off's | 871, 1,181 | 1,283, 1,367 |
        | Of them a brake's | 465, 830 | 727, 817 |
        | Of them a slide's | 363, 332 | 376, 402 |
        | A dive recover's squish cancels | 3,141, 4,111 | 11,179, 11,698 |
        | Cells of the coverage | 1,712, 2,153 | 2,487, 2,710 |
        | Squish cancels with a frame of tilt to spare, or two | 4,445, 7,401 | 9,957, 12,217 |
        | Squish cancels that end in a dive | 0, 0 | 1,549, 2,444 |
        | Lineages that end in a dive | 0, 0 | 211, 383 |

        The first form's search took 19% longer on average for the same
        shots: 27% longer in the first pair of runs, 11% in the second. The
        game's work was no more: frame advances and saves were within 3% of
        the old build's, and loads were 12% fewer.

        Against the old build's runs, the first form's two have 47% more
        lineages, 31% more squish cancels and 34% more cells, on average.
        The dive recover gains the most: 1.9 times the lineages and 3.2
        times the squish cancels. The four runs together have 4,131 cells.
        The old build's runs have 41% and 52% of them, the first form's 60%
        and 66%.

        One kind has fewer. The brake's squish cancels with hover frames are
        414 and 958 in the first form's runs, and 535 and 1,294 in the old
        build's. The dive recover's are more, through the slow leaves. Off a
        leave that faces within 45 degrees of straight off the edge, it has
        7,813 and 7,230 squish cancels with two hover frames, from 1,867 and
        1,731 lineages. The old build's runs have 2,737 and 3,404, from 1,020
        and 1,115.

        The squish cancels that end in a dive, in the three full-size runs
        that have them: the first form's two, then the built code's. A frame
        is counted from the fall's first, 1, to its last, 7.

        | Approach, and the way Mario faces at the departure | Squish cancels | Lineages | The dive on frames 1 to 4 | The dive on frames 5 to 7 | Speed at the squish |
        |---|---|---|---|---|---|
        | Dive recover, up the edge | 1,142, 1,891, 1,652 | 131, 245, 287 | 587, 896, 1,174 | 555, 995, 478 | 5.2 to 21.1 |
        | Dive recover, down the edge | 279, 388, 608 | 49, 106, 127 | 0, 0, 0 | 279, 388, 608, all on the fall's last frame | 10.0 to 16.8 |
        | Run off, up the edge | 72, 82, 18 | 11, 19, 10 | 72, 74, 18 | 0, 8, 0 | 22.6 to 25.9996 |
        | Brake, up the edge | 56, 83, 7 | 20, 13, 1 | 13, 70, 7 | 43, 13, 0 | 12.2 to 25.9 |

        Up the edge the dive comes on any frame of the fall. Of the dive
        recover's, half are on the fifth frame or later in the first form's
        runs, and three in ten in the built code's. Down the edge every dive
        is on the fall's last frame: an earlier one carries Mario past the
        edge's low end, where no push fits. That frame is the seventh in all
        but one, whose fall was caught a frame sooner and dived on its
        sixth. Of the dive recover's 945 lineages in the table, 862 left at
        5 of speed or under, and 869 came after a quickturn. 152 of its
        squish cancels have a frame of tilt to spare. The fastest dive is at
        25.9996, under the 26 a dive attacks from. In the first form's two
        runs the fall's search made every one of the 3,993: their rows in
        the CSV have `FALL_TO_CATCH` in `Move`. The CSV has every tenth new
        block of a thread. In it `LEAVE_ALONG` has 88 and 67 rows up the
        edge, at 1.3 to 5.0 of speed, and 399 and 384 down it, at 1.3 to
        9.7. More leaves are kept down the edge because a fall that way has
        catches without a dive as well.

        Tests. `test_bitfs_ending_geometry.cpp`, without the game: the search
        from four pinned leaves, each of its catches played again in the air
        model with B on the frame of its dive. A slow leave up the edge has no
        catch without a dive and 1,651 with one. A slow leave down the edge has
        733 without a dive, and 58 more with one, on the fall's frames 6 and 7.
        A run off up the edge has none without a dive and 14 with one, on
        frames 3 and 4. A leave straight off the edge has the same 1,406 with
        the dive asked for and without. From each of the first three, 20,000
        falls were played with one stick or the frame of the dive changed.
        2,363, 136 and 2,322 of them end in a catch, and each of those is
        within 2 units of one of the search's.

        Two more cases there check that a frame's falls depend on that frame
        and on nothing else. That is what lets the metric script search a
        departure once for every pellet that begins on it. The first asks one
        search object for fall after fall: one fall several times over, and
        between those the same fall on other sticks, with fewer frames, with
        no dive, from the next number along x, and a fall that is refused
        before any stick is played. Each answer is that of a search that never
        ran before, with the same states played, the same catches in the same
        order and the same sticks: 2,663 catches from 15,898 states for the
        fall asked several times. The second asks the metric script's
        own search (`SearchFall`) about the slow leave down the edge. It has
        740 falls that end in a catch, 62 of them with a dive, in the draw's
        order, and has the same ones when asked again and when asked again
        after another frame's falls. With the dive's weight at 0 it has the
        678 without a dive. A frame six frames into one of those falls has a
        fall that dives on its first frame, and none with B down on the frame
        before, since the game reads a press. A frame past the probe's window
        has no fall.

        `bitfs-turn --test` has a new case on the game. From the fourth
        example's landing stop the search finds 139 squish cancels in 300 shots
        that end in a dive. Each is replayed and read from the game: Mario left
        walking, facing 45 degrees or more from straight off the edge, B was
        pressed on a frame of the fall, and he dives at under 26 on the frame
        before the squish. From that landing the tilt leaves a fall five
        frames, so all 139 dive up the edge on the fall's first frame. The
        dives down the edge and the late ones are checked in the air model, and
        in a pipeline run by the replay on the game: every squish cancel of
        the full-size runs above reached the same state in the game.

        The same case checks what the metric script holds for the stage's
        moves, on the game's own frames. On each of the 139 departures it
        searches the falls again from the game's state and compares them with
        the ones in the frame's status: the same catches in the same order,
        with the same sticks. None differs. On each of the 139 idle frames at
        the edge it tries the slow leave's walks again, a frame each, and
        compares the slowest that leaves with the stick in the status. None
        differs. The run off's case makes the first check on its 111
        departures, and none differs.

        The metric script's falls in whole runs. Three builds were run in the
        deterministic mode with the cost model off, which makes a run's work
        counts exact. One is the built code. One is the first form, which kept
        the last search in the stage's script. One is a scratch build of the
        first form that never keeps a search, so that every fall is searched
        anew. Two runs were compared. One is the official build's determinism
        check (`determinism-check.json`: the ending from the fourth example,
        5,000 shots, 4 threads). The other is the ending from the 35
        hand-overs, 10,000 shots on 16 threads.

        | | Squish cancels | Blocks | Scripts | Frame advances | Saves | Loads |
        |---|---|---|---|---|---|---|
        | The determinism check's run, the first form | 61 | 95,964 | 962,814 | 9,338,164 | 5,149 | 1,400,385 |
        | The same run, the built code | 61 | 95,964 | 962,814 | 9,483,764 | 5,149 | 1,412,670 |
        | From the 35 hand-overs, the first form | 3,671 | 173,412 | 1,834,349 | 55,343,342 | 27,289 | 3,599,730 |
        | The same run, the built code | 3,671 | 173,412 | 1,834,349 | 56,693,887 | 27,289 | 3,662,415 |

        In each run the three builds wrote the same solutions file, byte for
        byte, and the built code did so on MSVC and on clang-cl. So where a
        fall's result is held changes what a run costs and nothing it finds.
        The scratch build has the first form's counts. Its search took 343 s
        of the second run, where the first form's took 274 s. The built code
        advances 1.6% and 2.4% more frames than the first form and loads 0.9%
        and 1.7% more often, with the same saves. Those are the slow leave's
        trial walks. The metric script plays them on every idle frame at the
        edge that a script visits, where the move played them only when it was
        drawn. With the cost model off a reverted trial is replayed from an
        older save, which costs frame advances. In runs as the pipeline makes
        them, with the cost model on, the built code's frame advances are 3%
        over the first form's and 1% under the old build's ("Against the old
        build, and against the first form", above).

        The air model beside the game, on the search's sticks as well. The
        search plays 33 sticks on every frame and trusts the model on each. So
        the model is now checked on such sticks, not only on the sticks of the
        falls a search chose. Three cases of `bitfs-turn --test` replay their
        falls in the game. On every frame of a fall they play the model beside
        the game under the fall's own stick, and again under 32 others: 16
        directions at a full and a half stick, with the fall's own B, each
        played in the game and reverted.

        | Case | Frames under the falls' own sticks | Frames under the 32 sticks | Frames that differ |
        |---|---|---|---|
        | The dive's, 139 squish cancels | 695, all of them the dive's | 22,240, 41 of them a bonk | 0 |
        | The run off's, 111 squish cancels | 555 | 17,760 | 0 |
        | The hovering falls', 13 falls | 31, 13 of them after a hover | 992, 416 of them after a hover | 0 |

        The 41 bonks were a fault in the model, and this check found it. Where
        a side face stops a dive, the game turns the dive's speed round
        (`act_dive`, `mario_bonk_reflection`). The model kept its sign, so all
        41 frames differed. A fall that bonks had the same kind of fault: under
        38 of speed the game leaves it 8 backward (`common_air_action_step`),
        and the model kept the fall's speed. Both are fixed in `AirStep`. No
        search result changes with the fix. The fall's search drops a state on
        the frame it bonks, and nothing else reads a bonk's speed. The pinned
        counts of the unit tests are the same before and after. The unit tests
        now check the two speeds: a fall's bonk leaves 8 backward, and a dive
        stopped at 15 leaves 14.65 backward. The dive's bonk has the game's
        frames above. The fall's bonk has none yet: no stick takes a run off's
        fall in under the side face within one frame (under "Still open").

        The hovering case changed with the turn. It plays the slowest leave
        from the fourth example's landing stop, which is one departure. With
        the turn drawn for each call it had 72 falls of 307 frames, 102 of
        them after a hover. With the turn from the place that departure has no
        catch ("One departure in numbers", above), and the case was left with
        1 fall of 2 frames. It now draws the walk off's small sticks as well,
        for more departures, and has 13 falls. The 32 sticks give it more
        frames after a hover than it had: 416 against 102.

        `scripts\test.ps1` passes on MSVC and on clang-cl: 137 cases and 7,544
        assertions each, and the US game's group besides. The ending's 19
        cases of `bitfs-turn --test` pass on both, 6,569 assertions each, with
        the same messages. Five of the cases that were there before are
        searches, and their counts are not the old build's, since the fall's
        draws changed. The run off's case has 111 squish cancels in 60 shots
        where it had 11. The old build searched a run off's fall at one drawn
        turn to keep the leave, and at another when the fall's move came. Now
        both are the one search.

        Not run: GCC (MSVC and clang-cl build clean, and the search's pinned
        counts are the same on both). The perf suite: none of its tiers runs
        the ending. The +x edge (uscz): every number here is the committed +z
        edge's. The pipeline from its first stage: the ending ran from saved
        hand-overs. `bitfs-turn --test` beyond the ending's 19 cases. The
        official build's determinism check on its two machines: it runs on a
        push, and here its config was run on one machine only. The built
        code at full size on MSVC: the full-size runs are clang-cl's, and
        MSVC has the runs of 100,000 shots.

        Still open:
        - What holding the falls in the metric script still costs. For the
          same shots the built code takes 24% more CPU time than the first
          form and finds the same squish cancels. The difference is the
          search a thread made on its call before: 248 s of the 1,665 s of
          the run whose searches were counted. Those are pellets of one shot
          that make the same departure again, each a new frame of its own
          pellet ("Where the rest goes", above). Three ways to get part of
          it back were assessed from that run's counts. None is built:
          - A look ahead of one frame. On the frame before a leave of one
            frame the metric script could play that leave, search its fall,
            and hand the fall on to the departure's frame where a pellet
            played that very input. It does as much for the slow leave's
            stick now. For the slow leave's fall that saves 30 s at the
            most, 1.8% of the run. For a frame with no stick and for a
            released stick it is an estimate only, 5 to 9%. It could cost
            more than it saves: the look ahead is played on every such frame
            a script visits, also where no pellet takes that leave.
          - `RUN_OFF` tries 18 leaves, and several of them end in the same
            departure. Telling those apart before their falls are searched
            would save about 47 s, 2.8%.
          - A search that finds no catch takes 386 s of the 1,665 s. A
            tighter test of whether a catch can still come would end those
            searches sooner (the item on a fall that faces along the edge,
            below).
        - A metric that is worked out when a script asks for it. The
          framework runs the metric script on every frame a script advances,
          and a root has one metric script. A value worked out only when a
          script reads it, and then kept in the table like any metric, would
          let a fall be searched only where a move asks for it, once a shot
          on a block's frame. A sandbox whose frames record no metrics would
          do the same for a move's trial leaves. Neither would hold a frame
          that a pellet makes itself. Both change the framework's shape, so
          they are designed with the maintainer first (hard rule 10). Not
          proposed here.
        - A departure with the fall next and no fall. Such a state passes
          the validation. Where it becomes a block, every pellet fired from
          it fails at once: the fall's move is the only one offered, and it
          has nothing to play. A scratch build counted them over a run of
          100,000 shots: the validation kept 62,873 departures with the fall
          next, and 59,580 of them had no fall. A rule that refuses them would spare the shots
          that pick those blocks. It changes which blocks a run has, and so
          what the run finds, so it is the maintainer's to decide. Not built,
          not measured.
        - The cap on a run's squish cancels. The committed `maxSolutions` is
          100,000, and a run of 500,000 shots now comes that far. Of the
          first form's two full-size runs, the first had 93,461 under that
          cap. The second ran with the cap raised and passed 100,000 at shot
          497,380, where the committed cap would have ended it. The built
          code's run, with the cap raised, had 82,053. Whether to raise it is
          the maintainer's, as before (4.34).
        - A solution does not say whether its fall dived, or on which frame.
          The CSV's `MarioAction` says it, and so do a solution's inputs where
          a run stores them: B on a frame after the departure. A metric for it
          needs a column in the solutions database as well, since
          `scripts/sc_db.py publish` refuses a metric it has no column for,
          and `scripts/ending_coverage.py` could then count the dives.
        - More turns for one departure. The first frame's stick decides what a
          slow leave's fall can reach. Three ways to give a departure more
          than one turn, none of them built:
          - A finer first frame in one search. It needs the search's pyramids
            found by a hash, where it now looks through them one by one, and
            more than 512 of them.
          - A turn drawn once a shot. The pellets of one shot would still
            read one search of the metric script, as they do now, and a
            later shot would search the same departure at another turn. It
            should cost about what the built code costs. But a metric script
            has no random numbers, and a script has only its pellet's
            (`GetTempRng`). The shot's are the search thread's own, so this
            needs a value from the framework: a change to its shape,
            designed with the maintainer first (hard rule 10).
          - A few searches for one departure, one for each of a few turns,
            all made by the metric script on the departure's frame, and a
            call draws among them. No framework change. Every turn is one
            more search of that fall.
        - A fall's bonk has no frame of the game in the tests. The air model
          gives a fall that a side face stops at over 16 the game's speed
          after it, 8 backward under 38, read from the game's source. The
          dive's bonk is checked on 41 frames of the game, the fall's on
          none: of the 17,760 frames the run off's case plays under the
          search's sticks, none is a bonk. The search does not read that
          speed, so nothing rests on it yet.
        - Where a full-size run's extra time goes. For the same shots the
          built code's search takes 28% longer than the old build's at
          100,000 shots and 38% longer at 500,000, so its later shots cost
          more than its first. The first form showed the same. In the runs
          made before these its search took 5% longer than the old build's
          at 100,000 shots and 19% longer at 500,000. Not measured. The
          likely place is the fall's search after a leave at the edge,
          since the blocks at the edge grow with a run. The count of the
          searches above was made over 100,000 shots. The same count over a
          run's later shots would say.
        - The cost of a fall that faces along the edge. Its search plays 27,000
          to 64,000 states from a sampled departure, where an average call
          plays a few hundred. The test of whether a catch can still come
          bounds Mario's distance from the edge and his place along it apart.
          Bounding them together would refuse more states sooner.
        - `AIR_DIVE`, the move of one frame. It is still drawn among the air's
          moves, by the same weight as the search's dive. In the run of
          2026-12-05 it made 26,023 rows and no squish cancel. Whether it adds
          anything beside the searched dive has not been measured: one weight
          turns both on, so that takes a scratch build.
        - The +x edge (uscz). Not run with the dive.
      - The slide to the edge gets its speed and its time from the hand-over; more
        running frames give it neither. Its dive needs 29 of speed within about 130
        units of the squish edge. The dive recover dives from 150 to 250 units out,
        because its rollout carries over 200 units, and a slide from those states
        stops short every time: 1,137 of 1,145 counted on the track movie's
        hand-overs of 2026-11-24, 23:41; the other 8 were lost. The move turns toward
        the edge and then runs straight at it, asking the game on every frame
        whether a slide from there leaves. Those frames are uphill and cost about
        half a unit of speed each, and that is where most attempts end, under 29.
        Running more frames along the low edge before the turn was measured too
        (2026-11-25, a scratch build, 40,000 shots on each of three hand-over sets,
        every attempt played again with one to ten more frames of the run first).
        Of the attempts that dive anyway, a later turn, most often one frame later,
        made the slide leave a frame or more sooner in 6% to 7%; in the rest it
        changed nothing or made the leave later. The search already draws the slide
        from every frame of the run, so those later attempts are mostly tried
        already.
        - The 23:41 hand-overs (tilt 0.705, (-0.227, -0.478), crossing at 26.2, the
          run's peak 31.2): 1 of 3,793 attempts dives, and one more with more
          frames first. At the turn's end Mario runs at 28.95 on average.
        - The track movie's hand-overs of 2026-11-25, 00:32 (tilt 0.665, all 100 at
          (-0.177, -0.488), crossing at 31.3, peak 36.6): 7,881 of 18,861 attempts
          dive. The slide leaves with 0.262 across the edge on average.
        - The pyramid movie's hand-overs of 2026-11-21 (tilt 0.665, 63 at
          (-0.177, -0.488) and 36 at (-0.167, -0.498), crossing at 32.9, peak
          36.7): 6,199 of 14,089 attempts dive. The slide leaves with 0.276 across.
        So on the 00:32 hand-overs the slide is about a frame late. Its falls are
        caught at 0.228 across, where about 1 catch in 100 cancels, against about
        9 in 10 at 0.238: that run's ending had 147 catches from the slide and one
        squish cancel. The 2026-11-21 hand-overs have that frame from two sources:
        36 of them cross with 0.01 more tilt across, and they cross 1.6 faster.
        12% to 38% of the attempts stop running during the turn; which action they
        end in was not looked into.
      - The slide to the edge on the +x edge. It leaves there and no fall after it is
        caught (above), where on the +z edge it brings most of a run's squish cancels.
        Two things could change that, and neither was tried. One is an aim further up
        the edge, so that the slide leaves where the brake's falls are caught, about
        50 units on. The other is a leave that faces up the edge, so that the fall
        moves up the rising edge as the brake's does; a slide's facing follows its
        dive's heading.
      - The falls again. The rule above is the safe form, and it refuses about a
        fifth of the states in the air. With two hover frames allowed for it would
        refuse about twice as many, and it lost none of the audit's 572 squish
        cancels. But it would refuse a fall that needs a third hover frame, and the
        game gives a third. Whether a fall with three can be squish cancelled at all
        is not known: none was. That is the maintainer's call. To refuse more than
        that, a state's own chance of a hover would have to be judged, since most
        leaves are too fast for one. The one-frame air moves, whose blocks are over
        half the table, are still to be measured against the fall as one move.
      - Too few positions along the edge after the departure. The maintainer's point
        (2026-11-29): when Mario leaves the edge slowly, facing straight off it, the
        stick held across his facing is the best control over where he is. It moves
        him up to 10 units a frame along the edge, either way. So one frame after
        the departure he can be anywhere in a stretch of 20 units along the edge,
        after two frames 40, after six frames 120. From one departure the search
        reaches a small part of that: about 3 units after one frame, and 10 to 12
        from the second frame to the sixth. Answered 2026-11-30 (below, "What one
        departure allows, and what stood in the way"): most of those 120 units
        cannot end in a squish cancel in the game, the stage's fall took little
        of what can, and a mistake in the air model had shut the dive recover out.
        The fall is searched since that day and takes what the game allows
        ("The searched fall, built").

        Measured that day with scratch builds: the ending alone, 500,000 shots a
        run, from the three hand-overs of 13:50 (tilt 0.635, the normal
        (-0.107, -0.528), crossing at 25 to 32). The three runs found 20, 19 and 48
        squish cancels. Every number below is for a Mario who faces within 30
        degrees of straight off the edge.
        - Why the search reaches so little. Nearly every move in the air gives the
          same next state every time it is played from a state, so playing it again
          adds nothing.
          - `FALL_TO_CATCH`, as it was that day, plays the whole fall at once. On
            each frame it tries 17 sticks in the game and keeps one by a fixed rule. Only two things in it
            are random: the height of the edge it wants to be caught at, and how
            many hover frames it tries for. It saves one block, at the fall's end,
            so the search has no block in the middle of the fall to try another
            stick from.
          - `STRAIN_BACK` plays one frame and saves a block. Its stick points
            straight in toward the platform or straight out. For a Mario who faces
            straight off the edge that is along his facing, so it moves him
            nowhere along the edge.
          - `AIR_DIVE`, `NUT_LAND` and the wait have nothing random in them either.
          - The plain random frame is the one move with a random stick. It played
            2.7% of the frames.

          The block table is not the cause. After the departure it tells two
          positions apart when they differ by a quarter unit.
        - How often the stick is fully sideways. Of 3.7 million air frames at under
          8 of speed, 17% moved Mario 9 units or more along the edge, 34% moved him
          6 to 9, and 49% under 6. `FALL_TO_CATCH` played 78% of those frames. It
          tries both full sideways sticks on every frame. But its rule asks first
          which stick keeps Mario just outside the edge as the sweep moves the edge
          outward, and the stick 45 degrees off his facing does that most often.
          That stick moves him 7 units along the edge and changes his speed by
          1.06. Of the move's 352,000 falls, 37% had no frame with a full sideways
          stick and 1.7% had five or more. The fourth example's fall moves 54 units
          up the edge in six frames, 9 a frame.
        - How far apart the blocks from one departure are. For every departure at
          under 8 of speed, the blocks that came from it were grouped by the frame
          of the fall they are on. The number taken is the distance along the edge
          between the two furthest apart. Its median, over the departures with ten
          or more blocks on the frame:

          | Frame of the fall | Stretch Mario can reach | Stretch the blocks cover |
          |---|---|---|
          | 1 | 20 | 3 |
          | 2 | 40 | 10 |
          | 3 | 60 | 10 |
          | 4 | 80 | 11 |
          | 5 | 100 | 11 |
          | 6 | 120 | 12 |

          So the blocks stop moving apart after the second frame. Over all the
          departures, those with fewer blocks included, the median is 0 to 3 units
          on every frame. The frames inside a `FALL_TO_CATCH` fall are further
          apart, 16 units on the third frame and 38 on the sixth, mostly to one
          side of the departure. None of those frames is saved as a block.
        - Whether squish cancels are lost by it. From each state a fall started at,
          three other versions of `FALL_TO_CATCH` were played next to the stage's
          own and undone again, with the same two random numbers. Counted for each
          version: the states from which its fall ended in a catch that a bully's
          push can cancel. The two columns are Mario under 8 of speed and at 8 to
          16.

          | Version of the fall | Under 8 | 8 to 16 |
          |---|---|---|
          | The stage's own | 122 | 50 |
          | Only the two full sideways sticks to pick from | 42 | 14 |
          | The stage's rule, three times as loose about staying beside the edge | 78 | 27 |
          | The stage's rule, 16 stick directions to pick from instead of 8 | 132 | 50 |

          In the last row, 34 and 20 of the states are ones the stage's own fall
          had no such catch from. Squish cancels came from 9 and 6 states with the
          stage's own fall, and from 8 and 9 with the last row's, 3 and 6 of them
          states the stage's own had none from.

          So moving further sideways does not help by itself: the second and third
          rows lose most of the catches. What helps is a second, different fall.
          Whether a fall is caught depends on small differences in the sticks, and
          from one state the search plays close to one fall. This was one run, so
          the small counts are rough.

        - Two changes, tried in scratch builds (2026-11-29, the same hand-overs,
          500,000 shots a run, three runs of each, three runs at a time). The first
          is the maintainer's idea: `FALL_TO_CATCH` plays one frame a call, so every
          frame of a fall is a block, and the search can pick it again later and try
          something else from it. In the second, `FALL_TO_CATCH` turns its 8 stick
          directions by a random angle, up to the 45 degrees between two of them,
          drawn once each time it is played. The same state then gives a different
          fall each time.

          | Run | Squish cancels | Lineages | Cells | Departures reached | Blocks, millions | Game frames, millions |
          |---|---|---|---|---|---|---|
          | The fall as it is | 32, 48, 6 | 9, 12, 6 | 13, 18, 5 | 417k, 424k, 484k | 2.4 to 2.6 | 1215 to 1302 |
          | One frame a call | 10, 305, 0 | 5, 31, 0 | 7, 28, 0 | 159k, 170k, 134k | 4.8 to 5.0 | 940 |
          | One frame a call, 5 times the weight | 24, 20, 25 | 5, 4, 10 | 8, 7, 9 | 153k, 179k, 179k | 4.6 to 4.9 | 1065 to 1121 |
          | The fall as it is, sticks turned | 542, 237, 121 | 18, 18, 19 | 43, 26, 23 | 411k, 440k, 474k | 2.5 to 2.8 | 1247 to 1302 |
          | The same, ended on the first frame the rules refuse | 93, 100, 138 | 10, 8, 10 | 18, 11, 15 | 504k, 407k, 393k | 2.5 to 2.6 | 844 to 861 |
          | One frame a call, 5 times the weight, sticks turned | 1000, 355, none | 8, 4, none | 14, 15, none | 15k, 41k, none | 2.6, 8.3, 10 | 309, 1285, none |

          The lineages and the cells are `scripts/ending_coverage.py`'s. A departure
          counts as reached when an air move was played from it. At 5 times the
          weight the one-frame move plays about three frames of a fall in four, as
          the whole-fall move does today. Every squish cancel replayed on the game,
          and every one had 0 frames to spare.
          - The turned sticks, with the fall still one move, are the one clear
            gain. Every run with them beat every run of the fall as it is, on squish
            cancels, on lineages and on cells: about twice the lineages and two and
            a half times the cells. The blocks and the game frames are the same.
          - A block on every frame does spread the positions. One departure's
            blocks are 34 to 38 units apart along the edge on the sixth frame of
            the fall, against 10 to 12. But a shot picks its block at random from
            the whole table (`SelectBaseBlock`). With a block on every frame of
            every fall most of the table is in the air, so most shots start there
            and few start on the run. The search reached under 40% as many
            departures. No gain in lineages or cells shows.
          - With the turned sticks as well, every frame of every fall is a new
            block. One run found the stage's limit of 1,000 squish cancels after
            108,597 shots, from 8 lineages. One found 355 from 4. The third reached
            the block cap of 10,000,000 after 473,410 shots, and the process ended
            with nothing written (4.14). These runs reached a tenth of the
            departures or fewer. So this form finds many falls from few
            departures: no more cells than the fall as it is.
          - Ending a fall on the first frame the rules refuse saves a third of the
            game frames, and it may cost lineages. Counted directly it costs next
            to nothing: in the six runs that play the fall as one move without it,
            6 of the 1,624 falls that ended in a squish cancel passed through a
            frame the rules refuse. But the three runs with it found about half
            the lineages, 10, 8 and 10 against 18, 18 and 19. That is not
            explained, and three runs of each do not settle it. It bears on one
            frame a call too, which ends a fall the same way: there the rules
            judge every frame.
          - Whether the squish cancels found are more spread out in position with
            a block on every frame (the maintainer's question, 2026-11-29: the aim
            is the whole range of squish cancels, and a lower count is a price
            worth paying for a wider spread). They are not. Spread here is how far
            apart the squish cancels are, not how many different places they
            stand on (the maintainer's correction of a first count of occupied
            units). Two measures: the stretch from the lowest value to the
            highest, and the mean distance between two taken at random. All on
            the frame before the squish, over all of a setting's runs.

            The stretch, lowest to highest:

            | Setting | Squish cancels | Lineages | Along the edge | Height above the lava | Speed | Facing, degrees |
            |---|---|---|---|---|---|---|
            | The fall as it is | 86 | 27 | 102 | 32 | 17 | 63 |
            | One frame a call | 315 | 36 | 83 | 28 | 8 | 40 |
            | One frame a call, 5 times the weight | 69 | 19 | 103 | 38 | 19 | 75 |
            | The fall as it is, sticks turned | 900 | 55 | 107 | 46 | 19 | 79 |
            | The same, ended on the first frame the rules refuse | 331 | 28 | 65 | 38 | 7 | 35 |
            | One frame a call, 5 times the weight, sticks turned | 1,355 | 12 | 72 | 27 | 8 | 34 |

            The distance outside the edge stretches over 3 to 4.5 units in every
            setting. The stretch along the edge in each run: 102, 73 and 43 for
            the fall as it is; 69, 99 and 49 for one frame a call at 5 times the
            weight; 104, 104 and 98 for the fall as it is with turned sticks; 46
            and 64 for one frame a call with turned sticks.

            The mean distance along the edge between two squish cancels, and
            between two lineages. A lineage is counted once there, at the mean of
            its squish cancels, so that a departure with hundreds of squish
            cancels weighs no more than one with a single one:

            | Setting | Between two squish cancels | Between two lineages |
            |---|---|---|
            | The fall as it is | 40 | 35 |
            | One frame a call | 29 | 24 |
            | One frame a call, 5 times the weight | 40 | 35 |
            | The fall as it is, sticks turned | 25 | 35 |
            | The same, ended on the first frame the rules refuse | 11 | 18 |
            | One frame a call, 5 times the weight, sticks turned | 12 | 25 |

            - Without the turned sticks, one frame a call at 5 times the weight
              is as spread out as the fall as it is, on every measure, with fewer
              squish cancels and fewer lineages. It is not wider.
            - With the turned sticks, one frame a call is narrower on every
              measure: 72 units along the edge against 107, 27 of height against
              46, 34 degrees of facing against 79.
            - The turned sticks in the fall as one move do not lengthen the
              stretch along the edge: 107 against 102 over three runs. What they
              change is that every run covers that stretch, where one run in
              three of the fall as it is did, and that the height and the facing
              stretch further. Their squish cancels are closer together on
              average, 25 against 40, because many more of them come from the
              same departures. Between lineages the distance is the same, 35.
            - From one departure the spread is the same in every setting. The
              squish cancels of a lineage lie 3 to 5 units from their mean along
              the edge (the standard deviation; the middle value over the
              lineages with two or more is 3.2, 3.5, 2.8, 3.6, 5.1 and 3.6 in
              the table's order). The widest stretch of any one lineage is 28 to
              40 units. A block on every frame put a departure's blocks three
              times as far apart, but not its squish cancels.

            What a fall can change, and what it cannot. Within one lineage every
            squish cancel has the same height above the lava, to a tenth of a
            unit, and the same facing. That holds in every setting, in all 76
            lineages that have more than one: a fall changes neither, and
            all the falls of a lineage that end in a squish cancel are the same
            length, since every squish cancel comes on the last frame the tilt
            allows. So more falls from one departure can move the squish cancel
            along the edge, by up to about 40 units, in and out of it by up to
            4.5, and change Mario's speed by up to 7. The height, the facing, the
            normal and the frame come from the departure. Covering those takes
            more departures, and a block on every frame of the fall reaches
            fewer.

          - The fall move drawn less often (the maintainer's idea, 2026-11-29).
            `FALL_TO_CATCH` still plays the whole fall, but at a weight where a
            fall takes it at some point about one time in two. The other falls
            are played a frame at a time by the other air moves. Each of their
            frames is a block, which a later shot can pick.

            The weight for that is `moves.fallToCatch` 0.22. A fall that ends
            in a squish cancel is six frames in most cases (63 of 86 at weight
            1, the rest five or seven), and every other air move plays one
            frame, so such a fall draws a move six times. The weights in a draw
            are 1 for the random frame, 1 for the wait, 6 for `STRAIN_BACK`, 2
            for `AIR_DIVE` on a plain fall, 2 for `NUT_LAND` where the platform
            is in reach, and 6 times the setting for `FALL_TO_CATCH`. At 1 the
            fall move is 33 to 38% of a draw, and 91 to 94% over six draws. At
            0.22 it is 10 to 12% of a draw, and 47 to 53% over six. This is
            arithmetic, not a count from the runs.

            Six runs at 0.22, and six at 0.22 with the turned sticks: the same
            hand-overs, 500,000 shots a run, three runs at a time. Beside them
            are the three runs of each at weight 1 from above. The stretches
            and distances are measured as in the tables above.

            | | Weight 1 | Weight 0.22 | Weight 1, sticks turned | Weight 0.22, sticks turned |
            |---|---|---|---|---|
            | Squish cancels a run | 32, 48, 6 | 31, 3, 24, 1, 7, 6 | 542, 237, 121 | 17, 614, 136, 5, 79, 128 |
            | Lineages a run | 9, 12, 6 | 9, 3, 8, 1, 4, 4 | 18, 18, 19 | 6, 15, 8, 2, 7, 14 |
            | Stretch along the edge, each run | 102, 73, 43 | 67, 90, 79, 0, 14, 95 | 104, 104, 98 | 80, 109, 101, 57, 95, 79 |
            | Stretch along the edge, all runs | 102 | 99 | 107 | 109 |
            | Stretch in height, all runs | 32 | 31 | 46 | 33 |
            | Stretch in speed, all runs | 17 | 18 | 19 | 19 |
            | Stretch in facing, degrees, all runs | 63 | 68 | 79 | 76 |
            | Mean distance between two lineages | 35 | 34 | 35 | 36 |
            | Widest stretch of one lineage | 34 | 27 | 38 | 40 |
            | Departures reached a run | 417k to 484k | 263k to 361k | 411k to 474k | 300k to 346k |
            | Departures with a catch a push can cancel, a run | 52 to 65 | 18 to 52 | 83 to 97 | 34 to 61 |
            | Blocks a run, millions | 2.4 to 2.6 | 2.7 to 3.2 | 2.5 to 2.8 | 2.9 to 3.2 |
            | Game frames a run, millions | 1215 to 1302 | 922 to 986 | 1247 to 1302 | 938 to 984 |

            Every squish cancel replayed on the game, and every one had 0
            frames to spare.
            - The squish cancels are not further apart at 0.22, with the turned
              sticks or without. Six runs at 0.22 together cover the stretch
              that three runs at weight 1 cover, along the edge and in speed
              and facing. With the turned sticks the stretch in height is
              shorter, 33 against 46.
            - A run finds about half the lineages: 4.8 a run against 9, and
              with the turned sticks 8.7 against 18.3. Counts differ a lot
              between runs, but both pairs agree, and the runs with the turned
              sticks at weight 1 are steady at 18, 18 and 19.
            - Why. A run reaches about 30% fewer departures: more of the block
              table is in the air, so fewer shots start on the run. And fewer
              of the departures it reaches get a catch that a push can cancel,
              about 40% fewer a run. A fall played a frame at a time is mostly
              `STRAIN_BACK`, whose stick points straight in or out, and a
              block in the middle of such a fall gives the same next state
              again when it is picked again.
            - One departure's blocks are a little further apart: 14 to 16
              units along the edge on the sixth frame of the fall, against 10
              to 12 (one frame a call gave 34 to 38). The squish cancels of
              one lineage are not: the widest stretch is 27 and 40 units,
              against 34 and 38.

          - What one departure allows, and what stood in the way (2026-11-30; the
            maintainer's question: why the strain does not spread the squish
            cancels, and whether that can be fixed for sure). Three causes, each
            measured. The game allows only a short stretch of the edge from one
            departure. The stage's fall move finds a small part of that stretch.
            And a mistake in the air model had kept the dive recover from finding
            squish cancels on these hand-overs at all.

            How it was measured. A scratch build took a departure and played
            every fall on a grid of sticks in the air model: 16 directions from
            Mario's facing at a full and a half stick, and neutral, on every
            frame, one state kept for each half unit of position and of speed.
            Every state after which the next frame would squish him was then
            played in the game with the bully's pushes, up to 8 states for each
            unit along the edge. So "some fall" below means a fall on that grid
            whose squish the game cancelled. From the same departure the stage's
            own fall was played for every pair of its two random numbers, 303
            falls, and again with its sticks turned by three angles. 209
            departures were looked at: those the search found a squish cancel
            from, and one in 150 of the others that still had seven frames of
            tilt. The same hand-overs as above.

            - The game's limit from a fast leave: a brake, a slide or a run off
              the edge, at 7 to 12 of speed. 39 departures. Some fall cancels a
              squish over 16.5 units of the edge at the median, 0.3 at the least
              and 44.3 at the most. The game's test for a squish (the top more
              than 78 above him, its side within 150 of the lava) would pass
              over 95 units for a Mario at his height, if he could be there.

              Why so little. Six frames of fall drop Mario 60 units, and the
              squish needs the top 78 above him. The other 18 come from moving
              up the edge, where the top stands higher. From the lowest place he
              can fall from, where the edge is 100 above the lava, that is 29 to
              32 units up the edge at the least. From a place where the edge is
              115 to 128 above the lava it is 40 to 48. The most he can move up
              the edge is 37 to 73 units. That depends on his facing, because
              the stick has a second job: the edge moves out about 4.7 units a
              frame, he leaves it faster than that, and the sweep only catches
              him if he has slowed down enough to be beside it on the one frame
              that counts. What the stick spends on slowing him it cannot spend
              on moving him along the edge. A Mario who faces up the edge needs
              less of it for slowing, since the stick across his facing then
              pulls him in as well:

              | Facing at the leave, from straight off the edge | Fall | Some fall cancels over |
              |---|---|---|
              | Within 9 degrees | 6 frames | 2 to 13 units, 17 once |
              | 11 to 17 degrees up the edge | 6 frames | 19 to 33 |
              | 23 to 29 degrees up the edge | 6 frames | 36 to 44 |
              | Any of these, from higher up the edge | 6 frames | 6 to 19 |
              | 7 to 12 degrees down the edge (the slide) | 7 frames | 22 to 40 |
              | 55 degrees up the edge at 16 to 20 of speed | 5 frames | 0.3 to 21 |

            - The game's limit from a slow leave: a dive recover's walk off its
              landing stop, at 2 to 8 of speed, with two hover frames and seven
              frames of fall. 57 departures. Some fall cancels a squish over
              35.6 units at the median, 7.6 at the least and 44.5 at the most.
              Here he can go either way, from 5 units down the edge to 32 up it.
              The limit is the game's test for a squish itself. He leaves where
              the edge stands about 150 above the lava and falls 84 in seven
              frames, so he is 50 to 75 above the lava when the sweep covers
              him. The top has to be 78 above him, and its side within 150 of
              the lava. Only where the top stands in a range of about 10 units
              of height are both true, and that range is 20 to 45 units of the
              edge.

            - Both limits come from the length of the fall, and the tilt sets
              that: six frames from a brake's leave, seven from a slide's or
              from a dive recover's with its two hovers. One more frame is 24
              to 28 more units of depth. A brake's fall would no longer have
              to move up the edge, and a dive recover's range would be about
              three times as long. The stick cannot give that frame. The
              hand-over can (the point on a frame to spare, below).

            - Most departures have nothing to find. Of 22 sampled fast leaves
              with seven frames of tilt, none had a squish cancel by any fall.
              Of 89 sampled dive recover leaves, 8 had one.

            - The stage's own fall. From the 39 fast leaves it cancels a squish
              from 8, and from 21 when its sticks are turned as well. Over the
              39, the stretch it covers is 0 at the median. From the 57 dive
              recover leaves it cancels one from 44, over 10.6 units at the
              median where the game allows 35.6, and with the turned sticks
              from 55, over 22.3. These departures are ones the search had a
              squish cancel from, through its other air moves, its turned
              sticks or a fall begun a frame later. It has few from each: 2 a
              departure at the median from a fast leave, 1 from a dive
              recover's.

              Why. On each frame the fall takes the stick that leaves Mario
              nearest the line beside the edge after that one frame. A stick
              along his facing changes his speed, and the speed moves him on
              every frame after. A rule that looks one frame ahead does not
              count that, so from a leave at 10 of speed it never slows him
              enough.

            - The air model's carry (found and fixed 2026-11-30). The game
              carries Mario with the tilting pyramid only when he was its
              platform on the frame before as well
              (`oTiltingPyramidMarioOnPlatform`). On his first frame back on it
              the pyramid tilts toward him and he stays where he is. The model
              (`AirStep::Pyramid::Tilt`) carried him at once. Found through the
              enumeration: of 27 states on the frame after a hover, none was
              the game's. One of them in numbers: the model had Mario 3.3 units
              lower and 2.8 off along his facing, landed, where the game has
              him still in the air. The model's tests did not show it, because
              on every frame they play Mario had been on the platform the frame
              before.

              What it did to the search. The stage steers the dive recover's
              rollout and landing by the model, holding each stick to the end
              of the flight in it. A flight that leaves the band and comes back
              into it before it lands was predicted a few units off from that
              frame on. Counted in a run of 120,000 shots: the steering ran
              478,573 times, 14,888 of them from a frame the game does not
              carry Mario on, and every earlier frame of such a flight was
              predicted through one. The slide's own frames were never such a
              frame.

              The fix: `AirStep::Pyramid` carries the game's flag
              (`marioOnPlatform`), read from the object, and moves Mario only
              where it is set. A pyramid made from a normal alone takes him to
              have been on it, as before. Tests: a frame after a hover is
              pinned in `test_bitfs_ending_geometry.cpp` from the game's own
              floats, and the hover case of `bitfs-turn --test` plays the model
              beside the game on every frame of its falls: 21 frames, 9 of them
              after a hover, none apart, and with the old carry 8 apart. In the
              scratch build with the fix, 8,994 states on the first four frames
              of 105 departures were all the game's, 2,701 of them hovers.
              Before it, 2,066 of 2,870 were.

              What the fix alone does: the stage as it is, the same hand-overs,
              500,000 shots a run, three runs.

              | | Before the fix | After the fix |
              |---|---|---|
              | Squish cancels a run | 32, 48, 6 | 174, 125, 218 |
              | Lineages a run | 9, 12, 6 | 86, 63, 93 |
              | Of them a dive recover's | 0, 0, 0 | 75, 55, 86 |
              | Of them a brake's or a slide's | 9, 12, 6 | 11, 8, 7 |
              | Stretch in facing, all runs, degrees | 63 | 135 |
              | Stretch in height, all runs | 32 | 43 |
              | Stretch along the edge, all runs | 102 | 80 |

              Every squish cancel replayed on the game. The dive recover's all
              have two hover frames and seven frames of fall, and lie in the
              lower 44 units of the edge. The stretch along the edge of all
              runs is shorter after the fix because these runs found no brake
              as far up the edge as the earlier ones did, not because anything
              was lost. What was written about the dive recover before this
              date was measured with the model's mistake in it. It is to be
              measured again where it still matters: the band (`landingBand`),
              the +x edge's dive recovers that land and are never caught, and
              the counts of 4.11.

            - The fall searched in the air model, as a scratch build first (built
              since: the next point).
              The idea: do in the fall move what the enumeration did. From the
              state the move is called on, every stick of a grid is played on
              every frame in the model alone, and one state is kept for each
              cell of position and speed. The states after which the next frame
              squishes Mario where a push can cancel it are the falls this
              departure has. One is drawn, evenly over where along the edge they
              are, and its sticks are played in the game, which is asked
              whether the next frame squishes him, as the stage's own fall asks
              it. A fall that can never be squished is refused before any
              search: he is too high above the lava on every frame the side is
              still steep, or the edge never stands 78 over him anywhere he can
              come to. That test turned away none of the 107 enumerated
              departures that have a squish cancel.

              What it looks for is the catch, by the tests the stage already
              has (`CatchPlacements`): a state of the fall after which the
              pyramid, a frame on, has its edge out over Mario, its top more
              than 78 above him, its side within 150 of the lava and still
              steep, and a place on the top where some push of the bully would
              set him. It does not look for a place, a speed or a best fall,
              and it does not judge the squish cancel: the move ends on the
              catch and the probe judges it, as now.

              What the draw is even over is open (the maintainer's). The
              catches of one departure differ in three things, by the
              enumeration: the place along the edge (19 units at the median
              from a fast leave, 36 from a dive recover's), the speed (4.0 and
              5.1) and how far inside the edge the sweep has him (3.7 and
              4.5). The height, the facing, the fall's length and its hover
              frames are the same for every catch of a departure. The scratch
              build draws evenly over the place along the edge alone.

              From one departure, on the grid of the enumeration: a squish
              cancel from 34 of the 35 departures that have one (the one it
              missed has half a unit of stretch). It covers 98% of the stretch
              the game allows from a dive recover's leave at the median, and
              89% from a fast leave (86% and 73% at the least). Of 100 calls
              from such a departure, 89 to 100 ended in a squish cancel. On a
              coarser grid, 8 directions and cells of 2 units along the edge,
              it found one from 32 of 38. It missed three dive recover leaves
              that have 14 to 36 units and three fast leaves that have 6 to 7.

              In a run, as the stage's only fall move, with the fix, on a grid
              between the two: 12 directions, cells of 2 units along the edge
              and half a unit across it. That grid was not checked against the
              enumeration. 100,000 shots a run, three runs, three at a time.
              Beside it the fix alone at 500,000 shots.

              | | The fix alone, 500,000 shots | The fix and the searched fall, 100,000 shots |
              |---|---|---|
              | Seconds a run | 1020, 999, 769 | 504, 760, 647 |
              | Squish cancels a run | 174, 125, 218 | 636, 1419, 471 |
              | Lineages a run | 86, 63, 93 | 117, 240, 65 |
              | Of them a dive recover's | 75, 55, 86 | 106, 234, 62 |
              | Of them a brake's or a slide's | 11, 8, 7 | 11, 6, 3 |
              | Stretch along the edge of one lineage, median | 7.9 | 17.8 |
              | Widest stretch of one lineage | 30 | 41 |
              | Stretch along the edge, all runs | 80 | 65 |
              | Stretch in height, all runs | 43 | 34 |
              | Stretch in facing, all runs, degrees | 135 | 99 |
              | Squish cancels with a frame of tilt to spare | 0 of 517 | 34 of 2,526 |

              Every squish cancel replayed on the game. So in less time, and a
              fifth of the shots, it finds as many lineages or more, and the
              squish cancels of a lineage lie about twice as far apart. The
              stretches of all runs are shorter because a fifth of the shots
              reaches fewer brakes and fewer facings. They say nothing against
              the move.

              Its cost, as written. Of 700,000 to 910,000 calls a run, 81 to
              88% were refused at once. Each of the others was searched, about
              70 thousandths of a second each with three runs at a time, and 97
              to 98% of those found nothing. That search was about 85% of a
              run's time, and a shot took three to four times the stage's. What
              is left to cut is the search from a departure that passes the
              early test and still has nothing: a test of the same kind on
              every frame of the search, and the tilt done once for all the
              states of a frame where the model now does it for each. Not
              measured: the search on the grid of the enumeration in a run,
              which covers more of a fast leave's stretch and costs several
              times as much.

              What it does not change: the stretch one departure allows.

            - The searched fall, built (2026-11-30, on the maintainer's word that
              day: it is fine as long as no squish spot is preferred over
              another from the whole run's point of view; compute may move to
              falls that were little explored). `FALL_TO_CATCH` is now this
              search. `BitfsScEndingMetrics::FallSearch` finds the catches of
              the state the move is called on, and the stage's `FallToCatch`
              draws one and plays its sticks. The fall that chose a stick a
              frame at a time is gone.

              The draw. First a place along the squish edge: every 2 units of
              the edge that have a catch are as likely as any other, the ends
              of the stretch as likely as its middle. Then a speed among the
              catches at that place, in steps of 1. Then one of the catches
              left. The move looks for no place, no speed and no best fall, and
              it does not judge the squish cancel: it ends on the catch and the
              probe judges it, as before.

              What the air model lacked. The game does not let a falling Mario
              move in under the pyramid's edge. Under the top, a quarter step
              to a place where a side face is within 160 over him is not taken:
              only his height changes, and the fall loses its speed
              (`perform_air_quarter_step`, `AIR_STEP_HIT_WALL`). Less than 78
              under the top he lands on it instead. So he is squished where the
              sweeping edge comes over him, or where he came up to the edge and
              it came over him a frame or two later. The model had no ceiling
              and let him move in under the edge. In the scratch build that
              showed as squish cancels that were not where the model had them:
              71 of 246 falls played from one departure. The model now has the
              pyramid's four sides as the game reads them
              (`AirStep::Pyramid::FindCeil`; their order is the collision
              data's, read from the game), the quarter step's rule, and the
              game's own test for the squish (`Pyramid::Squishes`). The search
              takes that test for a fall's end. The game has since squished
              Mario on every catch the move played, one catch a call.

              The model beside the game, in the scratch build: 79,518 frames of
              falls from 405 departures, 20,647 of them stopped under the face
              and 5,197 hovers. Every one was the game's, and the squish on the
              next frame was the same on all 74,321 tried.

              What keeps the search affordable. Most states have no catch ahead
              of them. Of the 405 departures, 67 had a squish cancel by some
              fall, and from 183 every squish is one no push cancels. As first
              built the search played 47,000 states a call at the median
              from a sampled departure, catch or no catch. It also kept 60,000
              states a frame at the most, and so found nothing from 7 of 25
              departures that have a squish cancel. So a state is now kept
              only where a catch can
              still come of it (`FallSearch::CanCatch`; the header has the
              rules): the side still steep, Mario able to be at the edge by
              then, the edge at a height there that squishes him, and room for
              a push. That test let two cases through, found with a replay of
              12,327 calls logged from a run. A fall in a dive, over 32 of
              speed, was not judged at all. And the test took him to be stopped
              under the edge on frames on which he is still too high for the
              game to stop him there. With both fixed the search plays a
              quarter of the states and finds the same catches on every one of
              those calls.

              | On the 12,327 logged calls | States played | Calls refused before any stick is played | Calls with a catch |
              |---|---|---|---|
              | The first rewrite | 15,473,417 | 6,813 | 205 |
              | As built | 3,756,558 | 8,666 | 205 |

              As built, a call plays 305 states on average, and the searches of
              all 12,327 calls take 5.5 seconds on one thread. A search that
              finds a catch plays about 8,000. Of the states played, 55% are
              still in searches that find nothing: departures from which a
              catch is nearly possible.

              Against the enumeration, as built. 405 departures of one run: one
              in 12 of those with seven frames of tilt, and every one the run
              found a squish cancel from. 100 calls of the move from each.

              | | |
              |---|---|
              | Departures with a squish cancel by some fall | 67 |
              | Of them, the move found one | 67 |
              | Departures where only the move found one | 7 |
              | The move's stretch along the edge, median | 15.1 units; the enumeration's 12.7 |
              | The move's stretch as a share of the enumeration's, median and least | 1.04 and 0.87 |
              | Calls of 100 that end in a squish cancel, median and least | 91 and 10 |

              Where the draws lie. Each call's own stretch of catches was cut
              into fifths, from the edge's low end up. The catch played lay in
              the five fifths on 20.5%, 19.0%, 20.1%, 18.8% and 21.5% of 3,986
              calls. So no part of the stretch is preferred, and the ends get
              their share. The squish cancels are 16.2%, 20.4%, 21.4%, 20.1%
              and 22.0%: in the lowest fifth the game cancels 72% of the
              catches played, in the others 93 to 98%. That is the room a push
              has near the edge's low end, not the draw. The least a departure
              yields, 10 calls of 100, comes from catches that need hover
              frames at particular places. A hover tilts the pyramid toward
              where Mario is, which decides whether the side is still steep at
              the catch, and only some of a call's sticks hover there.

              In a run. The same hand-overs as the fix alone above, 500,000
              shots a run, three runs, three at a time.

              | | The fix alone | The searched fall |
              |---|---|---|
              | Stretch along the edge, all runs | 80 | 116 |
              | Stretch in height, all runs | 43 | 50 |
              | Stretch in speed, all runs | 17 | 24 |
              | Stretch in facing, all runs, degrees | 135 | 155 |
              | Stretch along the edge of one lineage, median | 7.9 | 17.7 |
              | Widest stretch of one lineage | 30 | 49 |
              | Cells of the coverage a run has (`ending_coverage.py`) | 59, 53, 86 | 678, 523, 425 |
              | Cells of the three runs together | 155 | 861 |
              | Units along the edge with a squish cancel | 50 | 96 |
              | Lineages a run | 86, 63, 93 | 1,851, 1,788, 956 |
              | Of them a dive recover's | 75, 55, 86 | 1,705, 1,703, 925 |
              | Of them a brake's | 11, 8, 7 | 142, 79, 26 |
              | Of them a slide's or a run off's | 0, 0, 0 | 4, 6, 5 |
              | Squish cancels with a frame of tilt to spare | 0 of 517 | 2,310 of 56,073 |
              | Squish cancels moving backward | 2 | 10,414 |
              | Squish cancels a run | 174, 125, 218 | 22,719, 22,206, 11,148 |
              | Seconds a run, the replay on the game included | 1020, 999, 769 | 741, 754, 636 |
              | Frame advances a run, millions | 1,373, 1,350, 1,381 | 630, 636, 621 |

              Every squish cancel replayed on the game. Every stretch is wider
              and no kind is fewer. The run is faster as well, though the
              search is new work: the old fall played its sticks in the game,
              and seven calls in ten are now refused before any frame. The
              dive recover is nine in ten of the squish cancels, as it was
              (476 of 517 before, 50,737 of 56,073 now), so the search has not
              moved the run toward one kind. What it does not change is the
              stretch one departure allows.

              Tests. `test_bitfs_ending_geometry.cpp`: a frame stopped under
              the face and four squish verdicts pinned from the game's floats;
              and the search from a pinned departure, without the game: each of
              its 2,606 catches is a fall the model plays to that very state,
              and of 3,862 falls on random or changed sticks that end in a
              catch, none is missing from the search's. `bitfs-turn --test`:
              the fall's case now asks that the sticks taking Mario under the
              face match the model too.

              Not run: GCC (MSVC and clang-cl build clean, and the search's
              counts are the same on both). The perf suite: none of its tiers
              runs the ending. The +x edge (uscz): every number here is the
              committed +z edge's. `bitfs-turn --test` beyond the ending's 14
              cases.

        Built: the fall searched in the air model (above). The fall move's weight
        stays at 1 in the committed config.
        Still open, each the maintainer's or a later measurement:
        - The ending's cap on its solutions. The committed config ends the stage
          at 100,000 squish cancels (`maxSolutions`) since 2026-12-01 (4.34). At a
          cap of 10,000, two of the three runs above would have stopped at about
          half their shots, before the later departures were reached: they had
          over 22,000 by their 500,000th shot. Whether the stage stops at the cap,
          or runs its shots out, is the maintainer's.
        - What is left of the search's cost. 55% of its states are in searches
          that find nothing, from departures where a catch is nearly possible.
          The bound judges those by the face's geometry, which is good to a unit
          or three; the game's own triangles in the bound would tell more of
          them apart.
        - Departures that yield a squish cancel on few calls, 10 to 40 of 100:
          their catches need hover frames at particular places. More sticks on
          the frames that can hover would find those places more often.
        - The +x edge (uscz). Not run with the searched fall.
        Not tried, and less likely to matter now: the fall as one move that now
        and then stops early and leaves a block inside the fall, and one frame a
        call with enough shots to reach as many departures, which needs the block
        cap raised and 4.14 fixed. Neither can widen what one departure allows.
      - The spread between runs. Two runs of one build from the same 100 hand-overs
        found 110 and 28 squish cancels on the +z edge, from 54 and 20 lineages; on
        the +x edge 600 and 233. Runs of the same compute are to give much the same
        result, and why one run finds four times another's is not known. The place to
        look first is how many approaches of each kind reach the edge with tilt to
        spare in each run, since a run's count follows its lineages.
      - Squish cancels that face along the edge need tilt along the squish edge as
        well (above), which is the hand-over's, for the sweep (4.6).
      - The other kinds not reached. Facing the platform. Facing along the edge
        toward the corner: a walk down the edge has the top sink under it, so its
        fall is no shorter than a plain one. And exactly 0 on the +z edge, which
        needs a fall whose last frames take a stick exactly across the facing: the
        game's cosine of a quarter turn is exactly 0, so that stick leaves the speed
        alone.
      - A planned fall. Measured 2026-11-30 (above, "What one departure allows"): a
        fall does have a choice, over 0.3 to 45 units of the edge, and the stage's
        fall took little of it. The fall searched in the air model takes nearly all
        of it, and is built ("The searched fall, built").
      - What would give a frame to spare is the hand-over. 0.01 more tilt across the
        squish edge at the crossing is a frame. So, roughly, is 2 more of speed on the
        way to the edge, a run of about 500 units at about 30 a frame. The final
        oscillation stage ranks its hand-overs by speed alone. Whether to rank them by
        the frames they leave the ending is the maintainer's sweep (4.6).
      - A target normal for the uscz ending. It runs without one, as the ending does.
        Its squish cancels lie on the lattice the fixer sets for the uscx target, whole
        0.01 steps from it on each axis, so a uscz target on that lattice needs nothing
        new. A uscz target off it needs the fixer run for that target (4.8).
- [ ] **4.28 The track platform started.** Taken up 2026-11-24 on the maintainer's
      word: the pipeline's movie crosses the BitFS track platform on its way to the
      pyramids without starting it, and the setup is wanted with it started. The movie
      and a change to the layout check are done, and `config.json` names the movie
      since 2026-11-24 (the maintainer's switch: the movie and the stages' start at
      frame 3279). The corner moves the platform since 2026-12-06. The rule that kept
      the stages away from the platform until then is gone, and a squish cancel says
      instead whether Mario touched it (all three below). The first oscillation, which
      found nothing from the track movie's hand-over at first, is done too. What is
      open is listed at the item's end.

      **The movie.** `movies/bitfs-pyramid-track-jp.m64`, the track movie, is the
      pyramid movie (`bitfs-pyramid-jp.m64`) with the platform started. The
      `BitFsStartTrackPlatform` script made it, through the `trackstart` tool
      (docs/libsm64.md, "A movie with the track platform started", has the platform's
      mechanics and the movie frame by frame). The platform starts once Mario has been
      on it for 21 frames in a row and then never stops. The pyramid movie lands on its
      edge at frame 3095 with 44.6 of speed and is off it at 3096. Staying 21 frames on
      a platform 613 units wide allows under 29 units a frame, and the route after it
      needs about 44 of speed, so the script has Mario walk one circle on it: 34 frames,
      off the same edge with the same facing at 3129. The dive beside the edge, the
      rollout and the walk after it are searched together for the earliest slide kick
      that starts where the pyramid movie's does: frame 3165 against 3136. The circle
      costs 33 frames, and 4 come back, because the platform has carried Mario 130
      units on and his rollout lands 53 units higher on the slope. From the slide kick
      on the track movie plays the pyramid movie's buttons 29 frames later, with its
      sticks as they are on slides and steered in walks and in the air, and stays
      within 2.5 units of it to the end. At the stages' start frame, 3279 against 3250,
      Mario is 0.6 units off with the same speed, facing and action.

      Two things had to be found out to follow the pyramid movie that closely
      (docs/tasing.md, "Pitfalls"). A frame cannot be judged by the distance after it
      alone: the stick that closes a gap by slowing Mario leaves him behind for good.
      Judged that way he was 9 units off at the stages' start frame and a unit slower.
      And the pyramid movie's slide kick lands on the first pyramid's edge with 0.6
      units to spare, and its slide stops on a speed threshold, so a Mario slightly
      behind lands 8 units further on and stops a frame early; he is held 1.5 units
      ahead in that slide kick.

      **The rule, removed 2026-12-06.** From 2026-11-24 the stages before the ending
      kept Mario 50 units in z from the platform's wall on the pyramids' side (the
      maintainer's rule: `trackPlatformClearance` in the fixer's and the oscillation
      stages' arguments, 50 when absent, 0 for none). The platform's track runs at
      z = 0 and its box reaches 306 units to that side, so the wall is at z = -306
      wherever the platform is, and the limit was z = -356. A wall reaches Mario from
      50 units, so inside the limit he could neither touch the wall nor be over the
      platform's top. The rule was there because the corner could not move the
      platform: it kept the corner and the game in agreement. In corner 3 it never
      applied. In corners 1 and 4 it also refused the part of the top beside the +z
      edge, once the pyramid was tilted toward +z by 0.2 or more.

      The maintainer took the rule out on 2026-12-06, with the request for the contact
      flag below: "We also can remove the rule we have to auto fail if Mario gets past
      a certain Z during the oscillations". The corner moves the platform now, so
      nothing needs the rule, and a contact is recorded instead of refused. The rule is
      out of the oscillation stages, and out of the fixer too, which asked the same of
      its rest and its hand-over. The fixer's part is the agent's reading of that
      sentence; it has the same reason, and the flag covers the fixer's frames. The
      setting, the check (`BitFsNearTrackPlatform`) and its test case are gone. A
      config that still names `trackPlatformClearance` is refused for an unknown key.

      **The layout check** no longer asks the platform's home, only its behavior
      (`BitFsObjects.hpp`): once the platform has started, the game moves its home along
      the track with it, every 300 units.

      **Done 2026-12-06: the corner moves the platform.** Until then the corner refused
      a moving track platform ("the track platform moving (its track balls)"). On the
      track movie the config's `objects` therefore left `trackPlatform` out, and a
      Mario who met the platform on the game did not meet it on the corner: the replay
      on the game dropped such a solution. Measured 2026-11-24 on the track movie with
      the fixer's `minXzSum` at 0.52: the oscillation stage reached its 1,000
      solutions, the final oscillation handed over 100 crossings in its usual cell,
      (-0.18, -0.49), and the ending found 53 squish cancels in its 500,000 shots, all
      53 of which replayed on the game. None of them met the platform, then.

      The movement is the decomp's own text now:
      `platform_on_track_update_pos_or_spawn_ball` and `obj_perform_position_op`,
      copied into the corner's `obj_behaviors_2.inc` from `src/game/obj_behaviors_2.c`
      (this item named `object_helpers.c`; that was wrong). BitFS's platform asks for
      no track balls, so the spawn the movement could reach stays a refusal. The
      committed config and the determinism check's config have `trackPlatform` among
      their `objects` again.

      Two faults in how the corner ran the platform came out with it. The platform's
      script calls four natives: two before its loop, and in the loop its update and
      `load_object_collision_model`. The corner took both of the loop's for the
      update. So it ran the update twice a frame, and it never loaded the platform's
      triangles: on the corner Mario would have walked through the platform. Nothing
      had shown it. On the pyramid movie the platform waits far from Mario, and a
      waiting platform's update does nothing without him. The natives are run by their
      place among the four now, and a test checks that the game's script has four
      (`test_bitfs_corner.cpp`).

      The fuzz against the platform's walls found one more difference, which is not
      about the platform. A slide that hits a wall sets a particle flag at any speed on
      the JP game, and only over 16 of speed on the other versions. The copies keep
      the decomp's `VERSION_JP` branches with no version defined, so they had the
      other versions' form. At that branch the corner now asks which game its level
      was read from (`gameIsJapanese`: the JP game does not export
      `play_knockback_sound`). The search does not read particle flags, so no result
      was wrong.

      All 40 `VERSION_JP` branches of the `.inc` copies were then read, one by one.
      37 are left as they are. They differ in a sound or a definition only, or they
      are in something the corner cannot reach: a pole, the jump out of water, a
      throw, the wind, the wing cap, and an object over a death plane, which BitFS's
      collision has none of. Two more leave different state on a frame the corner can
      reach: Mario falling asleep, and sleeping lying down, each set a sound flag
      differently on the JP game. He falls asleep only after about 1,070 idle frames
      on the level's own ground, never on an object's surface, so no search and no
      fuzz segment got there. A parity case now does (`test_libsm64_parity.cpp`, "as
      Mario falls asleep on the level's ground"): 6,000 neutral frames from the
      plateau before the first pyramid, 5,047 of them asleep and 2,922 lying down. It
      differed from the JP game at the first frame of falling asleep (Mario's flags
      0x20111 on the game, 0x111 on the corner), and agrees since those two branches
      ask `gameIsJapanese` too. The fuzz's report counts frames on a ledge and frames
      asleep since then. Ledge grabs were the other suspect: the platform's walls
      have ledges, and one case has 201 ledge frames in its 6,000. The only version
      branch at a ledge grab is the one after a jump out of water.

      The parity harness on the track movie (`test_libsm64_parity.cpp`), with the
      platform among the objects: a million fuzz frames in each case on 2026-12-06,
      with no difference from the game, and no refusal but the bully's death in the
      last case, which ends a segment there.

      | Case | Frames that end with Mario on the platform | With one of its triangles his floor, wall or ceiling |
      |---|---|---|
      | The platform starts under Mario, neutral inputs (the game cut to the corner's objects) | 1,000,000 | 1,000,000 |
      | The same under the fuzz | 934,230 | 937,392 |
      | The platform passes the pyramid, under the fuzz (the whole game) | 9,096 | 10,510 |
      | The platform put beside Mario at every segment's start, somewhere else each time | 1,433 | 28,939 |
      | The same with the bully placed on Mario as the ending's probe places it | 15,440 | 66,174 |

      The exported solution movies made from the track movie are played with the
      platform among the objects too. And the corner replays the track movie itself
      from frame 3110, before the platform starts, to the stages' start at 3279, with
      its Mario the game's on every frame (`test_bitfs_corner.cpp`).

      **Built 2026-12-06: a squish cancel says whether Mario touched the platform, and
      where the platform was.** On the maintainer's request of that day: a flag on the
      squish cancels in which Mario interacted with the track platform at any point,
      not counting the activation at the beginning; the detection in the corner, on
      the wall and floor triangles within a frame; and the flag in the solutions
      database's schema, with the platform's index on the last frame, stored even when
      it is 0.

      The index. "The track platform index" is taken to be the frame number of
      STROOP's track platform table: how many times the platform has updated since its
      last frame at rest. It is 0 while the platform waits, 1 on the frame it starts,
      when only its action changes, and one more on every frame after that, on each of
      which it moves 10 units. The game keeps no such number. It does count the same
      moves for the track balls, shown or not: the distance since the last ball, which
      starts again at 300 units, and a count of the balls. The index is read off those
      two fields (`BitFsTrackPlatformIndex`, `BitFsObjects.hpp`), so no script counts
      frames, and a paused frame, on which the platform does not update, does not
      count. A lap of the track is 1,081 moves. The game keeps the count of the balls
      in 16 bits, so the index starts again from 1 after 1,966,080 moves, about 18
      hours of play. `test_libsm64_track_movie.cpp` checks the index against a count
      kept frame by frame on the game, a pause among the frames. On the track movie
      the platform starts at frame 3116. Its index is 148 at frame 3263, where the
      pipeline's corners are imported, and 164 at the stages' start.

      The contact. The game's state shows what Mario touches when a frame ends: his
      floor, his wall, his ceiling and his platform. His update makes collision checks
      from its start to its end. Before his action runs, the game pushes him out of
      the walls near him and finds his floor and his ceiling
      (`update_mario_geometry_inputs`), and it keeps none of those walls. The action
      then moves him in up to four quarter steps, each with checks of its own. So what
      he met on the way is gone by the frame's end. The track movie has such a frame.
      The last frame that ends with the platform under Mario is 3132, at index 17. On
      the next frame
      he is still over the platform when his update begins and has walked off it when
      the frame ends, and the game's state shows nothing of the platform. That is why
      the detection is the corner's, as the maintainer expected it would have to be. A
      contact is a collision check of Mario's that accepts one of the platform's
      triangles: a wall that pushes him, or the first floor or ceiling a search of the
      objects' triangles stops at, however far from him. The three copied list
      searches note it where they accept a triangle (`NoteContact`). A frame with a
      contact writes the platform's index into the corner's state
      (`trackPlatformContactIndex`, -1 for none). The record is part of a savestate,
      and a script reads it through `ReadState` like any symbol. The checks another
      object's update makes are not Mario's and are not noted: the bully looks for its
      own floor and walls. The camera's are not Mario's either. The C-up mode looks
      for room for the camera when it ends, after the frame's record is taken, so
      those checks are never recorded.

      The activation. A contact counts from the platform's index 100 on
      (`BitFsTrackPlatformContactFrom`). The maintainer asked for such a threshold and
      named no number; 100 is the agent's choice, from the numbers that follow. Mario
      starts the platform by standing on it,
      and in the track movie his last contact with it then is at index 18, on frame
      3133. At index 100 the platform has moved 1,000 units of the 2,300 to where it
      comes alongside the first pyramid, at about index 230. The pipeline's corners
      are imported at index 148, so on the committed config every contact a stage
      records counts.

      What the flag covers. The ending's corner plays every frame from its import on:
      the fixer's and the oscillations' inputs, then its own. So the flag covers them
      all, up to the frame before the squish. The squish's own frame is played only by
      the probe, under a bully push, so the probe reads the record after that frame
      too. After the search the pipeline plays every other push that cancels the
      squish (4.31), and sets the flag where Mario touches the platform under one of
      those. A row without a contact has none under any push it lists. The stage
      prints the count: "track platform: Mario touches it in n of the m squish
      cancel(s), in k of them only on the squish's frame, under a push other than the
      search's". The replay of the pushes also checks the flag against the search's
      record, with the squish's other values, and a difference stops the run as a
      desync.

      Where a value is left out. The contact is known only to a stage on a corner with
      the platform among its objects. A stage on the game, or on a corner without the
      platform, leaves `trackPlatformContact` out. `trackPlatformIndex` is left out on
      a corner without the platform. The solutions database has both as columns at the
      end of its squish cancels, a boolean and an integer, empty where the solution
      has no value and in every row published before. A run that has the values
      replaces stored rows of the same squish cancels that lack them, by the rule for
      duplicates (4.7): checked in a scratch store with two runs of the determinism
      check's config, where the second run's 61 rows replaced the first's.

      That the record misses nothing is checked without the game, which has no record
      to compare with. Two corners play the same fuzz from one frame of the track
      movie, one with the platform and one without it, and the platform is put beside
      Mario at every segment's start. On every frame with no contact recorded so far
      the two have to be the same, Mario, the pyramids and the camera. No game is
      played, so the run is twenty times the fuzz's frames. On 2026-12-06, at
      `TASFW_PARITY_FRAMES` of a million: 20,000,000 frames in 362,363 segments;
      13,426,429 frames before a contact, every one the same on both corners; 169,463
      segments with a contact, 161,537 of which end with the two corners different.
      So the record is not empty either: nearly every contact it has changed what
      followed. A second run places the bully on Mario for one frame, as the probe
      does, with the platform beside them: 831,308 such frames, 112,088 of them a
      knockback; 23,954 with a contact recorded, after 23,287 of which the two Marios
      differ; the other 807,354 the same on both corners. That is the case of the
      bully's own checks, which are not recorded: on the one frame the probe plays,
      nothing the bully met reaches Mario.

      On the committed setup no squish cancel touches the platform. An ending of
      100,000 shots from 40 hand-overs of 2026-12-06, with the platform among the
      corner's objects: 13,060 squish cancels in 92 s of search, all 13,060 reproduced
      by the game, none with a contact, under any of their 536,714 pushes. On the
      frame before the squish Mario was at z from -509.7 to -483.0, so 177 to 204
      units from the platform's wall, and the platform's index was 496 to 523. The
      1,495 squish cancels off a dive recover have an index 3 lower than the frame
      count gives, the three frames of their pause. The determinism check's run, on
      the fourth example movie, has the platform on its second lap: 61 squish cancels,
      the index 1,321 in each, no contact. With the platform among that run's objects
      its solutions, counts and first movie are the same as without it: 61 solutions,
      95,964 blocks, 962,814 scripts, 9,483,764 frame advances, 5,149 saves and
      1,412,670 loads, in 25 to 26 s either way.

      What it costs (docs/performance-changelog.md, 2026-12-07). The record adds
      nothing to a savestate: it is in six bytes of the corner's state that were
      padding, and the state is 41,904 bytes as before. A frame with the platform far
      from Mario costs what it did, 1.80 us on the perf suite's corner row before and
      after. With the platform among the corner's objects and passing the pyramid, a
      frame costs about a tenth more, 1.50 us against 1.34. That is the platform's
      update, its ten triangles while Mario is within 1,000 units, and his checks
      that look at them. The committed `dr` stage takes 1.1% longer with the platform
      among its objects than without it, for the same search. Two rows of the perf
      suite measure the frame both ways from now on
      (`BM_BitfsCorner_TrackFrameAdvance`; docs/performance.md, Tier B).

      Checked again on the build as it is now, 2026-12-07. The long runs above were
      made on 2026-12-06. After them the record was moved inside the state, into
      those six bytes, and the two sleeping branches were changed. So the corner's
      cases were run once more at a million frames each (`TASFW_PARITY_FRAMES`, the
      test filter `*BitfsCorner*,*track*`): the parity cases with the game, on the
      pyramid movie and on the track movie, and the two runs of the corner with the
      platform against the corner without it. All 22 test cases passed, 704
      assertions, and every count of those long runs came out as given above.

      The pipeline's own cases (`bitfs-turn --test`, MSVC) were run on that build too,
      all but the every-corner case: 34 cases in 39 minutes. One failed because of
      this change and is fixed. The push export's case works the pushes out a second
      time on three copies of the game, to show that the corner gives the game's
      pushes. It did that under the stage's own config, which says corner, so the
      pushes asked the game for the corner's record of the contacts and the game has
      no such symbol. The case's game context now names a stage on the game
      (`Tests.cpp`), and the four export cases pass. Three more cases fail, and fail
      on the commit before with the same output line for line (4.43). Two of them
      show something about this change. The fixer's regime case runs on the game, in
      all four corners. It solves the same 22 of its 26 sub-cases, with the same
      hand-overs and the same frame advance counts. So taking the rule out changed
      nothing there, in corners 1 and 4 either, where the rule could apply. The five
      hand-overs case runs the fixer and the oscillation stage on the corner, in
      corner 3. With the platform among the corner's objects it gives the same
      hand-overs and the same first oscillations as the commit before gives without
      it.

      The checks before the quarter steps. The maintainer asked (2026-12-07): "it's
      not just quarterframes but also the initial pre-qf check in update geo inputs,
      is that also accounted for?" It is, because of where the note is made: inside
      the three list searches, which every check of Mario's goes through, not in the
      code of a step. A test case of its own now shows it (`test_libsm64_parity.cpp`,
      "a wall of the track platform that pushes a standing Mario before his action
      runs is a contact"). An idle Mario takes no step, so the checks before his
      action are the only ones his update makes. The platform is written beside him
      with a wall of its box 30 units away. The game moves him 14.9 units, out to 50
      from the wall, and nothing it keeps of him shows the platform afterwards. The
      corner moves him the same way and records the contact at the platform's index,
      366. With the wall 80 units away nothing is recorded. The long run of the
      corner with the platform against the corner without it checks the same thing
      less directly: a push that was not recorded would move one Mario and not the
      other. Both compilers pass the whole suite with the new case, 148 test cases
      and 8,041 assertions.

      Listing Mario's checks outside a step for that answer showed a wrong comment in
      `BitfsCornerGame.hpp`. It said the camera makes no check in the modes the
      corner has. The C-up mode's exit makes some. They were never recorded, and the
      comment now says why.

      A punch and a push. The maintainer named two more interactions (2026-12-07): a
      punch, which can collide with a wall, and a bully push of the probe that takes
      Mario into the track platform and still cancels the squish. He ruled: "if any
      successful probes involve the track platform the flag should be set". The code
      already did both, for the reason above: each is a wall check through the same
      list search, and the flag is set under any push a row lists. But no test showed
      either, and no run had ever had such a push. Two tests show them now.

      The punch (`test_libsm64_parity.cpp`, "a punch that finds a wall of the track
      platform is a contact"). While Mario punches, the game looks for a wall within
      5 units of a point 50 units ahead of him and 80 above his feet
      (`check_kick_or_punch_wall`). It does so before his action runs, in no step.
      The ending punches on purpose, in its `PUNCH_CANCEL` move. The test writes a
      wall of the platform 2 units past that point before every frame of a standing
      punch, on the game and on the corner. The wall's lower edge is 76 units above
      Mario's feet, over the 60 his own checks reach to. Four frames after the B
      press the game turns the punch into the moving punch, at a speed of 39
      backward. The corner's Mario is the game's on every frame. The corner records
      the contact on that frame and not before, at the platform's index, 370. On
      that frame Mario slides 13 units up the slope, so the test follows his quarter
      steps: each is still under the wall or too far from it, and the punch's check
      is the only one that can have found it. With the wall 12 units past the point
      the punch finds nothing and nothing is recorded.

      The push (`bitfs-turn --test`, "export-pushes: a push that takes Mario against
      the track platform makes the squish cancel one that touched it"). The bully's
      push ends with a wall check where it lands Mario (`push_mario_out_of_object`).
      The test runs the ending from the fourth example's last crossing three times,
      300 shots each, every run on a corner of its own. The first run is the stage
      as it is: 11 squish cancels, none with a contact. Before the other two the
      platform is written onto the corner, before any script, on a track of the
      test's own, so that a wall of it arrives beside the squish on the squish's
      frame. A wall pushes Mario out from 50 units. In the second run the wall is at
      x -2314, where only the longest pushes land him within 50 of it. That run has 8
      squish cancels. The search set a contact on none, and working out the pushes
      afterwards set it on 5; the other 3 have none. In the third run the wall is at
      x -2246, just within 50 of where the search's own push lands him. That run has
      4 squish cancels, and the search set the contact on all 4. In 2 the contact was
      made under the search's own push. In the other 2 Mario's own frames had made
      one already: the wall passes through the low end of the squish edge, where he
      runs before he leaves it. Those contacts are at the platform's index 1,311 and
      1,318, and the frame before the squish has 1,321. The test tells the two kinds
      apart by the corner's record at the squish cancel's last frame, before any
      push. The three runs' searches differ, because the platform is in the way of
      other states of the search too. In all three runs the replay of the pushes
      agreed with the search about the contact; a difference there stops a run as a
      desync.

      Both compilers pass the suite with the punch's case, 149 test cases and 8,193
      assertions. `bitfs-turn --test` has 36 cases now. Its three export-pushes
      cases pass on both compilers, 3,756 assertions in 15 seconds. Its other cases
      were not run again: only `Tests.cpp` and a test file changed.

      **Done 2026-11-24: the first oscillation from the track movie's hand-over.** On
      the track movie the pipeline did not get past the first oscillation ("no solutions
      at target oscillation 1"). The cause was the config's `legExitSpeed` of 27.5. The
      track movie only exposed it.

      The first oscillation has a deadline. The leg runs against the steeper axis of
      the hand-over's normal, z here, and that axis steps toward flat by 0.01 on every
      frame until Mario is back past the equilibrium point on it. The stage refuses a
      normal under `minAxis`, 0.05, on an axis. So the hand-over's z sets how many
      frames the leg, the turnaround and the way back may take together: 25 to 30 from
      the fixer's hand-overs. `legExitSpeed` is the speed at which the leg ends, and so
      the least speed the first oscillation turns around at. At 27.5 the leg took 8 to
      11 frames. The turnaround took 9, a frame for every 3.3 of speed, since Mario
      faces downhill on the first oscillation. The way back took about 10, because he
      stops 120 to 180 units past the point. That is 27 to 30 frames. A hand-over taken
      a frame sooner after the rest, which has less speed and so a longer leg, or one a
      step flatter on z, left too few. The fixer's search is exact to the float, so a
      start 0.6 units off gives such a hand-over: the track movie's is taken 5 frames
      after the rest where the pyramid movie's is taken 6, and its z is a step flatter.

      Measured from the track movie's hand-over at 27.5: the leg ended soonest with 16
      frames left and the turnaround with 7, and on the last frame Mario was still 43
      to 100 units short of the point on z, getting 11 to 13 units nearer a frame.
      Lowering `minAxis` to 0.02 or to 0 did not help (none in 10 runs): the limit was
      not too high, the oscillation was too long. Lowering `legExitSpeed` did. The
      first oscillation's solutions follow the frames left for the way back: full from
      16 to 22, 321 to 364 at 24, 123 to 237 at 25, none at 27.5 (README.md, "The first
      oscillation's deadline", has the table).

      The eleven hand-overs, the dr stage run from each with the committed settings but
      for `legExitSpeed`. The last two columns are the solutions of the first
      oscillation's pass in its 20,000 shots, a number for each seed: seeds 31 to 33 at
      27.5, with 6 and 34 to 36 on the first and third rows; seeds 51 and 52 at 17.5,
      and 6, 31 and 32 on the first row. "At the hand-over" and "after the leg" are the
      frames the first oscillation has left there, the second where the leg at 27.5
      ended soonest:

      | Movie, `minXzSum` | Frames after the rest | Normal (x, z) | Tilt | At the hand-over | After the leg | At 27.5 | At 17.5 |
      |---|---|---|---|---|---|---|---|
      | pyramid, 0.5 | 6 | (-0.2273, -0.3378) | 0.565 | 28 | 19 | 50, 24, 34, 9, 20, 12, 22 | 943, 981, 912 |
      | track, 0.48 | 6 | (-0.2173, -0.3078) | 0.525 | 25 | 15 | 0, 0, 0 | 1,000, 1,000 |
      | track, 0.5 | 5 | (-0.2173, -0.3278) | 0.545 | 27 | 16 | 0 on all seven | 1,000, 1,000 |
      | track, 0.51 | 5 | (-0.2373, -0.3078) | 0.545 | 25 | 14 | 0, 0, 0 | 1,000, 1,000 |
      | track, 0.52 | 6 | (-0.2373, -0.3478) | 0.585 | 29 | 20 | 1, 5, 5 | 534, 516 |
      | track, 0.53 | 5 | (-0.2473, -0.3378) | 0.585 | 28 | 18 | 0, 0, 0 | 744, 765 |
      | track, 0.54 | 6 | (-0.2573, -0.3278) | 0.585 | 27 | 19 | 23, 0, 6 | 381, 378 |
      | track, 0.55 | 6 | (-0.2673, -0.3378) | 0.605 | 28 | 19 | 0, 0, 0 | 276, 267 |
      | track, 0.56 | 5 | (-0.2573, -0.3278) | 0.585 | 27 | 17 | 0, 0, 0 | 669, 571 |
      | track, 0.58 | 5 | (-0.2673, -0.3578) | 0.625 | 30 | 19 | 0, 0, 0 | 235, 180 |
      | track, 0.5 and the pyramid movie's hand-over named (`restX`, `restZ`) | 5 | (-0.2673, -0.3378) | 0.605 | 28 | 18 | 0, 0, 0 | 358, 286 |

      At 27.5 the six hand-overs with 18 frames or fewer after the leg gave nothing. Of
      the five with 19 or 20, the three at a tilt up to 0.585 gave 1 to 50 and the two
      over 0.6 gave nothing. The tilt sets a second limit: the leg's other axis
      steepens on every frame, and the platform's low end goes under the lava (4.6).
      That is also why the counts at 17.5 fall with the tilt. At 17.5 the dr stage went
      on to its 1,000 solutions from every hand-over at a tilt up to 0.585, and to 282
      to 395 from the three over 0.6. At 20 the counts are the same within a run's
      spread (161 to 1,000).

      What was changed. `legExitSpeed` is 17.5 in the config again, the value it had
      until 2026-11-20, with the reason in its comment. The stage prints the frames the
      first oscillation has left with the leg's result
      (`Scattershot_BitfsDr::FirstOscillationFramesLeft`). A case of `bitfs-turn --test`
      runs the leg and the first oscillation from five hand-overs on the config's own
      settings, the fixer's tilt floor at 0.48 to 0.56: 1,000, 570, 356, 247 and 209
      solutions within 4,000 shots, each replayed on the game, in seven and a half
      minutes. A setting that takes the first oscillation away from some hand-over
      fails there. The every-corner case could not catch this one, since it puts the
      measured setup over the config's.

      The committed config, run whole on the track movie (2026-11-24, seed 6, 16
      threads): the fixer's hand-over at frame 3365; 1,000 oscillation solutions in 24
      seconds; 100 final hand-overs in the usual cell, (-0.18, -0.49), at 22.4 to 35.6
      of speed; 19 squish cancels off the +z edge, and 84 and 148 in two more runs of
      that stage from the same hand-overs. Every solution of every stage replayed on
      the game. That run also had the two stages for the +x edge the config carried
      that day (87 hand-overs, 469 squish cancels, 27 minutes in all); they are out of
      the config since (4.27). The rule in the stages is not involved in any of this:
      in corner 3 it never applies.

      Not built: a US track movie. `m64splice` would make one from `1keyU.m64` and the
      track movie, as it made `bitfs-pyramid-us.m64`; nothing needs it yet.

      Still open, from the work of 2026-12-06:

      - The threshold is one number in the code, 100, and a row stores only the flag.
        A reader who wants another threshold cannot have it from the store. Storing
        the index of Mario's last contact itself (empty for none) would allow that,
        and the flag would then be a comparison a view makes. Not built: the
        maintainer asked for a flag.
      - Two squish cancels are duplicates by their state, and the state does not
        hold the two new values (4.7). The store keeps one copy, with that copy's
        own inputs, contact and index. A second copy that reached the same state
        another way is left out, also when it differs in the contact (only one of
        the two touched the platform on its way) or in the index (one of them
        paused and the other did not, or they come from two source movies). No such
        pair has been seen.
      - The record is of Mario's own collision checks. The probe's bully makes its
        own after Mario's update, unrecorded. With `probeFrames` at 1, the committed
        value and the default, nothing the bully met can reach Mario, which the
        second control run above shows. With more frames a bully that met the
        platform could push him differently on a later frame with no contact
        recorded. A stage that raises `probeFrames` needs the bully's checks
        recorded as well.
      - The stage's CSV has no column for either value, so the viewer of a run
        cannot filter by them; the database viewer can. `scripts/ending_coverage.py`
        does not count them either.
      - The corner's parity with the US game is checked by nothing. The copies have
        the other versions' form of every `VERSION_JP` branch but the three that ask
        `gameIsJapanese`, so on the US game the corner should be right as it was.
        But every parity case runs on the JP game: the tests' run on the US game is
        five cases, none of them a parity case.
      - The corner test's contact case and the control runs need the track movie
        and the JP game. Nothing runs them on the US game: there is no US track
        movie (above).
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
      2026-11-28, on the maintainer's question: does the probe test pushes near the
      shortest one the game allows, and the range of directions at each distance? It
      did neither, and a run rejected squishes that a push would cancel. Fixed
      2026-11-29; what was built and what it changed is at the end of this item.

      What the game allows. A bully knocks Mario back only when its centre is within 63
      units of his. 63 is the small bully's hurtbox radius, and Mario has none
      (`detect_object_hurtbox_overlap`; further out the bully carries
      `INT_SUBTYPE_DELAY_INVINCIBILITY` and `interact_bully` does nothing). The knockback
      then sets Mario 115 units from the bully's centre (73 + 37 + 5), on the line from
      the bully to him. So a push, the distance the knockback moves him, is more than 52
      units and at most 115. This is also why the first tests found that a bully at 0.6
      of the 115 and over never touched him (4.11, 2026-10-06): 0.6 of 115 is 69.

      What the probe tried until then. Three pushes, of 57.5, 69 and 80.5 units, each in
      one direction: along the edge downhill, turned in so that Mario lands about 5.6
      units inside the edge. That is the middle of the strip the squished walk can use,
      from 2.5 to about 9 units inside. Nothing from 52 to 57.5 was tried, and nothing
      over 80.5. `CatchPlacements` also refused a push that lands within 3 units of the
      top's end, the corner where the squish edge stops. Every other bound added its
      slack, so that the game's rounding never refuses a squish cancel. This one took
      it off.

      Measured with a sweep written into the probe for this and taken out again. It ran
      on each frame on which the stage expects the squish on the next one, which is the
      frame the probe runs on (a catch frame, below), where the side's normal y was over
      -0.51 and Mario was in the air. There it tried 270 pushes in the game. The pushed
      spot, where the push lands Mario, went from 47.5 to 115 units along the edge in
      steps of 2.5, and from 1 to 10 units in over the platform in steps of 1. One run
      of the committed ending from the hand-overs saved on 2026-11-25: 500,000 shots, 82
      solutions, 155,504 distinct catch frames. The sweep did not change what the search
      finds: the same run without it gave 86 solutions.

      Some push cancels the squish on 186 of those frames. The probe's three cancel it
      on 100. The 86 it misses are all near the low end of the squish edge, the corner
      the push goes toward. Under a steep side, by how far along the edge the top's end
      is from Mario:

      | The top's end, units from Mario | Catch frames | Some push cancels | The three cancel |
      |---|---|---|---|
      | under 48 | 14,769 | 0 | 0 |
      | 48 to 52 | 151 | 1 | 0 |
      | 52 to 56 | 132 | 51 | 0 |
      | 56 to 60 | 117 | 33 | 0 |
      | 60 to 64 | 61 | 15 | 14 |
      | 64 and over | 236 | 86 | 86 |

      The falls come down at that end of the edge, most of them too near it for any
      push. The game cancels a squish from 52 units out, and the probe finds none
      nearer than 60: 5.5 units for its shortest push and 3 for the slack. The catch
      frames are dense there, so those 8 units hold 84 of the 186.

      - Distance. The shortest push on the grid, 52.5, cancels the squish on every one
        of the 186. On half of them (95) the shortest and the longest push that cancel
        it are under 10 units apart. No frame needed a push over 80.5 here. A long push
        is for a Mario further under the top, and here the top was 78 to 96 above him:
        the top falls 0.27 to 0.36 a unit along the edge, so 52 units already lower it
        by 14 to 19.
      - Direction. On 170 of the 186 a push aimed at the middle of the strip cancels
        the squish, which is where the probe aims. On those the whole strip does, six
        to eight of the ten depths tried. The other 16 are within a unit or two of the
        top's end. There only the shallow end of the strip is left, one depth of the
        ten (two on 2 of them): the least angle, at the least distance.
      - By approach. The slide to the edge: some push cancels the squish on 145 frames,
        the three on 60. The brake: 41 and 40. The dive recover: none. Of its 12,089
        catch frames under a steep side, all but 2 are under 52 units from the top's
        end, so no push reaches the top from them. That looked like the whole reason
        its squish cancels are rare. It was not: see the runs after the change, below.
      - The frame the probe runs on is not the problem. A second run asked the game on
        every fall frame on which the stage expected no squish (the side's normal y
        over -0.51, Mario in the air): 10.4 million frames in 40,000 shots, and the
        game squished him after none of them. A run of 200,000 shots before it found
        none either.
      - The saved solutions agree. Of the 778 squish cancels of the run of 2026-11-25,
        446 were made with the 57.5 push as the only one `CatchPlacements` offered.
      - The 86 frames are not 86 lost squish cancels (worked out 2026-11-29). A move
        that ends on a refused state is tried again with another stick, so one fall is
        counted once for every retry. Grouped by fall (the same frame, height, vertical
        speed and normal), the 186 frames are 21 falls. On 18 of them the three pushes
        cancelled the squish on some frame, and 70 of the 86 missed frames belong to
        one fall. So the loss was 3 falls of 21.
      - The search also kept away from those catches. The fall to the catch ranked a
        squish that `CatchPlacements` had no push for below not being squished at all.
        So where it had the choice, it took a stick that was not caught within 60 units
        of the end, and such a fall never showed among the catch frames at all.

      The two examples' catch frames were swept on a finer grid (steps of 2.5 and 0.5,
      the northeast and the southwest example, both at frame 4449). The squish is
      cancelled with the pushed spot from 52.5 units along the edge, and 2.5 to 8.5
      units in over the platform. Nothing at 50 or under cancels it. The far limit is
      where the top stands 100 above the lava: 102.5 units along on the northeast
      example, 92.5 to 95 on the southwest one.

      Built 2026-11-29, on the maintainer's answers to two questions: a squish cancel
      counts when only one push within a unit gives it, and a solution does not record
      the range of pushes yet (both are 4.31). `CatchPlacements` offers 26 pushes,
      evenly from the shortest the game allows to the longest: from the bully 0.1
      inside its 63 units of reach, a push of 52.1, to the bully 0.1 from Mario's
      centre, a push of 114.9. Each push goes in five directions: the pushed spot in
      the middle of the strip, half a unit inside either end of it, and half a unit
      outside either end, because the edge the strip is measured from is good to a
      unit. The probe plays them in that order, the shortest push first, and stops at
      the first that cancels the squish. The slack at the top's end is the edge's, 1
      unit, and is added. `LeastEdgeHeight` uses the same shortest push, which puts
      the low end of the aim's window of heights about 2 units lower. The bully's and
      Mario's radii are read from the objects (`PushRange`). `Catch` in the CSV now
      counts up to 130 pushes, so the viewer shows it as a range, not as checkboxes.

      Checked:
      - The 63. A case of the parity tests places the bully 40, 62, 62.9, 63.1, 64 and
        100 units from Mario. It knocks him back from the first three and not from the
        others, and the game and the corner agree after every one.
      - The sweep again, on a finer grid (the pushed spot every 1.25 units along the
        edge and every 0.5 in), a full run each. With three directions a push the
        probe missed 2 of the 92 catch frames on which a push cancels the squish.
        Both were at the top's very end, where the spot that cancels the squish is up
        to a unit shallower than the strip's end by this geometry; hence the two
        directions outside the strip. With five it missed none of 72, and cancelled
        the squish on 3 frames where no push of the grid did. By fall: 25 and 29
        falls in the two runs, and on every one the probe cancels the squish on some
        frame.
      - The direction decides now and then. In those two runs the probe cancelled the
        squish on 165 frames. On 151 of them the first push it tried did it. On the
        other 14 it took a later one, mostly another direction of the shortest push.
      - The examples. The cases of `bitfs-turn --test` on the two example movies pass;
        the first push tried cancels the squish on both.

      What a run finds, before and after. The ending alone from the 38 hand-overs
      saved on 2026-11-25, 500,000 shots, 16 threads, the corner resource; every
      solution of every run replayed on the game. Four runs of the build before the
      change, seven after it (two of them with three directions).

      | | Before | After |
      |---|---|---|
      | Squish cancels | 82, 86, 40, 73 | 86, 59, 64, 71, 46, 51, 36 |
      | Lineages | 17, 41, 16, 19 | 30, 31, 29, 28, 21, 32, 26 |
      | The brake's squish cancels, and their lineages | 35 from 16, 56 from 38, 27 from 14, 37 from 13 | 68 from 19, 45 from 27, 41 from 21, 41 from 21, 33 from 18, 46 from 27, 23 from 15 |
      | The slide's | 47 from 1, 30 from 3, 13 from 2, 36 from 6 | 12 from 5, 13 from 3, 19 from 5, 28 from 6, 13 from 3, 2 from 2, 5 from 3 |
      | The dive recover's | none in any run | 6 from 6, 1 from 1, 4 from 3, 2 from 1, none, 3 from 3, 8 from 8 |
      | Normals at the squish | 4 in every run | 5, 5, 5, 5, 4, 5, 5 |
      | Cells of the coverage (`scripts/ending_coverage.py`) | 31, 42, 23, 30 | 34, 33, 37, 39, 29, 30, 28 |

      - The dive recover has squish cancels now: 24 from 22 lineages in the seven
        runs, none in the four before. All are at one normal, (-0.207, -0.218), which
        no other approach reaches. In the two sweep runs every catch frame of the dive
        recover on which the probe cancels the squish is 51.5 to 59.2 units from the
        top's end, the band the three pushes refused. Its falls come down there.
      - A run does not find more squish cancels: 40 to 86 before, 36 to 86 after. It
        finds a few more lineages: 23 a run before on average, 28 after.
      - The slide has fewer squish cancels for each lineage: 126 from 12 lineages
        before, 92 from 27 after. A lineage's squish cancels differ only in the fall.
        The likely reason, not verified: a fall whose catch was refused used to be
        tried again with other sticks until one was caught further up the edge, each
        a state of its own, and now the first catch is the solution.
      - Time and work do not differ in a way that shows. Taken in turn, each run
        alone: the build before 504 and 457 s, the build after 516 and 403 s, with
        1.21 to 1.26 billion frame advances in each. The game's own cost of a frame
        advance went from 3.1 to 2.6 microseconds over those four runs, so the
        machine's drift is larger than any difference between the builds.

      The band case of `bitfs-turn --test` (4.11) runs 400 shots since this change. At
      100 shots its search with `landingBand` on landed 7 dive recovers before the
      change and none after it, because the lower end of the aim's window moves a
      deterministic search's draws; at 200, 400 and 800 shots it lands 2, 7 and 8.

      Not verified: a build with GCC; the other edge (`"targetEdge": "z"`); the stages
      before the ending, which the change does not touch. The perf suite does not run
      the ending (its Tier D stages are `tilt-target`).
- [x] **4.31 How much room a squish cancel leaves the bully.** Done 2026-12-04, with the
      solutions database's fifth pull request (4.7). A solution carries the pushes that
      cancel its squish, as the game plays them. After an ending's search the pipeline
      plays every placement the catch admits on the frame before each squish
      (`BitfsScEndingPushes`) and lists those that cancel it, by their numbers in the table
      of pushes, which give each push's distance and angle of collision; `pushShortest`
      and `pushLongest` are the shortest and the longest distance. It plays them on the
      stage's own resource, the corner for the committed config, which plays them as the
      game does, bit for bit (the maintainer, 2026-12-04; a test compares the two).
      `scripts/ending_coverage.py` counts a run's squish cancels by them. On an ending of
      100,000 squish cancels from the `dr-final` hand-overs of 2026-12-02:
      - 31.4 pushes a squish cancel, from 1 to 88, of 55.4 placements played.
      - The units from the shortest push to the longest: under 5 for 18,012, the whole
        range of 60 or more for 14,043.
      - Every push within a unit of the shortest, the squish cancels the maintainer wants
        tracked: 9,880, from 1,338 lineages.
      - The shortest push is under 55 units for 94,062. The angles at it are 4 to 7
        degrees wide for most.
      - By approach, the pushes each and the units between the shortest and the longest,
        on average: the run off 71.5 and 57.8, the brake 38.0 and 30.0, the slide to the
        edge 22.4 and 16.8, the dive recover 12.3 and 8.7.

      The maintainer's two
      decisions on 4.30 (2026-11-29). A squish cancel counts when only one push within
      a unit gives it, but such squish cancels are to be tracked eventually. And a
      solution is to record the range of pushes that cancel its squish, eventually.
      Neither is built. What there is: the probe stops at the first push that cancels
      the squish and records that one (`probeIndex`, `probeDx`, `probeDz`), and the
      CSV's `Catch` counts the pushes the geometry admits, not the ones the game
      confirms. What 4.30's sweep found: of 186 catch frames on which some push cancels
      the squish, 95 have under 10 units between the shortest and the longest push that
      does, and 16 have one depth of ten a unit apart, at the shortest push only. Done
      when: a solution carries the pushes that cancel its squish, as played in the game
      (the shortest and the longest distance, and the directions at them), and
      `scripts/ending_coverage.py` counts a run's squish cancels by it. The maintainer,
      2026-12-03: the pushes are worked out when a run's solutions are exported, not in
      the search, so the ending's probe stays as it is, and they do not go into the
      stage's CSV for now. The solutions database stores them as a list in the squish
      cancel's row: for each push that cancels the squish, its row in a table of every
      push distance at every angle of collision the knockback tells apart (4.7;
      docs/solutions-database.md, "The table of pushes, and a squish cancel's pushes").
      The export places the bully through a metric script derived from the ending's that
      plays every placement through the probe's own step for one placement
      (`ProbeOnce`), so that the probe itself does not change; the maintainer extended
      hard rule 1's exception to it the same day. The export works each push's angle
      out as the game does (`pushAngle`; docs/solutions-database.md, "The bully pushes
      are stored").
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
- [ ] **4.33 The boost and the crouch slide.** Built 2026-11-30 on the maintainer's
      word: a move for the dive recover that uses its speed to make the brake's approach
      faster, and the crouch slide as an option after such a landing. Both are in the
      ending. On the committed setup neither finds a squish cancel, the boost is off in
      the committed config, and the reasons are measured below.

      **The boost.** A dive recover taken early for its speed, not to land at the squish
      edge. The dive adds 15 to Mario's speed, 48 at most, and the rollout keeps it. A
      landing stop's first frame still has that speed, and a stick on it turns the stop
      into a run at that speed on the same frame. A walk reaches 32 by itself. On the
      tilted top the game does not slow a faster run back to 32: such a run changes only
      by what the slope gives or takes, under a unit a frame. So the run after the
      landing can be at the edge sooner than a run at 30 to 35, and brake there. The
      moves: `BOOST_DIVE` (the turn toward the squish
      edge, as far as the speed allows, and the dive with the pause buffer), then
      `ROLLOUT` and `LANDING` as after the dive recover's dive, then on the landing's
      first frame `RUN_TO_EDGE` (the run goes on), `CROUCH_SLIDE` or `HOLD_BACK` (a
      turnaround at that speed). The metric script calls the frames after such a landing
      boosted (`boosted` in its status, `Boosted` in the CSV, `boosted` in a solution;
      `scripts/ending_coverage.py` puts "boosted" before the approach's name). The run
      after it is the run again (`SWING`), so every approach the stage has may follow
      it. A boosted run's brake is offered as much further out as a turnaround from its
      speed needs (`BoostBrakeReach`).

      The stage tells a boost from the dive recover by where the rollout can land. The
      dive recover's dive is taken only where some held stick lands within 30 units of
      the squish edge (`DrLandingReach`). The boost's is taken only where none does and
      one lands with room to slow down in. The room depends on the landing's speed
      (`SlideRoom`): what a crouch slide from that speed covers straight up the top
      before it is down to the speed a leave may have, 130 units from 46 and 60 from 32.
      The rule that refused a dive recover's landing further inside than 30 units (4.11,
      2026-10-12) now keeps such a landing on its first frame, which is the boost's, and
      refuses the stop after it.

      **The crouch slide.** Z on a run, with the stick held and not back. It is the
      dive's slide without the dive. The move `CROUCH_SLIDE` runs toward an aim on the
      squish edge and presses Z on the first frame from which a slide, played in the
      game with one stick held, carries Mario off the squish edge no faster than
      `maxLeaveSpeed`. `SLIDE` is its second move, as it is the slide to the edge's. It
      is offered on a boost's landing frame and on the boosted run after it. The
      approach is `CROUCH_SLIDE` in a run's CSV and solutions. The random frame no
      longer presses Z: with the crouch slide an action the stage keeps, a random Z
      would begin one anywhere on the run, with nothing to follow it.

      **The mechanics, pinned** (`bitfs-turn --test`, two cases on the fourth example).
      A landing at 45.69, 26 units inside the squish edge: after a stick 44.83 (the run,
      less the slope's 0.86), after a stick and Z 39.68 (the crouch slide, on the same
      frame), after a stick held back 40.83 (the turnaround, 4.86), with no stick 0. From
      a run at 33.85 across the slope: the crouch slide 29.83, 25.91, 22.79, 20.55, the
      turnaround 28.93, 24.02, 19.11, 14.19. So the crouch slide brakes harder than a
      turnaround only when it is fast and headed straight up the slope. From a run's own
      speed the turnaround is the faster brake. Z with no stick is the brake, and with
      the stick back the turnaround. And a rollout does not land sooner for a stick held
      back: on the same dives it landed with the stick held ahead and flew past the edge
      with it neutral or held back, because a slower Mario has less of the slope rising
      under him each frame.

      **Measured on the committed setup.** The ending alone from the 30 hand-overs of
      2026-11-30 (normal (-0.087, -0.528), crossings at 20 to 33 of speed), 250,000
      shots, 16 threads, the corner resource, `maxSolutions` raised so that no run ends
      early, the runs taken in turn (off, on, off, on, off, on):

      | | Boost off | Boost on (`boost` 1, `crouchSlide` 1) |
      |---|---|---|
      | Squish cancels | 403, 689, 664 | 333, 147, 118 |
      | Lineages | 91, 86, 151 | 31, 41, 46 |
      | of the dive recover | 66, 65, 106 | 23, 30, 37 |
      | of the brake | 21, 20, 42 | 7, 10, 7 |
      | of the slide to the edge | 4, 1, 3 | 1, 1, 2 |
      | after a boost | | 0, 0, 0 |
      | Boost landings | | 2,426, 1,488, 2,588 |
      | Time | 141, 123, 146 s | 115, 136, 130 s |
      | Blocks | 1.84, 1.75, 2.01 million | 1.42, 1.76, 1.60 million |

      With the boost on, a run has about a third of the lineages. The boost's dive is
      offered on most frames of the early run, and a pellet that draws it either fails
      or follows a boost, which ends without a squish cancel, so the run's own
      approaches get fewer pellets. With both weights at 0 the stage finds about as
      many lineages as before the change: 86 to 151 in 250,000 shots, against 229 in
      the maintainer's run of 500,000 shots that day. A build of the
      stage as it was before the change was not run beside these. Every squish cancel
      was replayed on the game.

      **Why a boost does not fit there.** Three things, each measured.
      - Room. A crossing is 388 units from the squish edge, and Mario heads 40 to 55
        degrees off the line to it, four or five frames of turning. A turn costs about
        half a unit of speed a frame and the crossings are at 27 to 32, so the dive's 29
        allows only part of it. The dive and the rollout then carry 140 units or more.
        The boosts land 38 to 120 units inside the squish edge (the median 66), at 24 to
        42 of speed (the median 30.5), at frames 3615 to 3633 (the median 3626). The dive
        recover lands at the edge at frames 3616 to 3637 (the median 3629). So a boost
        is there two or three frames sooner, and 66 units short.
      - Where the boosted run goes. Counted in a run of 60,000 shots, in a build with
        counters that was not kept: 5,118 boosted states kept on the platform, 3,103
        departures from them, none kept. 1,984 left the platform without being past
        the squish edge: 1,697 of them at the -x edge, the one the run follows, and 287
        at the squish edge but still inside it by the face. The dive is taken before
        the turn is done, so the flight and the run after it still head toward the -x
        edge, and a turnaround keeps moving the way Mario faces while it slows. 821 left
        faster than `maxLeaveSpeed`. 243 left where the fall could not
        be squished while the side is steep, and 55 where the edge does not stand in the
        catch's window of heights.
      - The tilt. The squish needs the low end of the squish edge down to 150 above the
        lava. That comes from the tilt along the edge, which grows a step on every frame
        Mario is on the platform toward its low side, and shrinks a step on every frame
        he is above the band. The boosts land with 0 to 0.1 of it, the dive recovers
        with 0.1 to 0.2. A scratch model of the tilt alone, the normal stepped as the
        game steps it and the edge's height read from the face, says the same. On the
        run, the edge is low enough over a stretch of 12 units for a leave 21 frames
        after the hand-over and over 75 units at 24 frames, and after that the side is
        no longer steep. With four frames above the band the first such stretch comes
        at 26 frames. So a flight costs about two frames of that tilt for each of its
        own, and being at the edge sooner gains nothing by itself: the squish is
        possible on about four frames, and the pyramid's tilt says which. In the runs
        above every squish cancel has no frame to spare, or one.

      The fourth example has no room either. From its last crossing the search made no
      boost in 400 shots. Of 288 dive recovers played by hand from its final run (twelve
      start frames, none to seven frames turned up the slope first, the rollout's stick
      held ahead, neutral or back), nine landed, all 10 to 26 units inside the squish
      edge.

      **The crouch slide from the plain run**, tried and not kept. Offered wherever the
      slide to the edge is, with no boost before it, three runs of 250,000 shots took
      211, 211 and 213 seconds against 123 to 146, and had 22, 27 and 65 lineages
      against 86 to 151. One of them made 87,759 crouch slides and 307,733 states in the
      air after them: 13 were caught and none cancelled. From a run's speed the slide
      slows less than a turnaround, so it is at the edge no sooner than a brake.

      **A second dive recover after a boost** (the maintainer, 2026-12-01: in place of
      the crouch slide, another pause-buffered dive recover after any number of frames
      of the boosted run, none included, this one to the landing zone at the squish edge
      and further up the edge). Built on the dive recover's own three moves, its first under a
      name of its own, `SECOND_DIVE`: from the boost's landing frame, where a stick and B are the run at the
      landing's speed and its dive on the same frame, or from the boosted run after it.
      It asks no turn. It dives on the first frame from which the air model lands a
      rollout in the zone at the squish edge, and until then it runs on toward the aim.
      `ROLLOUT` and `LANDING` follow as they follow any dive. "Further up the edge" is
      built as a later catch. A second dive recover is at the edge before the tilt
      allows a squish, so the catch comes later, and by then the edge has sunk and
      stands in the catch's window further up. So the dive's aim and the landing spot
      the rollout steers for are worked out for a later frame than the dive recover
      uses. How much later is drawn for each dive: a share of the frames the tilt still
      has (`Recover.wait`, `AimFrames`). A share of none gives the dive recover's own
      aim. A share of all gives the last frame on which the side under the edge is
      steep. The boost's own recover steers for it too. On a share of boosts, the second
      dive's weight among the three things that may follow a boost, it keeps only the
      landings from which the shortest dive recover comes down before the squish edge.
      The shortest is a dive straight ahead and a rollout with the stick held ahead
      (`Recover.secondDive`, `HeldFlight.diveRoom`). The config's `moves.secondDive` is
      its weight. The metric script calls a dive from a landing frame boosted, as it
      does a run from one.

      On the committed setup it is never taken. Counted in a run of 60,000 shots from
      the 31 hand-overs of 2026-11-30 23:37 (the same normal, crossings at 22 to 33 of
      speed), `boost` 1, in a build with counters that was not kept: the boost's
      recover chose a stick on 26,511 frames, and on none of them did any stick's
      landing leave a second dive recover room. The landing with the most room was 40 to 80 units
      inside the squish edge on 19,016 of those frames, 80 to 120 on 7,493, under 40 on
      2, and never over 120. A dive recover covers 125 units toward the edge at the
      least: the one the landing-frame test plays on the fourth example goes from 150
      units inside the edge to 26 with a dive and three frames of rollout at 45. So the
      second dive was not offered once, and its own frames have not been played in the
      game by any run or test. The maintainer's run of 2026-11-30 23:42 with `boost` at
      2 shows the same as the runs above: 1,250 squish cancels in 79 lineages, none
      after a boost, 2,977 boost landings 38 to 95 units inside the squish edge.

      Whether the second dive recover is too fast, coming down at once and short of the
      zone, so that less speed would give it air frames to steer in (the maintainer's
      question, 2026-12-01): no, it is the other way round. Counted at every boost
      landing of a run of 100,000 shots from the 72 hand-overs of 2026-12-01 00:51, in a
      build with counters that was not kept, with the second dive recover played in the
      air model on each of the recover's sticks. 7,292 landings, 20 to 100 units inside
      the squish edge, 5,187 of them 60 to 80, at 24 to 36 of speed. 6,072 have the
      dive's 29. From 4,677 of those the dive is past an edge of the top at the end of
      its own frame. From the other 1,395 the dive never lands on its own frame, and on
      every stick it is past the squish edge before a rollout can come down, 9 units
      past it at the mean when it leaves the top. Entered at 33 or at 29 of speed the
      dive ends the same way: from no landing does any stick land in the zone or short
      of it. So the second dive recover does not come down too soon. It does not come
      down before the edge at all: a boost lands 60 to 80 units from the edge, and the
      dive alone covers 45 a frame. Less speed makes a rollout fly longer, so it would
      carry further.

      **In the CSV** (the maintainer, 2026-12-01: the new moves are to show there). The
      ending's CSV has a last column, `Move`: the move that made the row, by its name in
      the stage (`BOOST_DIVE`, `CROUCH_SLIDE`, `SECOND_DIVE` and the rest; `NO_SCRIPT` is
      the random frame, `-` the first row). The search still knows which move it applied
      when it writes a row, so the stage reads it there and the framework is unchanged.
      Every row after a boost is written, where other rows are written one in ten unless
      the stage forces them. A boost's own dive, rollout and
      landing were written already, as rows of the dive's phase and a dive recover's
      landing: its dive's row has `Move` `BOOST_DIVE`, and its landing is a `LANDING` row
      over 30 units inside the squish edge. A row is written only where a move ends in a
      block the search had not seen, so a move that fails, or ends in a state the stage
      refuses, has none. Seen in a run of 100,000 shots with the boost on: 35 `BOOST_DIVE`
      rows, 19 `CROUCH_SLIDE` rows, 816 rows after a boost (263 of them `RUN_TO_EDGE`,
      the run on from the landing, and 211 `HOLD_BACK`), and no `SECOND_DIVE` row, since
      that move is never taken.

      `Move` names the move that ended on a row, so on a squish cancel's row it is
      usually the fall. The column that says which way Mario came is `Approach`. It is
      carried to every later row of the lineage, the squish cancel's included, and it
      names the boost too (the maintainer, 2026-12-01): after a boost the value is `BOOST_BRAKE`, `BOOST_CROUCH_SLIDE`, `BOOST_DIVE_RECOVER` (the second dive
      recover) or `BOOST_DIVE_SLIDE`, and `BOOST` while the boosted run has no approach
      yet. The metric script still keeps the approach and the boost apart
      (`approach`, `boosted`; a solution has both), and the CSV's value is made of the
      two (`BitfsScEndingMetrics::ApproachName`). Seen in a run of 100,000 shots from the
      72 hand-overs of 2026-12-01 00:51 (normal (-0.117, -0.518)) with the boost on: 344
      `BOOST` rows, 508 `BOOST_BRAKE`, 12 `BOOST_CROUCH_SLIDE`, and 8,684 squish cancels,
      none of them with a `BOOST` approach. Those hand-overs give a boost no more room:
      1,934 boost landings 38 to 90 units inside the squish edge.

      **Open.**
      - No test runs the boost's dive or the metric script's naming of a boosted frame:
        no committed movie has a state a boost fits. Both were seen in the runs above
        (the boosted states counted, the CSV's `Boosted` rows by phase and approach).
      - The second dive recover has not run at all: not its dive after a boost, not the
        later catch its aim is taken on, not the metric script's naming of a dive from
        a landing frame. What is checked is that it builds, that the stage with the
        boost off is unchanged (the deterministic searches of `bitfs-turn --test` find
        the same solutions in the same blocks and scripts as before it), that the
        boost's steering for it runs (the 26,511 frames above), and in the game that a
        stick and B on a landing stop's first frame are a dive at the landing's speed
        plus 15 (`bitfs-turn --test`). It needs a boost that lands 125 units or more
        from the squish edge at 29 of speed or more.
      - Not run: GCC, the +x edge (`"targetEdge": "z"`), and any hand-over on which a
        boost has room. The dr stage's last crossing runs toward the target corner, not
        toward the squish edge, so it does not make one.
      - Not assessed: whether a run straight at the squish edge from the hand-over
        brings the brake there sooner than the run along the low edge does.
        `RUN_TO_EDGE` is offered only once the edge is within the dive recover's reach,
        and the run along the low edge also builds the tilt along the squish edge.
      - The perf suite was not run: none of its tiers runs the ending.

      Done when: the maintainer has decided whether the moves stay (the boost, the
      crouch slide and the second dive recover), and either a setup on which a boost
      lands with room has been run with them, or the item is closed on the measurements
      above.
- [ ] **4.34 The run off along the edge.** Taken up 2026-12-01 on the maintainer's
      question. In the viewer one squish cancel of his run stood alone, at x -2196.6,
      z -496.4: about 7 units further in from the squish edge than every other squish
      cancel that far up it. He asked for its cause, and for more squish cancels there.

      **What the outlier was.** A brake that braked for one frame. Mario ran at the +z
      edge at 27, a neutral frame slowed him to 22, and three frames of a stick up the
      edge turned him 2048 a frame. He ran off at 21, facing 56.5 degrees up the edge
      (solution 9289 of that run; its movie's name begins `9289_-0.307264`). A fall from
      such a leave moves about 19 units a frame up the rising edge. After five air
      frames he was 94 units up it, where the top stood far enough above him for the
      squish. A slow leave's fall moves 40 to 70 units and needs six air frames. So the
      squish came a frame sooner: the tilt was a step steeper, the edge had swept one
      frame less, and the squish cancel had a frame of tilt to spare. Of that run's
      32,667 squish cancels it was the only one off a brake with a frame to spare, and
      one of 6 after a fall of five frames.

      **Why it stood alone.** The leave needs the same stick three to five frames in a
      row. The move with that stick, `PARALLEL`, was one frame a draw, one draw in nine
      after a brake, and half its draws point down the edge. The outlier's frames were
      a neutral frame, a random frame and two such draws. Of 115,589
      departures off a brake or a run in that run's CSV, 243 left at 18 of speed or
      more, and 4 of those on a frame early enough for a frame to spare. The fall's
      search (`FALL_TO_CATCH`) is not what limits it. From the outlier's own departure
      it finds five-frame catches over 7 units of the edge and six-frame ones over 21.
      A search of every fall on the same sticks, with no state refused ahead of time,
      was run from two leaves made from the outlier's approach, a unit and 4 units from
      its own. From the first both searches find the same catches, 11 of five frames
      and 33 of six. From the second, 5 units lower on the edge at the same speed and
      facing, both find none.

      **What the game allows.** Measured in the air model alone, which is the game's
      (4.27): a Mario put a unit and a half outside the squish edge at the top's
      height, at each of 71 places along it, 27 speeds (4 to 30) and 17 facings (straight
      off to straight up the edge), on the tilt of the outlier's leave and on the tilts
      a frame sooner and one, two and three frames later. Each fall was searched. The
      outlier's own departure, entered by hand, gave what the game's state gave.
      - On the outlier's frame a slow leave (4 to 15 of speed) has a catch from 2,380 of
        the leaves tried, all after six air frames, none with a frame to spare. A fast
        leave (16 to 30, facing 51 to 79 degrees up the edge) has one from 1,804, and
        from 957 of those a five-frame fall with a frame to spare. Those 957 leave where
        the edge stands 101 to 116 above the lava, the lowest 35 units of it that a
        walk can leave from. Their catches lie from x -2237 to x -2186 at z -498 to
        -493: the stretch the outlier is in.
      - A frame later no leave has a frame to spare. Fast leaves have five-frame falls
        from 1,864 of the leaves tried, up to x -2156.
      - Two frames later no slow leave has a catch. Fast leaves facing 51 to 84 degrees
        still have one, from 923 of the leaves tried, up to x -2166. Three frames later
        no leave has a catch.
      - A frame sooner, slow leaves at 4 to 11 of speed facing within 34 degrees of
        straight off have a frame to spare as well.
      - About a tenth of the fast leaves with a catch move out from the edge at 12 to
        12.8 a frame, over the stage's `maxLeaveSpeed` of 12. None moves out faster.

      **Built first: the held stick.** `PARALLEL` holds its stick: for one to six frames
      as drawn, or until Mario is in the air. Nothing else changed. A draw whose first
      frame leaves the platform plays that one frame, as before.

      **Measured, the held stick.** The ending alone, 500,000 shots, from the hand-overs
      of the maintainer's run of 2026-12-01, on the working tree's config (its `moves`
      weights: `boost` 2, `dive` 0.1, `fallToCatch` 0.22), two runs at a time. Squish
      cancels, with lineages in brackets:

      | run | after a five-frame fall | further up the edge than x -2188.5 | off a brake, a frame to spare | all | coverage cells |
      |---|---|---|---|---|---|
      | the maintainer's | 6 (3) | 0 | 1, the outlier | 32,667 (1,027) | |
      | before, 1 | 6 (3) | 7 (4) | 1, at x -2287 | 37,221 (1,112) | 1,749 |
      | before, 2 | 18 (3) | 10 (5) | 0 | 39,511 (1,559) | 1,767 |
      | held, 1 | 220 (15) | 188 (10) | 25 (1), x -2199 to -2192, z -497 to -495 | 44,598 (1,218) | 1,767 |
      | held, 2 | 192 (13) | 156 (8) | 16 (1), x -2211 to -2201, z -493 to -490 | 40,285 (1,378) | 1,798 |

      Departures off a brake or a run at 18 of speed or more, in the CSV: 247 and 239
      before, 1,052 and 855 held. Of those, early enough for a five-frame fall to be
      caught: 112 and 126 before, 496 and 401 held. On the outlier's frame or sooner:
      6 and 9 before, 25 and 19 held. Every solution replayed on the game. The other
      kinds of squish cancel did not change in a way that two runs each can show. The
      brake's coverage cells were 372 and 368 before, 389 and 382 held. Its lineages
      were 295 and 275 before, 264 and 228 held, with 208 in the maintainer's run. The
      brake's squish cancels faced up to 59 degrees up the edge before, and up to 66
      and 70 held.

      Also tried, and left out: `PARALLEL` offered from the run as well, where the
      brake is offered, so that the run-off needs no braking frame. Two runs gave
      five-frame falls from 10 and 13 lineages. Neither had a frame to spare off a
      brake at the upper end of the edge. That is no more than the held stick alone.

      **The maintainer's decision (2026-12-01).** Build the move that searches the leave,
      for two kinds of fall. One is the outlier's. The other slows to under 16 of speed
      in the air and, on its last frame of movement, hits the side face on a late
      quarter step, which sets its speed to 0. A run's results are to show both: squish
      cancels whose speed was set to 0 and squish cancels that kept theirs.

      **The ceiling stop.** In the air the game does not take a quarter step to a place
      under the top where a side face is a ceiling within 160 over it
      (`perform_air_quarter_step`). Only Mario's height changes, and the game treats the
      frame as a hit against a wall. A fall then loses its speed at 16 or under, and
      bonks over 16 (`common_air_action_step`). The bonk is `ACT_SOFT_BONK`, an
      invulnerable action: the game lets no bully touch an invulnerable Mario, so
      nothing knocks him back and the squish is not cancelled. So a run off, which
      leaves at over 16, has to slow down in the air before a side face can stop it.
      The air model has had the rule since 4.27. The fall's search now says which of
      its catches end that way (`FallSearch::Catch::stopped`).

      From the outlier's own departure the fall's search, with its grid of sticks
      turned to four angles, finds three kinds of catch:
      - 174 after five air frames, each with a frame of tilt to spare, at z -497.1 to
        -495.0. The outlier is one.
      - 209 after six air frames that keep their speed, at z -492.9 to -490.0.
      - 180 after six air frames that end in a ceiling stop, at z -496.0 to -492.8,
        from x -2211 to x -2189.
      So both kinds asked for lie where the outlier lies, 3 to 7 units further in than
      the other falls of the same leave. A stop leaves Mario at the edge as it stood on
      that frame, and the next frame's sweep goes over him there. A Mario who is still
      moving is caught between that edge and the next. Both kinds also need the same
      leave, one with seven frames of tilt left. A leave a frame later has five-frame
      falls with nothing to spare and stops at z -492 to -488.

      With the grid at one angle (the test below) the same departure has 96 catches
      that keep their speed and 47 stops. Every stop is on the fall's last frame. 8 of the
      47 come on a later quarter step, after a part of that frame's movement; the other
      39 on its first, from beside the edge. The fastest fall had 17.81 of speed on the
      frame before its stop. From this leave no stop has a frame of tilt to spare:
      slowing down to 16 costs the fall the reach up the edge that a squish a frame
      sooner needs.

      **What a run had of them.** In the maintainer's run 334 of the 32,667 squish
      cancels had no speed at the squish, 4 of them off a run at over 16. Near the
      outlier (x over -2215, z under -492) it had 4 squish cancels from 3 lineages: the
      outlier and 2 with no speed among them.

      **Built: the searched leave** (`RUN_OFF`, the config's `moves.runOff`). From a run
      at over 16 of speed, within 150 units of the squish edge, the move plays 18
      leaves in the game and reverts each: none, one or two frames of the stick held
      back, then one of six sticks up the edge, from 34 degrees off straight off the
      edge to the edge's own line, held until Mario is in the air, ten frames at the
      most. A leave counts when he falls off the squish edge from a run at over 16, no
      faster off the edge than `maxLeaveSpeed`, the pyramid stepping fully on every
      frame. Sticks that end in the same leave count once. The leaves are then taken in
      a drawn order, and the first whose fall has a catch ahead is kept, by the fall's
      own search. Since 2026-12-06 that is the whole search. The metric script makes it
      on the leave's departure, and the move reads it from that frame's status. The
      fall's move, next from that departure, reads the same status and searches
      nothing (4.27, "The dive in the fall, built"). Until then the search stopped at
      its first catch for this question, and the fall's move searched the fall again,
      on sticks turned by another drawn angle. Each
      leave with a catch is as
      likely as another, and no kind of fall is asked for: a leave's falls are whatever
      the game allows from it. The move ends on the departure, so the departure has a
      row in the CSV. On a run off's departure the fall's move, `FALL_TO_CATCH`, is the
      only move offered, as the rollout is after the dive's slide.

      With it:
      - The metric script names a leave from a run at over 16 the approach `RUN_OFF`,
        whatever came before it. Such a leave was `BRAKE` or `NONE` until now.
      - The CSV has a `CeilingStop` column and a solution a `ceilingStop`: Mario's fall
        was stopped by a side face and he has no speed. The metric script reads it from
        the game's state: no speed forward and none on either axis. A frame of air
        without a stop leaves that only when the frame before already had under 0.35 of
        speed, which is what the air's drag takes.
      - `scripts/ending_coverage.py` counts, by approach, the squish cancels with a frame
        of tilt to spare and the ceiling stops.

      **The first version, and what it cost.** At first the move was drawn from the run
      and from the brake, twice as often as the random frame, within 100 units of the
      edge, and the fall after it was drawn by its weight like any other air move.
      Counted in scratch builds over 60,000 shots:
      - 198,275 calls, 2,151 kept: 1 call in 92. In 156,554 calls no stick made a leave
        at all. A failed move ends the pellet.
      - 72,587 of the calls came from the brake, where the move was 2 of 11 draws.
        They kept 1,079 leaves. The move plays its own braking frames, so each of
        those leaves can also be had from the run before the brake.
      - The move took 99 s of the run's 787 s of CPU time, 72 s of it the leaves
        played in the game.
      - In the two full runs the fall's move made 19 in 20 of the run offs' squish
        cancels and all but one of their ceiling stops. But it was 1 draw in 8 after a
        departure, at the working config's `fallToCatch` of 0.22. From 136 and 289
        departures with seven frames of tilt left, 47 and 102 squish cancels came
        near the outlier.

      So the move is now drawn from the run alone, as often as the random frame; it
      reaches 150 units, since the leaves from 90 units out were kept as often as nearer
      ones; and the fall is the next move after a run off. Counted again over 60,000
      shots: 88,695 calls, 1,098 kept, 60 s of 930 s of CPU time. The fall's move took
      247 s where it had taken 112 s: it now follows every run off, and a fast leave's
      fall is the largest to search.

      A rule on the tilt was measured and not built. It would offer the move only
      while the tilt lasts the frames to the edge, five air frames and the squish's
      frame. It drops 67,079 of the 198,275 calls and none of the 2,151 kept leaves.
      But five air frames as the shortest fall is measured on this setup, not derived.
      What can be derived, three air frames from the lowest height a walk leaves at,
      drops 839 calls.

      **Measured, the searched leave.** The ending alone, 500,000 shots, the same
      hand-overs and working config as above, two runs at a time. Squish cancels, with
      lineages in brackets. A lineage is counted here as one departure: the same
      frame, speed and facing at the leave. "Near the outlier" is x over -2215 and z
      under -492. The last column is the coverage cells of the whole run and, in
      brackets, those the run offs have. "Held, 3" and "built, 3" ran side by side,
      for the cost below.

      | run | run off | five air frames or fewer | a frame to spare | ceiling stop | near the outlier | further up than x -2188.5 | all | cells |
      |---|---|---|---|---|---|---|---|---|
      | the maintainer's | 628 (24) | 5 (2) | 1 (1) | 4 (4) | 4 (3) | 0 | 32,667 (1,027) | 1,466 (53) |
      | held, 1 | 873 (40) | 220 (15) | 25 (1) | 33 (5) | 55 (2) | 188 (10) | 44,598 (1,218) | 1,767 (90) |
      | held, 2 | 953 (31) | 190 (11) | 16 (1) | 58 (5) | 9 (5) | 156 (8) | 40,285 (1,378) | 1,798 (100) |
      | held, 3 | 1,398 (41) | 35 (11) | 0 | 21 (6) | 2 (2) | 29 (8) | 38,059 (1,059) | 1,374 (105) |
      | first version, 1 | 1,609 (158) | 1,418 (118) | 5 (4) | 46 (18) | 47 (11) | 988 (88) | 30,742 (1,059) | 1,409 (134) |
      | first version, 2 | 6,445 (244) | 2,913 (142) | 40 (13) | 225 (46) | 102 (12) | 1,254 (111) | 66,999 (1,753) | 2,079 (217) |
      | built, 1 | 20,690 (533) | 14,044 (398) | 845 (36) | 812 (55) | 449 (50) | 8,879 (288) | 75,785 (1,449) | 1,895 (418) |
      | built, 2 | 20,675 (549) | 12,925 (398) | 954 (32) | 764 (71) | 479 (45) | 7,750 (299) | 67,370 (1,956) | 1,965 (383) |
      | built, 3 | 19,549 (505) | 14,875 (368) | 529 (24) | 756 (52) | 481 (37) | 9,724 (264) | 61,392 (1,853) | 2,147 (321) |

      The columns from "five air frames" to "ceiling stop" count the run offs' squish
      cancels. In the rows before the approach was named, a run off is a leave from a
      walk at over 16, and a ceiling stop a squish cancel with no speed.

      - Near the outlier the built runs have 449, 479 and 481 squish cancels. 182, 210
        and 97 of them had a frame of tilt to spare, from 20, 17 and 10 lineages. 116,
        137 and 187 ended in a ceiling stop, from 11 lineages each. So a run shows both
        kinds there, and the CSV tells them apart.
      - Next to none is both. Of the 2,332 ceiling stops off a run in the three built
        runs, one had a frame of tilt to spare: a leave at 22.5 facing 49 degrees up
        the edge, stopped after five air frames at x -2219, z -493.9.
      - Half of a run's ceiling stops come on a later quarter step, as the maintainer
        described them. The 756 off a run in "built, 3" were played back in the game.
        388 were stopped after a part of that frame's movement, up to 14 units of it.
        368 were stopped on the frame's first quarter step, with no movement on it.
        The 187 near the outlier were all stopped on the first quarter step. Those
        stopped later in the frame lie at z -490 to -488, off leaves a frame later,
        but for the one that had tilt to spare.
      - The fall as the only move after a run off cost no kind of squish cancel that
        shows in the cells. The one-frame air moves had made 1 in 20 of the first
        version's run-off squish cancels. Of the 257 cells those runs' run offs have,
        30 are not among the built runs' 579. One built run has 51 to 113 such cells
        that the other two lack, so 30 is within what two runs differ by.
      - Every run off's squish cancel came through the fall's move, and every solution
        replayed on the game.
      - 330, 293 and 259 of the run offs' cells are cells no other approach has in that
        run. The held runs had 42, 68 and 55 such cells.
      - The other approaches did not change in a way three runs each can show.
        Lineages, held then built: the brake 226, 197 and 160, then 207, 205 and 158;
        the dive recover 664, 883 and 559, then 411, 940 and 921; the slide to the edge
        288, 267 and 299, then 297, 258 and 267.
      - A run makes 793 to 895 different run offs. 108 to 128 of them leave with seven
        frames of tilt left, the outlier's kind; 524 to 559 with six; 161 to 208 with
        five.

      **The model beside the game.** Both kinds are found by the fall's search in the
      model, so its catches were played in the game, in a scratch build that was not
      kept: from five leaves made from the outlier's approach, every catch the search
      finds with its grid of sticks turned to four angles. Of 12,059 catches, 11,360
      keep their speed, 459 are stopped on a frame's first quarter step and 240 on a
      later one. Every one ended in the game where the model said, to the last bit of
      position and speed, and the game squished Mario on the next frame.

      **The cost.** One pair, the build before the move ("held, 3") and the built one
      ("built, 3"), run at the same time from the same hand-overs, 500,000 shots each:

      | | search | CPU time | frame advances | saves | loads | scripts | blocks | squish cancels |
      |---|---|---|---|---|---|---|---|---|
      | before | 462 s | 6,606 s | 897,290,759 | 58,599,377 | 136,061,875 | 36,192,225 | 4,528,917 | 38,059 |
      | built | 544 s | 8,093 s | 938,108,245 | 58,569,323 | 148,088,746 | 37,400,976 | 5,094,456 | 61,392 |

      The search takes 18% longer for the same shots, and 22% more CPU time. Most of
      it is spent outside the game: that share of the CPU time went from 33% to 44%.
      Two things account for it. The fall's move now follows every run off, and a fast
      leave's fall is the largest the model searches: in the 60,000-shot counts above
      it took 247 s where it had taken 112 s. And the move itself took 60 s there, 48 s
      of it the leaves played in the game. A squish cancel costs less than before:
      113 a second of search against 82. One pair is one measurement; the counts of
      squish cancels vary by a factor of two between runs.

      **Tests.** Without the game (`test_bitfs_ending_geometry.cpp`): on the outlier's
      tilt its leave has falls of five frames with a frame to spare and of six with
      none, a slow leave from the same stretch has falls of six only, and two frames
      later the slow leave has no catch and a fast leave still has its five-frame
      falls. And the two kinds of that leave: catches that keep their speed, and
      catches that end in a ceiling stop, each on the fall's last frame, some after a
      part of that frame's movement, the stopped ones further in; a Mario beside the
      edge is stopped at 15 of speed and bonks at 17. On the game (`bitfs-turn --test`):
      from the southwest example's final run the search, with the dive recover, the
      slide and the brake off, finds 111 squish cancels off a run in 60 shots. It found
      11 until the fall's search changed on 2026-12-06 (4.27, "The dive in the fall,
      built"). Each leaves walking at over 16, is named `RUN_OFF` and is caught after
      five air frames or fewer. From that run no fall ends in a ceiling stop: none of
      the 111, and none of 203 squish cancels of 300 shots on 2026-12-01. A stop takes
      six air frames there, and the tilt does not last them.

      **Open.**
      - A ceiling stop with a frame of tilt to spare is rare: one in three runs, and
        none in the model from the outlier's leave. Not assessed: which leaves have
        one, and whether a move could look for them.
      - The squish cancels near the outlier need a leave with seven frames of tilt
        left. A run makes 108 to 128 such leaves, and how many depends on the
        hand-over and on the run before the leave, as for every approach (4.27).
      - The run takes 18% longer. The fall after every run off is most of that. Drawn
        less often it would cost less and find fewer; not measured in between. That
        is the build of 2026-12-01. Since 2026-12-06 the metric script searches the
        fall of every leave the run off tries, and the fall's move after the kept
        leave searches nothing (4.27, "The dive in the fall, built"). Counted in a
        scratch build over one run of 100,000 shots, the falls of the run off's
        leaves took 95 s of the run's 1,665 s of CPU time. 14 s of that are the kept
        leave's: the move plays its frames a second time to keep them, and the
        metric script searches its fall again. The frames the move plays are not in
        that count.
      - `maxLeaveSpeed` at 13 would let through the tenth of the fast leaves it refuses
        now. Not run. It is a setting, so the maintainer decides it.
      - The built runs ended with 61,392 to 75,785 squish cancels, under the working
        config's `maxSolutions` of 100,000. A run from more hand-overs could end at
        that cap before its shots are fired (the known problems in AGENTS.md). An
        ending of 2026-12-03, from the 64 hand-overs of a `dr-final` run of the day
        before, reached it at shot 497,345 of its 500,000 (4.7).
      - The move fails 99 calls in 100. The rule on the tilt above would spare a third
        of those calls. Not built: its five air frames are measured, not derived.
      - Half of `PARALLEL`'s draws hold the stick down the edge, toward the target
        corner. Off a brake no squish cancel found faced more than 34 degrees that way.
        A dive recover's slow leave does, down to 75. Not assessed: whether the draws
        down the edge find anything after a brake.
      - Not run: GCC, the +x edge (`"targetEdge": "z"`), and the cases of
        `bitfs-turn --test` that are not the ending's. The perf suite was not run:
        none of its tiers runs the ending.

      Done when: the maintainer has looked at both kinds in a run of his own, and the
      open points are decided or have items of their own.

- [x] **4.35 A stage that continues another judges its roots by the tilt they had
      before it.** Found 2026-12-01 in the maintainer's run of that day: `dr-final` made
      no block. Every shot ended with its 84 roots and nothing else. Done the same day,
      in two steps. First `dr-final` judged the tilt at its crossing only ("Decided and
      built" below). Then one rule on every frame, the window rule, took that gate's
      place ("Reworked the same day" below). That evening it held the tilt in every
      oscillation stage. Since 2026-12-02 it is `dr-final`'s alone, and `dr` has the
      three floors again ("`dr` back on the floors" below).

      **What happened.** The fixer handed over at a tilt of 0.675 (`minXzSum` 0.63). The
      `dr` stage had its regime's floor at 0.6, so its lineages were in the regime from
      the hand-over on, and it brought the tilt down to 0.615, where its exit window
      was. `dr-final` had its regime's floor at 0.64, and its regime begins at its
      roots' oscillation. So by its own settings the roots, at 0.615, were below the
      regime. Two of its rules then refused every state that came from a root:

      - The climb rule. Below the regime the tilt may be at most 0.02 under the highest
        tilt the lineage has had. That highest tilt is counted from the fixer's
        hand-over, so it was 0.675 or more, and the rule asked for 0.655.
      - The floor below the rest (`maxDropBelowRest`, `Scattershot_BitfsDr::TiltFloor`):
        the lower of the rest's tilt less the drop and the stage's `startXzSum`. With
        the drop at 0 that was 0.64; at 0.05 it is 0.625.

      **Measured.** `dr-final` alone, from that run's 84 hand-overs, 1,000 shots each:

      | `dr-final` setting | Floor | Climb rule | Blocks |
      |---|---|---|---|
      | as configured | 0.64 | on | 84 |
      | `maxDropBelowRest` 0.07 | 0.605 | on | 84 |
      | `startXzSum` 0.6 | 0.6 | off, the roots are in the regime | 121,887 |

      So the climb rule alone refuses every state, and with the drop under 0.06 the
      floor does too. The last row was run to find the cause. It is not a setting to
      keep: whether that stage then reaches its exit window was not measured.

      **The cause.** Both rules compare a state with what its lineage did before the
      stage began. The crossings already follow another principle (the maintainer,
      2026-10-18): a stage judges the crossings it makes, and the input's crossings
      stand as the input's stage judged them. The same for the tilt would be: in a
      stage that continues another, the highest tilt so far is counted from the stage's
      roots, and the floor below the rest is no higher than a root's own tilt. Which
      form the two rules take is the maintainer's decision.

      **Decided and built** (2026-12-01, the maintainer: "the tilt gate for dr-final
      should be enforced at the crossing only"). An oscillation stage has a setting for
      where its tilt floors are judged, `tiltGate` in `normalSpecs`: `"everyFrame"`,
      which is what every stage did and what a stage without the setting does, or
      `"crossing"`, only on the frame of a crossing. The floors are three: the regime's,
      the one below the rest, and the climb rule. They are one function now,
      `Scattershot_BitfsDr::TiltPasses`, with a test on this run's numbers. The
      committed `dr-final` has `"crossing"`; `dr` is unchanged. At `dr-final`'s crossing
      the exit window decides, as before. Between crossings the tilt was free at first.

      **No step down from a start below the window** (2026-12-01, the maintainer: "the
      rule is too permissive. If the tilt starts below the window, it should not be
      allowed to decrease"). Free between crossings, the search spent states on tilts
      further and further under the window: from roots at 0.615 the sampled states went
      down to 0.535. Now, with the gate at the crossing, an oscillation that started
      below the exit window, under `minXzSum`, may not have its tilt go down on any
      frame. That is taken literally: a step down after a step up is refused too, not
      only a tilt under the start. An oscillation that started in the window or above
      it is free between crossings. The metric script carries the two facts from frame
      to frame, since a state is checked only where a move ends: the tilt the
      oscillation started at (`oscillationStartXzSum`, the tilt at the crossing before)
      and whether the tilt has gone down since (`tiltFellSinceCrossing`). The test
      covers the rule.

      Measured, `dr-final` alone from the same 84 hand-overs with the gate at the
      crossing: 147,583 blocks in 1,000 shots, where there were 84. In its configured
      50,000 shots: 2,305,465 blocks and 1 hand-over, in 137 seconds, in the cell
      (-0.14, -0.52), crossing at 25.95 of speed with a probed run of 30.06, and it
      replays on the game. So the stage works again, and it finds little. The sampled
      states say why. Near the crossing most of them still have the roots' tilt, 0.615:
      3,107 at the cell's place on the larger axis, against 87 one step up and 33 at
      the window's 0.655, two steps up. The window, the cell and the difference between
      the axes are settings the maintainer sweeps (4.6).

      With the rule against a step down, from the 82 hand-overs of a later run of the
      maintainer's (not the same roots, so the two counts are not a comparison): 50,000
      shots, 1,776,072 blocks and 2 hand-overs in 103 seconds, both in (-0.14, -0.52),
      crossing at 25.70 and 21.53 with probed runs of 31.26 and 31.12, and both replay
      on the game. No sampled state is under the roots' 0.615 any more. At the cell's
      place on the larger axis there are 4,476 sampled states at 0.615, 93 one step up
      and 45 at the window's 0.655.

      **Reworked the same day: one rule, on every frame** (2026-12-01, the maintainer:
      "It should be checked every frame as originally. If the tilt is below the window,
      it shall not decrease. If the tilt is above the window, it shall not dip below the
      window floor. I believe this rule can uniformally be applied, although the window
      floor definition can change depending on the situation"). With the gate at the
      crossing, an oscillation that started in the window or above it was free between
      crossings. In the maintainer's run of that evening `dr` handed over at 0.675,
      above `dr-final`'s window of 0.64 to 0.66, so nothing kept `dr-final`'s states at
      the window on the way to the crossing.

      The rule as built that evening, in every oscillation stage and on every frame
      of an oscillation (since the next day it is `dr-final`'s alone, below): a
      tilt below the window floor may not go down, and a tilt at or above it may not
      go below it. The window floor is `startXzSum`. It is the exit window's low end,
      `minXzSum`, unless the config puts it lower. The rule compares a frame with the
      frame before it and with the floor. It never looks at what the lineage did
      earlier, which is what had made the old floors refuse `dr-final`'s roots. So one
      rule serves a stage that starts from the rest and a stage that continues
      another's oscillations, with its roots below its window or above it.

      That evening it took the place of the three floors and of that day's two
      settings: `tiltGate` and `maxDropBelowRest` were gone, and a config that named
      one was refused for an unknown key. What it changes for a stage that has it:

      - A tilt at or above the floor is held as the regime's floor held it.
      - A tilt below the floor may not go down at all. Before, it could be 0.02 under
        the highest tilt the lineage had had (the climb rule, 2026-09-26), and
        `maxDropBelowRest` under the rest's.
      - `minOscillations` no longer delays the floor. It still says where the regime
        begins for the speed rule and the bins.
      - The rule is judged on every frame, the frames inside a move that plays
        several included. The old floors were read where a move ended.

      How it is built. `BitfsDrMetrics::TiltStepAllowed` is the rule for one frame.
      The metric script judges each frame and carries the answer, `windowRuleBroken`.
      The flag starts again on the frame after a crossing. A pass's roots are
      crossings, so a pass judges the frames it makes and not the frames its roots
      came by. The leg's frames are not judged. The stage's validation refuses a state
      with the flag set. The metrics that only the old floors read are gone.

      Tests. The rule for one frame is in `test_bitfs_dr_rules.cpp`. The carried flag
      has a case of `bitfs-turn --test`, on the game: the stage's search for one
      oscillation from the southwest example's seventh crossing, whose tilt is 0.708,
      without the rule and with it, then every crossing's path replayed and each of
      its frames judged by the rule. With the floor at 0.70, under the crossing's
      tilt: without the rule 68 of 158 crossings had a frame that breaks it and the
      tilt went down to 0.668; with it none of 144 did, and the tilt never left 0.708
      downward. With the floor at 0.80, over the crossing's tilt: 37 of 281 without
      the rule, none of 250 with it. In all four searches the flag was set on exactly
      the paths that had such a frame.

      Measured, the binary before the rework against the one after, on the working
      config of that evening: the fixer at 0.675, `dr` with its window at 0.66 to 0.68
      and 6 oscillations, `dr-final` at 0.64 to 0.66. 16 threads, not deterministic,
      the two binaries running at the same time, so the seconds compare within a pair
      only.

      *`dr-final` alone*, 50,000 shots, three runs of each binary from each set of
      saved `dr` hand-overs. The ranges are over the three runs.

      | Roots | Binary | Hand-overs | Blocks | Seconds | Fastest crossing | Fastest probed run |
      |---|---|---|---|---|---|---|
      | 100 at 0.675, a step above the window | old | 57, 57, 59 | 918,000 to 928,000 | 87 to 93 | 34.4 to 35.1 | 39.4 to 39.8 |
      | | new | 61, 64, 56 | 753,000 to 762,000 | 71 to 76 | 34.4 to 35.0 | 38.9 to 39.8 |
      | 100 at 0.655, the window's own tilt | old | 58, 55, 56 | 1,388,000 to 1,394,000 | 104 to 107 | 35.0 to 35.1 | 39.5 to 40.5 |
      | | new | 59, 63, 65 | 1,074,000 to 1,119,000 | 83 to 86 | 35.0 to 35.1 | 39.6 to 40.5 |
      | 86 at 0.635, a step below it | old | 44, 46, 43 | 1,499,000 to 1,547,000 | 114 to 121 | 36.0 | 37.8 to 38.6 |
      | | new | 44, 41, 46 | 1,521,000 to 1,538,000 | 116 to 121 | 35.9 to 36.0 | 38.6 to 39.5 |

      From roots in the window or above it the rule makes about a fifth fewer blocks in
      about a fifth less time, for the same hand-overs. The blocks that are gone are
      states under the window, which the gate at the crossing had left free. The roots
      at 0.655 are the 100 fastest of 152 from one run of `dr` with its window at 0.64
      to 0.66. From roots below the window nothing changes: there the rule of that
      afternoon already refused a step down. Every hand-over of every run replays on the game.

      *`dr` on the working config*, where the rest is above the floor. Deterministic,
      20,000 shots a pass. The leg and the first two oscillations are the same work in
      both binaries: 2, 12 and 34 solutions in 3, 792 and 179,494 blocks and 200,002,
      417,661 and 3,209,492 scripts, and the three pool files are the same byte for
      byte. The third oscillation was stopped after 6,000 shots, the two still equal
      at 301,825 blocks. So the rework does not change this stage on this config.

      *`dr` from a rest below its floor*, the one place where the rule is stricter
      than the floors it replaced. The fixer at 0.575 (`minXzSum` 0.53), `dr` with its
      window at 0.61 to 0.63 and the working config's other settings, three runs of
      each binary. The old binary ran with `maxDropBelowRest` at its default of 0.05.

      | | Old floors | The rule |
      |---|---|---|
      | First oscillation, crossings in 20,000 shots | 430, 448, 445 | 443, 447, 445 |
      | Oscillation 2, shots to its 1,000 crossings | 4,724, 4,343, 5,633 | 7,259, 8,835, 7,540 |
      | Oscillation 3, the same | 3,084, 2,144, 2,387 | 20,000 (978 found), 4,997, 12,530 |
      | Oscillation 4, the same | 1,175, 1,729, 2,169 | 15,230, 2,603, 2,116 |
      | Last pass, crossings in the window in 20,000 shots | 868, 838, 817 | 438, 576, 587 |
      | Their fastest and median speed | 35.9 to 36.2, 30.7 to 31.1 | 35.6 to 35.7, 30.6 to 31.2 |
      | The stage, seconds | 80, 80, 81 | 124, 86, 95 |

      So the stage gets through under the rule, at the same speeds, and it costs
      shots. The middle passes took between the same number of shots and thirteen
      times as many to fill, twice as many at the median, and one of the nine did not
      fill (978 of 1,000). The last pass found a half to three quarters as many
      crossings. The two populations differ as the rule says they must. Under the old
      floors a fifth to two fifths of each middle pass's crossings were back at the
      rest's 0.575: the tilt had come down a step. Of the 100 roots the last pass
      started from, 47 to 85 were below the window (15 to 29 at 0.575, 32 to 59 at
      0.595). Under the rule no crossing after the first oscillation is under 0.595,
      and the last pass's roots are 12 to 56 at 0.595 and 38 to 64 at 0.615, the
      window's tilt. Which of the paths the rule refuses made the difference in the
      counts was not looked at. A config that wants the old freedom from a low rest
      puts `startXzSum` under the rest's tilt: the floor is then below every state,
      and the exit window alone decides at the last pass. Not run.

      *The first oscillation from rests below the floor.* The pipeline has a case for it
      (`bitfs-turn --test`, "the first oscillation comes from each of five hand-overs,
      on the config's own settings"). It takes five hand-overs of the fixer at tilts
      of 0.535 to 0.575, all below `dr`'s floor of 0.66 on the working config, and asks
      for 100 crossings in 4,000 shots from each. One thread, deterministic. Under the
      rule it passes, with 1,000, 749, 849, 473 and 196. The binary before the rework
      fails it on the same config, with 364, 0, 0, 528 and 0. The cause, confirmed
      the next day by the fix (below): the
      working config had `maxDropBelowRest` at 0, which put the old floor at the rest's
      own tilt with nothing allowed under it. The tilt is a sum of two floats, and at
      one tilt that sum differs in its last digits from step to step along the chord.
      From these rests it comes out up to 0.00000018 lower a few steps on, which is
      under such a floor. The window rule allows 0.001 for it.

      Not run for the rework: GCC, the other long cases of `bitfs-turn --test` (the
      first oscillation in every corner, the fixer's regime), the ending from the new
      hand-overs, and the perf suite, whose tiers do not run these scripts. The rows
      of 4.36 for roots at `dr-final`'s own tilt and above it were measured with the
      gate at the crossing. The table of `dr-final` alone above has those two cases
      again under the rule, with the same hand-overs.

      **`dr` back on the floors** (2026-12-02, the maintainer: "revert to the old
      behavior on dr"). The window rule stays `dr-final`'s. The `dr` stage has the three
      floors again, with `maxDropBelowRest`, as before the rework. A stage chooses with
      `tiltRule` in `normalSpecs`: `"floors"`, which a stage without the setting has,
      or `"window"`, which the committed `dr-final` has. `tiltGate` stays gone. Both
      rules are judged on every frame after the leg, by one function,
      `Scattershot_BitfsDr::TiltPasses`. The metric script computes what each reads:
      for the floors whether the tilt has begun to rise and the highest it has been,
      for the window rule the carried flag, now named `windowRuleBroken`. The committed
      config's `dr` stage is line for line what it was before the rework.

      Checked by deterministic pairs of runs, which must give the same files byte for
      byte, and did:

      - `dr` on the working config, four passes of 3,000 shots, against the binary from
        before the rework: 2, 10, 3 and 45 solutions in 3, 693, 87,573 and 141,520
        blocks in both.
      - `dr` from a rest below its floor (the fixer at 0.575, the window at 0.61 to
        0.63, the default drop of 0.05), four passes of 4,000 shots, against the same
        binary: 2, 348, 800 and 286 solutions in 3, 10,787, 321,138 and 355,088 blocks
        in both.
      - `dr-final` from the 100 roots at 0.675, 2,000 shots, against the binary that
        had the window rule in every stage: 19 solutions in 168,619 blocks in both.

      One thing differs from the floors as they were, a fix. The floor below the rest
      now allows 0.001 under it. With `maxDropBelowRest` at 0 and a rest below
      `startXzSum`, that floor is the rest's own tilt. The tilt is a sum of two
      floats, and at one tilt the sum differs in its last digits from step to step
      along the chord, so states at the rest's own tilt came out up to
      0.0000002 under the floor and were refused. That is what failed the
      five-hand-overs case of `bitfs-turn --test` on the working config (above: 364,
      0, 0, 528 and 0 first oscillations). With the allowance the same case gives
      1,000, 749, 849, 473 and 196 and passes. The allowance changes nothing where the
      floor is not at a tilt the stage visits: the three pairs above were run with it.
      The tilt moves in steps of 0.02, so 0.001 lets no step through.

      Run on the final build: MSVC and clang-cl, both without warnings, and
      `scripts\test.ps1` on both; of `bitfs-turn --test` the window rule's case, the
      turnaround's, the leg's and the five hand-overs'. Not run: GCC, the other long
      cases of `bitfs-turn --test`, a whole pipeline run, and the perf suite, whose
      tiers do not run these scripts.

      **Fixed the same day: the rewind read an earlier run's pool files.** Having found
      nothing at oscillation 12, `dr-final` handed the ending 46 hand-overs at
      oscillation 10. They came from `dr-final.oscillation10.pool.json`, which a run
      two hours older had written, from another fixer hand-over and under another
      config. The rewind looked for pool files of every earlier pass under the stage's
      name. A stage that continues another has no earlier pass of its own: its first is
      the one after the input's latest. The rewind now reads only the stage's own
      passes (`Stages.cpp`, `firstOwnPass`). Checked on `dr-final` alone with that old
      file in its output folder: before, "handing on the 46 solution(s)"; after, no
      solutions and nothing handed on. The rewind of a stage started at a later
      oscillation (`--start dr:6`) still reads the pool files of the run it resumes;
      the leg's case of `bitfs-turn --test` checks that and passes.

      Done when: `dr-final` makes blocks from hand-overs whose tilt is below the
      fixer's rest, under the form of the two rules the maintainer chooses, with a test.
      Met 2026-12-01, as measured above, and met again under the rule that replaced
      the two ("Reworked the same day"). Not run: GCC, the long cases of
      `bitfs-turn --test` other than those named above, and the perf suite. Its Tier C
      runs frozen copies of the scripts, which this change does not touch, and its
      Tier D only the `tilt-target` stage.

- [ ] **4.36 What the stages before `dr-final` can change about its hand-overs.**
      Assessed 2026-12-01 on the maintainer's question: with `dr-final`'s settings
      fixed, can the settings of the stages before it give faster hand-overs? Not
      faster than the working config already has. Its fastest hand-over crosses at
      36.0, and no setting of `dr` or of the fixer gave more. What those settings do
      change is below. Nothing was built and no setting was changed; the choices are
      the maintainer's.

      **The setup.** The working config of that evening. The fixer hands over at a
      tilt of 0.675. `dr` runs 12 oscillations with its exit window at 0.62 to 0.64
      and `minCrossingAxisDiff` 0.35. `dr-final` has its window at 0.64 to 0.66, 0.38
      and `oneCell`, which is the cell (-0.137, -0.518). The tilt moves in steps of
      0.02, so `dr` hands over at 0.635 and `dr-final` at 0.655, one step higher.
      Every run below is the built pipeline on a copy of that config with the named
      settings changed: 16 threads, not deterministic, one run each unless a count is
      given.

      **The grid.** `dr`'s window against its `minCrossingAxisDiff`, `dr-final`
      untouched. A window here is `startXzSum` and `minXzSum` at its low end and
      `maxExitXzSum` 0.02 above. Each cell has `dr-final`'s hand-overs, then the
      fastest crossing and the fastest probed run among them.

      | `dr` window | 0.25 | 0.30 | 0.35 | 0.38 |
      |---|---|---|---|---|
      | 0.58 to 0.60 | none | none | none | none |
      | 0.60 to 0.62 | 3: 24.7 / 31.5 | 3: 25.2 / 30.7 | none | 1: 20.8 / 30.6 |
      | 0.62 to 0.64 | 48: 36.0 / 38.6 | 45: 35.9 / 38.6 | 44: 36.0 / 37.8 | 45: 36.0 / 38.4 |
      | 0.64 to 0.66 | 58: 34.8 / 40.3 | 59: 34.8 / 40.3 | 55: 35.1 / 39.6 | `dr` ends at oscillation 2 |
      | 0.66 to 0.68 | 56: 34.3 / 39.7 | 59: 34.5 / 39.7 | `dr` ends at oscillation 3 | `dr` ends at oscillation 2 |
      | 0.68 to 0.70 | `dr` ends at oscillation 2 | `dr` ends at oscillation 2 | `dr` ends at oscillation 2 | `dr` ends at oscillation 2 |

      Where `dr` ends early at 0.66 to 0.68, its rewind hands on 2 roots from
      oscillation 1, and `dr-final` makes 4 and 2 hand-overs from them, crossing at
      20.5.

      **The window decides the hand-over.** What counts is how many tilt steps lie
      between `dr`'s hand-over and `dr-final`'s window. Counting also the runs
      further down, which give `dr-final` roots at one tilt in other ways:

      | `dr` hands over | Runs | Hand-overs | Fastest crossing | Fastest probed run | Crossing at 35.5 or more | At 34 or more |
      |---|---|---|---|---|---|---|
      | two or three steps below | 10 | 0 to 3 | 26.0 at most | 32.5 at most | 0 | 0 |
      | one step below (the working config) | 14 | 42 to 55 | 35.9 to 36.0 | 37.8 to 38.7 | 2 to 6 | 6 to 13 |
      | at `dr-final`'s tilt | 17 | 52 to 69 | 34.2 to 35.1 | 39.5 to 40.4 | 0 | 5 to 14 |
      | one step above | 2 | 56 to 59 | 34.3 to 34.5 | 39.7 | 0 | 3 to 4 |

      So the working window is the one that gives the fastest crossing, and the only
      one that gives any at 35.5 or more. From two steps below `dr-final` finds next
      to nothing: it can raise the tilt one step at its crossing, hardly ever two
      (4.35 has the same). Above 0.68 `dr` itself does not get past its second
      oscillation.

      These rows were measured with `dr-final`'s tilt judged at its crossing only. The
      window rule took that gate's place later the same day (4.35). Under it the rows
      for one step below, `dr-final`'s own tilt and one step above were run again,
      three runs each, and gave the same hand-overs: 41 to 46 with the fastest at 35.9
      to 36.0, 59 to 65 at 35.0 to 35.1, and 56 to 64 at 34.4 to 35.0. The row for two or
      three steps below was not run again.

      **The difference decides how `dr` itself holds up.** Where `dr` gets through,
      its difference changes nothing about `dr-final`'s hand-overs (the rows above).
      It changes how many crossings `dr`'s own passes find. At the working window,
      oscillations 3 to 11:

      | `minCrossingAxisDiff` | Crossings found, pass by pass |
      |---|---|
      | 0.25 | 903, 825, 421, 201, 130, 82, 27, 96, 89 |
      | 0.30 | 409, 510, 210, 168, 76, 107, 65, 59, 146 |
      | 0.35 | 148, 161, 82, 35, 59, 26, 34, 42, 70 |
      | 0.38 | 24, 78, 30, 35, 10, 15, 3, 12, 30 |

      A pass that finds nothing ends the stage or rewinds it, so a pass at 3 is one
      unlucky run from that. One window higher the numbers are lower still (0.35:
      45, 43, 17, 13, 10, 4, 4, 2, 46), and 0.38 finds nothing at oscillation 2. A
      higher window has fewer cells with a large difference: the larger axis stops
      at about 0.527 at every tilt, because further out is under the lava.

      **Why the window matters.** The speed at a crossing comes from the way back,
      about 0.9 a frame once over 32: 18 frames of way back give about 34.1, 19 about
      35.0 and 20 about 35.9. Three things set how many frames the way back has.

      - *The frames of the oscillation.* `dr-final`'s oscillation lasts until the
        root's smaller axis has stepped up to the exit cell's 0.518. The lower a
        root's tilt, the smaller that axis is, since the larger one stops at 0.527
        or a step short of it whatever the tilt: 0.108 at 0.635, 0.128 at 0.655,
        0.158 at 0.675. So the oscillation is 43 frames from one step below, 41
        from the window's own tilt and 40 from one step above.
      - *The platform's edge.* Speed at the root does carry over: a faster root runs
        out further, and the way back is longer for it. Roots from oscillation 3,
        crossing at 29.6 at most, gave 35.1; roots from oscillation 5 on, at 33 to
        35, gave 36.0, and there it stops. The run out is up the slope and ends at
        the platform's far edge (the maintainer's reading, 2026-12-01). Every
        hand-over of the working config's run was traced on the game: 43 of the 46
        turnarounds end within 40 units of an edge, 22 at the median, and the run
        out has slowed from 30 to 35 down to 24 to 27 by then. From the window's own
        tilt the turnaround ends 43 units from the edge at the median, and from one
        step above 55: there the frames run out before the platform does.
      - *The lava.* From one step below, the tilt rises on the frame before the
        crossing, when Mario is past the equilibrium point on one axis and not yet on
        the other. That is further into the low corner. The five fastest crossings
        are 0.2 to 2.8 units above the lava. From the window's own tilt the fastest
        are 2.2 to 8.0 above it. The probed run goes on down the slope, so what it
        gains follows that height: over the 81 hand-overs of six runs that cross at
        33 or more, nothing under 1 unit, 1.8 at 1 to 2 units, 2.7 at 2 to 4, 3.6 at
        4 to 6 and 5.4 at 6 to 9 (the medians). That is why the runs from the
        window's own tilt reach 40 and those from one step below stop at 38.7.

      **Where `dr` built its roots does not matter, only the tilt it hands them over
      at.** A `dr` with a low floor makes some crossings a step or two higher, and
      `dr-final` from those does what it does from a `dr` at that tilt. From a floor
      of 0.58 or 0.60, roots at 0.635: 36.0 both times. Roots at 0.655, from floors
      of 0.58 to 0.62: 34.2 to 35.1 in six runs. Roots at 0.615: 3 hand-overs. As
      whole runs, `dr` with its floor at 0.60 or 0.62 and its exit window at 0.64
      to 0.66 gave 34.3 / 40.4 and 35.0 / 39.5. So building the oscillations lower
      and raising the tilt at the end gains nothing beyond the one step that
      `dr-final` makes.

      **Other settings of the earlier stages, none of which changed the
      hand-overs.** At `dr`'s window 0.64 to 0.66 with 0.25, where the base is
      34.8 / 40.3 and 34.8 / 40.4 in two runs:

      - 6 oscillations in place of 12: 34.2 / 39.8. At the working window, roots
        from oscillation 5, 7 and 11 all gave 35.9 or 36.0, in six runs.
      - The speed rule off: `dr`'s passes stay full (425 to 746 crossings) and its
        roots are slower, crossing at 28.2 at the median. `dr-final`: 35.1 / 39.6.
      - The fixer's hand-over at 0.615 (`minXzSum` 0.57): 34.9 / 40.1. At 0.695
        (`minXzSum` 0.67) the first oscillation found nothing, in one run.

      **What the ending makes of the two kinds.** The ending as configured, 500,000
      shots, from the hand-overs of two grid runs. Every squish cancel replayed on
      the game.

      | Hand-overs from | Squish cancels | Lineages | Cells | A frame to spare | Two | Soonest squish after the crossing |
      |---|---|---|---|---|---|---|
      | one step below (0.62 to 0.64, 0.35): 44 | 78,027 | 3,386 | 2,055 | 5,419 | 90 | 26 frames (474 of them) |
      | `dr-final`'s tilt (0.64 to 0.66, 0.35): 55 | 73,119 | 3,227 | 2,124 | 2,358 | 116 | 27 frames |

      One run each, and an ending's counts vary two to three times between runs, so
      the two are level by these. The lineages and cells are
      `scripts/ending_coverage.py`'s. What does hold in both runs is how soon the
      squish comes for a hand-over's crossing speed:

      | Crossing | Soonest squish after it |
      |---|---|
      | 36.0 | 26 frames |
      | 34.1 to 35.1 | 27 |
      | 32.4 to 33.8 | 27 to 29, mostly 28 |
      | 31.1 to 31.5 | 29 or 30 |
      | under 31 | 29 to 32, mostly 30 |

      So a frame is worth 1.5 to 2 of crossing speed, and the crossing's speed is
      what counts, not the probed run's: a hand-over that crosses at 36.0 with a run
      that gains nothing gave 9,329 squish cancels and the soonest squish, and
      hand-overs with runs of 39.5 behind crossings at 33 to 34 squish at 27 or 28.
      The need for a probed run of 37 was measured on crossings with z at 0.488 and
      0.498 (4.11). At this cell's 0.518, hand-overs whose run gains nothing still
      give squish cancels: 685 from one that crosses at 29.5, 1,327 from one at
      30.7. By the spacing above, one frame sooner than the working config's best
      would take a crossing of about 38, and nothing here reached it.

      **A hand-over with both kinds.** `dr-final` from roots at 0.635 and 0.655
      together, as an exit window of 0.62 to 0.66 in `dr` would hand them on: 62 to 74
      hand-overs, 16 to 22 of them crossing at 33 or more, in three runs. The fastest
      was 35.8, 35.0 and 35.1, so the crossings at 36 are not reliably among them.
      The ending was not run from one.

      **Open, the maintainer's.**

      - `minCrossingAxisDiff` in `dr`: 0.25 or 0.30 gives `dr-final` the same
        hand-overs as 0.35, and `dr` more crossings in nearly every pass, two to six
        times as many in the early ones.
      - Whether `dr` runs 6 oscillations. The hand-over comes about 240 movie frames
        sooner and the stage takes about a third of the time.
      - Whether a hand-over of both kinds is wanted, for the hand-overs between 33
        and 35 it adds.

      Not done: the ending from more than two hand-over sets or more than once from
      either; any window of `dr-final` but the working one, so what holds for higher
      tilts is not measured; the +x edge.

      Since no setting gives more, the maintainer turned to new moves. The first, the
      running loop, was built on 2026-12-02 and gives no hand-over on this setup
      (4.38). Its runs also measured what this item left fixed: the fastest crossing
      in each cell `dr-final` can hold its hand-overs to, from a difference of 0.24
      to 0.40 (4.38, "The difference on both stages"). The second, the dive recover
      turn, was built the same day. It gives crossings at 37 to 39, with less
      tilt across the squish edge and several frames later. The ending finds
      squish cancels from its hand-overs in the thousands, once a fault in how
      the ending read them was fixed (4.39).

      Done when: the maintainer has decided the first two.

- [ ] **4.37 A search with `csvSamplePeriod` 0 still tries to write its forced
      rows.** Found 2026-12-01 while running the ending with the CSV off. With the
      period at 0 the search opens no CSV. A state its script forces into the CSV
      (`ForceAddToCsv`) still goes to the export, which does not ask whether a file
      is open (`ScattershotThread::AddCsvRow`). The write fails, is tried five times
      under the export's critical section, and each try prints two lines. An ending
      of 500,000 shots printed 466,000 error lines in its first six minutes. The
      search's results are not affected; its time is, and its log is unreadable.
      Not fixed: the export should return at once when no CSV is open.

      Done when: a search with the period at 0 writes and prints nothing for a
      forced row, with a test on the mock resource.

- [ ] **4.38 The running loop.** Built and measured 2026-12-02, on the maintainer's
      idea. On this setup it gives no hand-over, so it is off unless a config gives it
      a weight. Whether the move stays in the code is the maintainer's to decide.

      **The idea.** The speed at a crossing comes from the way back, and a turnaround
      starts the way back at 8 (4.12, 4.36). Mario could reverse by running a loop
      instead. He slows on a few frames of a turnaround, breaks it off into a walk,
      and turns as far as a walk turns, 2048 a frame, round through the downhill
      until he faces the way he has to run back. That takes more frames than a
      turnaround. But he goes into it with part of his speed, and he faces downhill
      on most of its frames, so he gains on them.

      **The move.** `RunningLoop` (`Scattershot_BitfsDr`), all of it in one draw. Its
      weight is the stage's `moves.runningLoop`, beside the turnaround's in the
      uphill-turn phase, on the oscillations after the first. At 0, which it is when
      absent, the move is never drawn and takes no random number, so the stage is
      what it was. Only the weight is a setting. The ranges below are constants
      beside the move's declaration (`Scattershot_BitfsDr.hpp`), so changing one
      needs a rebuild.

      - A climb, added the same day on the maintainer's second idea (below): up to
        four frames straight up the slope before the brake and up to six after it,
        both counts drawn. A climb frame is kept only while the pyramid goes on
        tilting the oscillation's way, which ends at the equilibrium point.
      - The brake: one to three frames with the stick straight back, the count
        drawn. Each has to face uphill, as the stage asks of a turnaround (4.26).
      - The loop: the stick 45 degrees from the facing, on the side of the downhill
        that the way back's heading is on. That stick is not held back, so Mario
        walks, turning 2048 a frame.
      - The cutoff: the loop ends when his facing is within a drawn angle, 11 to 90
        degrees, of the heading the way back holds, which is the facing nearest the
        chord end that still runs downhill. The way back's own moves go on from
        there. At 90 degrees or less the stick they hold is not held back from the
        facing, so they do not start a turnaround.
      - The move is refused whole when a frame of the brake or the loop does not
        keep the pyramid stepping, when Mario dies, leaves the pyramid or stops in
        the brake, or when he already faces the heading's own side of the downhill.

      The stage picks its moves by the phase the metric script gives a frame. After
      a brake of two or three frames the phase is the way back's, as it is after a
      turnaround, so the way back's moves are drawn next. After a brake of one frame
      the phase would stay the turnaround's, and the stage would draw only the
      turnaround. So where the stage draws the loop, the metric script puts the
      first walking frame after a one-frame brake in the way back's phase
      (`BitfsDrMetrics`, its `runningLoop`). A stage that does not draw the loop
      keeps the phases it had.

      **What the game does, which a test holds** (`bitfs-turn --test`, "the running
      loop slows on a turnaround's frames, then walks and turns 2048 a frame, in the
      way back's phase"; the same numbers on MSVC and Clang). From 28.28, a frame with
      the stick held back leaves 23.38. The next frame, with the stick 45 degrees from
      the facing, is a walk at 23.04 that turned 2048. The stage's move, from the
      southwest example's run out, finished 9 loops in 100 shots, 1, 6 and 2 of them
      after a brake of 1, 2 and 3 frames, and 4 with a climb after the brake. Every
      brake frame took 4 to 6 of speed. Every frame after it was a walk in the way
      back's phase: the climb's frames first, then the loop's, each a turn of 2048
      the same way. The longest loop went in at 16.89 and came out at 29.06 after
      15 frames.

      **What was measured.** `dr-final` alone, 50,000 shots a run, on the working
      config of that day, from two sets of `dr` roots saved for 4.36: 70 roots one
      tilt step below `dr-final`'s window, and 46 roots at its tilt. 16 threads, not
      deterministic. The move was run first without the climb, then with it.

      | Roots | Loop | Hand-overs | Fastest crossing | At 35.5 or more | From a loop |
      |---|---|---|---|---|---|
      | one step below | off | 44, 42, 44 | 36.0, 36.0, 36.0 | 4, 4, 4 | |
      | one step below | no climb, weight 2 | 43, 40, 50 | 36.0, 36.0, 35.9 | 1, 3, 1 | 0 |
      | one step below | no climb, weight 4, the run out wandering | 54 | 35.9 | 3 | 0 |
      | one step below | with the climb, weight 4 | 51, 47, 37 | 35.9, 36.0, 36.0 | 2, 3, 3 | 0 |
      | one step below | with the climb, weight 2 | 47 | 35.9 | 3 | 0 |
      | at its tilt | off | 65, 60, 62 | 34.9, 34.9, 35.1 | 0 | |
      | at its tilt | no climb, weight 2 | 62, 60, 56 | 34.8, 34.9, 35.0 | 0 | 0 |
      | at its tilt | no climb, weight 4, the run out wandering | 57 | 35.1 | 0 | 0 |
      | at its tilt | with the climb, weight 4 | 57, 63, 59 | 34.9, 34.9, 35.1 | 0 | 0 |
      | at its tilt | with the climb, weight 2 | 63 | 35.1 | 0 | 0 |

      Each hand-over's last oscillation was traced on the game (`dllcheck --trace`).
      A hand-over is from a loop when the frames of its turnaround are followed by a
      walk, and from a turnaround when they are followed by the stop. All 846
      hand-overs of the 16 runs that drew the loop are from a turnaround. With the
      loop drawn at weight 2 a run plays a seventh to a sixth fewer moves and makes
      a tenth to an eighth fewer blocks in the same shots, since a refused move ends
      its pellet (docs/performance-changelog.md, 2026-12-02).

      **Without the climb the loop does not fit.** Counters in the move, taken out
      again after the runs, say what became of every loop drawn. Over six runs of
      `dr-final`:

      | Brake | Drawn | Finished |
      |---|---|---|
      | none: the loop alone, played beside each draw and taken back | 610,482 | 0 |
      | 1 frame | 203,743 | 6 |
      | 2 frames | 203,206 | 311 |
      | 3 frames | 203,533 | 4,861 |

      The others ran off the platform. One run drew 20,981 loops with a 3-frame
      brake. 2,104 were refused in the brake. 11,740 left the top over its low edge,
      two thirds of them on the loop's eighth to twelfth frame. 5,039 reached the
      lava inside the edge. 1,445 left over the far edge, on the loop's first seven
      frames. 653 finished.

      The loops that finished had not turned all the way either. A loop is finished
      when Mario's facing is within the drawn cutoff of the heading, so it can
      still have up to 90 degrees to turn. Of 1,538 looked at, none had under 39
      degrees left, and each ended at the bottom of the platform: 0 to 70 units
      above the lava, and 0 to 64 units from the top's low edge. Two runs counted
      the states that passed the stage's rules after a loop. None was later than
      frame 35 after the crossing, where the oscillation takes 41 or 43 frames. No
      loop was followed by a crossing, in any cell of the normal.

      The reason is room. For the whole oscillation Mario has to stay on the low
      side of the equilibrium point, or the pyramid starts tilting back before the
      crossing is due. The lava is below him there. Where he reverses, that leaves
      a band about 165 units deep between the equilibrium point and the lava. In
      the two fastest hand-overs traced it is 160 and 168 units, measured along z
      from the equilibrium point on the turnaround's first frame to where the final
      run begins, which is at the lava's level. A walk turns 2048 a frame at any
      speed, so a loop is as wide as it is fast: its radius is 5.1 times the speed.
      After a 3-frame brake Mario goes in at 12.6 and comes out at 26 about twelve
      frames later. By then he still has 80 degrees to turn, he has come 180 to 190
      units down the platform from where the move began, and he is at the lava. A
      longer brake would leave under 8. A turnaround already does better than
      that: it stops in five frames and walks off at 9.7, facing down the slope
      from its first frame.

      **The run out is not the cause.** The search's run outs keep 60 to 100 units
      further down the platform than the equilibrium point, which is more than they
      must, and it costs the loop that much room. So for two runs the run out was
      made to wander. Half of its frames up the axis were steered at random
      instead, up to a frame's turn either way, and the loop's weight was 4. The
      random steering was a temporary option and is not in the code. These are the
      table's "wandering" rows. As before, about 1 loop in 120 finished, 1,599 and
      1,431 of them. None got further: frame 35 at the latest, and no crossing.

      **The climb: more loops fit, and they come too early.** The maintainer's second
      idea, the same day: turn uphill before the loop, for more room. A climb can go
      as far as the equilibrium point and no further. Above it the pyramid's tilt
      falls, which the stage's rule for the tilt refuses. So the climb can gain the 60
      to 100 units the run outs keep below that point. Six runs with the climb in the
      move, the weight at 4, and the same counters.

      More loops fit. By how far below the equilibrium point the loop began, in two
      of the runs:

      | Units below the point | Finished of those played, one run | The other run |
      |---|---|---|
      | 0 to 20 | 4 of 7,539 | 2 of 8,147 |
      | 20 to 40 | 596 of 5,745 | 384 of 5,915 |
      | 40 to 60 | 780 of 7,130 | 536 of 6,952 |
      | 60 to 80 | 462 of 8,388 | 271 of 7,874 |
      | 80 to 100 | 84 of 9,833 | 52 of 9,045 |
      | over 100 | 0 of 18,015 | 0 of 16,147 |

      Begun 20 to 60 units below the point, one loop in ten to fourteen finishes.
      Without the climb, where loops began 60 units or more below it, one in 120
      did. Within 20 units nearly none does. The loop's first frames run level
      while the point comes down toward Mario, and a frame within about 6 units of
      the point does not keep the pyramid stepping, which the stage asks of every
      frame. The finished loops also got further round: within 21 degrees of the
      heading at best, where it was 39.

      But a loop fits only early in the oscillation. The room below the equilibrium
      point shrinks on every frame: the point moves down the platform about 6 units a
      frame, and the lava comes up the low side as the tilt grows. By the frame the
      loop began, counted from the crossing, for loops that began within 60 units of
      the point, in two more of the runs:

      | Loop began on frame | Finished of those played, one run | The other run |
      |---|---|---|
      | 10 to 15 | 964 of 5,937 | 580 of 4,630 |
      | 16 or 17 | 245 of 3,187 | 213 of 3,016 |
      | 18 or 19 | 82 of 3,950 | 94 of 3,733 |
      | 20 | 2 of 2,311 | 6 of 2,425 |
      | 21 or later | 0 of 4,551 | 3 of 6,816 |

      A loop takes 16 to 19 frames. The crossing is due on frame 43 from the roots
      one step below and on frame 41 from those at the tilt, and the final run before
      it takes five or six frames. So a loop that is to arrive on time has to begin
      on about frame 17 to 21. Of the 272 finished loops looked at that began on
      frame 18 or later, the best ended at the lava with 43 degrees still to turn.
      The loops that fit begin on frames 10 to 17 and are over by frames 27 to 35.
      Mario is then at the lava's level with seven frames or more to wait and nowhere
      to spend them. No state after a loop was later than frame 37, and no loop was
      followed by a crossing in any of the six runs.

      **A loop is not faster than a turnaround over the same frames.** For every
      finished loop, the stage's plain turnaround and the run back at the minimum
      downhill angle were played from the same state and taken back. Few of those
      runs back were still going after as many frames as the loop took, since most
      had crossed or left the platform by then. Where one was, in two runs:

      | Brake | Pairs | Frames from the state | Loop's speed | Turnaround's way back |
      |---|---|---|---|---|
      | 3 frames | 85, 54 | 18 | 25.9, 25.7 | 25.6, 26.3 |
      | 2 frames | 29, 10 | 19 | 28.9, 28.7 | 26.0, 25.9 |
      | 1 frame | 1, 3 | 18 to 19 | 31.3, 31.5 | 24.9, 26.0 |

      On that frame the loop still has 72 to 85 degrees to turn. A turnaround stops
      in five or six frames and then faces downhill at once, gaining 1.6 a frame. A
      loop keeps the speed the brake left for its first few frames, while it turns
      round to face downhill, and gains only from there. So after a 3-frame brake a
      loop is no faster than the turnaround it replaces. After a 2-frame brake it is
      about 3 faster, and after a 1-frame brake about 6, from few pairs. Those are
      the loops that need the most room: of the loops that finished in one run,
      1,531 had a 3-frame brake, 464 a 2-frame brake and 46 a 1-frame brake.

      **The difference on both stages does not change it.** The maintainer's third
      idea, the same day: draw the loop in `dr-final` only, and choose
      `minCrossingAxisDiff` on both stages for it, a lower one on `dr` to give the
      loop room. Six runs of `dr-final` with the loop at weight 2, from the roots of
      `dr` runs at a difference of 0.25, 0.30 and 0.35, at both tilts. `dr-final`
      took every cell from a difference of 0.24 up (`oneCell` off), so a loop
      followed by a crossing in any cell from z 0.448 up would have counted.

      | Roots | `dr`'s difference | Loops drawn | Finished | Finished, of those begun 20 to 60 units below the point | Followed by a crossing |
      |---|---|---|---|---|---|
      | one step below | 0.25 | 69,804 | 1,433 | 988 of 12,843 | 0 |
      | one step below | 0.30 | 89,775 | 2,750 | 1,999 of 18,341 | 0 |
      | one step below | 0.35 | 62,569 | 1,830 | 1,322 of 11,830 | 0 |
      | at its tilt | 0.25 | 126,181 | 2,380 | 1,900 of 29,409 | 0 |
      | at its tilt | 0.30 | 100,668 | 2,004 | 1,574 of 21,586 | 0 |
      | at its tilt | 0.35 | 64,077 | 1,244 | 920 of 11,879 | 0 |

      No more loops finish from the roots of a lower difference, and no loop was
      followed by a crossing in any cell. A root's cell only sets where the final
      oscillation starts. On every frame of that oscillation the normal's x shrinks
      by 0.01 and its z grows by 0.01, so every root goes through the same normals,
      and the room below the equilibrium point is the same at the same normal. A
      root from a lower difference starts further along, with fewer frames to run
      out in before the room is gone.

      These runs also counted what ends a lineage after a finished loop. The way
      back's next move found no frame it could play 13,780 times: Mario is at the
      top's low edge and still turning, and one frame on he is off the top. He was
      over the lava 2,494 times and dying 812 times. 272 times the way back's
      stick was held back from his facing, which began a turnaround.

      The same runs show what each cell gives without the loop, since all their
      hand-overs are from turnarounds. The fastest crossing in each cell, from the
      roots of `dr` at 0.25, 0.30 and 0.35:

      | Cell of the normal | Difference | Roots one step below | Roots at its tilt |
      |---|---|---|---|
      | (-0.207, -0.448) | 0.24 | 32.6, 32.6, 32.7 | 31.4, 31.5, 31.5 |
      | (-0.197, -0.458) | 0.26 | 33.4, 33.4, 33.4 | 31.6, 31.7, 31.7 |
      | (-0.187, -0.468) | 0.28 | 33.7, 33.5, 33.7 | 32.7, 32.8, 32.9 |
      | (-0.177, -0.478) | 0.30 | 34.4, 34.4, 33.9 | 33.0, 33.0, 33.1 |
      | (-0.167, -0.488) | 0.32 | 34.7, 34.6, 34.7 | 33.2, 33.8, 33.2 |
      | (-0.157, -0.498) | 0.34 | 34.9, 34.9, 34.9 | 34.0, 34.1, 34.1 |
      | (-0.147, -0.508) | 0.36 | 35.8, 35.8, 35.9 | 34.2, 35.0, 34.2 |
      | (-0.137, -0.518) | 0.38 | 35.1, 35.9, 36.0 | 34.2, 34.2, 34.9 |
      | (-0.127, -0.528) | 0.40 | none | 32.8, 35.1, 33.2 |

      A crossing one cell sooner comes one frame sooner and has 0.01 less on z.
      From the roots one step below, the cell at 0.36 gives about the fastest
      crossing the working 0.38 gives. With `oneCell` off the solutions are spread
      over the cells, so each cell has fewer than a run held to it would find.

      **Other tilt windows: lower ones suit the loop better, and none is enough.** On
      the maintainer's question, the same day. One run of `dr-final` at each of five
      tilts, with the loop at weight 2. Each run starts from saved `dr` roots at
      that tilt (24, 71, 70, 46 and 63 of them) and has its window at the roots' own
      tilt, with every cell from a difference of 0.24 up allowed.

      | Tilt | Loops drawn | Finished | Finished, of those begun 20 to 60 units below the point | Least turn a finished loop had left | Latest state after a loop | Followed by a crossing |
      |---|---|---|---|---|---|---|
      | 0.595 | 38,159 | 865 | 583 of 5,516 | 31 degrees | frame 35 | 0 |
      | 0.615 | 62,478 | 1,758 | 1,228 of 10,716 | 15 degrees | frame 38 | 0 |
      | 0.635 | 69,180 | 1,880 | 1,351 of 12,978 | 16 degrees | frame 36 | 0 |
      | 0.655 | 63,718 | 1,209 | 887 of 12,032 | 43 degrees | frame 36 | 0 |
      | 0.675 | 89,515 | 1,352 | 1,134 of 20,986 | 43 degrees | frame 35 | 0 |

      From 0.635 down, about one well-started loop in nine finishes. At 0.615 and
      0.635 the best came within 15 and 16 degrees of the heading; at 0.595 it was
      31, from fewer loops. At 0.655 and 0.675 one in 14 to 18 finishes, and the
      best had 43 degrees left. At every tilt a loop fits only when it begins by
      about frame 17 to 19 after the crossing, and at none was a loop followed by a
      crossing. The nearest was at 0.615. Of 600 finished loops looked at there, the
      best began on frame 15, 21 units below the equilibrium point. It went in at
      13.1 after a 3-frame brake and ended on frame 34 at 31.5, 5 units above the
      lava with 20 degrees still to turn. A 3-frame brake is the kind that is no
      faster than a turnaround over the same frames (above). The loops after a
      2-frame brake were further from fitting: the best of them there had 38
      degrees left, and at the other tilts 45 to 57.

      The same runs give the fastest crossing in each cell without the loop, by
      the tilt. These are roots at the window's own tilt, one run each, with the
      solutions spread over the cells:

      | z at the crossing | 0.595 | 0.615 | 0.635 | 0.655 | 0.675 |
      |---|---|---|---|---|---|
      | 0.458 | 33.0 | 33.2 | 32.7 | 31.7 | 30.6 |
      | 0.468 | 33.2 | 33.4 | 33.5 | 32.8 | 31.8 |
      | 0.478 | 34.0 | 33.6 | 33.7 | 33.1 | 32.0 |
      | 0.488 | 33.0 | 34.5 | 33.9 | 33.9 | 32.1 |
      | 0.498 | 33.2 | 34.7 | 34.7 | 34.1 | 33.3 |
      | 0.508 | 33.0 | 33.9 | 35.0 | 35.0 | 33.2 |
      | 0.518 | 32.6 | 33.2 | 35.1 | 35.0 | 33.5 |
      | 0.528 | 30.8 | 32.7 | 33.2 | 32.8 | none |

      **The `dr` stage.** Measured without the climb. One run with the weight at 2
      beside one without, on the working config. Its early oscillations are slower,
      so more loops finish: 19,868 of 243,217 drawn, and 19,696 of the 243,217
      played with no brake. They end at the lava there too: of 400 looked at, each
      was 0 to 34 units above it with 59 degrees or more still to turn. Two loops
      were followed by a crossing. Both had the normal's axes 0.24 apart, under the
      0.35 the stage asks, so neither counted. The stage's passes found 11, 15, 28,
      26 and 61 crossings with the loop and 11, 20, 29, 28 and 66 without. The
      fastest hand-over was 35.1 both times.

      **Open, the maintainer's.** Whether `RunningLoop` stays in the code, off, as
      the boost does (4.33), or comes out. It changes nothing while its weight is 0.
      It can give something only on a platform with room below the equilibrium point
      for the whole loop, which this one does not have: no loop that finished here
      had under 21 degrees still to turn. And the loop needs a brake of two frames
      or fewer, since after three it is no faster than a turnaround. On 2026-12-02
      the maintainer kept the move for now, to try other settings with it himself.

      Not done: the perf suite (no framework code changed, and its Tier D workloads
      run another stage type); a deterministic pair of runs before and after with
      the weight at 0; GCC; the +x edge; the ending, since no hand-over changed; the
      `dr` stage with the climb; the ending from hand-overs held to an earlier cell
      than the working one, which the table above says costs little crossing speed
      at 0.36. The ending needs 0.488 on z at the crossing (4.11), which is the
      cell at 0.32.

      Done when: the maintainer has decided whether the move stays.

- [ ] **4.39 The dive recover turn.** Built and measured 2026-12-02, on the
      maintainer's second idea for a new move. It works in the game, and it gives
      crossings at 37 to 39 where a turnaround's are at 33 to 36. Those crossings
      have less tilt across the squish edge and come several frames later. What
      they are worth to the ending was measured wrong at first. Until a fix later
      that day the ending took the turn's dive recover for its own approach, and
      such a hand-over gave next to nothing ("The ending read the turn as its own
      approach", below). With the fix the ending finds squish cancels from these
      hand-overs in the thousands, of more kinds than from turnaround hand-overs
      out of the same roots. The move is off unless a config gives it a weight.
      It then needs three more things of the stage: a window floor under its dip, an
      exit cell it can reach, and, from slower roots, a weight on the probe's run
      ("What a stage needs", below). An exit cell fewer than three tilt steps under
      the roots is reached late and from one root ("One exit cell two steps under
      the roots", below). Whether it stays in the code is the maintainer's to
      decide.

      **The idea.** A turnaround takes Mario's speed a frame at a time, and the way
      back then starts at 8. A pause-buffered dive recover (PBDR) up the slope stops
      him at once where it lands, and a quickturn lets him leave facing any way. So
      he should have more frames to build speed on the way back. The dive has to go
      up the slope, so he turns uphill first. The maintainer also expected the way
      back to curl, for more distance to gain speed over.

      **The move.** `DiveRecoverTurn` (`Scattershot_BitfsDr`), all of it in one draw.
      Its weight is the stage's `moves.diveRecover`, beside the run out's moves on the
      oscillations after the first, from any walking frame at 29 of speed or more. At
      0, which it is when absent, the move is never drawn and the stage does exactly
      the work it did (measured, below). Only the weight is a setting. The ranges are
      constants beside the move's declaration (`Scattershot_BitfsDr.hpp`).

      - The turn uphill: up to eight frames with the stick up the slope, within 22.5
        degrees of straight up. The count and the heading are drawn.
      - The dive: B and START with the stick held. The dive's frame pauses the game.
        The next three frames release B, unpause and return, and the level does not
        run on them. So B can be pressed again on the slide's first frame.
      - The rollout: that press, then the flight, with the stick held forward or 45
        degrees toward straight uphill, drawn.
      - The stop: a frame with no stick on the landing stop, which takes the
        landing's speed.
      - The quickturn: one frame of the smallest stick the game reads, then a frame
        with no stick. Mario is idle after it.
      - The wait: up to ten more frames standing, drawn.
      - The leave: a full stick within 112.5 degrees of the floor's downhill, drawn.
        From idle Mario faces where the stick points at once, and walks at 8.
      - The move is refused whole when a frame of it does not keep the pyramid
        stepping, when Mario dies, when the dive has not landed on its own frame, or
        when the rollout has not landed after eight frames.

      The metric script has two rules for the move, only where the stage draws it
      (`BitfsDrMetrics`, its `diveRecover`). A dive puts the frame in the dive
      recover's phase even while the run has lost no speed yet. And the way back's
      phase begins on the quickturn's idle frame. A stage that does not draw the move
      keeps the phases it had.

      **What the game does, which a test holds** (`bitfs-turn --test`, "the dive
      recover turn dives up the slope with the pause buffer, stops on its landing,
      and leaves from idle in the way back's phase"; the same numbers on MSVC and
      Clang). From the southwest example's sixth crossing the stage's move finished
      47 turns in 300 shots. Each dived at 29.0 and had 44.2 at the end of the dive's
      frame, which ended on the slide. On the next three frames nothing in the level
      moved. The rollout was in the air for 5 frames and carried Mario 266 to 283
      units, and the tilt fell 4 or 5 steps of 0.02 on the way. The landing stop had
      its speed for one frame and none on the next. Then came one frame at under 1 of
      speed, 1 to 11 idle frames, and a walk at about 9, in the way back's phase. The
      example is only just fast enough for this: its Mario crosses at 31 and has 29.0
      left after the turn.

      **How it was measured.** `dr-final` alone, 50,000 shots a run, 16 threads, not
      deterministic, on a snapshot of the working config of 2026-12-01, from the `dr`
      roots saved for 4.36: 46 roots at `dr-final`'s tilt (0.655), 70 one step below
      it, and roots from a `dr` at a difference of 0.25 and 0.30. The exit cell was
      left open (`oneCell` off, a difference of 0.24 or more), so every crossing
      counts and is listed by where it crossed. A temporary build counted what became
      of every call of the move; the counters are not in the code. The move was
      tightened twice on the way (its aim from 34 to 22.5 degrees, the stick in the
      rollout's air, the wait), and the counts below are the version named.

      **What a dive recover takes.** These runs had the working config's weights, in
      which every move of the run out loses speed, so Mario dived at 29 to 30. A
      faster dive does better; see "What a stage needs" below. One run of the move
      without the wait, 22,701 calls: 2,961 lost a frame of the turn, 8,211 were
      under 29 of speed after it, 8,651 dived and had not landed at the end of the
      dive's frame, 1,273 flew longer than eight frames, 282 failed a later frame,
      and 1,323 finished.

      - The turn is long. At a crossing Mario faces about 90 degrees from straight
        uphill, and only a dive within about 40 degrees of it lands on its own
        frame. So the turn takes five to eight frames, and he loses half a unit to
        a unit of speed on each. Roots that cross at 33 to 35 dive at 29.6 on
        average, five to ten frames after the crossing. Roots much under 33 are
        under 29 after the turn.
      - The flight is long too. The rollout is in the air for 5 to 8 frames and
        lands about 300 units from where he dived, at the platform's far side.
        It is up to 16 units over the top on the way, so it is above the
        pyramid's 4-unit band for 4 to 7 frames, and the tilt falls 0.02 on each:
        0.08 to 0.14 in all. Of 2,487 rollouts that landed, none kept the band on
        every frame, the 108 within 10 degrees of straight uphill included. The
        stick in the air matters: with none he is above the band for 7 frames,
        with it forward for 5, with it 45 degrees toward uphill for 4 or 5.
      - From the dive to the leave the level runs 11 to 14 frames, and the pause
        adds three to the movie. He leaves at 9.2 to 9.6.

      **What the dive recover replaces.** In all 42 hand-overs
      of one earlier run, the turnaround took 5 frames, from 24.5 to 26.5 of speed.
      The run out before it took 17 to 20 frames and lost speed all the way, since
      the game counts it as uphill. A dive needs 29, which that run out has only in
      its first few frames. So the dive recover does not take the turnaround's
      place. It takes the place of most of the run out as well: it crosses the
      platform at 44 where the run does 25 to 31. Traced frame by frame, the fastest
      dive recover lineage leaves on the oscillation's 18th level frame, and the
      fastest turnaround lineage starts back on its 24th.

      **Under the stage's tilt rule those turns were all refused.** With the window
      floor at the working 0.64, every turn that finished was refused for its dip:
      2,204 in four runs, at windows of 0.64 to 0.66 and 0.66 to 0.68. The `dr` stage, under
      the floors, finished one turn in 12,932 calls and refused it.

      **With the window floor at 0.5 the lineages come back.** `startXzSum` 0.5 lets
      the tilt dip. The exit window was left at the working 0.64 to 0.66, or opened
      to 0.62 to 0.66. The lineage wins the tilt back at its end: on the last frames
      before the crossing Mario is past the equilibrium point on x while the point
      on z has not reached him, so both axes grow and the tilt rises 0.02 a frame.
      In the traced lineage that is four frames, from 0.555 to 0.635. A turnaround
      lineage has one such frame. The crossings come at every tilt from the dip's
      low point up to the roots' own. The fastest are one or two steps under the
      roots'.

      The fastest crossing by the normal's z at the crossing, which is the tilt
      across the squish edge. Without the wait: seven runs, 26,273 turns finished,
      159,401 crossings after one. With the wait: four runs, 25,301 turns, 180,753
      crossings. The turnaround's row is the fastest in the same eleven runs.

      | z at the crossing | 0.428 | 0.448 | 0.468 | 0.478 | 0.488 | 0.498 | 0.508 | 0.518 |
      |---|---|---|---|---|---|---|---|---|
      | dive recover, no wait | 38.4 | 39.5 | 39.2 | 38.2 | 38.9 | none | none | none |
      | crossings | 28,325 | 23,387 | 2,511 | 927 | 286 | 0 | 0 | 0 |
      | dive recover, with the wait | 38.5 | 38.5 | 39.4 | 38.2 | 38.0 | 38.3 | 37.6 | 33.1 |
      | crossings | 21,182 | 22,938 | 17,268 | 13,152 | 9,080 | 5,705 | 2,514 | 131 |
      | turnaround | 33.5 | 33.7 | 34.6 | 35.2 | 35.5 | 35.7 | 35.8 | 36.0 |

      Two things make the dive recover lineage faster. It starts back about five
      frames sooner. And it has more room to run back in. The frames above the band
      have set the normal's z back, so the equilibrium point on z is nearer the
      middle of the platform, and the way back can start higher up and curl deeper
      before it has to cross. That is the curl the maintainer expected. In the
      traced lineage Mario runs back for 26 frames, from 9.6 to 39.2. In the
      fastest turnaround lineage he runs back for 20, from 9.7 to 36.0. The room is
      read off those two traces; it was not counted over all the lineages.

      The frames above the band also make its z lower. A frame on the platform adds
      0.01 to z, and a frame above the band takes 0.01 off, so 4 or 5 such frames
      leave z 0.08 to 0.10 behind. Standing after the landing wins z back, a frame
      for each 0.01. The speed goes down as z comes back: with the wait the
      crossings reach 0.508 at 37.6, and at 0.518 they are slower than a
      turnaround's.

      **The frames.** The oscillation of a dive recover hand-over is 46 to 50 movie
      frames, three of them the pause: 46 for the fastest, at z 0.448, and 47 to 50
      for 22 hand-overs at 0.488 and over. The usual hand-overs' is 38 to 42. So the
      hand-over comes 5 to 9 frames later.

      **The ending, as first measured.** These runs were made before the fix
      described under "The ending read the turn as its own approach", below. The
      ending then took every hand-over with a dive recover turn in it for a Mario
      standing at the squish edge, and offered it only the moves that leave the
      platform. So the dive recover rows of this table measure that fault, not the
      hand-overs. They are kept as the record of what was run.

      150,000 shots a run, three runs at a time, each from one kind
      of hand-over out of the same `dr-final` runs. A dive recover hand-over here is
      one that crosses at 36.2 or more, which no turnaround did.

      | Hand-overs | Crossing | Squish cancels | Lineages | Hand-overs that gave one | Crossing to squish |
      |---|---|---|---|---|---|
      | 44 usual, z 0.508 and 0.518 | 33.0 to 35.0 | 15,622 | 7,820 | 33 | 26 to 33 frames |
      | 88 dive recover, z 0.458 to 0.478 | 36.2 to 38.4 | 17 | 17 | 1 | 26 |
      | 60 slower, the same cells | 33.0 to 34.9 | 0 | | | |
      | 58 dive recover, z 0.478 | 36.4 to 38.2 | 212 | 178 | 2 | 26 |
      | 22 dive recover, z 0.488, one at 0.508 | 36.2 to 38.9 | 187 | 134 | 1 | 26 to 27 |
      | 26 dive recover, z 0.488 | 36.2 to 37.9 | 68 | 65 | 1 | 27 |
      | 22 slower, z 0.488 | 34.1 to 34.7 | 0 | | | |
      | 9 dive recover, z 0.498 | 36.5 to 37.4 | 1,018 | 930 | 1 | 27 to 28 |
      | 20 slower, z 0.498 | 34.1 to 35.0 | 968 | 636 | 6 | 26 to 29 |

      The last four rows are from three more `dr-final` runs with the move as it
      is, on the build that went into the tree.

      Each set of dive recover hand-overs gave squish cancels from one or two of
      its hand-overs, and none had a frame of tilt to spare. Three later sets,
      still before the fix, gave none at all in 150,000 shots each. How the few
      in this table came about under the fault was not looked into.

      **What the trade is.** For the ending a hand-over is worth its tilt across the
      squish edge and its speed. After the crossing z falls 0.01 a frame, so 0.01
      less z at the crossing is one frame less of the tilt the squish needs. And a
      frame in the ending is worth 1.5 to 2 of crossing speed (4.36). The dive
      recover's best trade is 37.6 at z 0.508 against 36.0 at z 0.518: a frame of
      tilt given for a frame of speed gained, at 5 to 9 more frames of movie. From
      slower roots and with the probe's run ("What a stage needs", below) the turn
      does a little better: at z 0.51 its crossing is up to 1.6 faster than a
      turnaround's from the same roots, for seven more frames of movie. What the
      ending makes of such hand-overs is under "The ending read the turn as its
      own approach".

      **Without the pause** the slide has a frame of its own before B can be pressed
      again. Four runs, 129,107 calls: of the dives that landed on their own frame,
      8,250 in all, no rollout had landed after eight frames, so no turn finished.
      Not looked into further.

      **What a stage needs for the move, and the probe's run.** Added the same day,
      after the maintainer turned the move on in `dr-final` with turnarounds off and
      got no hand-over. His roots were 103 crossings out of a `dr` of five
      oscillations at a window of 0.66 to 0.68: tilt 0.677, crossing at 30.3 in the
      middle and 33.0 at most. Every row of his run's CSV was a state still on the
      run out, so no turn had got through. One setting was changed at a time, on
      those roots, 50,000 shots a run:

      | `dr-final` | Crossings | What the CSV and the hand-overs show |
      |---|---|---|
      | as he had it: window floor 0.64, one exit cell at a difference of 0.38 | 0 | 9 of 8,811 rows are states after a turn |
      | window floor 0.5 | 0 | 33,282 rows are states after a turn and 214 are crossings, none in the cell |
      | and the cell opened to a difference of 0.30 or more | 49 | all from dives at 29.1 to 29.2 |
      | and the probe's run at 4 | 203 and 308 | dives at 29.2 to 31.1, from 8 roots |

      So three things stopped it, and none was a weight of his.

      - The window floor. With the floor at 0.64 a turn may lose one step of tilt
        from those roots, and most lose three or four. With the weights 2, 8, 12, 6
        of the table below, a floor of 0.64 gave 4 crossings, 0.60 gave 313, and
        0.50 gave 197 and 253.
      - The exit cell. At that tilt a difference of 0.38 is the cell with z at 0.52,
        where the move's crossings are rare and slow. Their z is 0.48 to 0.51.
      - The roots' speed. A dive needs 29 after the turn, and the run out's moves in
        that config all lose speed, so only the fastest root dived. The probe's run
        (`probeRun`, 0 in the working config) is a frame downhill at the least angle
        from the facing. With a weight it is drawn after the crossing, Mario gains
        speed on it, and then he turns and dives. Roots down to 28.4 dived.

      The probe's run also changes the dive. A faster dive lands its rollout
      sooner, so the flight loses less tilt, and from 31.1 the rollout kept the
      band. The 100 hand-overs of one such run, each played back frame by frame.
      A step of tilt is 0.02:

      | Tilt lost in the flight | Hand-overs | Dived from | Frames in the air | Fastest crossing | z at the crossing |
      |---|---|---|---|---|---|
      | none | 22 | 31.1 | 2 | 33.3 | 0.51 |
      | 2 steps | 10 | 30.6 | 4 | 35.1 | 0.51 |
      | 3 steps | 59 | 30.5 to 31.6 | 4 to 5 | 36.5 | 0.48 to 0.50 |
      | 4 steps | 9 | 29.0 to 29.9 | 4 to 5 | 36.7 | 0.48 to 0.49 |

      As before, the less tilt the flight loses, the higher z is at the crossing
      and the slower the crossing.

      The weights, on the same roots with the floor at 0.5 and the cell open. Each
      row is one run. A cell has the number of crossings and the fastest of them.

      | Lead run, probe's run, run up the axis, dive recover | Crossings | z 0.48 | z 0.49 | z 0.50 | z 0.51 | z 0.52 |
      |---|---|---|---|---|---|---|
      | 6, 4, 12, 6 | 308 | 152, 36.9 | 113, 37.0 | 32, 35.8 | 9, 35.8 | 2, 33.9 |
      | 2, 8, 12, 6 | 253 | 114, 36.6 | 67, 37.0 | 56, 36.3 | 16, 34.5 | none |
      | 2, 12, 12, 6 | 277 | 123, 37.3 | 98, 37.6 | 51, 35.6 | 5, 34.1 | none |
      | 2, 8, 6, 12 | 311 | 104, 37.3 | 118, 37.5 | 70, 36.5 | 19, 34.6 | none |
      | 0, 8, 12, 6 | 313 | 125, 36.5 | 122, 37.5 | 37, 35.6 | 27, 35.5 | 2, 34.1 |
      | 2, 8, 12, 6, and the uphill turn at 6 | 201 | 104, 37.7 | 74, 37.0 | 23, 33.2 | none | none |
      | turnarounds only: 6, 0, 12, turnaround 2 | 414 | 105, 33.2 | 96, 33.2 | 97, 34.0 | 86, 34.2 | 30, 34.4 |
      | turnarounds with the probe's run: 2, 8, 12, turnaround 2 | 408 | 106, 33.2 | 103, 33.2 | 91, 33.3 | 86, 34.2 | 22, 34.3 |
      | both: 2, 8, 12, 6, turnaround 2 | 575 | 187, 34.9 | 153, 36.1 | 116, 36.2 | 85, 34.6 | 34, 34.4 |

      The weights matter little once the probe's run has one. The uphill turn's own
      move is not needed, since the dive recover turn turns uphill itself, and the
      one run with it found fewer crossings. The probe's run does nothing for a
      turnaround's crossings. From these roots the dive recover's crossings are
      about 2 to 4 faster than a turnaround's at z 0.48 to 0.50 and up to 1.6 faster
      at 0.51. At 0.52 the turnaround's are the faster. The dive recover's
      oscillation takes 43 to 47 frames there, and the turnaround's 34 to 40.

      **One exit cell two steps under the roots.** Later the same day the
      maintainer ran `dr-final` with the move on, turnarounds off and 500,000
      shots. It found nothing until close to the end, and then dozens at once.
      His `dr` had handed over 847 roots at a tilt of 0.697. They crossed at 27.2
      in the middle, 19 of them at 31 or more, none at 32. His `dr-final` had the
      window floor at 0.64, the exit window at 0.64 to 0.66 and one exit cell at
      a difference of 0.38. That is the cell (-0.137, -0.520), two tilt steps
      under the roots. The weights were 2, 8, 12 and 6 for the lead run, the
      probe's run, the run up the axis and the dive recover.

      Two runs on those settings, on a temporary build that counted what became
      of every call of the move (the counters are not in the code):

      | | Run 1 | Run 2 |
      |---|---|---|
      | Calls of the move | 577,564 | 582,174 |
      | Turns that finished | 57,714 | 61,111 |
      | of those, passed by the tilt rule | 55,065 | 58,326 |
      | whose flight lost no tilt | 24,729 | 24,069 |
      | whose flight lost one step | 4,439 | 4,127 |
      | whose flight lost two steps | 25,897 | 30,130 |
      | Solutions | 39 | 29 |
      | Roots they came from | 1 | 1 |
      | Shot of the first and of the tenth | 166,590 and 192,320 | 56,700 and 61,700 |
      | Crossing speed | 25.9 to 33.3 | 28.0 to 33.1 |

      So the tilt rule is not what holds the stage back on these settings: 19
      finished turns in 20 pass it. With the probe's run Mario dives at 30 to
      34, and such a flight loses two steps of tilt at the most. What holds it
      back is that the cell can be reached in one way only, and that way is
      short of frames.

      - On the way back the tilt can be won back but not given up. It rises
        0.02 on every frame on which Mario is past the equilibrium point on x
        while the point on z has not reached him. It would fall 0.02 on a frame
        in the other order. At this cell the other order is not possible: the
        place he would have to be is 9 to 20 units under the lava.
      - So only a turn that lost exactly two steps can cross in the cell. A
        turn that lost less is over the cell's tilt and cannot come down to it.
        A turn that lost more is under the window floor and is refused.
      - The frame of the cell's crossing is fixed by the root. The normal steps
        0.01 a frame on each axis, so it reaches the cell 31 to 38 frames after
        the root's crossing: 38 from a root that crossed with x at 0.497, 31
        from one at 0.427. A step of tilt won back would add two frames, and
        here none is won back.
      - The turn takes about 20 of those frames. Of run 1's 25,897 turns that
        lost two steps, 3,137 left the landing with 16 frames to go and 1,842
        with 15. They are then 225 to 300 units from where the crossing has to
        be. A way back that starts at 8 cannot pass 33.7 in 17 frames.
      - So only the roots with the most frames get there. In run 2 all 1,130
        crossings in the cell came from one root's turns. Until the search has
        built that root's lineage far enough, it finds nothing.

      Turnarounds do not reach the cell from these roots at all. With the dive
      recover at 0 and the turnaround at 2, a run of 500,000 shots found
      nothing. A run with both on found nothing either.

      The same roots and weights under other exit windows, 500,000 shots a run.
      Each row is one run, but for the first, which is the two runs above. One
      exit cell at a difference of 0.38. The speeds are of every crossing the
      run found.

      | Exit window | Window floor | Steps under the roots | The cell's z | Crossings | First at shot | Roots | Middle and fastest | At 33 or more |
      |---|---|---|---|---|---|---|---|---|
      | 0.64 to 0.66 | 0.64 | 2 | 0.52 | 39 and 29 | 166,590 and 56,700 | 1 | 29.2 and 31.2, 33.3 | 4 and 6 |
      | 0.64 to 0.66 | 0.50 | 2 | 0.52 | 11 | 143,000 | 2 | 29.0, 33.9 | 1 |
      | 0.62 to 0.64 | 0.62 | 3 | 0.51 | 83 | 71,200 | 6 | 30.7, 34.5 | 15 |
      | 0.60 to 0.62 | 0.60 | 4 | 0.50 | 133 | 2,860 | 15 | 29.5, 34.8 | 11 |
      | 0.58 to 0.60 | 0.58 | 5 | 0.49 | 152 | 6,640 | 24 | 29.0, 33.5 | 9 |

      And two runs with a wider exit window, where a crossing counts in any of
      its cells. A cell has its crossings, the fastest, and how many were at 33
      or more.

      | Exit window, window floor | Crossings | First at shot | z 0.52 | z 0.51 | z 0.50 | z 0.49 | z 0.48 |
      |---|---|---|---|---|---|---|---|
      | 0.62 to 0.66, 0.50 | 175 | 5,070 | 11, 34.1, 2 | 164, 36.5, 54 | | | |
      | 0.56 to 0.66, 0.56 | 773 | 2,220 | 14, 35.0, 5 | 183, 36.6, 53 | 193, 35.5, 45 | 197, 33.3, 7 | 186, 33.1, 2 |

      The cell two steps under the roots has 11 to 39 crossings in a run
      whatever the window floor, and none at 35. A cell three or more steps
      under them has 83 to 197, from 6 to 24 roots. The cell at z 0.51 does
      best with the window floor below it: 164 and 183 crossings, 17 to 20 of
      them at 35 or more, where the floor at the cell's own tilt gave 83 and
      none at 35. With the floor lower a turn may lose more tilt and win a step
      back before the crossing, and each step won back gives the way back two
      more frames.

      Two changes to the move were tried in a scratch copy of the tree and not
      kept. One dived on the first frame a dive would land: 14,600 turns
      finished where the move as it is finishes about 58,000, and most had lost
      three steps or more. The other planned the way back from the cell's
      crossing: 2 to 6 solutions on the maintainer's settings against 29 and 39,
      and 42 against 133 at the window two steps lower.

      **The ending read the turn as its own approach.** Found the same day. The
      ending's metric script reads every frame from the fixer's hand-over on,
      the oscillations among them. A dive recover turn has the frames of the
      ending's own dive recover approach: a dive with the pause buffer, a
      rollout and a landing stop. The script then held that Mario stood at the
      squish edge after his approach, for good. A turnaround's frames look like
      the ending's brake, and the script already went back to the run's phase
      when Mario ran again after one. It had no such rule after a landing stop.
      So the ending offered a hand-over with a dive recover turn in it only the
      moves that leave the platform.

      A census shows it. Each hand-over is replayed under the ending's metric
      script, and the script is read on the hand-over's last frame. Of 229
      hand-overs with a dive recover turn, from three `dr-final` runs, all 229
      were in the edge's phase with the dive recover for their approach. Of 100
      turnaround hand-overs all were in the run's phase. The ending from each of
      the three sets found no squish cancel in 150,000 shots.

      The fix is one rule in the script's phase for the edge
      (`BitfsScEndingMetrics::CalculatePhase`). A walk on the platform at over
      the run off's 16 that is still gaining speed is the run's phase again,
      with no approach. With it all 229 are in the run's phase. A test holds it
      (`bitfs-turn --test`, "a dive recover turn in the oscillations is not the
      ending's approach once Mario runs again"): it replays the 47 turns of the
      move's own test under the ending's metric script and runs Mario down the
      slope after each. 45 of the 47 run again and are in the run's phase from
      the walking frame at 16.0 to 17.5 of speed. The other two leave their
      landing facing the edge beside it and walk off the platform, and are
      judged up to there. The same numbers on MSVC and Clang. With the rule
      taken out, the case fails 90 of its 236 checks. The census's script is not
      in the code.

      The case starts the ending's metric script two frames after the example's
      crossing, for a reason that is the game's. Mario is 0.17 above the lava at
      that crossing. The search's first frame from it takes him a step further
      down, to the lava's height. The lava is his floor at the end of that one
      frame and the pyramid is not his platform, so the script reads a
      departure, as the glossary defines one. He does not burn: on the next
      frame he is walking on the pyramid again, 4 units up. None of the 329
      real hand-overs of the census had such a frame.

      The rule changes nothing for the hand-overs the ending had before. A
      deterministic pair of ending runs from 100 turnaround hand-overs, 10,000
      shots, the cost model off, the build before the rule against the build
      with it: the same 12 solutions byte for byte, 136,832 blocks, 1,949,839
      scripts, 49,566,433 frame advances, 10,086 saves and 2,690,429 loads in
      both.

      The ending with the rule, 150,000 shots a run, three runs at a time. The
      dive recover sets are what the `dr-final` runs of the tables above handed
      over. The turnaround set is from the same `dr` roots, with turnarounds at
      the roots' own tilt. Each set was run twice. The first run of a dive
      recover set was on a scratch build with the rule, the second on the
      tree's. The turnaround set's first run was before the rule and its second
      with it.

      | Hand-overs | Crossing | Squish cancels | Lineages | Cells of the coverage | With a frame of tilt to spare | With two |
      |---|---|---|---|---|---|---|
      | 29 dive recover, z 0.52, tilt 0.657 | 28.0 to 33.1 | 6,305 and 9,229 | 409 and 355 | 381 and 337 | 301 and 13 | 0 |
      | 100 dive recover, 93 at z 0.51 and 7 at 0.52 | 33.8 in the middle, 36.5 at most | 20,372 and 17,316 | 1,016 and 1,253 | 1,026 and 1,042 | 638 and 398 | 5 and 13 |
      | 100 dive recover, z 0.48 to 0.51 | 31.1 to 35.8 | 8,738 and 7,402 | 582 and 679 | 593 and 671 | 107 and 363 | 8 and 7 |
      | 100 turnaround, z 0.50 and 0.51, tilt 0.697 | 28 to 29 in the middle, 31.2 at most | 4,119 and 5,729 | 215 and 441 | 104 and 317 | 0 and 10 | 0 |

      Every dive recover set gave squish cancels by all four approaches: the
      run off, the slide to the edge, the ending's own dive recover and the
      brake. The turnaround set gave none by the slide, whose dive needs 29 of
      speed near the edge. The squish cancels with two frames of tilt to spare
      all came off the ending's own dive recover. This roadmap records none
      with two before these runs.

      The two kinds of hand-over are not alike in more than the turn. The dive
      recover hand-overs have 0.13 to 0.14 of tilt along the squish edge and the
      turnaround hand-overs 0.19 to 0.20, and the turnaround set's crossings
      are slower. So the table says what each reversal's hand-overs gave the
      ending out of the same roots. It does not say what the turn alone is
      worth at a given tilt and speed.

      **A weight of 0 costs nothing.** A deterministic pair of `dr-final` runs,
      2,000 shots, the cost model off so that every count is exact, the build before
      the move against the build with it: the same 25 solutions byte for byte,
      161,686 blocks, 1,210,964 scripts, 139,401,855 frame advances, 2,017 saves and
      3,923,702 loads in both.

      **Open, the maintainer's.**

      - Whether `DiveRecoverTurn` stays in the code, off, as the running loop does
        for now (4.38).
      - The tilt rule. A turn whose flight loses tilt passes only with `startXzSum`
        under the dip, which loosens the window rule for every lineage of the
        stage. A rule that left the dive recover's own frames out of the window
        rule would let the window floor stay where it is. It was not built: the
        window rule is the maintainer's (4.35), and this would change what it
        says.
      - Where `dr-final`'s exit cell lies under the roots when the move is on.
        Two steps under them the cell is reached late, from one root, and at 33
        at the most. Three or more steps under them it is reached within a few
        thousand shots, from many roots, and at up to 36.6 ("One exit cell two
        steps under the roots"). The windows and the difference are the
        maintainer's to sweep (4.12).

      Not done: the perf suite (no framework code changed, and its Tier D workloads
      run another stage type); GCC; the +x edge; the `dr` stage with a lowered
      floor; more than two ending runs from a set of hand-overs; more than one
      run for a row of the weights' table or of the exit windows' tables; a `dr`
      that hands over one tilt step higher (an exit window of 0.70 to 0.72),
      which would put the maintainer's exit cell three steps under the roots;
      the ending from turnaround hand-overs at the dive recover hand-overs' tilt
      and speed, which would say what the turn alone is worth; why a run with
      both reversals on found nothing at the maintainer's cell; how the first
      ending table's few squish cancels came about under the fault; whether a
      walking frame with the lava for Mario's floor should be a departure when
      it comes in the oscillations (no hand-over of 329 had one); a comparison
      of the two reversals from one state over the same frames, as 4.38 has for
      the loop (the comparison here is by lineage within the same runs); why the
      dive without the pause does not land.

      Done when: the maintainer has decided whether the move stays.

- [ ] **4.40 The workflows use actions made for Node.js 20.** Found 2026-12-04 in the
      warnings GitHub attached to the official build's first run and to PR CI's jobs.
      GitHub has deprecated Node.js 20 for actions. It runs such an action on Node.js 24
      instead, and adds a warning to every job that uses one. In `build.yml` these are
      `actions/cache@v4` and `ilammy/msvc-dev-cmd@v1`. `official-build.yml` has those
      two, and `actions/upload-artifact@v4` and `actions/download-artifact@v4` besides.
      Every job passes with them. Not done: move each to a version made for Node.js 24,
      where one exists.

      Done when: a run of each workflow has no Node.js 20 warning.

- [ ] **4.41 A save row of the perf suite takes two different times on one binary.**
      Found 2026-12-07 measuring the track platform's contact record (4.28;
      docs/performance-changelog.md). `BM_BitfsCorner_SaveErase` took 0.68 us when its
      baseline was saved and 0.89 us in the whole run minutes later, on the same
      binary, and the gate flagged it. The cause is the heap, not the corner. Every
      save allocates two small nodes, one in each of the slot manager's two index maps
      (`slotIdsByLastAccess`, `slotLastAccessOrderById`), and the erase frees them.
      The pair costs about 120 cycles or 580 to 720. Which one depends on how many
      blocks of that size the process has live when the row starts: holding 64 more
      turns either state into the other. That count follows from everything the
      process allocated before, down to the size of its environment. The state's copy
      costs the same in both states. So a row of this shape can differ by 30% between
      two launches, or change when a benchmark is added elsewhere: `SaveErase` on every
      resource, `SlotManager_CreateErase`, `Resource_SaveLoadState`. The shifts of
      `Resource_SaveLoadState` on record as code layout (149 to 340 ns) are the size of
      this one and may be this; that is not measured. A search is not affected as a
      rule: its count of live nodes changes all the time.

      Two fixes, either or both. One is in the suite: such a row measures at a few
      counts of held nodes and reports the fastest, with every allocating row's
      baseline saved again (`tasfw-perf`, docs/performance.md). The other is in the
      slot manager: a save allocates nothing. Its pool already keeps the state's own
      map node since 2026-10-11 (`std::map::extract`); the two index nodes could be
      kept the same way. That is a measured optimization in `tasfw-core` behind an
      unchanged interface, with the suite's delta table (hard rule 8), and it takes
      two allocations off every save of a search as well.

      Done when: the corner's `SaveErase` row has no slow state left. Launched with a
      padding environment variable of every size from 0 to 64 characters, in steps of
      8, it takes the same time each time, within the spread between its repetitions
      (docs/performance.md, "Noise control", has how that is launched).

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

- [x] **4.43 Three more cases of `bitfs-turn --test` fail on the committed config.**
      Found 2026-12-07, running the cases for the track platform's contact record
      (4.28). AGENTS.md knew of one failing case, the every-corner one (4.20). The
      other 34 cases the suite had then take 39 minutes, and three of them fail (a
      36th case, which passes, was added later that day; 4.28). The commit before that
      change, `a73e1ad`, with its own config, fails the same three with the same
      output line for line. So they are older than the change. How much older is not
      known: no CI job runs these cases, and they take too long to run with every
      change.

      - "are-fixer: the refusals, before any frame", 2 checks. The case starts the
        fixer at frame 3275 and expects the refusal "the start frame is not the run
        before the dive, the dive or its slide". Frame 3275 is the rollout in the
        pyramid movie. The config has named the track movie since 2026-11-24, in which
        everything from the slide kick on is 29 frames later. Its frame 3275 is the
        pyramid movie's 3246: four frames before the stage's start, in the run before
        the dive. So the fixer accepts it. The case should take its frame from the
        stage's start frame, 25 frames after it on either movie.
      - "are-fixer: the regime: every corner, the tolerances, the tilt floors and the
        start frames", 4 of its 26 sub-cases not solved: corner 1 at the tilt floor
        0.60, exact and within 100 ULPs, corner 2 at 0.60 within 100, and corner 4 at
        0.50 with two fine frames. For all four the fixer prints "not solved in 0
        landing and 0 turn rounds". The regime was measured on the pyramid movie
        (2026-10-06; 4.8). Whether the track movie's approach cannot
        reach those rests, or the fixer could reach them and does not, has not been
        looked into.
      - "dr-oscillations: the first oscillation comes from each of five hand-overs, on
        the config's own settings", 2 checks. The five hand-overs give 378, 307, 78,
        94 and 108 first oscillations within 4,000 shots. The case asks for 100 from
        each, and had 1,000, 570, 356, 247 and 209 when it was written (2026-11-24,
        4.28). The config and the oscillation scripts have changed since then. Which
        change lowered the yield has not been looked into.

      The committed target normal changed later that day (the maintainer), from
      (-0.357264161, -0.190210417) to (-0.364964161, -0.193210417). The numbers above
      are the old target's. At the new one the same three cases fail, and the other
      32 of the suite's 35 pass, the every-corner case left out (34 minutes). The
      fixer's two cases fail in the same checks, the regime in the same four
      sub-cases. The five hand-overs give 256, 159, 126, 91 and 36 first
      oscillations: two are under 100 again, now the last two.

      Done when: each of the three passes on the committed config. That is by a fix
      of the case's frame, of the fixer or of the stage, or by an expectation measured
      again and written into the case with its reason. AGENTS.md's known problem then
      lists only what is left.

      Done 2026-12-07. The first case was wrong, the second showed a fault in the
      fixer, which is fixed, and the third has an expectation measured again.

      **The refusals.** The case takes its frame from the stage's start now, 25 frames
      after it: the rollout on either movie.

      **The regime.** The fixer could reach those rests and did not. The track movie
      only showed it: on the pyramid movie the same 26 sub-cases happened to pass. Two
      causes, both in the landing search.

      The first. The fixer sets the normal's x by where Mario rests, and the rests that
      set it lie on a line across the platform, the x curve. The search asked for one
      point of that line, the one straight along z from the aimed rest (`CurvePoint`).
      That point was up to 30 units away. The last air frames' sticks move a landing a
      unit or two, so a try reached the point only when the aim happened to rest near
      it. The search now asks for the landing on the line nearest the one it has, at
      most three units off. It keeps the candidates in strips across the line, plays
      those predicted nearest the last landing first (`NearLanding`), and sets the
      target again from every play that misses.

      The second showed once the first was fixed. The turn can set z only when x and z
      then need step counts of the same parity, and the fixer allows one extra run
      frame to change x's. With the rest now staying where it was aimed, some asks had
      the parities different at both run lengths, steps of (-5, 8) and (-6, 9), and no
      turn was searched. The fixer reckons the parity from the ask before any frame
      (`ParityAsked`), and that reckoning is off by part of a band: in corner 1 at the
      floor 0.5 the parity changed 0.6 units from the ask. So the fixer now plays the
      plain turn from the aimed rest, the run straight along x and then the turn, and
      moves the rest along z until that turn leaves z within a quarter band of a band
      with the right parity (`AimForTurn`). `ParityAsked` stays as the first guess:
      without it 76 of the track movie's 84 exact runs below are solved, with it 78.

      Measured on a grid, not on the case's sub-cases alone: every corner, the floors
      0.4, 0.5 and 0.6, exact and within 100 ULPs, and seven start frames, from three
      before the stage's to three after. That is 168 runs of the fixer on each movie.

      | Movie | Fixer | Solved of 168 | Frame advances |
      |---|---|---|---|
      | track | before | 116 | 39.9M |
      | track | now | 156 | 18.5M |
      | pyramid | before | 128 | 39.9M |
      | pyramid | now | 156 | 20.2M |

      No run the old search solved is lost. The 12 left on each movie are one start
      frame, three before the stage's, in corners 1 and 4: from it 58 ways rest, none
      within 300 units of those asks, with either search. The case's 26 sub-cases all
      pass on both movies, in 21.0M frame advances on the track movie where the old
      search took 78.9M and left 4. The case now asks for the whole regime: every
      corner at every floor, exact and within 100, 29 sub-cases
      (docs/performance-changelog.md has the tables).

      Two things the grid found and the code keeps as they are. `NearLanding` is 0.005
      units by measurement: 78 of the 84 exact track runs, against 76 at 0.05 in twice
      the frame advances and 72 at 0.001, where every candidate ends on the same few
      rests. And two fine frames still give no exact match in corners 1 and 2: the
      landing sets x with two, but the turn's two frames leave z 1 to 26 ULPs off
      (none of 12 runs; 9 of 12 in corners 3 and 4; 24 of 24 within 100 ULPs).

      The committed config's own hand-over is another one since the change, because
      the rest is placed for the turn. On the track movie it is at frame 3370 with a
      tilt of 0.678, where it was at 3368 with 0.658, in 71,211 frame advances where
      it took 79,264. Over the grid the hand-over's tilt is steadier than it was: 0.03
      above the floor asked in 305 of 312 solved runs, where the old search gave 0.01
      to 0.07. The `dr` stage runs from the new hand-over (263 crossings handed on in
      one run, 148 from the old hand-over in another). What the higher tilt costs the
      first oscillation there is in 4.45.

      **The five hand-overs.** The cause is one setting. The committed config has had
      `legExitSpeed` at 22.5 since 2026-12-03 (`c492fa2`, the maintainer's), and the
      case's 100 was set at 17.5. Measured with the new fixer, first oscillations
      within 4,000 shots from the five hand-overs:

      | `legExitSpeed` | First oscillations |
      |---|---|
      | 17.5 | 1,000, 892, 598, 326, 188 |
      | 20 | 956, 793, 469, 304, 133 |
      | 22.5 | 175, 151, 139, 166, 88 |

      `maxDropBelowRest`, which also changed since the case was written, makes no
      difference to these counts. The setting is the maintainer's to choose, and a
      case that fails on his choice says nothing a run does not. What the case is
      there to show is that every hand-over gives the next pass enough to start from.
      So it now asks each hand-over for the share of `keepTop` that its shots are of
      the config's pass: 20, at 100 roots and 20,000 shots. The case was written
      against 27.5, and still fails there: three of the five hand-overs gave none in
      20,000 shots at that value, and the other two 0 to 23 (2026-11-24). README.md,
      "The first oscillation's deadline", has the table.

      Checked: `bitfs-turn --test` without the every-corner case, on the committed
      config, MSVC: 35 cases of 35 pass, 100,973 assertions, in 19.5 minutes, where
      the code before took 34 and failed three. The regime case's 29 sub-cases took
      27.6M frame advances and 557 s of that, with two other test processes running.
      The every-corner case is not one of the three and still fails, for a reason in
      the config: 12, 28, 14 and 25 first oscillations where it asks 200 (4.20). With
      the fixer before this change it found 1 in corner 1 and stopped in corner 2,
      where that fixer did not hand over.

- [ ] **4.44 Movies that only the pipeline's export made.** Found 2026-12-07, when the
      pipeline's movie export was removed on the maintainer's ask (4.7). A movie is now
      made in the database viewer, or by `sc_db.py m64`, from a published squish
      cancel's row. Three things had their movies from the export and have nothing in
      its place:

      - A squish cancel of a run that is not published, a local build's among them.
        `bitfs-turn --export-row` makes its movie from a solutions file that holds that
        one solution. No command cuts that file out of a stage's solutions file, so it
        is written by hand. `sc_db.py` has code that does it for the rows of a rerun
        (`read_solution`).
      - A solution of a stage before the ending: the fixer's hand-over, an
        oscillation's crossing. `--export-row` checks a squish cancel's ten values and
        refuses a solution without them. Such a solution's inputs are the first part of
        the movie of every squish cancel found from it, which is how they can be
        watched today.
      - The parity harness's movie set (4.13). It plays the movies under
        `analysis/m64`, and every run of the pipeline added to them. The folder now
        keeps what it has. Movies made from the database serve when they are put there:
        each holds the inputs of the stages before the ending and then the ending's.
        The inputs of a new move reach the set only that way.

      Done when: a command writes the movie of solution `n` of any stage's solutions
      file, checked on the game as `--export-row` checks a row where the solution has a
      squish cancel's state; and the docs name the one place the parity harness's movies
      come from. Or the maintainer decides that one of the three is not wanted.

- [x] **4.45 The committed config's first oscillation finds a handful of crossings.**
      Found 2026-12-07, checking the `dr` stage from the fixer's new hand-over (4.43).
      On the committed config the first oscillation's pass finds 2 to 4 crossings in
      its 20,000 shots, and found 1 to 7 from the hand-over the fixer gave before
      4.43. The stage goes on from those: the second oscillation found 222 crossings
      from 3 roots in one run and 416 from 1 in another. But a pass that finds none
      stops the pipeline ("no solutions at target oscillation 1"), and the config's
      `passRetries` is 0.

      Measured on the corner at 16 threads, each run stopped once the first
      oscillation's pass had ended. The first column of counts is from the hand-over
      the fixer gives now, at a tilt of 0.678. The second is from the hand-over it
      gave before 4.43, at 0.658. The fourth count at 22.5 is from a whole run of the
      stage.

      | `legExitSpeed` | From the hand-over at 0.678 | From the hand-over at 0.658 |
      |---|---|---|
      | 22.5 (the config's) | 3, 4, 2, 3 | 7, 4, 5, 1 |
      | 20 | 8, 6, 10 | 18, 26, 24 |
      | 17.5 | 21, 8, 17 | 13, 17, 19 |

      Two settings leave the pass few crossings, and both are the maintainer's, set while he
      swept the stages toward a higher tilt (2026-12-03 to 2026-12-07). One is the
      hand-over's tilt: the fixer's floor is 0.63, and the hand-over is 0.02 to 0.05
      above the floor asked. A hand-over at a higher tilt gives fewer first
      oscillations whatever the leg does (README.md, "The first oscillation's
      deadline": the pass's full 1,000 at 0.525, 180 to 358 at 0.605 and 0.625). The
      other is `legExitSpeed` at 22.5. At 17.5 the hand-over at 0.658 already runs
      faster than that, so the leg is over on its first frame and the pass starts
      from two states. Not measured: how often the pass finds nothing, which takes
      some fifty runs, and what `maxDropBelowRest` at 0 and `minFirstCrossingSpeed` at
      17 take of it.

      Done when: it is known how often the first oscillation's pass finds nothing on
      the committed config, over fifty runs or more, and the maintainer has decided
      what follows from it: the settings, a retry of the pass, or nothing.

      Done 2026-12-07. The maintainer decided before the fifty runs were made: he had
      seen the same in his own runs, the pass is to find many more crossings, and it
      must never find none. The cause turned out to be in the stage's moves, not in
      the two settings. Two changes to the first oscillation's moves fix it, and the
      settings stay as they are. The pass now finds 21 to 66 crossings on the
      committed config, over 55 runs. Before, 57 runs found 0 to 10, and one of them
      found nothing. From a hand-over at a higher tilt the pass still finds few,
      which is 4.47.

      **The cause.** Counted on the committed setup, in one pass of 20,000 shots, by a
      scratch build that logged every turnaround and every crossing.

      A crossing is the frame on which both axes of the normal step the other way.
      The pyramid steps each axis 0.01 a frame toward where Mario stands. A lead is
      how far its goal still is from the normal on an axis: how far Mario is from the
      equilibrium point there, in the normal's units. For a crossing, each lead has to
      be a full step long on one frame and a full step long the other way on the next.
      A frame that leaves a lead shorter than a step ends the lineage: the pyramid
      would move the axis by less than a step and lose the adjusted remainder error
      the fixer set. So the stick of one frame decides whether the next frame can
      cross at all.

      - The way back's moves each choose one frame by itself. About 92,000 turnarounds
        were begun in the pass and 1,755 reached a crossing, 2 in 100. On 37 in 100 of
        the way back's frames no stick kept both axes stepping.
      - Of the 1,755 crossings, 870 were under the speed the first crossing must have
        (`minFirstCrossingSpeed`, 17), 52 were in the lava and 833 passed every rule
        of a frame. Of those 833, 10 passed the end clearance rule (`minEndClearance`,
        20 units), and they were 2 to 5 different states.
      - The end clearance took the rest because of the order the two axes reverse in.
        The leg flattens the normal's z and grows its x. In 1,530 of the 1,755
        crossings z reversed one or two frames before x. On such a frame both axes
        grow: the tilt rises 0.02 and the platform's low corner sinks about 10 units.
        From a hand-over at 0.678 that leaves the corner under the 20 units asked.
        The order comes from the run out. The lead run keeps the two leads alike, and
        the way back then uses up z's lead about twice as fast as x's.

      The search's bins were not the cause: bins that held the two leads found the
      same handful.

      **What was built**, in `Scattershot_BitfsDr`, for the first oscillation only.

      - The run out draws the run up the axis (`RunUpAxis_1f`) as often as the lead
        run, whatever the config's `runUpAxis` is. That run makes z's lead the longer
        one. Then x reverses first, or the two together, and the tilt holds or drops
        at the crossing. The lead run stays in the draw, because from a hand-over at a
        lower tilt its crossings are the ones that count (the table of pieces below).
      - The planned crossing (`PlanCrossing`), a new move for the last frames of the
        way back. It tries the sticks of up to four frames in the game: nine on each
        frame, the facing turned by up to 2048 either way. It keeps the first run of
        frames that ends on a crossing the pass counts, and fails where there is
        none. Which stick is tried first is drawn, so two pellets from one state do
        not keep the same crossing. The move is in the draw once both leads are short
        enough for four frames to use them up (`CrossingInReach`). Until then the
        one-frame moves run the way back as before.

      **Measured.** The first oscillation's crossings in its 20,000 shots, on the
      corner at 16 threads, seeds 21 to 25, each run stopped when the pass ended:

      | Hand-over, `legExitSpeed` | Before | Now |
      |---|---|---|
      | 0.678, 22.5 (the committed config) | 2, 3, 3, 1, 4 | 46, 48, 50, 46, 47 |
      | 0.678, 20 | 12, 10, 9, 8, 9 | 50, 45, 33, 49, 49 |
      | 0.678, 17.5 | 22, 16, 21, 16, 16 | 64, 40, 50, 45, 35 |
      | 0.658 (the fixer before 4.43), 22.5 | 10, 12, 6, 14, 10 | 44, 41, 46, 48, 27 |

      How often the pass finds nothing was the item's own question. On the committed
      config, 57 runs before the change found 0 to 10 crossings. 11 of them found 1
      or 2. One found nothing: a whole run of the stage, which stopped there after 3
      seconds. Three more runs on that run's seed found 3, 5 and 3. 55 runs with the
      change found 21 to 66.

      The fixer's floor at five other values, everything else the committed config,
      five runs each. The committed hand-over's normal is (-0.285, -0.393); the one
      the fixer gave before 4.43 was (-0.305, -0.353).

      | Fixer's floor | Hand-over's normal (x, z) | Its tilt | Before | Now |
      |---|---|---|---|---|
      | 0.59 | (-0.285, -0.333) | 0.618 | 116, 100, 108, 102, 112 | 210, 248, 183, 162, 226 |
      | 0.61 | (-0.285, -0.353) | 0.638 | 62, 72, 63, 44, 50 | 175, 168, 176, 187, 132 |
      | 0.63 (the config's) | (-0.285, -0.393) | 0.678 | 0 to 10 | 21 to 66 |
      | 0.65 | (-0.305, -0.373) | 0.678 | 0, 0, 0, 0, 0 | 7, 0, 6, 14, 10 |
      | 0.67 | (-0.315, -0.383) | 0.698 | 0, 0, 0, 0, 0 | 1, 1, 4, 1, 1 |
      | 0.69 | (-0.325, -0.393) | 0.718 | 0, 0, 0, 0, 0 | 0, 0, 0, 0, 0 |

      So the pass is no longer close to finding nothing on the committed hand-over,
      or on one at a lower tilt. One step of the fixer's floor higher it still is: at
      0.65 one run in five found nothing. Before the change every run found nothing
      from 0.65 up. What is known about those hand-overs is in 4.47.

      The two changes one at a time, three runs each on the committed setup, and one
      run each from the five hand-overs at lower tilts (the fixer's floor at 0.48 to
      0.56, within 4,000 shots on one thread, the case of `bitfs-turn --test`). On
      one thread a build gives the same counts every time. But the scratch build that
      tried the changes one at a time draws its moves in another order than the built
      code. With the same two moves it gave 437, 462, 91, 315 and 313 where the built
      code gives 603, 672, 548, 228 and 308. So a difference of that size between two
      rows of this table is not a finding:

      | Moves | Committed setup | The five hand-overs |
      |---|---|---|
      | before | 1 to 4 | 227, 195, 163, 85, 64 |
      | the run up the axis alone | 7 to 20 | 107, 127, 57, 83, 94 |
      | the planned crossing alone | 11 to 13 | 877, 442, 288, 375, 257 |
      | both (built) | 39 to 50 | 437, 462, 91, 315, 313 and 603, 672, 548, 228, 308 |

      So neither change is enough on the committed setup without the other, and the
      run up the axis costs the lower tilts part of what the planned crossing gains
      them. It is kept in the draw at the lead run's weight, not in its place: the
      stage is to work from any hand-over, and the committed one is the kind that
      came close to finding nothing.

      Tried and dropped: a rule in the planned crossing that refused a plan in which
      z reverses first. On the committed setup it changed nothing, and from the five
      hand-overs it left 75, 48, 10, 72 and 170.

      The count does not grow with the shots as a count of tries would. It is a count
      of different states, and the pass finds the same ones again: 22 to 39 at 5,000
      shots, 46 to 50 at 20,000 and 67 to 69 at 60,000.

      **The rest of the stage**, the whole committed config from the fixer's
      hand-over, two seeds, the crossings each pass found:

      | Pass | Before | Now |
      |---|---|---|
      | Oscillation 1 | 3, 5 | 61, 66 |
      | Oscillation 2 | 180, 208 | 494, 553 |
      | Oscillation 3 | 776, 824 | 749, 755 |
      | Oscillation 4 | 731, 690 | 499, 467 |
      | Oscillation 5 | 249, 236 | 177, 191 |
      | `dr-final`'s hand-overs | 39, 37 | 32, 29 |
      | their fastest crossing | 35.05, 35.94 | 35.89, 35.98 |
      | their fastest probed run | 38.60, 38.52 | 38.61, 38.69 |

      Three more runs of the `dr` stage each way, alone on the machine, gave the
      same: 0, 4 and 3 first crossings before, 21, 44 and 55 now; 186 and 150 second
      crossings before, 495, 428 and 541 now; 237 and 257 at the fifth oscillation
      before, 173, 186 and 185 now.

      Before, every lineage of a run came from 3 to 5 first crossings in one cell of
      the normal. Now the first crossings are in 11 cells. The second oscillation
      finds two and a half times as many, and its 100 fastest are faster: 23.3 to
      29.1 where they were 19.7 to 25.4. The fourth and fifth oscillations find fewer.
      The likely reason is the speed rule: a crossing has to be faster than the last
      one the same way, and that one is now faster. What they keep is faster too: the
      slowest of the fourth's 100 roots is at 30.1 to 30.2 where it was 29.2. That
      reason is not measured (4.46).

      The ending shows no difference. From `dr-final`'s hand-overs of one stage run
      before and one now, 100,000 shots, two seeds: 24,355 and 19,985 squish cancels
      before, 21,227 and 19,979 now. Their cells of the coverage
      (`scripts/ending_coverage.py`): 1,538 and 1,322 before, 1,468 and 1,557 now.

      The cost, the whole stage alone on the machine, three seeds: 127.3, 136.0
      and 135.6 s now, where it took 114.7 to 117.6 s over five runs. It plays 304
      to 316 million frames where it played 272 to 275 million. The first two
      passes now have a pass's work to do: before, the second pass started from 3
      to 5 roots (docs/performance-changelog.md, 2026-12-07).

      Checked. MSVC and clang build with no warnings, warnings as errors, and
      `scripts\test.ps1` passes on both (it does not play the scripts). `bitfs-turn
      --test` without the every-corner case: 35 of 35 pass, in 32.5 minutes beside
      other runs, where they took 19.5. The five hand-overs case is what takes
      longer: it finds 603, 672, 548, 228 and 308 first oscillations where it found
      175, 151, 139, 166 and 88. The every-corner case finds 28, 37, 37 and 39 where
      it found 12, 28, 14 and 25, and still fails its 200 (4.20). Not run: GCC and
      Linux, and the perf suite, which has no row that plays this script.

- [ ] **4.46 The planned crossing on the later oscillations, and what the later passes
      make of more first crossings.** Found 2026-12-07 with 4.45, which changed the
      first oscillation only. Three things were left unmeasured.

      The first. The later oscillations' way back is still made of one-frame moves.
      What 4.45 found holds on any way back: one frame's stick decides whether the
      next frame can cross. The later passes find hundreds of crossings, so none of
      them fails. But 4.45 counted the first oscillation only. How many of a later
      pass's turnarounds reach a crossing, and which of its rules refuses the
      crossings they reach, is not known. If few reach one, the pass may be leaving
      out kinds of crossing, the ones that need the last frames chosen together.

      The second. With 4.45 the third to fifth oscillations find fewer crossings
      than before. The third: 701 to 755 over five runs, against 776 to 824 over
      four. The fourth: 467 to 548 against 690 to 739. The fifth: 173 to 191 against
      236 to 257 over seven. `dr-final` handed over 32 and 29 against 39 and 37, in
      two runs each. The crossings kept were as fast or faster. The likely reason is
      the speed rule, which now compares with faster crossings; that is not
      measured. Two runs of `dr-final` do not tell its difference from the
      difference between any two runs. Nor does the ending: from the hand-overs
      of one run each way it found 24,355 and 19,985 squish cancels before and 21,227
      and 19,979 after, in 1,322 to 1,557 cells of the coverage either way.

      The third. The first oscillation's count levels off as the shots grow: 22 to
      39 at 5,000 shots, 46 to 50 at 20,000, 67 to 69 at 60,000. It counts different
      states, in 11 cells of the normal on the committed hand-over. Whether there are
      kinds of first crossing the pass still does not reach has not been looked at.

      Done when: the counts of 4.45 are made on a later pass (turnarounds begun,
      crossings reached, crossings refused by each rule); the planned crossing is
      either offered on the later oscillations, behind a weight and judged by
      `dr-final`'s hand-overs and the ending's squish cancels, or shown to gain
      nothing there; and the second point is settled over ten runs or more of the
      stage before and after 4.45.

- [ ] **4.47 The first oscillation from a hand-over at a higher tilt.** Found
      2026-12-07 with 4.45. With the moves of 4.45 the first oscillation's pass is no
      longer close to finding nothing from the committed hand-over, or from one at a
      lower tilt. One step of the fixer's floor higher it still is. Two steps higher
      it finds next to nothing (the table of floors under 4.45: 0 to 14
      crossings at a floor of 0.65, 1 to 4 at 0.67, none at 0.69; before 4.45, none
      at all three). The maintainer sweeps the fixer's floor and the target normal,
      so a run from such a hand-over is to be expected, and a pass that finds nothing
      stops it.

      Two things about a hand-over decide the count. One is its tilt: the higher,
      the fewer first crossings. The other is where the normal is at that tilt. The
      floors 0.63 and 0.65 both hand over at 0.678, the first at (-0.285, -0.393) and
      the second at (-0.305, -0.373). The pass finds 21 to 66 crossings from the
      first and 0 to 14 from the second.

      **Which rule refuses the crossings.** Counted by the scratch build of 4.45: one
      pass of 20,000 shots from each of three hand-overs, with the moves 4.45 built.
      The pass reaches thousands of crossings, 45,495, 42,103 and 5,224. All but a
      few hundred fail one of two rules: the first crossing's speed
      (`minFirstCrossingSpeed`, 17) or the end clearance (`minEndClearance`, 20
      units). Which of the two depends on the order the axes reverse in. Each cell
      has the crossings reached and how many of them pass both rules; "none" is no
      crossing of that kind:

      | Which axis reverses first | Tilt at the crossing | Floor 0.63 (the config's) | Floor 0.65 | Floor 0.67 |
      |---|---|---|---|---|
      | z, by two frames | 0.04 above the hand-over's | 5,286, 4 pass | none | none |
      | z, by one frame | 0.02 above | 3,760, 28 pass | 28,349, 23 pass | none |
      | both on one frame | the hand-over's | 7,658, 462 pass | 1,993, 192 pass | 3,743, none passes |
      | x, by one frame | 0.02 below | 9,591, 174 pass | 1,821, 47 pass | 1,436, none passes |
      | x, by two frames | 0.04 below | 4,549, 110 pass | 5,482, none passes | none |
      | x, by three frames | 0.06 below | 14,651, 2 pass | 4,458, none passes | 45, none passes |

      The crossings that pass are many times the crossings the pass keeps, because
      most are the same state reached again: 780 gave 46 on the committed
      hand-over, and 262 gave 13 at the floor 0.65.

      Where z reverses first, or both reverse on one frame, the tilt rises or holds,
      and the crossing is too low over the lava. At the floor 0.67 the crossings with
      both on one frame clear the lava by 13 units at the median. 180 of them clear
      it by 20, and none of those is at 17 of speed.

      Where x reverses first, the tilt drops and the crossing is higher over the
      lava, 24 to 50 units at the median. Nearly all clear the 20 units; at the floor
      0.67, three in four of those with x one frame first do. But they are slow:
      14.2 to 15.9 at the median. At the floors 0.65 and 0.67 the fastest are at 17.6
      and 15.9.

      **Why a crossing with x first is slow.** Read off the frames of two lineages
      from the floor 0.65. The way back starts at 8 of speed. A frame that faces
      within 90 degrees of the slope's downhill gains 1.6 to 1.8, and any other
      frame loses about 0.2. So five downhill frames reach 16.7 and six reach 18.3.

      To reverse an axis, its lead has to go from a full step one way to a full step
      the other way in one frame: a change of 0.02 or more. On a downhill frame near
      the crossing, x's lead changes by about 0.015. Of that, 0.01 is the normal's
      own step, and the rest is Mario's movement toward +x. That is not enough. A
      frame turned toward +x changes it by 0.018 to 0.021, and such a frame runs
      uphill. So the frame that reverses x runs uphill. The frame before it does
      too: it brings the lead down to just one step, so that the next frame can take
      it a full step past. And so does every frame after it until z reverses. Once x
      has reversed, the equilibrium point follows Mario on x at about 6 units a
      frame, and he has to stay a full step ahead of it.

      So a crossing with both axes on one frame ends on three uphill frames, and
      each frame that x is first adds one. Six downhill frames and three uphill ones
      leave 17.5. Five downhill frames and four to six uphill ones leave 15.6 to
      15.9, which is what most of the crossings with x first have.

      No downhill facing moves Mario toward +x fast enough because of where the
      normal is by then. Its x moves 0.01 further out on every frame until x
      reverses. In both lineages that was 22 frames after the hand-over: 6 or 7 for
      the leg to reach `legExitSpeed`, 3 to 5 for the run up the axis, 4 for the
      turnaround and 7 or 8 of the way back. From the hand-over at -0.305 the
      normal was then at (-0.525, -0.153). Downhill is nearly along -x there, and
      the facings that still count as downhill move Mario mostly along z.

      Why the second of the two hand-overs at 0.678 does so much worse than the
      first is not worked out beyond this. Its crossings with both axes on one frame
      are lower, 20 units over the lava at the median against 22. Its crossings with
      x one frame first are slower, the fastest at 17.6 against 19.1. Both counts
      were small on the committed hand-over, so a small shift takes most of them.

      The pass also reaches few kinds of way back. At the floor 0.65, 29,000 of the
      42,000 crossings began their way back with x's lead at 60 to 70 units and z's
      at 60 to 100. From there z reverses first, and 23 of them pass. The way backs
      that began with z's lead at 100 to 120 gave 8,300 crossings, and 237 pass.

      **Tried.**

      - A lower `legExitSpeed`, which shortens the leg. The first oscillation's
        crossings now, three to five runs each, and before 4.45 in brackets:

        | Fixer's floor | At 17.5 | At 20 | At 22.5 (the config's) |
        |---|---|---|---|
        | 0.65 | 13, 14, 10, 11 (2, 2, 3) | 12, 8, 14, 14 (7, 7, 5) | 7, 0, 6, 14, 10 (none) |
        | 0.67 | none (none) | none (none) | 1, 1, 4, 1, 1 (none) |
        | 0.69 | none (none) | none (none) | none (none) |

        At the floor 0.65 the lower speeds gave 8 to 14 and no run found nothing,
        in eight runs. At 0.67 they gave nothing, where 22.5 gives 1 to 4. So the
        leg's speed is not what holds the pass back there.

      - A run up the axis whose stick is chosen by the leads. Of nine sticks it took
        the one that leaves z's lead longest while x's stays at 3 to 8 steps or
        more, the number drawn on each frame. Four runs each at the config's
        `legExitSpeed`: 54, 40, 48 and 47 on the committed hand-over, 7, 5, 11 and
        16 at the floor 0.65, 5, 2, 1 and 0 at 0.67, none at 0.69. At 17.5 and 20 it
        gave 10, 10, 10 and 22, 11, 13 at 0.65, and one crossing in six runs at
        0.67. That is what the built moves give, so it was not kept.

      Not tried: other weights for the run out's moves on the first oscillation. A
      planned crossing of more than four frames, which is more search for the same
      way backs. A first oscillation planned back from its crossing as a whole: the
      turnaround's frame and facing chosen for the way back they leave, so that the
      way back has six downhill frames before x has to reverse.

      Done when: from the hand-overs of the fixer's floors 0.65 and 0.67 the first
      oscillation finds 20 crossings or more in every run of ten, under the
      committed rules. Or a search of the first oscillation that is not limited to
      the stage's moves shows that no more such crossings exist there, and the
      maintainer has decided what follows.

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
  (`main.cpp`), and nothing handles Ctrl+C, so a million-shot stage killed with 900
  solutions in memory loses them all. The design as discussed: a stop request on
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
- **A savestate policy the run chooses** (3.11, tabled here 2026-09-13). What the design
  discussion settled before tabling it:
  - The policy is a property of the scenario, not of the resource type. It is configured
    per run at the top-level script, `UseSavePolicy()` on `TopLevelScriptBuilder` and the
    scattershot builders, with the agnostic policy and today's parameters when nothing is
    said; the resource only supplies what it measured (`ResourceWork`). Not a template
    parameter of `TopLevelScript` (that welds the rule to the script class, so one workload
    under two policies is two instantiations and the pipeline cannot choose from
    config.json) and not one of `Script` (every reusable script would carry the scenario's
    rule): the run holds the policy and the root keeps a type-erased view of it.
  - The per-frame decision stays static. The root caches the policy's terms and refreshes
    them through the view at cold points only (the start of the run, after a save, after a
    load); the replay loop compares a counter with a cached number, no call.
  - Two policies were named. *Agnostic*, today's: it assumes nothing about the search and
    saves once a replayed stretch has proven hot, its thresholds derived from the measured
    save, load and advance cost (a save when the stretch's replay history has cost one
    save, a jump to a save ahead when the frames it skips cost one load), with given
    thresholds as an option of the same policy: a never case replaces `costModel: false`,
    and a given threshold makes automatic saves timing-independent, which is what an exact
    gate or a test needs. *Interval*: save whenever the cursor lands on a multiple of N
    unless a save already exists there, keep at most M, evicting the earliest frame's
    (the slot manager would have to learn frames for that; it orders by touch and by
    creation today); replays never earn a save. A separate "fixed thresholds" policy was
    rejected as too similar to the agnostic one to be a type.
  - A preemptive policy built from a profile of a test run was considered and judged
    harder than it looks: in a scattershot a frame's replay heat says little about a save's
    worth there, since the next rewind-and-write invalidates the save before a load can
    use it, so a profile would have to measure what a save served before it died, not how
    often its frame was passed.
  - Why it is tabled: the engine's per-level bookkeeping is not policy-neutral. The diff,
    the save bank, the two lookup caches and the load tracker serve any policy (they are
    how a save is found, owned and invalidated), but `frameCounter`, its increment per
    replayed frame, its erasure at every write site, the state-owner accounting that
    says whose counter is charged, and `OptionalSave` are the agnostic model's own state,
    which an interval policy would carry for nothing. A real abstraction lets a policy
    own its state and has the engine report events to it (a frame replayed under an
    owner, writes erased from a frame, a level popped), with that state following the
    script hierarchy the way `LevelStack` does. That is the same shape question as 3.2 and
    the console-agnostic resource above, decided once, with a second workload in hand.
    Until then `useCostModel` stays on the resource and the pipeline sets it there.
