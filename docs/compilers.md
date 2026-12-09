# Compilers and cross-platform compatibility

Cross-platform compatibility is a requirement, not a nicety. The code must build clean with
**MSVC, Clang and GCC**, through Ninja, on Windows and Linux. The reason is practical
experience: features that the standard and vendor documentation say are supported are
sometimes not supported in practice, and the only way to know is to build with more than
one compiler. Three compilers with three different template implementations is the minimum
that gives real confidence in C++23 code like this.

## Supported toolchains

| Toolchain | Status (2026-09-15) | How to build |
|---|---|---|
| MSVC 19.51 (VS 2026), Ninja | primary since 2026-09-15: `scripts\build.ps1` takes the latest install vswhere finds, and the perf baselines under `perf\baselines\tyler-desktop\` are saved on it; warning-free at `/W3` | `scripts\build.ps1` (preset `msvc-<config>`) |
| MSVC 19.44 (VS 2022), Ninja | the primary until 2026-09-15; warning-free at `/W3`; its inliner treated `LevelStack::Grow()` differently (pitfall below) | the same, when it is the latest install |
| clang-cl 22.1 (VS 2026's "C++ Clang tools for Windows"), Ninja | warning-free at `/W4`; the baselines under `perf\baselines\tyler-desktop-clang\` are saved on it | `scripts\build.ps1 -Compiler clang` (preset `clang-cl-<config>`) |
| clang-cl 19.1 (VS 2022's), Ninja | warning-free at `/W4` locally and in CI (windows-clang-cl job) | the same |
| GCC 14 on Linux (Ubuntu 24.04), Ninja | the CI compiler since the move to C++23 (2026-09-14, GCC 13 before; "Language standard" below), built without LTO (`-DTASFW_LTO=OFF`: its LTO link of `bitfs-turn` fails, pitfall below); warning-free at `-Wall -Wextra` in CI (ubuntu-24.04-gcc job) and in the 24.04 container below; cannot run the game there, the Linux libsm64 `.so` needs glibc 2.43 (docs/libsm64.md) | `cmake --preset gcc-release`, then `cmake --build --preset gcc-release` |
| Clang 18 on Linux (Ubuntu 24.04), Ninja | the CI compiler since the move to C++23 (Clang 17 before); warning-free at `-Wall -Wextra` in CI (ubuntu-24.04-clang job) and in the 24.04 container below | presets `clang-<config>` |
| GCC 15.2 on Linux (Ubuntu 26.04), Ninja | warning-free at `-Wall -Wextra` in the 26.04 container below; `LibSm64`'s `mprotect`/`SIGSEGV` save path passes the libsm64 test group against bitfs-sbb's JP `.so`, drift test max diff 0 (2026-09-08) | same presets, or the container commands below |
| Clang 21.1 on Linux (Ubuntu 26.04), Ninja | as GCC 15.2, once the tests target got `-Wno-#warnings` (pitfall below) | same |

## Language standard: C++23

