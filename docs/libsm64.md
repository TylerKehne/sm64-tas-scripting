# libsm64: the game DLL

The framework does not emulate the N64. It loads a native x64 shared library (a `.dll` on
Windows, a `.so` on Linux) that is the SM64 decompilation compiled for the host, with two
extra exports:

- `sm64_init()`: initialise the game (called once from `LibSm64`'s constructor).
- `sm64_update()`: run one frame (called by `LibSm64::advance`).

Every game global (`gMarioState`, `gObjectPool`, behaviors, tables) is also exported by
name, which is how `Resource::addr` resolves symbols. The builds used here have about 9,000
exports.

## Where it comes from

The binaries are **libsm64 builds from wafel's lineage** (https://github.com/branpk/wafel).
They are *not* built from the decomp checkout at `C:\repos\sm64`; that checkout has no DLL
tooling and is only reference material.

Nobody distributes an unlocked build, because the game's assets are inside it. Both known
sources ship the binaries "locked" (Fernet-encrypted with a key derived from the vanilla ROM
by PBKDF2-SHA256) and unlock them on the user's machine:

- **wafel** ships `sm64_<version>.dll.locked` for Windows. The application unlocks them when
  pointed at a ROM, and `wafel/libsm64_lock` (a Rust binary; `cargo build --release` in the
  wafel repo) does it standalone:

  ```
  libsm64_lock --unlock -i sm64_jp.dll.locked -o sm64_jp.dll -r "<path to JP ROM>.z64"
  ```

  Wafel's locked files since 2021-06-15 are libsodium password boxes (`pwbox`, JSON with
  their own salt) that only this locker opens; a built copy is at
  `C:\repos\wafel\target\release\libsm64_lock.exe`, and wafel's git history holds every
  locked file it ever shipped, which is how the builds below were identified. Wafel 0.7.x
  locked with Fernet and a key derived from `wafel-<version>` plus the ROM; bitfs-sbb's
  script reproduces that derivation minus the version prefix, so the two families of
  locked files are not interchangeable.

- **bitfs-sbb** (https://github.com/jgcodes2020/bitfs-sbb, checkout at `C:\repos\bitfs-sbb`)
  ships `libsm64/data/win32/sm64_<version>.dll.locked` **and**
  `libsm64/data/linux/sm64_<version>.so.locked` for `jp`, `us`, `eu` and `sh`, plus
  `libsm64/fernet-lock.py`, a Python port of wafel's key derivation (`pip install
  cryptography`). ROMs go in `libsm64/roms/` (gitignored there) as `sm64-<version>.z64`;
  `.v64` and `.n64` byte orders are converted on the fly:

  ```
  cd C:\repos\bitfs-sbb\libsm64
  python fernet-lock.py unlock-all jp us        # this platform's binaries -> lib\sm64_jp.dll, lib\sm64_us.dll
  python fernet-lock.py unlock data/linux/sm64_jp.so.locked -k roms/sm64-jp.z64 -o lib/sm64_jp.so
  ```

  `unlock-all` picks the `data/<platform>/` directory of the machine it runs on, so the
  second form (explicit input, key and output) is how a Windows machine unlocks the Linux
  `.so`. The EU and Shindou builds needed audio patches and their author does not vouch for
  their accuracy; JP and US are the ones to use.

`scripts\unlock_libsm64.py` does the bitfs-sbb route in one command and is how a fresh
machine populates `res\`: it fetches the locked JP (or US) build for this platform from the
pinned bitfs-sbb commit into `build\downloads\`, checks its sha256, derives the key from a
ROM (or takes it from an environment variable, which is what CI does), unlocks, checks the
unlocked bytes against the sha256 recorded in the script, and writes N per-thread copies.
The derivation is wafel 0.7.1's (PBKDF2-HMAC-SHA256 over the z64 image, no salt, 10,000
iterations, urlsafe base64), standard library; the Fernet step needs `pip install
cryptography`:

```
python scripts\unlock_libsm64.py --rom <sm64 jp>.z64 --out res --copies 24     # res\sm64_jp_0.dll .. sm64_jp_23.dll
python scripts\unlock_libsm64.py --rom <sm64 jp>.z64 --print-key               # the value for the LIBSM64_KEY secret
python scripts\unlock_libsm64.py --key-env LIBSM64_KEY --platform linux --out res   # the .so, key from the environment
```

**Never commit a ROM or an unlocked binary, and do not vendor the locked ones either**; link
to wafel or bitfs-sbb (AGENTS.md hard rule 6). If CI ever needs the game, the unlock key or
the ROM goes in a maintainer-only repository secret so that forks and pull requests from
outside never see it, and the job skips when the secret is absent (ROADMAP 3.4).

## Known builds

Every build below has been run through `dllcheck` and, where a movie exists for it, through
the libsm64 test group (`scripts\test.ps1 -Dll <file> -Filter 'libsm64*'`): the layout
checks, the golden state at frame 3330 of `movies/bitfs-pyramid-jp.m64`, save/load
determinism, and the parity harness of the corner resource (ROADMAP 4.13).

| Build | File | Size, MD5 | Status (2026-09-08) |
|---|---|---|---|
| wafel v0.8.1's libsm64, built 2021-06-17 (**pinned**) | `res\sm64_jp_0.dll` .. `_23.dll` | 32,958,049 B, `463a5be6` | The reference: every offset, check and golden value in this repo was taken from it. Provenance established 2026-09-13 by unlocking every `sm64_jp.dll.locked` in wafel's history with wafel's own locker: byte-identical to the file committed 2021-06-20 (`c155b258`) and shipped in v0.8.1 (`19262ea4`); v0.8.0's file is in an older lock format the current locker refuses. The PE header's build time is 2021-06-17 02:39 UTC; the "2022-03-12" this table used to say was a file date. |
| wafel's 2022-08-07 update (`e81ee16b`, after v0.8.5; never in a release), JP | `C:\repos\wafel\libsm64\sm64_jp.dll` | 31,872,634 B, `da7b3620` | Passes every layout check including fixed-slice coverage; identical golden state; drift test max diff 0 (MSVC). `dirty` mode: 125 pages per save, 7 us, leak scan zero bytes. Formerly listed as "wafel 2023-09-07", the checkout's date. |
| bitfs-sbb, JP (= wafel v0.8.5's libsm64, built 2022-06-26, re-locked with Fernet; the "2026-06-30" is the lock date) | `C:\repos\bitfs-sbb\libsm64\lib\sm64_jp.dll` | 33,068,386 B, `625fd921` | Byte-identical to what wafel's `1fa9a832` (v0.8.5) unlocks to. Passes every layout check including fixed-slice coverage; identical golden state; drift test max diff 0 on MSVC and clang-cl. `dllcheck`: 8.5 us per frame; `dirty` mode 123 pages per save, 7 to 8 us, leak scan zero bytes. Tier C exact counts and allocations identical to the pinned build's baseline (2026-09-13), which is what lets CI gate them on this build; its `DownhillAngle_PyramidUpdate` workload reads about 85% slower and `PyramidOscillation` 7% slower, the build's own code. |
| bitfs-sbb, US (= wafel v0.8.5's libsm64, re-locked) | `res\sm64_us_0.dll` (copied from `...\lib\sm64_us.dll`) | 33,508,967 B, `e2efd078` | Byte-identical to what wafel's `1fa9a832` unlocks to with the US ROM. With `movies/bitfs-pyramid-us.m64` at frame 3397 ("A movie for the US game" below): every layout check and the fixed-slice coverage, the same golden state as the JP movie's frame 3330, and the whole libsm64 test group including the drift test with max diff 0 (2026-09-13). `dllcheck`: 7.8 us per frame, `fixed` save and load 49 us. Its `.data` is 2,819,248 B against the JP builds' 2,388,752 and its `.bss` 4,884,240; the hot symbols sit inside the slices. |
| bitfs-sbb, 2026-06-30, JP, Linux | `res/sm64_jp_0.so` (copied from `...\lib\sm64_jp.so`) | 16,733,032 B, `06c58c69` | On Ubuntu 26.04: every layout check, identical golden state, drift test max diff 0 with GCC 15 and Clang 21 (see "Linux"). |
| bitfs-sbb, 2026-06-30, US, Linux | `res/sm64_us_0.so` | 17,168,016 B, `61e27e4f` | Loads; not yet run on the US movie. |

bitfs-sbb's Windows DLLs are wafel v0.8.5's libsm64, re-locked (both unlock to the same
bytes as wafel's own files); only its Linux `.so` builds are jgcodes2020's own, built on
EndeavourOS with GCC 16.1.1 (the `.so`'s `.comment` section says so) from a decomp
revision he did not record. Every build after v0.8.1 comes from a newer decomp than the
pinned DLL, which shows in two ways:
the renamed exports below, and `.data`/`.bss` layouts that differ from the pinned build by
tens of bytes on Windows (the hot symbols still fall inside the fixed slices) and by
hundreds of kilobytes on Linux (where the fixed slices do not fit and `dirty` is the mode; the `.so`'s
`.bss` is 3.6 MB against the DLL's 4.9 MB). Each of the four Windows builds has its
`LibSm64KnownGameBytes` entry, so a savestate on any of them leaves the runtime's bytes at
the sections' edges alone ("Savestates", "The game's bytes"); the `.so` builds have none and
need none.

### Renamed symbols

The decomp renamed the tilting-pyramid behaviors after the pinned build:
`bhvBitfsTiltingInvertedPyramid` became `bhvBitFSTiltingInvertedPyramid` and
`bhvLllTiltingInvertedPyramid` became `bhvLLLTiltingInvertedPyramid`. The pinned DLL exports
only the old names, every later build only the new ones, so before 2026-09-08 every BitFS
script and the drift test threw "procedure not found" on anything newer than the pinned DLL.
Scripts keep using the pinned names. `LibSm64::addr` tries the name it is given and only
when that lookup fails consults `LibSm64SymbolAliases` (`LibSm64.hpp`) for the other
spelling, in either direction. The pinned DLL therefore pays nothing; a newer build pays one
extra failed lookup the first time a name is asked for, since `LibSm64::addr` resolves a
name once and answers from its own table after (`_symbols`; docs/performance.md, ROADMAP
3.7). Add a pair there when the decomp renames something else the framework uses.
`sm64_update_and_render` exists in the pinned and the v0.8.5 builds but not in wafel's
2022-08-07 one; nothing
here calls it.

## What is in `res/` today

| File | Notes |
|---|---|
| `sm64_jp_0.dll` .. `sm64_jp_23.dll` | 24 byte-identical copies of the pinned build. |
| `sm64_us_0.dll` | The US build (bitfs-sbb's), one copy: the US run of the libsm64 tests (`scripts\test.ps1`) and `m64splice`. |
| `sm64_jp_0.so`, `sm64_us_0.so` | bitfs-sbb's Linux builds, for the container runs in "Linux". |
| `comissonPyra2-Fanart_XZ.m64` | An unreferenced JP movie (3,382 frames). The movie the tests, the perf suite and CI use is committed under `movies/` as `bitfs-pyramid-jp.m64` (formerly `comissonPyra2-Fanart_x-Z.m64`; 3,804 frames, 16 KB), with `bitfs-pyramid-track-jp.m64`, the movie `config.json` names, made from it ("A movie with the track platform started"), beside `bitfs-osc-final-jp.m64` (formerly `test3.m64`; 3,726 frames; the oscillations done by hand to frame 3604, the source of a final-oscillation experiment the config no longer carries). |
| `bitfs_nut_*.m64` (thousands) | Exported solutions from past runs. Later runs wrote theirs under `analysis/m64/<stage>/`, until the pipeline stopped writing movies on 2026-12-07. Safe to delete. |

## Savestates

`LibSm64` treats the game's bytes of the DLL's `.data` and `.bss` sections as the whole game
state: the sections minus the C runtime's own state at their edges ("The game's bytes"
below). How a save
represents them is `LibSm64Config::saveMode`, set once at construction (`"saveMode"` under
`"resources"` in `config.json`, `--save-mode` for `dllcheck`, `LibSm64SaveMode` in code) and
invisible to scripts: savestate management stays automatic whichever mode is set. `dirty`
is the default when nothing says otherwise; the committed pipeline config and the Tier D
workloads select `fixed`, which measures faster for the BitFS search (below).

| Mode | A save copies | Pinned DLL, MSVC | When |
|---|---|---|---|
| `full` | the game's bytes of both sections, 7.3 MB | about 190 us per save or load | the reference; under a debugger (no page faults) |
| `fixed` | five hand-tuned byte ranges (`LibSm64FixedSlices`), 1.5 MB | about 41 to 49 us, constant | when a constant cost matters more than speed; the pinned build only |
| `dirty` (default) | the pages the game wrote since the current baseline: about 122 pages (488 KB) after 60 frames of play, up to 526 pages (2.1 MB) within a scattershot shot | about 7 us at 122 pages; the search's loads restore up to 2.1 MB from scattered pages, so the deterministic Tier D workload runs about 10% slower than in `fixed` and the 16-thread one about 25% slower | any build, Linux, exploration that stays near a settled state |

**The game's bytes.** Both sections hold, besides the game's state, the state of the C
runtime the DLL was built with (mingw-w64), at their edges: `crtdll.c`'s atexit table and
attach count in the first 32 bytes of each, and at the tail the startup lock and state, the
TLS index, the pseudo-relocation table, the thread-key list with its critical section
(`__mingwthr_cs`), gdtoa's memory and its own critical section, and the math-error and
exception handlers (about 3 KB at the end of `.bss`, 200 bytes at the end of `.data`). The
loader runs the runtime's code on every thread of the process, not just on the one that
owns the instance: at every thread's exit it calls the DLL's TLS callback
(`__dyn_tls_dtor`), which enters and leaves `__mingwthr_cs`, and at every thread's attach
and detach `DllMainCRTStartup`. So those bytes change on threads the resource never sees,
at times it cannot control, and a savestate that included them raced with the loader: a
`dirty` or `full` load that restored the last `.bss` page while another thread was inside
that critical section reset it under that thread, which then died in
`RtlLeaveCriticalSection` with `STATUS_RESOURCE_NOT_OWNED` and left the process hanging on
its join. That was the sixteen-thread hang of the thread-scaling benchmark family (ROADMAP
3.12, found 2026-09-12, named from its crash dump 2026-09-13: every benchmark thread ends
its measurement with a load and then exits, and under CPU pinning the two overlapped often
enough to fire once in ten launches). A save with the section's tail held by an exiting
thread would have been the other half: a state carrying a locked critical section, which a
later load would have left locked by a thread long gone.

Since then a savestate is the game's bytes only: `LibSm64KnownGameBytes` (`LibSm64.hpp`)
names, per known build, where the game's bytes of `.data` and `.bss` begin and end, and
every mode copies and restores inside those bounds (`full` the two ranges, `fixed` its
slices cut to them, `dirty` each page but for the part outside them; the fault handler's
baseline copies stay whole pages, a read). The bounds are a property of the build, read
from the DLL's COFF symbol table, which names for every object file linked where its part
of each section starts: the runtime's objects (`crtdll` first, `gccmain`, `natstart`,
`tlssup`, `tlsthrd`, `pseudo-reloc`, gdtoa, ... after the game's) form a run at each edge.
`python scripts\dll_game_bytes.py <dll>` prints the entry for a DLL with the objects at
each boundary; the table has the pinned build, wafel v0.8.5's JP and US builds
(bitfs-sbb's) and wafel's 2022-08-07 JP update. A build is recognised by its sections'
sizes, and construction then checks that `__mingwthr_cs` reads as an initialised, unlocked
critical section at the offset the entry gives; a mismatch refuses the DLL with the
script's name, since a wrong entry would leave the race in place silently. A build no
entry knows (the Linux `.so`, whose loader runs nothing in the library at a thread's exit)
is saved and restored whole, as before; `dllcheck` prints which applies on its `bytes:`
line. The test in `test_libsm64_savemodes.cpp` sets the spin count of `__mingwthr_cs`
through the Windows API for that and requires a load in every mode to leave it; without
the bounds a `dirty` or `full` load puts the saved count back.

**Fixed** was found empirically for the pinned build. Construction refuses it, with the
reason, on a build whose sections are smaller than the slices (the Linux `.so`'s `.data` is
330 KB and its `.bss` 3.6 MB, against 2.4 MB and 4.9 MB in the DLL); on a build where they
fit, nothing at run time checks coverage: `dllcheck --save-mode fixed` reports whether every
hot symbol lies inside a range, and `--leak-scan` measures what a load misses; run both
before trusting `fixed` on a new build. On the pinned DLL `--leak-scan` shows a
Fixed load misses 4 to 6 bytes of lava texture scroll that nothing in the physics reads.

**Dirty** write-protects the pages of both sections and catches the first write to each
page in a fault handler (a vectored exception handler on Windows, `SIGSEGV` on Linux). A
baseline holds, for every page written since it began, the page's content as it was when
it began: the handler copies the page into every live baseline that lacks it before the
first write (copy-on-write; storage is one lazily touched buffer per live baseline). A save
copies the pages written since the current baseline began; a load writes them back and
restores every other page written since the state's baseline began from that baseline's
copy, so a load is exact by construction on any build, and taking a baseline copies
nothing. The resource takes a fresh baseline on its own, from what it observes and nothing
else, whenever it is asked to save while it holds no live slots: the start save every
top-level run begins with, and the first slot of a run, which is the save `LongLoad` makes
at the frame exploration starts from. From then on a save copies only what the run itself
writes. A baseline costs a first-write fault, and a page copy per live baseline, for every
page the game touches afterwards (about 120 in BitFS play, 525 during the replay to frame
3330), and the set grows with what the game writes until the next baseline: level loads,
deaths and warps make saves and loads bigger. The BitFS scattershot stage is such a run:
its pellets die and the level reloads, so each thread's set reaches 526 pages (2.1 MB)
within a shot and every load of the shot's base state restores that much from scattered
pages, against the 1.5 MB `fixed` copies from five contiguous ranges that stay
cache-resident; the stage runs about 10% slower than in `fixed` mode on the
deterministic Tier D workload and about 25% slower on the 16-thread one, identical
counts (docs/performance-changelog.md; `bitfs-turn` prints the set size and the number of
baselines per stage). Re-baselining again during a run, at a save once its loads had paid
for one, was measured and dropped: the set regrows within a shot whatever the baseline, and
with the cost model saving often the rule fired about a thousand times per thread. No
result depends on when a baseline is taken. Older states stay loadable: a state takes a
reference on the baseline it was saved under and gives it back when its slot is erased
(`LibSm64Mem::dispose`, the slot manager's hook), a referenced baseline keeps its pages,
the start save's is referenced for as long as the start save stands, and the rest are
released at the next baseline. Debuggers stop
on the deliberate first-write faults unless told not to; use `full` there.

## Checking a DLL: `dllcheck`

```
build\Release\out\dllcheck.exe <libsm64.dll> <movie.m64> <frame> [--version jp|us] [--save-mode full|fixed|dirty] [--leak-scan [frames]] [--objects] [--dirty-scan [frames]] [--dirty-replay] [--levels] [--trace [frames]] [--pyramid [frames]] [--keep-objects <i,j,...>]
```

Runs the `VerifyLayout` script (`tasfw-scripts/inc/VerifyLayout.hpp`) to `<frame>` (pick
one inside a level) and prints one `ok:`/`FAIL:` line per check, then replays the movie on
the resource itself and prints the measured cost of a frame advance and of a savestate
save/load. Exit code 0 means every check passed. The pipeline runs the same script once, on
one resource, before its first stage, so a wrong DLL fails at start-up with a readable
message instead of producing garbage searches.

What is checked: `gMarioState` points at `gMarioStates[0]`; Mario's object is a whole slot
of `gObjectPool`; its `behavior` is `bhvMario`; `MarioState::marioObj` points back at it;
`oPosX/Y/Z` and `header.gfx.pos` equal `MarioState::pos` (the game mirrors them every
frame); the floor normal is unit length and the floor's object pointer is null or a slot of
the pool; `gCamera` is set. The script reads through `resource->addr()` only, so it checks
each pointer against the pool or the `gMarioStates` array before following it and stops at
the first such failure, so that a wrong layout ends in a `FAIL` line rather than a crash.
In the `fixed` save mode `dllcheck` adds a second section: whether `gMarioStates`, the
whole object pool, the timer, controller pads, camera, current floor, `gCurrentArea`,
`sSurfacePool` and `gAreas` are inside the slices (`FAIL:` otherwise). The camera globals
(`gLakituState`, `gPlayerCameraState`, `sModeTransition`, ...) and the controller structs
(`gControllers`, `gControllerBits`) are reported as `WARN:` rather than `FAIL:` when
outside the slices; on the pinned DLL all of them are inside. The other modes have nothing
to cover. The save and load costs are measured 60 frames into the run so that a `dirty`
save has the pages a pellet dirties to copy (right at the first slot it would copy none).
The script takes a list of expected objects (`ExpectedObject`; the pipeline passes
`BitFsExpectedObjects`, `dllcheck` an empty list) and verifies each hardcoded `gObjectPool`
slot: active, running the declared behavior and, unless the declaration opts out, at the
declared home. `bitfs-turn --dry-run` prints the report at the first stage's frame; a run
prints it before its first stage and stops on a failure.

Before the layout checks `dllcheck` prints which game the DLL is declared to be
(`--version jp|us`, or its file name: `sm64_jp`, `sm64_us`; JP when neither says) and which
game the movie's header names, with a `FAIL:` when they differ: a movie for the other
version desyncs without a word, so nothing below it would mean anything. Its `bytes:` line
says what a savestate holds of the sections: the game's bytes, with their bounds, when the
build has a `LibSm64KnownGameBytes` entry, or the whole sections when none has its section
sizes ("Savestates", "The game's bytes").

`--dirty-scan [frames]` (default 120) and `--dirty-replay` measure what the game writes:
consecutive frames are compared page by page (4 KB), under a fixed input pattern from
`<frame>` or while replaying the movie from power-on to `<frame>`. They print pages and
bytes changed per frame (min / median / max), how the set of touched pages grows at
checkpoints, its total against the full sections and the fixed slices, and every touched
page the fixed slices do not fully contain, as `<section>+<offset>` for `dll_symbols.py`.
These are the numbers behind ROADMAP 2.3 (docs/performance.md, "What the game writes").

`--objects` prints every active object in the pool at `<frame>`: slot, behavior as
`<section>+<offset>`, `oBehParams`, position and home. Pipe it through
`python scripts\dll_symbols.py <dll> -` to turn the offsets into behavior names. This is how
the slot declarations in `BitFsObjects.hpp` were established (2026-09-08: 89 active objects
at frame 3330, two of them `bhvBitfsTiltingInvertedPyramid`, at homes x = -2866 in slot 83
and x = -1945 in slot 84; `bhvPlatformOnTrack` in slot 85 at (-5744, -3072, 0)).

`--keep-objects <i,j,...>` measures how much of a frame is the rest of the level: at
`<frame>` it times a neutral-input frame (2,000 of them) and counts the pages it writes
(the median of 30 consecutive frames compared page by page), then deactivates every active
object but the listed slots and Mario the way `obj_mark_for_deletion` does it
(`activeFlags = 0`, unloaded by the game at the end of the next update), advances that one
frame, and measures the same again; it prints both with the object counts and loads the
state back. The write happens outside any script, on the tool's own state, and nothing is
played on it. On the pinned DLL at frame 3330 (2026-10-11, `fixed` mode, tyler-desktop):
15.5 us and 52 pages a frame with all 89 objects; 6.3 us and 17 pages with the two pyramids,
the track platform and the ending's bully (`--keep-objects 84,83,85,27`); 5.5 us and 14
pages with the pyramid of slot 84 alone, each of the other three about 0.3 us. The first
measurement of ROADMAP 4.13, the resource that runs only those objects.

`--levels` lists every frame up to `<frame>` at which the movie changes level or area (the
`LevelTransitions` script, `tasfw-scripts/inc/LevelTransitions.hpp`): the frame, the level
number with the decomp's name for it, the area and the course. The state at frame f is
what inputs 0..f-1 produced, so the frame listed is the first one inside the new level.
This is how the frame a movie enters a level is found: a stage's `startFrame`, the frame
the tests play to, or the frame `m64splice` joins two movies at. `movies/bitfs-pyramid-jp.m64`
enters BitFS at frame 3001 and `movies/1keyU.m64` at 3068, both through the castle grounds,
the vanish cap course and the basement.

`--trace [frames]` prints Mario, the camera and what a movie carries between levels for the
`frames` (default 30) frames ending at `<frame>` (the `MarioTrace` script): position, speed,
action, facing and intended yaw; the tilting pyramid's normal (`pyramid=`, object slot 84,
zero when the pool is not exported); the camera's mode and yaw, `gCameraMovementFlags`, the
R-button camera selection, the 8-directions camera's base yaw and C-button offset; health,
coins, lives, `MarioState::flags` and `gRandomSeed16`. What a movie is doing around a frame,
and, when two movies that enter a level alike part inside it, why ("A movie for the US game").

`--pyramid [frames]` prints the two tilting pyramids and Mario's floor and ceiling for the
`frames` (default 30) frames ending at `<frame>` (the `PyramidTrace` script,
`tasfw-scripts/inc/PyramidTrace.hpp`), a line for each frame. For each pyramid it prints
its normal, its top's two triangles as the game made them on that frame (their corners,
normal and `originOffset`) and the order the game's floor search tests them in, and its
four sides, which the game counts as ceilings, with the order its ceiling search tests
them in. For Mario it prints his place, action, platform, floor and the floor's height,
and his ceiling and its height: the pyramid's side it is, where it is one.
`scripts/sc_db_pyramid_test.py` reads these lines to check the solutions database's
pyramid macros against the game (docs/solutions-database.md, "The pyramid on a frame").

`--leak-scan` answers the other question about a save mode: not "are the symbols we know
about inside the slices" but "does a load restore everything that changed". It saves a state
at `<frame>`, snapshots `.data` and `.bss`, plays 120 frames (or the count given) of a fixed
input pattern, loads the state back and snapshots again; every byte range that differs is
state the load did not restore. A second pass with a different pattern shows which ranges
depend on what was played. `python scripts\dll_symbols.py <dll> -` reads that output and
names each range from the DLL's export table. On the pinned DLL a `full` or `dirty` load
restores both sections exactly (`dirty` also on the 2023 and 2026 builds and the Linux
`.so`; the runtime's bytes at the sections' edges, which no load restores, do not change
while the scan plays, so they never appear in it), and a `fixed` load misses only four to six bytes: the texture-scroll offsets of the
BitFS lava animation (`bitfs_movtex_tris_lava_*`), which nothing in the physics reads.

## A movie for the US game

The US build runs the same BitFS as the JP one; the way there differs (the text and the
intro run longer, so a movie for one version desyncs on the other before the castle:
`1keyU.m64` on the JP DLL never gets past the castle grounds). So the US test movie was
not TASed but joined from two movies: a US movie that reaches the level, and the JP
movie's part inside it. `movies/1keyU.m64` is a whole US 1-key run (7,628 inputs; on the
US DLL it goes castle grounds, vanish cap course, basement, BitFS at frame 3068, Bowser 2,
then DDD, BitS and Bowser 3; its header carries the JP CRC and country code, which nothing
here reads, and the DLL it syncs on is what says which game it is). `movies/bitfs-pyramid-jp.m64`
takes the same route and enters BitFS at frame 3001. `m64splice` made
`movies/bitfs-pyramid-us.m64` from the two (2026-09-13):

```
build\Release\out\m64splice.exe res\sm64_us_0.dll movies\1keyU.m64 res\sm64_jp_0.dll movies\bitfs-pyramid-jp.m64 bitfs movies\bitfs-pyramid-us.m64 --lead 10
```

`m64splice` (`tasfw-tools/m64splice`) plays each movie on its own DLL through the
`LevelTransitions` script to find the first frame whose state is inside the level, cuts
both there (`--lead 10`: ten frames earlier, see below), and runs the `SpliceMovie` script
(`tasfw-scripts/inc/SpliceMovie.hpp`) on the US DLL: the US movie to its cut, then the JP
movie's inputs from its cut as the script's own diff (`Apply`), exported with `ExportM64`,
so every frame written was played by the game. It then traces the output on the US DLL and
the JP movie on the JP DLL from their entry frames with the `MarioTrace` script and compares
position, speed, action and facing frame by frame. The output plays all 803 in-level
frames of the JP movie identically: JP frame f is US frame f + 67, the pipeline's frame
3330 is 3397, and there Mario's position, action, facing and the pyramid normal equal the
JP golden values (`test_libsm64_smoke.cpp`). Of the 89 objects in the pool only two moving
ones far from the pyramid (slots 28 and 61) sit elsewhere; slots 83, 84 and 85 are as
`BitFsObjects.hpp` declares.

The lead is what the first attempt taught. Cut at the entry frames themselves, the output
parted from the JP movie at the first frame the player controls, 41 frames in, because the
US movie enters with the 8-directions camera turned one step: its author presses C-left
during the pipe warp (frames 3065 and 3067) and keeps pressing after entry, and
`s8DirModeYawOffset`, the camera static those presses step, persists across levels, so the
same stick pointed 45 degrees elsewhere. `dllcheck --trace` shows it (the `8dir=` field);
the 37 frames of warp before entry are otherwise identical in the two movies down to
Mario's coordinates, so cutting ten frames earlier drops the presses and nothing else. The
trace is also where to look when another pair of movies parts: health, coins, lives, cap
flags, the R-button camera selection and the RNG seed are all in it.

The output's header names the US game: `m64splice` marks the output as the first DLL's
game (`M64Metadata`, which `M64` reads from a header and writes back), and
every place a movie meets a DLL checks that the two agree (`LibSm64::CheckMovie`: the
pipeline before its first stage, the libsm64 tests, `dllcheck`), since the other pairing
desyncs without a word. `1keyU.m64`'s own header says JP, whoever wrote it; `m64splice`
notes that and plays it anyway, because playing is what settles which game a movie is for.
`scripts\test.ps1` runs the libsm64 group on `res\sm64_us_0.dll` and this movie at frame
3397 whenever that DLL exists; the group passes there (2026-09-13): layout, slots,
determinism, every save mode, the drift test with max diff 0.

## A movie with the track platform started

The BitFS track platform (`gObjectPool[85]`, `bhvPlatformOnTrack`) waits near the level's
start, on the way to the pyramids. `movies/bitfs-pyramid-jp.m64`, the pyramid movie,
crosses it without starting it: Mario touches its edge for one frame at 3095 and for one
more at 3100. `movies/bitfs-pyramid-track-jp.m64`, the track movie, is the same movie with
the platform started (the maintainer, 2026-11-24; ROADMAP 4.28). `trackstart` made it:

```
build\Release\out\trackstart.exe res\sm64_jp_0.dll movies\bitfs-pyramid-jp.m64 movies\bitfs-pyramid-track-jp.m64 --at 3250
```

**What the platform does** (read from the game with the movie at frame 3095, and from the
decomp's `platform_on_track.inc.c`):

- It waits until Mario has been on it for 21 frames in a row. "On it" is the game's own
  test at the end of a frame: the platform is the floor under him and he is within 4 units
  of it. A frame off it, or in the air above it, starts the count again.
- Then it moves along its track at 10 units a frame, for good. Its parameters (0x0733) say
  to go back to the start at the track's end, not to disappear when Mario leaves it and not
  to turn. They also leave out the bit that spawns track balls, so it spawns none.
- The track runs along x at z = 0: from (-5744, -3072) to (-608, -3072) and back, 40
  waypoints. Beside the pyramids it dips to y = -3500. The platform's top is under the
  lava while its position is between x = -2832 and x = -1968, which is from the middle of
  the far pyramid to the middle of the setup's, and above the lava again beside the +x
  half of the setup's pyramid.
- Its collision box reaches from -306 to 307 on x and z and from 0 to 205 on y, from its
  position: a top and four walls, 10 triangles, and no underside. Its wall on the
  pyramids' side is therefore at z = -306 wherever it is (`test_bitfs_corner.cpp` checks
  the track's z and the box's reach against the game).
- Its index is how many times it has updated since its last frame at rest: 0 while it
  waits, 1 on the frame it starts, one more on every frame it moves. The game keeps no
  such number, but it counts the same moves for the track balls, shown or not: the
  distance since the last ball (`oPlatformOnTrackDistMovedSinceLastBall`, which starts
  again at 300) and a count of the balls (`oPlatformOnTrackBaseBallIndex`). The index is
  one more than 30 times the count plus a tenth of the distance
  (`BitFsTrackPlatformIndex`, `BitFsObjects.hpp`). A lap of the track is 1,081 moves. The
  index is taken to be the frame number of STROOP's track platform table, which counts
  the same thing (ROADMAP 4.28).
- Once it has started, the game moves its home along the track with it, every 300 units.
  The layout check therefore asks only its behavior, not its home (`BitFsObjects.hpp`).

**What the script does** (`BitFsStartTrackPlatform`, `tasfw-scripts/inc`). The pyramid
movie lands on the platform's edge at frame 3095 with 44.6 of speed and walks off it on
the next frame, into a dive along the edge, a landing back on it and a rollout to the
slope ahead. Staying 21 frames on a platform 613 units wide allows under 29 units a frame,
and the route after it needs about 44 of speed, so Mario cannot simply cross it more
slowly. The script has him walk one circle on it instead:

| Part | Frames | What happens |
|---|---|---|
| The circle | 3095 to 3128 | 31 frames of the hardest turn a walk makes and 2 frames straight among them, all on the platform. It has its 21 frames at 3115, switches at 3116 and moves from 3117. |
| Off the edge | 3129 | The same edge and the same facing as the pyramid movie at 3096, at 31.1 of speed where the pyramid movie has 43.6. |
| The edge dive | 3129 to 3132 | B in the air, two frames beside the edge, back onto it as a dive slide. The dive's 15 of speed bring him to 46. |
| The rollout | 3133 on | To the slope ahead, strained 20 degrees across. The platform has carried him 130 units on by now, so he lands 53 units higher on the slope than the pyramid movie. |
| The walk | to 3164 | Up the slope and across the plateau to where the pyramid movie presses Z, with its facing. |
| The slide kick | 3165 | The pyramid movie's is at 3136: 29 frames behind. It starts 0.2 units along the old facing from the old one and 2.0 across, with the old facing exactly. |
| The rest | 3165 to 3832 | The pyramid movie's buttons 29 frames later. Its sticks as they are on slides; in walks and in the air the stick that keeps Mario on the pyramid movie's Mario. |

The dive, the rollout and the walk are searched together for the earliest slide kick that
starts where the pyramid movie's does. The circle costs 33 frames; the platform's carry
and the higher landing give 4 back.

**How close the result is.** The tool plays its output from power-on and compares it with
the movie it was given, from the slide kick on (the `MarioTrace` script on both). The
track movie's Mario is never more than 2.5 units from the pyramid movie's (at the first
frames of the walk on the first pyramid). At the frame the pipeline's stages start from:

```
the movie's frame 3250 is the output's frame 3279:
  movie  frame 3250: pos (-2866.879, -2905.413, -779.076) speed 30.930 action 0x04000440 facing 16384, the pyramid's normal (0.0000, 1.0000, 0.0000)
  output frame 3279: pos (-2866.903, -2905.669, -779.638) speed 30.930 action 0x04000440 facing 16384, the pyramid's normal (0.0000, 1.0000, 0.0000)
```

That is 0.6 units, with the same speed, facing and action. It is not the same state to
the float, and a stage whose search is exact to the float finds other results from it:
the ARE fixer hands over at another rest (README.md, "On the track movie").

`test_libsm64_track_movie.cpp` checks the two movies against each other on every test
run: the platform waits in the one and moves in the other, and at 3250 and 3279 Mario is
within a unit with the same speed, facing and action. With `TASFW_TRACK_MOVIE_REBUILD`
set it also runs the script on the pyramid movie and compares the output with the
committed track movie, input for input (about fifteen seconds). The script gives the same
movie built with MSVC and clang-cl on Windows and with GCC 15 and Clang 21 on Linux
(2026-11-24).

The same file checks the platform's index on the game: against a count of the platform's
updates kept frame by frame, with a pause written at frame 3300, whose three frozen
frames do not count. The platform starts at frame 3116 (index 1). The last frame that
ends with it under Mario is 3132 (index 17). At frame 3263, where the pipeline's corners
are imported, its index is 148, and at the stages' start, 3279, it is 164.

**What a stage has to know.** The corner resource moves the platform as the game does
(since 2026-12-06; ROADMAP 4.28), so on the track movie the config's `objects` include
`trackPlatform`. With it the corner also records Mario's contacts with the platform,
which the game's state does not keep: on the frame that ends at 3133 Mario is still over
the platform when his update begins and has walked off it by the frame's end, and the
game shows nothing of the platform then. The corner has that frame as his last contact,
at index 18 (`test_bitfs_corner.cpp`). An ending's squish cancels say whether he touched
the platform after that (README.md, "On the track movie").

## Why one copy per thread

Windows and Linux both map a given library path into a process once: `LoadLibrary` and
`dlopen` hand back the already-loaded image (checked 2026-09-08 with two `dlopen`s of the
same `.so` and one of a copy; only the copy got its own `gGlobalTimer`). Each scattershot
thread needs its own private game memory, so each thread loads a distinct file, and a
savestate stays with the copy it was taken from: a `LibSm64Mem` is the bytes of that copy's
own ranges, the game's pointers included (`gMarioState`, an object's `marioObj`, a floor's
surface), and every copy is mapped at its own base address, so a state saved on one copy
would put another copy's addresses into its memory. Nothing in the framework moves a state
between copies, and a search that wanted to share decoded states across threads would have
to (ROADMAP 4.3, closed 2026-09-19).
`Configuration::ResourcePaths` must list at least `TotalThreads` files. To make copies:

```powershell
1..23 | ForEach-Object { Copy-Item res\sm64_jp_0.dll "res\sm64_jp_$_.dll" }
```

```bash
for i in $(seq 1 23); do cp res/sm64_jp_0.so res/sm64_jp_$i.so; done   # and "dllPattern": "sm64_{version}_{}.so"
```

## Linux

The `.so` runs in the Ubuntu 26.04 container from docs/compilers.md ("GCC and Clang
locally"); the repository is mounted at `/src`, so `res/sm64_jp_0.so` is
`/src/res/sm64_jp_0.so` inside it.

- **glibc 2.43 or newer.** The bitfs-sbb `.so` imports `sqrtf@GLIBC_2.43` (and nothing else
  newer than 2.17). Ubuntu 24.04, CI's `ubuntu-latest`, has glibc 2.39 and refuses it with
  `version 'GLIBC_2.43' not found (required by .../sm64_jp_0.so)`; Ubuntu 26.04 LTS ships
  2.43 and loads it. The bitfs-sbb README expects this ("may not work on systems built
  against Ubuntu or Fedora") and invites a rebuild per distro, but records no recipe.
- **Save modes.** The same three as on Windows ("Savestates" above), through `mprotect` and a
  `SIGSEGV` handler for `dirty`; several instances per process are fine (each has its own
  page set, the handler finds the owner of a faulting address). `fixed` is refused at
  construction on the `.so` because its sections are smaller than the slices, which is the
  intended answer; the tests fall back to `dirty` there. doctest installs its own `SIGSEGV`
  handler around every test case and restores the
  previous one afterwards, which would drop ours; `LibSm64` therefore re-checks and
  re-installs its handler at every construction and chains to whatever it found for faults
  that are not its own.
- **Numbers**, `dllcheck` on the JP `.so` at frame 3330 in the container (Docker Desktop on
  the Windows machine, so not comparable with the Windows column): 21.0 us per frame
  advance with GCC 15, 22.4 us with Clang 21; save 45 to 46 us; load 42 to 44 us;
  `dlsym` 33 to 37 ns.
- **Running the checks** (from a build tree inside the container):

  ```bash
  ./out/dllcheck /src/res/sm64_jp_0.so /src/movies/bitfs-pyramid-jp.m64 3330
  TASFW_LIBSM64=/src/res/sm64_jp_0.so TASFW_M64=/src/movies/bitfs-pyramid-jp.m64 TASFW_FRAME=3330 ./out/tasfw-tests -tc='libsm64*'
  ```

  Both pass with GCC 15 and Clang 21 (2026-09-08): identical golden state to the pinned
  Windows DLL, save/load determinism, drift test max |diff| = 0 over 240 frames.
- **The search is the same search.** The `.so` is jgcodes2020's build of a newer decomp
  than the DLLs (2026 against 2022), and the CI-sized Tier D search (`perf/tierd-ci-linux.json`,
  100 shots, seed 3) reaches the DLL's exact counts on it, with GCC 15 and Clang 21
  (2026-09-13: 2,981,801 frame advances and 10 solutions; since the deterministic queue
  became a ticket on 2026-09-14 the counts are 2,948,886 and 12, `perf/baselines/tierd-ci.json`,
  which the Linux jobs gate on the same way). It did not at first: the search
  read 2,867,262 frame advances and 11 solutions on Linux, identically in `dirty` and
  `full` mode and on both compilers, and the cause was the framework, not the game:
  scattershot's hashes went through `std::hash<std::byte>`, which libstdc++ and MSVC's
  STL implement differently, so the RNG chain diverged from the first pellet. The
  framework owns that hash now (`HashByte`, docs/compilers.md). What a longer search
  might still find in the newer decomp is not known; the drift test and this workload
  are the evidence there is.

## What depends on the exact build

Changing the DLL build silently invalidates all of the following. ROADMAP Phase 2 is about
making these derived instead of hardcoded.

1. **Struct headers** in `tasfw-core/inc/sm64/`. They are hand-copied from the decomp with
   64-bit pointer handling (`IS_64_BIT` in `ObjectFields.hpp`); [docs/decomp.md](decomp.md)
   records the upstream commit each file came from. A field added or reordered in the decomp
   version wafel built from shifts every access, which is what "Struct layouts" below checks
   on every run of the tests: the thirteen structs the code reads through, field for field,
   against the pinned DLL's DWARF. (The v0.8.5 build lays them out identically.)
2. **The `fixed` save mode's slices** (`LibSm64FixedSlices` in `LibSm64.hpp`): byte offsets
   into `.data` and `.bss` chosen for this build. The `dirty` and `full` modes depend on
   nothing in the build.
3. **Object pool slots 84, 83 and 85** (the pyramid, the far pyramid, the track platform),
   which depend on the level's object spawn order, not the DLL, but are equally fragile. Kept
   by decision (ROADMAP 2.4) and declared with behavior and home in
   `tasfw-scripts/inc/BitFsObjects.hpp`; the `VerifyLayout` script verifies them inside the
   level before the pipeline's first stage, so a shift fails start-up loudly.
4. **ROM/country codes** in `M64.hpp` (`Rom`, `CountryCode`: the JP and US values). `M64`
   reads them from a movie's header and writes them back, and `LibSm64::CheckMovie` compares
   a movie's with the game a DLL was declared to be (its file name, `--version`, or the
   movie itself in the pipeline). A build of another version is a new pair of values.
5. **Exported names.** See "Renamed symbols"; new renames go into `LibSm64SymbolAliases`.

## Struct layouts

The Windows DLLs carry their full DWARF debug info, which is how wafel reads the game: the
PE sections named `/4`, `/19`, ... are `.debug_info` (12.7 MB), `.debug_abbrev`,
`.debug_line`, `.debug_str` and the rest. The pinned build's is DWARF 4 from GCC 10.3.0, the
v0.8.5 build's DWARF 5 from GCC 12.1.0. The Linux `.so` builds have none, only a symbol
table. wafel's `sm64_layout` reads the DWARF into JSON (`tools/sm64_layout.exe` in every
wafel release, or `cargo build --release -p sm64_layout` in a wafel checkout): 702 types
with every field's offset, 24,680 globals with their addresses, 5,216 constants. Two things
in that JSON are not from the DLL: the constants and the Object struct's `o*` field names
(`oPosX`, ...), which wafel injects from its own table of the decomp's `object_fields.h`
macros (`wafel_layout/sm64_macro_defns.json`).

`scripts/dll_layout.py` turns the JSON into `tasfw-tests/src/sm64_layout.inc`: one line per
struct with its size and one per field with its offset, for the thirteen structs the code
reads through (`MarioState`, `Object` with its 686 `o*` fields, `ObjectNode`, `GraphNode`,
`GraphNodeObject`, `Surface`, `Camera`; and, read out of the game by `BitfsCorner`
(ROADMAP 4.13), `SurfaceNode` in `sm64/SurfaceLoad.hpp`, `Controller` in
`sm64/Controller.hpp`, and the camera's `PlayerCameraState`, `LinearTransitionPoint`,
`ModeTransitionInfo` and `CameraStoredInfo`; the other structs in `Types.hpp` are unused).
The sizes are the strides of the DWARF's pointers to and arrays of each struct, or, for a
struct the game only embeds, the distance from one of its members to the next field of
the struct that embeds it; `ModeTransitionInfo` and `CameraStoredInfo` have neither, so
their fields are checked and their sizes are not (the table says so in a comment line).
`test_sm64_layout.cpp` compiles the table against `tasfw-core/inc/sm64/` with `sizeof` and
`offsetof` on every run of the tests, with or without the game. A field the DLL has and the
headers do not (the newer decomp's names) is counted and tolerated up to a tenth of the
fields; a field at another offset, or a struct of another size, fails and prints both
numbers. The committed table is the pinned DLL's: 13 structs (11 with a size), 851 fields,
0 mismatches, 42 names absent (`oUpVel`, `oBhvParams`, Bowser and coin fields, `animList`,
all added to the decomp after the copies' revision; docs/decomp.md).

To check a new build:

    python scripts\dll_layout.py --dll <new>.dll --sm64-layout <wafel>\sm64_layout.exe --out <new>.inc
    git diff --no-index tasfw-tests\src\sm64_layout.inc <new>.inc

The diff names every field that moved. For the v0.8.5 build it is the header line and
`Camera`'s two filler names, nothing else: the headers fit it as they are. Otherwise,
replacing the committed table and running the tests says whether the headers still
describe the build, and deliberately moving to it means editing the headers until they do
(AGENTS.md, hard rule 2) and moving the decomp pin. `--json` takes a JSON `sm64_layout`
already wrote instead of running it. `dllcheck` and the `VerifyLayout` script remain the
checks on the running game (relationships between live values, the object slots); this one
is the binary's own description of itself against the headers, and it costs no DLL.

## Verifying a DLL by hand

Without the framework: parse the PE export table and confirm `sm64_init`, `sm64_update`,
`gMarioState`, `gObjectPool` and `gControllerPads` are present and that the image is PE32+
(x64). Any PE tool works; a 40-line Python script using `struct` is enough
(`scripts\dll_symbols.py` has the parser). For a `.so`: `nm -D --defined-only` for the
exports, `objdump -T | grep GLIBC` for the glibc versions it needs. With the framework, use
`dllcheck` above.

## Continuous integration

`.github/workflows/build.yml` runs the game when the `LIBSM64_KEY` repository secret is
set: the Windows jobs (MSVC and clang-cl) and two Ubuntu 26.04 container jobs (GCC 15 and
Clang 21; the `.so` needs that release's glibc, "Linux" above) call
`scripts/unlock_libsm64.py --key-env LIBSM64_KEY` to fetch the pinned bitfs-sbb JP build
and unlock it into `res/` on the runner (16 copies on Windows, the real config's thread
count; 4 on Linux), then run everything about the game that is exact:

- the `libsm64*` test group on `movies/bitfs-pyramid-jp.m64` (layout checks, the golden
  state at frame 3330, save/load determinism, the drift test);
- `dllcheck` in `fixed` mode on Windows (the layout checks and the fixed-slice coverage
  report, exit 1 on any `FAIL`) and in `dirty` mode with `--leak-scan` on both platforms,
  where the workflow fails the step if either pass reports a byte a load did not restore;
- the pipeline's dry run: `bitfs-turn --dry-run` on the real `config.json` on Windows, and
  on `perf/tierd-ci-linux.json` on Linux (the `VerifyLayout` script to the first stage's
  frame, the same check a real run makes before its first stage);
- the movie test on Windows, `scripts/sc_db_movie_test.py`: three rows of the solutions
  database, kept with their inputs in `tasfw-tests/data/sc_db_rows.json`, each made into a
  movie twice. `bitfs-turn --export-row` plays the row on the game and writes the movie
  only if the game reaches the row's state. `sc_db.py`'s `write_movie` writes the same
  movie with no game, as the database viewer's release does (ROADMAP 4.52). The step
  fails unless the two files are the same, byte for byte. The rows come from runs made
  on wafel v0.8.1, and CI plays them on the bitfs-sbb build, so the step also shows that
  the two builds play a published row alike;
- the pyramid test on Windows, `scripts/sc_db_pyramid_test.py`, on Python 3.12 with
  `sc_db.py`'s packages: the solutions database's pyramid macros against the game, through
  `dllcheck --pyramid`. Each pyramid's top on every frame traced has to be the game's two
  triangles, bit for bit and in the game's order, and its four sides the game's, in the
  order the game tests them for a ceiling. Mario's floor height on the top has to be the
  height the macros give at his place. Under a side, his ceiling's height and its
  normal's y have to be the values the macros give where he was as the frame started.
  Each of the test store's 199 squish cancels, played from its movie, has to have the
  normal the macros give on every frame from its departure on, as long as Mario stays
  off the pyramid (docs/solutions-database.md, "The pyramid on a frame");
- the check of the solutions database's corrected flag on Windows,
  `scripts/sc_db_corrected_test.py`. It needs no game. It runs here because the step
  before it installs `sc_db.py`'s packages. It checks the rule that corrects
  `leaveFirstPerson` on made-up rows, and on the test store a read through the view, a
  mirror and a merge of a copy (docs/solutions-database.md, "A corrected flag");
- Tier C with `perf_compare.py --counts-only` against the committed baseline, three
  repetitions like the suite's; the Framework benchmarks warm the resource with one
  unmeasured run first, so a cold first repetition cannot read the symbol table
  `LibSm64::addr` fills on first use as allocations (it did on 2026-09-15). A failed gate's
  compare output is re-emitted as annotations, as build errors are, so it is readable
  through the public API without the job log;
- Tier D on a CI-sized workload, `perf/tierd-ci.json` (`tierd-ci-linux.json` with the
  `.so` pattern and `dirty` saves): the deterministic tilt-target stage cut to 100 shots
  on 4 threads, cost model off, about 40 s on the desktop, exact counts compared with
  `perf/baselines/tierd-ci.json` through `perf_compare.py tierd` and `--counts-only`. The
  counts are the same in `fixed` and `dirty` mode, on every compiler and on both game
  builds ("Linux" above), so one expected file serves every job; regenerate it with the
  same two commands when the framework legitimately changes its work.

So an extra frame advance, save, load or allocation anywhere in the framework, a struct
that stopped matching the DLL, a slice that stopped covering a hot symbol, or a load that
stopped restoring a byte fails the pull request. The secret is the derived key, not the
ROM (`--print-key`), set by the maintainer under Settings, Secrets; GitHub withholds
secrets from forks and from pull requests opened from them, so there those steps are
skipped and the jobs are green on the DLL-free tests alone. The unlocked binaries are never
uploaded as artifacts. Hosted runners' timings are not gated (they compare to nothing).
The pinned DLL (wafel v0.8.1's) itself never enters CI: it is a local artifact, and the
bitfs-sbb build (wafel v0.8.5's) reaches the same golden state and counts ("Known
builds"). The US game is not in CI, by decision (2026-09-13): the local run covers it
(`scripts\test.ps1` with `res\sm64_us_0.dll` present, "A movie for the US game").

The official build's workflow, `.github/workflows/official-build.yml`, uses the same secret
the same way for its determinism check (README.md, "The official build"). On each of its
two runners it unlocks 4 copies of the bitfs-sbb build into `res/` and runs the release's
`bitfs-turn` on them. Without the secret it builds and releases the binary and skips the
check. Its artifacts are each run's manifest, log and movie of the first squish cancel, and
a `machine.txt`; the unlocked game is not among them. The manifest names the game's
SHA-256, which `scripts/unlock_libsm64.py` already records, never its bytes.

## Reproducing the DLL from source (not yet done)

Wafel's DLLs are compiled from a decomp fork maintained by branpk that builds the game for
the host and exports the two entry points; bitfs-sbb's Linux `.so` builds follow the same
recipe on a newer decomp. Which wafel commit each Windows build belongs to is now known
("Known builds": the pinned DLL is v0.8.1's, bitfs-sbb's are v0.8.5's), so a copy of the
exact bytes can always be recovered from wafel's git history with wafel's locker and a
ROM. What is still not recorded anywhere, in this repo, in the wafel checkout at
`C:\repos\wafel`, or in bitfs-sbb, is the decomp fork, the commit and the build command
that produced them. ROADMAP 2.1 was closed without them on 2026-09-13: nothing depends on
rebuilding, the bytes are recoverable, and a build from source with a recorded recipe
would be its own item if ever wanted (jgcodes2020 built the Linux `.so` from the current
decomp, so it can be done; start from https://github.com/branpk/wafel/issues/23, which
discusses libsm64 as an external dependency, and from jgcodes2020). Treat the pinned DLL as
an opaque artifact and keep a backup of it; the v0.8.5 build is the tested fallback.

What the DLLs say about their own source (read from their DWARF, 2026-09-13): every
compile unit's path starts with `D:\a\libsm64-build\libsm64-build`, a GitHub Actions
runner's checkout of a repository named `libsm64-build`, which is not among branpk's public
repositories and which GitHub search does not find, so the recipe is private. The tree is
a decomp fork with a `src/pc_headless/` target (`main.c`, `ultra_reimplementation.c`) beside
`src/pc/gfx/gfx_pc.c`, `src/pc/mixer.c` and `src/rwlock.c`; the producer is mingw-w64 GCC
10.3.0 for the pinned build and 12.1.0 for v0.8.5's. The fork follows the decomp's
development line, not upstream master: the v0.8.5 build (June 2022) already exports
`bhvBitFSTiltingInvertedPyramid`, a rename upstream master only received in Refresh 16
(August 2023). So no commit of n64decomp/sm64 is the source of any build; the nearest
public revision is a bracket, and for the pinned build that bracket is Refresh 13 to 14
(docs/decomp.md).