Every first-party target asks CMake for `cxx_std_23` (since 2026-09-14; C++20 before). The
one C++23 feature the code relies on is the explicit object parameter (P0847, "deducing
this"): `ScattershotThread`'s movement-option calls take the script's own nested
`CustomMoves` enum from the object they are called on (ARCHITECTURE.md,
"Scattershot"), which no C++20 shape managed without a word in front of the script author,
and `Script::GetMetrics(frame)` takes the metric script from the calling class the same way
(`MetricScriptOf`, ARCHITECTURE.md, "Metric scripts"), so no call names a type.
The floors that sets: MSVC 19.32 (VS 2022 17.2), clang-cl 18, GCC 14 and Clang 18. CMake
spells the standard `/std:c++latest` for MSVC (no `/std:c++23` exists yet) and `-std=c++23`
for clang-cl; the Ubuntu 24.04 CI jobs moved from GCC 13 and Clang 17 to GCC 14 and Clang
18 for it, both in that release's own packages.

The enum has to be public, as `CustomScriptStatus` has to be: the framework names it from
outside the class, and a base class has no access to a derived class's private names. With
a private `CustomMoves`, MSVC 19.44 rejects each call as C2664, "cannot convert argument 1 from
'Shot::CustomMoves' to 'BasicMoves'", with the note that the `Self` overload "failed to
specialize" (`Self=Shot`); the fix is the `public:` section, nothing else.

### A requires-expression outside a template is not a soft check

`test_scattershot_mock.cpp` first asserted the typing of the movement-option calls at
namespace scope, `static_assert(!requires(CustomShot& s) { s.CheckMovementOptions(ForeignOption::Other); })`.
MSVC 19.44 reports the failed call as an error (C2665) and the assertion as failed (C2607)
instead of evaluating the expression to `false`, and it is right: a requires-expression
whose requirement is invalid is ill-formed unless it appears in a templated entity
([expr.prim.req.general]). The calls are also protected, which namespace scope cannot
reach. The checks are variable templates of a class template derived from the script
(`Probe<TShot>`), so both hold.

Every build goes through a `CMakePresets.json` preset named `<compiler>-<config>`
(`msvc-release`, `clang-cl-debug`, `gcc-relwithdebinfo`, ...), with build and test presets
of the same names. The build directory is `build\<Config>` for MSVC and
`build\<Config>-<compiler>` otherwise (`build\Release-clang`, `build/Release-gcc`), so every
compiler can coexist on one machine. Not across machines sharing a checkout: the Linux
`clang-<config>` presets and the Windows `clang-cl-<config>` presets name the same
directory (`build/Release-clang`), so in a container with the Windows checkout mounted the
Linux preset finds the Windows cache and refuses; configure with `-B /tmp/build-clang` there,
as the container commands below do. `build.ps1` only adds the Visual Studio environment on top of the
Windows presets, and its `-CMakeArgs` passes extra cache variables through. `-KeepGoing`
passes `-k 0` to ninja so every error in the tree is reported in one pass, which is what
you want when checking a compiler for the first time.

Warning levels are set by `cmake/Warnings.cmake` on every first-party target, found by
walking the directory tree so that the dependencies CMake fetches are left alone: `/W3` on
MSVC, `/W4` on clang-cl and `-Wall -Wextra` on GCC and Clang (CMake itself adds no `/W`
flag since 3.15, policy CMP0092). The same module puts `/WX` or `-Werror` behind
`TASFW_WARNINGS_AS_ERRORS`; every CI job passes it, and locally
`build.ps1 -CMakeArgs '-DTASFW_WARNINGS_AS_ERRORS=ON'` reproduces the CI build. It is off by
default so that a newer compiler's new warnings cannot block a fresh build. The conventions
the tree follows to stay clean at these levels: a narrowing conversion that is intended is
written as an explicit cast of the same expression (`float(a * b - c * d)`, so the
arithmetic and the result are unchanged), a parameter an override or a callback does not
use is left unnamed (`Script<TResource>* /*currentScript*/`), and dead locals and fields
are deleted rather than silenced.

## GCC and Clang locally

There is no Linux toolchain on the Windows machine, but Docker Desktop is installed. A
container with the CI toolchain, the repository mounted read-write and the build tree
inside the container (a build tree on the mount is slow):

```bash
docker run -d --name tasfw-linux -v "C:/repos/sm64-tas-scripting:/src" -w /src ubuntu:24.04 sleep infinity
docker exec tasfw-linux bash -c "apt-get update -qq && apt-get install -y -qq ninja-build g++-14 clang-18 libomp-18-dev cmake python3"
docker exec tasfw-linux cmake -S /src -B /tmp/build-gcc -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++-14 -DTASFW_WARNINGS_AS_ERRORS=ON -DTASFW_LTO=OFF
docker exec tasfw-linux cmake --build /tmp/build-gcc -- -k 0
docker exec -w /tmp/build-gcc tasfw-linux ./out/tasfw-tests
```

The same with `clang++-18` and `/tmp/build-clang`, without `-DTASFW_LTO=OFF`. The dependency tarballs come from the
shared `build/downloads` cache, so nothing is downloaded twice. From Git Bash, prefix
`docker` commands with `MSYS_NO_PATHCONV=1`, or the container paths in the arguments are
rewritten into Windows paths. The container is throwaway: `docker rm -f tasfw-linux`.
Docker Desktop is usually not running; start it and wait for `docker ps` to answer. A
restart of Docker Desktop stops the container (`Exited (255)`); `docker start tasfw-linux`
brings it back with its packages installed, but build trees under `/tmp` did not survive
that on 2026-09-08, so reconfigure.

That image matches CI (GCC 14, Clang 18, CMake 3.28, glibc 2.39). To run the game on Linux
the `.so` needs glibc 2.43 (docs/libsm64.md), which means a second container from Ubuntu
26.04 (GCC 15.2, Clang 21.1, CMake 4.2):

```bash
docker run -d --name tasfw-linux-26 -v "C:/repos/sm64-tas-scripting:/src" -w /src ubuntu:26.04 sleep infinity
docker exec tasfw-linux-26 bash -c "apt-get update -qq && apt-get install -y -qq ninja-build g++ clang llvm libomp-dev cmake python3 binutils"
docker exec tasfw-linux-26 cmake -S /src -B /tmp/build-gcc -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ -DTASFW_WARNINGS_AS_ERRORS=ON
docker exec tasfw-linux-26 cmake --build /tmp/build-gcc -- -k 0
docker exec -w /tmp/build-gcc tasfw-linux-26 ./out/dllcheck /src/res/sm64_jp_0.so /src/movies/bitfs-pyramid-jp.m64 3330
docker exec -w /tmp/build-gcc -e TASFW_LIBSM64=/src/res/sm64_jp_0.so -e TASFW_M64=/src/movies/bitfs-pyramid-jp.m64 -e TASFW_FRAME=3330 tasfw-linux-26 ./out/tasfw-tests -tc='libsm64*'
```

The same with `-DCMAKE_CXX_COMPILER=clang++` and `/tmp/build-clang`. Build with both
containers before calling a change done: the 24.04 one is what the four matrix jobs run,
the 26.04 one is what the `ubuntu-26.04-gcc` and `ubuntu-26.04-clang` jobs run, where the
Linux game path is tested and where the newest compilers see the code first. Job names
are `<os>[-<release>]-<compiler>`, the release only where two are in play; which jobs run
the game is in docs/libsm64.md, not in the names.

A Clang build tree gets link-time optimization (LTO) only when CMake's check for it passes
(`check_ipo_supported` in `cmake/AddOptimizationFlags.cmake`). For Clang that check needs
LLVM's archiver, `llvm-ar`, from the `llvm` package. Without it the tree is built without
LTO, and the configure step does not say so. Its links then have no `-flto=thin`
(`ninja -C <tree> -t commands <target>` shows a link's command), and a failure that only
an LTO link has does not show there. "Clang with ld.bfd: ThinLTO stops on a library named
twice on a link line", under "Known pitfalls", is such a failure. The 26.04 container had
no `llvm-21` until 2026-12-09, so its Clang tree had no LTO, while CI's tree has it. CI's
job installs `clang`, and in its run of that day that brought `llvm-21` with it.

## Policy

1. A change is not done until it builds with MSVC, Clang and GCC with no warnings; CI
   builds all four, plus GCC 15 and Clang 21 in the Ubuntu 26.04 jobs, with warnings as
   errors, so one warning anywhere fails the matrix. It runs on pull requests only, on the
   branch merged into `master` (the state a merge would produce); a plain push runs
   nothing, and `workflow_dispatch` runs it by hand. On a
   Windows machine that means MSVC and clang-cl locally plus GCC through the Linux CI job;
   on Linux it means GCC and Clang locally.
2. When one compiler rejects or miscompiles something the standard allows, do not argue with
   the compiler in the code. Write the portable form, add a one-line comment naming the
   compiler and version and pointing here, and add the case to the pitfall list below.
3. Prefer the form that every compiler accepts over the form that is merely shorter. In
   template-heavy code that usually means: explicit template parameter lists over abbreviated
   function templates, in-class definitions of constrained member templates, and forwarding
   functions over using-declarations for overloaded names.
4. `-Wall -Wextra`-class warnings from Clang are signal, not noise. Several of the Clang-only
   warnings on first contact pointed at real bugs (see "What Clang found" below).

## Known pitfalls

Each entry records the construct, the compiler that has trouble, and the workaround in use.

### MSVC: out-of-class definition of a constrained member template of a class template

Defining a constrained member function template of a class template outside the class,
matching the in-class declaration's `requires`-clause or concept-constrained parameter, is
valid C++20 but MSVC has failed to match the definition to the declaration. Reported by the
repo owner: <https://stackoverflow.com/questions/72425473/msvc-when-implementing-template-method-of-template-class-outside-of-the-class/72425702>.
Workaround in this codebase: keep the definition's template-head in the exact same form as
the declaration, and when in doubt define the member inside the class body. Watch the
`ExecuteAdhoc` / `ModifyAdhoc` / `TestAdhoc` family in `Script.hpp` and `Script.t.hpp`,
which mixes abbreviated (`AdhocScript auto`) and explicit template forms for this reason.
The compare family's 32 entry points stay in the class body for the same reason: they are
`Script.compare.hpp`, a member include, rather than definitions in `Script.t.hpp`.

### MSVC and IntelliSense: friend class template for `TopLevelScript`

`Script` declares `TopLevelScript` a friend with the primary's exact template-head,
constraints included:

```cpp
template <derived_from_specialization_of<Resource> R, std::derived_from<Script<R>> T>
friend class TopLevelScript;
```

Until 2026-09-15 a class of static accessors, `ScriptFriend`, stood in for it: the MSVC of
the time did not accept the friend template, and where it did, Visual Studio's IntelliSense
(a different front end) rejected it, or the other way round. Retired under ROADMAP 3.2 once
the declaration compiled in a minimal reproduction on MSVC 19.44 and clang-cl 19, with a
control that failed without it, and in the project on MSVC 19.51 and clang-cl 22; the
editor check, Visual Studio 2026's IntelliSense, is the maintainer's and pending as of
2026-09-15. From the same reproduction, two forms that do not work:

- An unconstrained head, `template <class R, class T> friend class TopLevelScript;`, is
  rejected by both compilers (Clang: "type constraint differs in template redeclaration"),
  since a friend template's head must be equivalent to the primary's.
- MSVC 19.44 rejects with C3855 a friend head whose type-constraint names `TopLevelScript`
  (`derived_from_specialization_of<TopLevelScript> TTop, ...`, what befriending the builders
  from `TopLevelScript` would take), with or without a variadic pack, while the same head
  naming `Script` or a standard concept compiles: a type-constraint whose template
  argument carries a dependent constraint in its own head. The `Main*` entry points stay
  public for that reason.

A passkey (a non-template key class befriending the `TopLevelScript` template, keyed public
entry points on `Script`) compiled on both and is the fallback should a front end balk at
the direct friend. One thing the accessor class hid: a `TTopLevelScript` may declare names
that hide `Script`'s (`ScattershotThread::Initialize`), so `InitializeAndRun` reaches
`Script`'s members through a `Script<TResource>&`.

### Visual Studio 2026 IntelliSense: `ImportSave(ExportSave<PyramidUpdateMem>(pyramid))` is an error in the editor

In Visual Studio Community 2026 18.10.1, the IntelliSense (an EDG front end, not cl) marked
every `ImportSave(ExportSave<PyramidUpdateMem>(pyramid))` in the scripts with E0304, "no
instance of overloaded function matches the argument list", and `ExportSave` itself with
the same for `(Object *)`, under the msvc and the clang-cl presets alike, while MSVC 19.51
and clang-cl 22 build clean.

The construct it cannot evaluate: a requires-expression in a member template's
requires-clause whose body calls a member template of the class template's parameter with
the member template's own parameter as an explicit template argument. `Script::ExportSave`
asked `Resource::State` for its constraint that way,
`requires(requires(TResource& r, Us&&... params) { r.template State<UState>(std::forward<Us>(params)...); })`,
and the editor never satisfied it. Bisected on a minimal host (a class template with only
the two constrained member templates, a derived class calling
`ExportSave<PyramidUpdateMem>(_pyramid)` unqualified) with cl and clang-cl accepting every
probe: red with that requirement, with a single overload, with the state parameters as
`declval` instead of the requires-expression's own, with the state returned instead of
`ImportedSave<UState>`, and with an empty pack (`ExportSave<Plain>()`); green with the
requirement calling `State<PyramidUpdateMem>` for a concrete type at namespace scope or as
a dependent call inside a class template, with a requires-expression calling a plain
member (`r.SaveState()`), with a concept-id (`std::constructible_from<UState, const
TResource&, Us...>` or the same on `const Resource<Sm64Mem>&`), and with no constraint.
Lookup is not involved: unqualified, `this->`, base-qualified and after a using-declaration
all failed alike.

Since 2026-09-15 both overloads carry the concept-id, `Resource::State`'s own constraint
restated on the resource:

```cpp
requires(std::constructible_from<UState, const TResource&, Us...>)
```

It accepts and rejects the same calls (`test_script_saves.cpp` pins on the mock that
`ExportSave<MockState>(3)` is the frame form), and is looser only in that a state
constructible from the derived resource but not from `const Resource<TState>&` passes
`Script`'s check and fails inside `State`. The editor resolves every site with it
(checked 2026-09-15). The exact form as a named concept (`template <class TResource, class
UState, class... Us> concept ... = requires(...)`, every parameter the concept's own) was
not checked in the editor; it would be a new framework term (hard rule 10) and was not
needed.

Two things about probing this front end: a header Visual Studio does not know yet opens as
a Miscellaneous File with no configuration and is not analyzed, so probes go into a source
file of a target (a temporary namespace at the top of `Stages.cpp` served here, each probe
a small class whose member function makes the failing call, so the red mark and the hover
land on the call); and Include Cleanup underlines symbols whose header is only indirectly
included, which look like errors at a glance and are not. The VS Code C/C++ extension,
also EDG, fixed a sibling case in its 1.34.3 (a
requires-expression with a parameter in a constrained hidden friend of a class template,
microsoft/vscode-cpptools#14696); Visual Studio's IntelliSense ships its own EDG build.

### MSVC 19.51 inlines a single-call-site function whatever its size

`LevelStack::operator[]` is a compare, a branch and a pointer select, with the growth loop
in a separate `Grow()` so that the accessor inlines into every caller (LevelStack.hpp). MSVC
19.51 (Visual Studio 2026) inlined `Grow()`, allocation and vector growth included, back
into the accessor, because it has one call site, and then inlined the 200-instruction
result nowhere: seven calls per level in `Script::GetInputsMetadata`, fifteen per
`AdvanceFrameWrite`, and the Script family 14 to 35% slower than the 19.44 baseline. The
fix is `TAS_FW_NOINLINE` on `Grow()` (`__declspec(noinline)` on MSVC and clang-cl,
`__attribute__((noinline))` elsewhere, defined in LevelStack.hpp): a compiler keyword for
an inlining decision, not a language feature, like the rdtsc header fork in ResourceWork.hpp.
With it the accessor is 23 instructions and inlines everywhere
(docs/performance-changelog.md, 2026-09-15, ROADMAP 3.19).

### MSVC: dependent base members need using-declarations

Members of a dependent base (`Script<TResource>` inside `ScattershotThread<...>`) must be
brought in with `using Script<TResource>::LongLoad;` etc. or MSVC fails to find them. GCC and
Clang need `this->` or the same using-declarations; the using-declarations satisfy all three.

### MSVC accepts a missing `template` keyword on dependent member templates

`script->ExecuteMetricScript<T>(...)` where `script` has a dependent type must be written
`script->template ExecuteMetricScript<T>(...)`; otherwise GCC and Clang parse the `<` as
less-than and fail. MSVC compiles the omission. Found by the first Linux CI run in
what is now `TopLevelScript::GetMetricsInternal` (`Script.t.hpp`). Same rule for
`foo.template bar<T>()` and `typename` on dependent nested types.

### libstdc++ 13 does not declare the f-suffixed math functions in `std`

`std::sqrtf`, `std::floorf`, `std::fabsf` and friends compile with MSVC's STL but not with
libstdc++ 13 ("`sqrtf` is not a member of `std`"). Use the unsuffixed `std::sqrt(float)`
overloads, which select the same single-precision instruction, or the global `sqrtf`.

### CMake 4 rejects dependencies with `cmake_minimum_required` below 3.5

The GitHub runners ship CMake 4.x, which errors (not warns) on doctest 2.4.11's
`cmake_minimum_required(VERSION 3.0)` (nlohmann/json did the same until 3.12, which declares
`3.5...4.0`). The root `CMakeLists.txt` sets `CMAKE_POLICY_VERSION_MINIMUM 3.5` before the
first `FetchContent_MakeAvailable`; CMake 3.31 and newer honor it, older versions ignore it.
Bumping doctest past 3.5 removes the need.

### MSVC accepts using-declarations that name inaccessible overloads

`using Base::Save;` where `Save` has a public and a private overload is ill-formed
([namespace.udecl]: every named declaration must be accessible). Clang rejects it; MSVC
compiles it. Found in `tasfw-perf/src/bench_script.cpp` on the first Clang build.
Workaround: a forwarding function per public overload.

### Clang 19.1: crash on a namespace-scope `static` structured binding

```cpp
const auto static [a, b] = MakePair();   // namespace scope
void f() { a.contains(x); }              // clang-cl 19.1.5: access violation while parsing f
```

Workaround in `tasfw-core/src/core/Inputs.cpp`: a named `static const auto` plus two
`static const auto&` references. Same code, no runtime cost.

### Clang 17 with `-fopenmp`: a lambda cannot capture a structured binding

`test_sm64_layout.cpp` iterated a map with `for (const auto& [name, count] : ...)` and
put `name` in a doctest `INFO`, which wraps its argument in a lambda. Clang 17 rejects the
capture whenever OpenMP is enabled, with "capturing a structured binding is not yet
supported in OpenMP", and every first-party target is built with `-fopenmp`. MSVC, clang-cl
19.1, GCC 13 and 15 and Clang 21 accept it; CI's ubuntu-24.04-clang job was the only one
to fail (2026-09-13). The loop names the pair (`entry.first`, `entry.second`) instead. Any lambda, including the ones
behind `INFO`, `CAPTURE` and the compare helpers, gets the same treatment. Clang 18 on
ubuntu-24.04 still rejects it: `bitfs-turn`'s `Tests.cpp` hit it with a `CHECK_MESSAGE` on
2026-09-21 and names its pair the same way. So did the sweep's lava check in `Sweep.cpp` on
2026-12-09, with a `std::find_if` whose lambda looks a stage up by its name.

### Clang 21 with libstdc++ 15: doctest's `<ciso646>` include is a `#warning`

doctest (2.4.11, and still 2.4.12) does `#include <ciso646>` under Clang to probe for
libc++. libstdc++ 15 answers with `#warning "<ciso646> is not a standard header since
C++20"`, and Clang reports `#warning` directives (`-W#warnings`) even from system headers,
so the `-isystem` treatment from `cmake/SystemIncludes.cmake` does not help and `-Werror`
fails every test translation unit. Seen with Clang 21.1 on Ubuntu 26.04 (2026-09-08); GCC
does not take that include path and clang-cl uses the MSVC STL. Workaround:
`tasfw-tests/CMakeLists.txt` adds `-Wno-#warnings` to the tests target for Clang with the
GNU front end only, and `tasfw-bruteforcers/bitfs-turnaround/CMakeLists.txt` the same to
`bitfs-turn`, whose `Tests.cpp` (its optional `--test` cases) includes doctest too. Remove
both when doctest drops the include.

### CMake 3.28: no `$<CXX_COMPILER_FRONTEND_VARIANT>` generator expression

That generator expression arrived in CMake 3.30. The project's minimum is 3.22 and Ubuntu
24.04's apt CMake is 3.28.3, which fails the generate step with "Expression did not evaluate
to a known generator expression", and only when the enclosing `$<AND>` gets that far, so
the GCC configure passed while the Clang one failed (2026-09-08). Use the variable
`CMAKE_CXX_COMPILER_FRONTEND_VARIANT` in an `if()` instead, as `AddOptimizationFlags.cmake`
and `Warnings.cmake` do.

### clang-cl silently ignores GNU-style flags

`clang-cl` accepts a subset of GNU-style options (`-march=`, `-flto`, `-std:`), but anything
it does not recognise is **ignored with only a `-Wunknown-argument` warning**, not rejected.
`-ffp-contract=off` was ignored this way for a day, which left FP contraction on in every
clang-cl build while the CMake file said otherwise. Pass such flags as `/clang:<flag>`
(handled in `AddOptimizationFlags.cmake` via `CMAKE_CXX_COMPILER_FRONTEND_VARIANT`). Treat
`-Wunknown-argument` as an error in spirit: it means a flag you rely on is not applied.

### clang-cl: Google Benchmark's `/MP`

Google Benchmark's own `CMakeLists.txt` appends `/W4 /MP` to `CMAKE_CXX_FLAGS` under any
MSVC-style compiler. clang-cl accepts `/MP` and ignores it, and its driver says so on every
source (`-Wunused-command-line-argument`, 21 warnings: 20 in `benchmark`, one in
`benchmark_main`). The flag sits in benchmark's directory scope, so
`tasfw-perf/CMakeLists.txt` silences that one warning on those two targets after
`FetchContent_MakeAvailable`. Nothing first-party is affected.

### MSVC CRT: `getenv` is deprecated

MSVC's CRT marks `std::getenv` deprecated in favour of `_dupenv_s`. cl only says so at
`/W3` (C4996), clang-cl at its default level (`-Wdeprecated-declarations`), so under
warnings as errors the clang-cl build is the one that fails. The tests and benchmarks read
their optional inputs through one `tasfw::testing::Env`
(`tasfw-testing/inc/tasfw/testing/Env.hpp`), and `tasfw-testing` defines
`_CRT_SECURE_NO_WARNINGS` for its consumers. Do not fork to `_dupenv_s`, and do not put the
define in a header: it has to precede the first CRT include of the translation unit.

### Windows headers: `near`, `far` and `small` are macros

`<windows.h>` (which `LibSm64.hpp` brings in on Windows) defines `near` and `far` as empty
macros for 16-bit compatibility, so a variable or parameter of either name is a syntax
error on MSVC and clang-cl (`BitFsAreFixer::execution` once had a `for (bool near : ...)`),
while GCC and Clang on Linux accept it. Name such things something else (`farSide` in
`BitFsAreFixer::StepsReversibly`). The same headers define `small` as `char` (in
`rpcndr.h`), so `const double small = ...` reads as `const double char` and MSVC stops
with C2632, "'double' followed by 'char' is illegal" (2026-12-08: the sweep's lava check in
`Sweep.cpp`, which gets the headers through the scripts' headers; the variable is
`lesser` there).

### CI's newer compilers warn inside dependency headers

The first matrix run with `TASFW_WARNINGS_AS_ERRORS` on (2026-09-08) failed both Windows
jobs on headers we do not own while the same option passed locally: the runner's MSVC
warned at doctest 2.4.11's forward declarations of `std` types (`doctest.h` line 539; the
runner's warning text is not in the annotations, only its C2220), and its clang-cl, newer
than the 19.1 in Visual Studio here, deprecated nlohmann/json 3.11.2's spaced
`operator "" _json` (`-Wdeprecated-literal-operator`; json 3.12 writes `operator ""_json`,
ROADMAP 1.8). The general answer is `cmake/SystemIncludes.cmake`: every fetched dependency's
interface include directories are re-declared as system directories, so its headers get
`-isystem` on GCC and Clang, `-imsvc` on clang-cl and `-external:I` with `-external:W0` on
MSVC, and warnings from them never reach `-Werror`. Apply `tasfw_system_includes` to any
dependency added later.

### clang-cl: a GNU-style `-Wall` is MSVC's `/Wall`

clang-cl accepts most GNU-style flags, but `-Wall` collides with the CL option `/Wall`
(the same option with the other prefix), which clang-cl maps to `-Weverything`: 117 unique
warnings on this tree, from "`long long` is incompatible with C++98" to old-style casts.
clang-cl's spelling of GNU `-Wall -Wextra` is `/W4` (`/W1` to `/W3` are `-Wall`). The
`-Wextra` half has no CL homonym and would work on its own; `cmake/Warnings.cmake` uses
`/W4`. Found 2026-09-08 (ROADMAP 1.7).

### clang-cl: `FrameMap::operator[]` not inlined into `M64::save`

With the frame-keyed containers as sorted vectors (ROADMAP 3.7), `M64::save` looked every
frame up four times through `FrameMap<uint64_t, Inputs>::operator[]`. clang-cl 19.1 (thin
LTO) emitted it as a call, a third of the benchmark's samples; MSVC inlined it, as both had
inlined the `std::map` lookups before. The loop walks the sorted frames once now (ROADMAP
3.16), so the difference no longer matters there, but it is the shape to expect from
clang-cl for a small member template called in a loop from another translation unit.

### GCC 14.2: the LTO link of `bitfs-turn` loses a vtable

Ubuntu 24.04's `g++-14` (14.2.0-4ubuntu2~24.04.1, binutils 2.42) compiles every target but
cannot link `bitfs-turn` with LTO: `ld` dies with signal 11, and with an unlimited stack
it reports the error the crash was hiding, `undefined reference to 'vtable for
Scattershot_BitfsDr'` from LTO-generated code in `Scattershot::RunBase`. The class's key
function is in `Scattershot_BitfsDr.cpp`, so the vtable exists; GCC 14's link-time
optimizer drops it and keeps the reference. It is not the C++23 change: the C++20 head
before it fails the same way, and GCC 13 and GCC 15.2 link both; nor is it a linker or a
partitioning question (gold, lld, `-flto=1`, `-flto-partition=none`, `-fno-devirtualize`,
`-fno-ipa-icf`, `-fno-ipa-cp-clone -fno-ipa-sra`, `-fno-inline` all fail the same way;
2026-09-14). Without LTO the same tree builds, links and passes the tests. So
`TASFW_LTO=OFF` exists, CI's ubuntu-24.04-gcc job passes it, and the LTO build on GCC is
covered by the ubuntu-26.04-gcc job (GCC 15).

### Clang with ld.bfd: ThinLTO stops on a library named twice on a link line

Since 2026-12-09 the pipeline's library, `tasfw::bitfs_pipeline`, links the dive recover's
scripts, `tasfw::scripts_scattershot_bitfs_dr`, for the sweep's lava check. `tasfw-tests`
listed the scripts before the pipeline. On a GNU link line a library has to come after
the code that uses it, so CMake named the scripts' library a second time, after the
pipeline's. CI's ubuntu-26.04-clang job (Clang 21.1.8, binutils 2.46) then failed to link
the test binary:

```
ld.bfd: error: Failed to link module tasfw-scripts/libtasfw-scripts-scattershot-bitfs-dr.a.llvm.41606.Scattershot_BitfsDr.cpp: Expected at most one ThinLTO module per bitcode file
```

LLVM's link-time optimizer gives that message when two of its inputs have the same name:
here one object of that library, taken from each of its two places on the line. The same
link line fails the same way in both containers (2026-12-09), with Clang 18.1.3 and
binutils 2.42 and with Clang 21.1.8 and binutils 2.46, and links in both when the library
is named once. MSVC, clang-cl and GCC 15 with LTO linked the same tree. Workaround: `tasfw-tests` lists `tasfw::bitfs_pipeline` first,
as `bitfs-turn` does. The order then already puts the scripts after the pipeline, and
CMake names their library once. Other libraries are still named twice on that line
(`tasfw-core`, `tasfw-resources`, `tasfw-scripts-general`), without the error. When a
library starts to link another one, list it before that one in every target that links
both.

### GCC and Clang: an unused copy of a script's metrics

`TiltTargetShot::SelectRandomInputs` copied the metrics into a local it never read,
`auto state = GetMetrics<TiltTargetShotMetrics>(GetCurrentFrame());`. While that
status held `std::vector`s no compiler said anything; the day it became `std::array`s
(2026-09-14, the metric script status change of ROADMAP 3.7) GCC 14 and 15
(`-Wunused-but-set-variable`) and Clang 18 and 21 (`-Wunused-variable`) rejected it under
`-Werror`, while MSVC at `/W3` (C4189 is a level 4 warning) and clang-cl 19.1 at `/W4` did
not report it. The line is gone; the lookup only primed the metric script's cache for a frame
nothing read there. Found in the containers before CI saw it: build every compiler.
Again 2026-10-13, a plain pointer this time: `Scattershot_BitfsScEnding::ApplyMovement`
kept `MarioState* marioState` after the change that removed its last use, and clang-cl
rejected it (`-Wunused-variable` under `/WX`) while both MSVC configurations built clean.

### GCC 13: `-Wdangling-reference` on a reference returned past a temporary

`const json& RequireObject(const json& parent, const char* key, const std::string& where)`
returns a reference into `parent`, but a call with a string literal binds a temporary
`std::string` to `where`, and GCC 13's heuristic assumes the returned reference might refer
to that temporary. The warning is in `-Wall` and there was no real bug. The fix that keeps
the function honest is to take `where` by value as a `std::string_view`, which the heuristic
does not consider; GCC 14 narrowed the check, and 13 was the CI compiler when this was
found (2026-09-13). The fix stays, and GCC 14 and 15 still fire on the same shape:
`bitfs-turn`'s `Tests.cpp` got the warning on a `const std::string&` type name looked up
in the config (2026-09-21) and takes a `std::string_view` now too.

### GCC 14: `-Wmaybe-uninitialized` in the corner's decomp copies

The corner's copies of the decomp (`tasfw-resources/src/bitfs-corner/decomp`) come in
through a system include path, so their warnings normally do not count (docs/decomp.md).
GCC 14.2 at `-O3` reported three of them anyway, as errors under `-Werror`, on the first
pull request that built them (2026-10-17); GCC 15 with LTO, Clang 18 and 21, MSVC and
clang-cl were silent. Two are the decomp's own: `act_freefall`'s `animation` and
`act_crazy_box_bounce`'s `minSpeed` are set in a `switch` over `actionArg` for the values
0 to 2, which are all the game ever passes, and for nothing else. Each now starts at its
first case's value. The third is `mtxf_mul`'s `temp`: every one of its 16 entries is
written, but `mtxf_copy` then copies the matrix as `u32` words through a cast. Reading a
float's bytes through an integer pointer is undefined in C++ (strict aliasing), and GCC 14
took those reads as reads of memory never written. The copy now goes through `f32`
pointers: the same 64-byte copy, without the undefined read. Each edit is marked
`the corner's edit` in the copy and recorded in the pin (docs/decomp.md). The `animation`
locals of `act_hold_freefall` and `act_long_jump` are set on every path and were not
reported.

### GCC 14: `-Wmaybe-uninitialized` on a `std::optional` tested and read in one condition

`std::optional<double> x = input ? input->Metric("pyraNormX") : std::nullopt;`, then
`if (x && y && *x != 0.0 && *y != 0.0)`, is valid: each read comes after its own test.
GCC 14.2 at `-O3` reported both reads as reads of an uninitialized value, an error under
`-Werror` (2026-11-24, where the ending works out its corner in `Stages.cpp`). GCC 15,
Clang 18 and 21, MSVC and clang-cl accepted it, and the same file reads another optional
inside its own `if (x)` block without the warning. The form every compiler accepts takes
the value at once, `input ? input->Metric("pyraNormX").value_or(0.0) : 0.0`, with a value
the data cannot have standing for an absent one.

### GCC 14: `-Wformat-truncation` on a `snprintf` with a width given as an argument

`std::snprintf(number, sizeof(number), "%0*zu", digits, i + 1)` into 24 bytes is valid,
and `digits` was 2 or 3. GCC 14.2 at `-O3` cannot see the width's range, so it reports
that the output "may be truncated writing between 2 and 2147483647 bytes", an error under
`-Werror` (2026-12-08, where a sweep numbers its runs in `Sweep.cpp`). MSVC and clang-cl
accepted it. The form every compiler accepts pads the number without `snprintf`:
`std::to_string(i + 1)` with the zeros inserted in front.

### Clang: `-Wdangling-gsl` on a reference into a temporary container

`const SweepRun& last = PlanSweep(q).back();` binds a reference to an element of a vector
that is gone at the end of the statement. That is a real bug, not a compiler difference:
the test read freed memory. MSVC compiled it without a word and the test passed by
chance; clang-cl 22.1 refused it under `-Werror` (2026-12-08, `test_pipeline.cpp`). Copy
the element, or keep the container in a variable of its own.

### `static` function declarations in a header

`sm64/Surface.hpp` declared the decomp's file-local helpers (`get_floor_class`, ...) as
`static` next to the public ones. A `static` declaration in a header is a separate unused
function in every translation unit that includes it and does not define it, which clang
reports (`-Wunused-function`) per translation unit. The declarations moved into
`Surface.cpp`, the only place that defines and calls them. The struct layouts in that
directory are untouched (AGENTS.md hard rule 2 is about layouts).

### `-Wunused-parameter` at `-Wextra`

The no-op default virtuals on `Script` (`RecordMetrics`, `EraseMetrics`, ...), the
generator, comparator and terminator lambdas passed to the compare helpers, and the
decomp's `get_object_vertices` all have parameters they do not use. The convention is to
leave the parameter unnamed with the name in a comment, `Type /*name*/`, never
`(void)name` or a `[[maybe_unused]]` that hides a parameter that should be used.

### `-Wtype-limits` on `uint8_t < 0`

`BinaryStateBin` checked `bitCursor < 0 || bitCursor >= nBytes * 8` on a `uint8_t`; the
first half is always false and GCC says so. The check is now only the upper bound.

### Clang 19: `-Wmissing-field-initializers` on a brace list that leaves out a member

`SolutionRecord` gained a member, `pushes`, and every brace list that built one with two
values (`SolutionRecord { diff, metrics }`) became an error under Clang 19's
`-Wmissing-field-initializers` with warnings as errors; MSVC says nothing. Clang does not
warn when the left-out member has a default member initializer, so the member carries
one, `std::optional<std::vector<int32_t>> pushes {};`, and the brace lists stay as they
are. Give a new member of an aggregate that is built by brace lists a default member
initializer.

### Clang: `-Winconsistent-missing-override`

Classes that mark some overriding functions `override` and not others warn on Clang. The
scattershot script classes in `tasfw-scripts` and the bruteforcer do this. Fix is mechanical:
mark every override.

### Clang 18 with `-march=native` on an AVX10 CPU: `-Winvalid-feature-combination`

On a CPU that reports AVX10.1, which some GitHub `ubuntu-24.04` runners do since
2026-09-21, Clang 18 expands `-march=native` to a feature set with `+avx10.1-256` and its
driver then warns that it will promote the combination to `avx10.1-512`; with `-Werror`
every translation unit fails, and only on the runs that land on such a machine. The
promotion is harmless and the warning is the driver's about its own expansion, so
`cmake/AddOptimizationFlags.cmake` passes `-Wno-invalid-feature-combination` beside
`-march=native` on Clang. The exact counts have never depended on the target (they match
on every compiler and machine with `-ffp-contract=off`, docs/performance.md), so a job that
builds AVX10 code gates the same numbers. The module keeps the detected flags in an internal
cache entry (`_arch_flags`) and skips detection while one exists, so a change to the
detection reaches an existing build directory only under a new entry name or after
`-Clean`; the entry was renamed for this change for that reason.

### MSVC: a hot accessor stops inlining when its slow path grows

`LevelStack::operator[]` is called on every bookkeeping access in `Script`. When its body
contained the growth loop (an `std::optional::emplace` and a `vector::push_back`), MSVC
19.44 with LTO stopped inlining it and every access became a call: a depth-16 `LongLoad`
went from 4.1 to 4.9 us and an empty `ExecuteAdhoc` from 262 to 295 ns, while clang-cl
inlined it regardless and showed no change. Keeping the inline body to a compare and a
pointer select, with the loop in a separate `Grow()`, restored inlining and gained 8 to 15%
over the previous code on MSVC. For anything called per frame, keep the inline body tiny and
move the rare path out; and measure on both compilers, because only one of them will tell you.

### `std::hash<std::byte>` is a different function in MSVC's STL and libstdc++

Found 2026-09-13 by the first Tier D run in CI on Linux: the deterministic search took a
different path on the `.so` than on the DLL from the very first pellet, with every game
check identical. Both of scattershot's hashes (the block table's state-bin hash and the RNG
chain behind `GetRng`/`GetTempRng`) mixed `std::hash<std::byte>` per byte, and the standard
does not say what that function is: MSVC's STL computes FNV-1a over the byte (measured:
`std::hash<std::byte>{}(std::byte{42})` is 12638128926439346813), libstdc++ returns the byte
itself. The framework now owns the function, `HashByte` in `Scattershot.hpp`, defined as the
FNV-1a step so that every Windows result stays valid; `test_scattershot_hash.cpp` pins the
values. Rule: nothing whose result must be reproducible across platforms goes through
`std::hash`, and the same goes for the iteration order of `std::unordered_*` containers and
for `std::sort` on equal keys.

### A concept-id as a requirement expression is always satisfied

```cpp
concept ScriptTerminator = requires { std::same_as<std::invoke_result_t<F, ...>, bool>; };
```

checks that the expression is *well-formed*, never that it is *true*: a requirement-body
expression is not evaluated. Such a concept rejects an `F` that cannot be called with those
arguments (the expression cannot be formed) but accepts any return type. GCC's
`-Wmissing-requires` (on by default) points at it; Clang and MSVC are silent. Every concept
in `ScriptCompareHelper.hpp` had this shape until 2026-09-13 (ROADMAP 3.10): a comparator
returning `bool` passed the constraint and failed inside the instantiation. Write the
constraint itself (`concept C = std::same_as<...>;`, what `AdhocScript` in
`ScriptStatus.hpp` always did) or a nested requirement (`requires std::same_as<...>;`).

A second form of the same mistake unpacked a tuple: `AdhocCompareScript` there and
`constructible_from_tuple` (`SharedLib.hpp` then, `Concepts.hpp` now) were `requires { std::apply(check, tuple); }`
with `check` a generic lambda carrying a `static_assert`. A requires-expression never
instantiates the lambda's body, so the assert never fired and every tuple passed; and
`std::apply`'s deduced return type makes a non-tuple argument a hard error inside
`std::tuple_size` rather than a constraint that does not hold. A concept over a tuple's
elements is a class template with a partial specialization for `std::tuple<Ts...>` whose
`value` is the real constraint. `test_script_compare.cpp` pins both forms with
static_asserts on the concepts and on the `Compare` and `CompareAdhoc` calls.

## What GCC found on first contact (2026-09-07)

`-Wmissing-requires` on every concept in `ScriptCompareHelper.hpp` (`ScriptParamsGenerator`,
`ScriptComparator`, `ScriptTerminator`, `AdhocScriptComparator`, `AdhocScriptTerminator`),
the pitfall above: the `Compare` family was effectively unconstrained and a wrong comparator
failed deep inside the instantiation instead of at the call. Muted with
`-Wno-missing-requires` in `add_optimization_flags` until the concepts were rewritten on
2026-09-13 (ROADMAP 3.10); the mute is gone and the warning is live again.
`tasfw-scripts-scattershot-bitfs-dr` never had that call, which is why the GCC job kept
annotating this warning, and why that library was built without LTO, until 2026-09-08.

## What Clang found on first contact (2026-09-07)

Warnings MSVC did not emit, all fixed under ROADMAP 1.5 on 2026-09-07 and kept here as
the record of what a second front end was worth:

- `-Wempty-body`: `if (...);` with the body on the next line, in
  `Scattershot_BitfsDrApproach.hpp` (line 528) and `Scattershot_BitfsDrRecover.hpp` (line 592).
  Both computed a rejection condition and discarded it, fixed to `return false;` then;
  both headers went with the ending stage on 2026-10-05 (ROADMAP 4.11).
- `-Wreturn-type`: the `TurnAround` lambda in `Scattershot_BitfsDr.cpp` (line 695) can fall
  off the end. MSVC reports the same as C4715.
- `-Wunused-value`: three `ModifyAdhoc(...).executed;` statements whose result is dropped.
- `-Wswitch`: unhandled enum values in phase switches (may be intentional; make it explicit
  with `default:`).
- `-Wmain`: `main` returns `false`.
- Not a warning, but seen while reading the warning sites: `TurnUphill_1f` in
  `Scattershot_BitfsDr.cpp` returns `action == ACT_FINISH_TURNING_AROUND && action == ACT_WALKING`,
  which is always false. Its siblings use `||`.

## Floating-point determinism across compilers

The framework re-implements parts of the game's physics in C++ (`PyramidUpdate`, the
downhill-angle probes, the fixed-point tilt targeting) and compares its floats with the
game DLL's. Those floats must be bit-identical, on every compiler. The rules:

- **No FMA contraction.** With an AVX2 or newer target, GCC defaults to
  `-ffp-contract=fast` and Clang to `-ffp-contract=on`, both of which fuse `a*b+c` into an
  FMA with a single rounding. MSVC does not contract under its default `/fp:precise`.
  `cmake/AddOptimizationFlags.cmake` passes `-ffp-contract=off` to GCC/Clang and
  `/fp:precise` to MSVC on every target. Do not add `-ffast-math`, `/fp:fast`, or
  `/fp:contract` anywhere.
- **The game DLL is the reference.** It was compiled by wafel's toolchain with its own FP
  settings; matching it is an empirical question. The drift test in `tasfw-tests`
  (`libsm64: PyramidUpdate reproduces the DLL's pyramid normal bit-for-bit`) runs
  `PyramidUpdate` against `LibSm64` for 240 frames and requires identical normals. It passes
  with max |diff| = 0 on both MSVC and clang-cl with the flags above; it is the test that
  catches any of this going wrong.
- x87 is not a concern on x86-64 (SSE2 is the baseline), but 32-bit builds are unsupported
  for this reason as well as the DLL's.

## CMake pitfall: unquoted variables in `if()`

`if(${CMAKE_CXX_COMPILER_ID} STREQUAL "MSVC")` expands to `if(MSVC STREQUAL "MSVC")` and
CMake dereferences the bare token `MSVC` as the variable of that name, which is `1` on MSVC.
The comparison was always false, so MSVC builds never ran the `/arch` probe and were built
without any `/arch` flag while clang-cl got `-march=native`. Fixed 2026-09-07; always write
`if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")`.

## CMake pitfall: no `{n}` in a regular expression

CMake's regular expressions have no counted repetition. `MATCHES "^[0-9a-f]{40}$"` does not
mean 40 hex digits, and it refused every real commit hash when the official build's commit
check was first written (2026-12-04). The check in
`tasfw-bruteforcers/bitfs-turnaround/CMakeLists.txt` takes the length with
`string(LENGTH)` and the characters with `^[0-9a-f]*$` instead.

## PowerShell pitfall: several `-CMakeArgs` under `-File`

`-File` hands a script its arguments as plain strings, without reading them as PowerShell.
Run from a PowerShell prompt, `powershell -File scripts\build.ps1 -CMakeArgs
'-DA=1','-DB=2','-DC=3'` gave the script one string, `-DA=1,-DB=2,-DC=3`, and CMake set `A`
to `1,-DB=2,-DC=3` (2026-12-04, building the official preset with a commit and a branch).
Several arguments go through `-Command` instead:
`powershell -ExecutionPolicy Bypass -Command "& scripts\build.ps1 -CMakeArgs '-DA=1','-DB=2'"`.
One argument works either way.

## Toolchain notes

- OpenMP: MSVC provides the 2.0 runtime via `-openmp`; clang-cl uses `-Xclang -fopenmp`
  (OpenMP 5.1) and links `libomp`. Both are found by CMake's `FindOpenMP`. Behavioral
  differences between the two runtimes (scheduling, barrier cost) are a Tier D concern.
- LTO: MSVC `/GL` + `/LTCG`; clang-cl `-flto=thin` with `lld-link`; GCC `-flto=auto`. All are
  enabled by `cmake/AddOptimizationFlags.cmake` through CMake's IPO support; `-DTASFW_LTO=OFF`
  turns it off for a toolchain whose LTO is broken (GCC 14, below).
- `-march=native` is accepted by clang-cl and detected as such; MSVC gets an `/arch` flag
  from a configure-time probe. Clang builds add `-Wno-invalid-feature-combination` beside it
  (the AVX10 pitfall below). `TASFW_ARCH_FLAGS` replaces what is detected with the flags it
  names, in the compiler's own form: the official build's preset, `msvc-official`, sets
  `/arch:AVX2`, so that its binary does not depend on the machine that built it (README.md,
  "The official build").
- `__rdtsc` comes from `<intrin.h>` on MSVC and `<x86intrin.h>` elsewhere (`ResourceWork.hpp`).
