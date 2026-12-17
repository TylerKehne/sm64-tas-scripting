# TASing with the framework

How to make a TAS with this framework: which tool to reach for, how a goal turns into a
script and a run, how a result is checked, and which of the hard rules bite on the way.
Written for an agent or a person who writes scripts and runs them (AGENTS.md, "Who it is
for"): comfortable with code, not necessarily with C++, and not expected to know the
framework's internals. ARCHITECTURE.md explains how the pieces work; this page says how to
use them. The status of the guidelines is ROADMAP 3.17.

## The rules

The maintainer's rules for TASing with the framework (2026-09-15):

- **Use the framework's methods and idioms for TASing; do not hack around it.** Frames
  advance through `AdvanceFrameWrite` and `Apply`, game memory is read through
  `ReadState`, saves and loads are the framework's, results leave a script through its
  `CustomStatus`. A direct write into game memory, a file edited by hand, a result
  smuggled out through a member, each defeats what the framework guarantees (replay,
  reverts, determinism) and is how the search silently corrupts itself.
- **If something you want to do seems impossible, bring it up.** It may be possible with
  some direction, or it may be a gap the framework should close (hard rule 10 makes that
  a design discussion, not a workaround). Do not conclude "the framework cannot" and route
  around it.
- **Use the existing scripts as a guideline, not a constraint.** They show the idioms and
  they work, but they were written at different times and some of their patterns are
  worse than what the framework now offers. There may be better ways within the
  framework; experiment.
- **The compare family may help even though it is not used much.** `Compare`,
  `ModifyCompare`, their `Dynamic` variants and the ad-hoc forms run a candidate over a
  parameter sequence and keep the best; most of the sweeps in the existing scripts are
  hand-rolled loops that could be one of these.
- **Make the TAS as fast as possible and the script efficient.** Use the framework, the
  game's mechanics from the decompilation, and general algorithmic knowledge for both:
  the fewest frames in the movie, and the fewest frame advances, saves and loads per
  useful frame of output (docs/performance.md). The two trade off, and it is not always
  possible to improve one without hurting the other; which matters more depends on the
  context. Usually, in a TASing context, saving movie frames matters more; for the
  squish-cancel brute forcer, overall performance matters more (the maintainer,
  2026-09-16). Say which one a change serves.
- **Ad-hoc scripts for simple or one-off tasks, script classes for heavy or modular ones**
  that other scripts may want to use (AGENTS.md, "Conventions").
- **No A press after the BitFS entry.** The setup is for an A-button-challenge run (the
  maintainer, 2026-09-21). The airborne moves a BitFS script may use are the dive (B while
  walking at 29 or more with the stick past 48; airborne for about ten frames) and the
  rollout (B in the dive slide; it rests where it lands).
- **Metrics are a powerful feature.** A metric script makes state about the game
  available at any frame, computed once and cached: derived quantities, so a decision
  that rests on more than a raw memory variable is made in one place and the script that
  decides stays small, fast and organized; and raw variables too, when a script wants to
  look at them in the past without rewinding. Looking into the future can be worth it as
  well (the maintainer, 2026-09-16).

## Which tool to reach for

| You want to | Reach for |
|---|---|
| Try a sequence of inputs and keep it only if it worked | `ModifyAdhoc([&] { ...; return ok; })`, checked through `.executed` |
| Look at what would happen without keeping it | `ExecuteAdhoc` (the diff comes back in the status), or `TestAdhoc` (it does not) |
| A move other scripts will reuse, or one with its own validity and result | A script class: `class X : public Script<Sm64Resource>` with `validation`, `execution`, `assertion` and a `CustomScriptStatus` |
| Run a child script and keep its frames | `Modify<X>(args...)`; to look first and decide later, `Execute<X>` then `Apply(status.m64Diff)`; for a query that advances nothing, `Test<X>` |
| Find the best of a parameter sequence | The compare family: `ModifyCompareAdhoc<TStatus, std::tuple<Ts...>>(generator, candidate, comparator[, terminator])`, and `Dynamic...` when the candidates are "one more frame of the same thing" |
| State about the game at another frame: a raw variable in the past without a rewind, or a derived quantity (phase, oscillation count, distance to a target) | A metric script, read with `GetMetrics(frame)` |
| What the game would compute one frame on, without committing to it | A child script that advances the frame and is reverted with it (`Test<GetMinimumDownhillWalkingAngle>`), on the resource the script runs on; the corner resource makes the frame cheap (see "Simulating the part of the game that matters") |
| Explore a large input space, or find a near-optimal route | A scattershot search, a proven route finder for SM64 in general: a metric script, a `ScattershotThread` subclass and a solution type, run as a stage of `bitfs-turn` |
| What a stick does on a frame of Mario's air over the tilting pyramid, for many sticks at once, with no frame played | `BitfsScEndingMetrics::AirStep`: the game's own arithmetic for the dive from a walk, the slide's press into the rollout, their air frames, and a fall's frames with B as the dive in the air, with the pyramid's tilt, its carry, its top as the game loads it and its sides, which are ceilings over a Mario under the top, exact to the float (`bitfs-turn --test` plays 321 sticks at ten frames of the example movies' dive recovers against it, and at the six frames of the southwest example's fall, and plays it beside the game on every frame of the falls three of its searches find, falls that hover, falls that dive and a run off's falls, each frame under the fall's own stick and again under 32 others, sixteen directions at a full and a half stick). The game carries Mario with the tilt only when he was the pyramid's platform on the frame before as well, so `AirStep::Pyramid::Of(object)` reads that flag from the game; a pyramid made from a normal alone takes him to have been on it. The game does not let a falling Mario move in under the pyramid's edge: a quarter step to a place under a side face is not taken, and the fall loses its speed; the model has that rule since 2026-11-30, and the game's squish test with it (`AirStep::Pyramid::Squishes`). The ending's `RecoverFrame` holds each of 33 sticks to the end of the flight in it and writes one; a move that needs a walk or a wall still plays the frame |
| Every fall a state in the air has that ends in a catch, with no frame played | `BitfsScEndingMetrics::FallSearch`: every stick of a grid on every frame in the air model, one state kept for each cell of place, speed and height, and a state dropped as soon as no catch can come of it (most are refused before any stick). Asked to, it plays every stick with B as well, the dive in the air, on any one frame of the fall, so the dive's frame is searched with the sticks. The same state on the same sticks has the same catches however often it is asked about, so the ending's metric script searches a departure once for the pellets that begin on it (`fallNext`, `SearchFall`). The ending's `FALL_TO_CATCH` move draws one of the catches, first whether the fall dives and on which frame, then evenly over where along the squish edge they are and how fast, and plays its sticks (ROADMAP 4.27) |
| Choose frames on the ground whose worth only shows frames later in the air | Play each candidate in the game and revert it, then ask the fall's search whether a catch can come of where it ends. The ending's `RUN_OFF` move does this for the run off along the edge: 18 leaves played, those that end in the same state counted once, and the first in a drawn order whose fall has a catch is kept. The question is asked with the fall's whole search. The metric script makes it on the leave's departure and stores it in that frame's status, where this move reads it, and where the fall's move reads it next and searches nothing. The ending's `LEAVE_ALONG` move asks the same of the one leave it draws. Expect most calls to find nothing, and draw the move accordingly: a failed move ends the pellet (ROADMAP 4.34) |
| Put Mario at rest at a float-precise position | `BitFsAreFixer`'s way (ROADMAP 4.8): a dive recover, the rollout's air frames steered and resting where it lands; the last air frames' sticks measured one frame at a time from the game, combined with the forward speed each leaves behind and the fraction of the landing frame's velocity that reaches the floor, and the combination predicted nearest the target played out; a set value is accepted only when its steps round back exactly over the range the oscillations tilt through (`StepsReversibly`), and a target the arithmetic cannot hold is refused by validation before any frame (`LeastError`); the rest sets one axis, and the turn out of a run from it the other, at in turn, since the settle reaches only about one float position in ten |
| Change one place of a movie's route and keep the rest | `BitFsStartTrackPlatform`'s way (ROADMAP 4.28): the new part searched up to a state the old route passes through with a facing the game cannot change after it (a slide kick's start), then the old movie's buttons a fixed number of frames later and, on each frame, the stick that keeps Mario on the old movie's Mario: the old stick as it is on a slide, steered in a walk and in the air |
| Run a script on the game | A stage type in `Stages.cpp` (run by `bitfs-turn --stage`), a doctest case under `libsm64:`, a tool, or a new folder with its own `main.cpp` (see "Running a script") |
| Look at the game rather than play it | `VerifyLayout`, `LevelTransitions`, `MarioTrace`, `PyramidTrace` through `dllcheck`; `--objects`, `--trace`, `--pyramid`, `--levels` (docs/libsm64.md) |

## The anatomy of a script

A script is one class. `<tasfw/Script.hpp>` is the framework include (it pulls in the
root and the builders itself; never include `TopLevelScript.hpp` or
`TopLevelScriptBuilder.hpp` directly, they refuse), plus the resource's header
(`<Sm64Resource.hpp>`: the SM64 game as a script sees it, run on the DLL or on the BitFS
corner) and the decomp headers it dereferences (`<sm64/Sm64.hpp>` for
`MarioState` and the `ACT_*` constants, `<sm64/Camera.hpp>`, `<sm64/ObjectFields.hpp>` for
the `o*` object fields, `<sm64/Trig.hpp>` for `sins`, `coss`, `atan2s` and the tables).

The shape, modelled on `BrakeToIdle` (tasfw-scripts/inc/General.hpp, the committed
primitive to copy):

```cpp
#include <tasfw/Script.hpp>
#include <Sm64Resource.hpp>
#include <sm64/Sm64.hpp>
#include <sm64/Camera.hpp>

// Walk toward a yaw for a number of frames. Illustrative: the same shape as BrakeToIdle.
class WalkTowardYaw : public Script<Sm64Resource>
{
public:
	class CustomScriptStatus
	{
	public:
		float finalSpeed = 0;
	};
	CustomScriptStatus CustomStatus = CustomScriptStatus();

	WalkTowardYaw(int16_t yaw, int frames) : _yaw(yaw), _frames(frames) {}

	bool validation()
	{
		MarioState* marioState = (MarioState*)(ReadState("gMarioStates"));
		return marioState->action == ACT_IDLE || marioState->action == ACT_WALKING;
	}

	bool execution()
	{
		MarioState* marioState = (MarioState*)(ReadState("gMarioStates"));
		Camera* camera = *(Camera**)(ReadState("gCamera"));
		for (int i = 0; i < _frames; i++)
		{
			auto stick = Inputs::GetClosestInputByYawHau(_yaw, 32, camera->yaw);
			AdvanceFrameWrite(Inputs(0, stick.first, stick.second));
			if (marioState->action != ACT_WALKING)
				return false;
		}
		CustomStatus.finalSpeed = marioState->forwardVel;
		return true;
	}

	bool assertion()
	{
		return !IsDiffEmpty() && CustomStatus.finalSpeed > 0;
	}

private:
	int16_t _yaw;
	int _frames;
};
```

**The lifecycle** (hard rule 4). `validation()` says whether the script applies to the
state it was started in; `execution()` produces the input diff; `assertion()` says whether
the result is the one wanted. Validation and assertion run in a sandbox the framework
reverts, so they may advance frames or load to look around, and nothing they do persists;
execution is the only phase whose diff can persist, and only if all three returned true.
A parent reads the outcome from the returned `ScriptStatus<X>`: `validated`, `executed`,
`asserted`, the `m64Diff`, the counts `nFrameAdvances`, `nSaves`, `nLoads`, and the
script's own `CustomScriptStatus` fields, flattened into the same object
(`status.finalSpeed`). Check `asserted`; `executed` alone says the body ran, not that it
succeeded. Fields written during `validation()` reach the parent even when validation
fails (`BitFsScApproach_AttemptDr` uses that to say why).

**Results leave through `CustomStatus`**, never through a member the parent reads or a
global. Keep it plain data with defaults; it is moved into the returned status. Keep it
small in a metric script: it is stored once per frame, and a `std::vector` in it is an
allocation per frame (hard rule 8).

**Reading the game.** `ReadState("symbol")` returns the address of a DLL export, the one way
a script sees memory (hard rule 9); cast it to the copied decomp type. The pointer stays
valid across frame advances and loads, so resolve it once at the top of `execution()` and
read through it as the game moves. Two names look alike and are not: `gMarioStates` is the
array (`MarioState*`), `gMarioState` a pointer variable (`MarioState**`, so `*(MarioState**)`).
`gCamera` and `gMarioObject` are pointer variables too; `gObjectPool` is the array of 240
`Object`s. An unknown name throws; a symbol a build may not export is probed with a
`try`/`catch` (`MarioTrace.cpp`), and `python scripts\dll_symbols.py <dll> -` lists what a DLL
exports. Objects a script addresses by pool slot (the pyramid at `gObjectPool[84]`, the
track platform at 85) are declared with their behavior and home in `BitFsObjects.hpp` and
verified by `VerifyLayout` before the pipeline's first stage; a new hardcoded slot goes
into that list (AGENTS.md, "Known problems"). Writing through a `ReadState` pointer is a
hack, forbidden (hard rule 1; `TryHackedWalkOutOfBounds` is the anti-pattern that remains
in the tree, and it is dead code).

**Writing inputs.** `Inputs(buttons, stick_x, stick_y)`; buttons are the `Buttons` bits
(`A`, `B`, `Z`, `START`, `C_UP`, ...), combined with `|`. The stick is quantised and
camera-relative, so aim it through the helpers: `Inputs::GetClosestInputByYawHau(yaw, mag,
cameraYaw[, bias])` for the nearest input whose intended yaw matches to the HAU (an angle
unit of 16), `GetClosestInputByYawExact` for an exact yaw, and
`GetIntendedYawMagFromInput(stickX, stickY, cameraYaw)` to read back what the game will see.
Both lookups settle on one ray of raw sticks (the first yaw, or the first HAU, with any
stick: a HAU is 0.09 degrees and holds one ray at most) and take the nearest magnitude on
that ray, which may be its only one, so a magnitude asked for is not a magnitude got:
straight back from the ARE fixer's dive, every magnitude gave the full stick. A script
that steers by a stick's effect (forward and sideways shares of the air movement) picks
the stick whose effect is nearest among all distinct sticks, as `BitFsAreFixer::Stick`
does from a yaw-sorted table of them (2026-10-05).
When an input must satisfy a constraint on what the game reads, round-trip it: draw, convert
to a stick, convert back, and keep only if the read-back value satisfies the constraint.
`nextafter(0.0f, 1.0f)` is the smallest non-zero magnitude (`BrakeToIdle`), which only a
camera cardinal's ray has (`Scattershot_BitfsScEnding::Quickturn`).

**The cursor.** The state at frame *f* is what inputs 0 to *f - 1* produced, and the cursor
is the frame whose inputs come next. `AdvanceFrameWrite(inputs)` writes them into the
script's diff and advances; `AdvanceFrameRead()` advances with the inputs already there
(the parent's, an ancestor's, the movie's, else neutral); `Apply(diff)` loads the diff's
first frame and plays it at the diff's own frame numbers (re-base it first if it came from
another frame, as `SpliceMovie` does); `GetInputs(frame)` reads the resolved inputs;
`GetCurrentFrame()` is the cursor; `ExportM64(path)` writes the source movie up to the cursor
with the diff applied, for the game the movie's header names.

**Saves and loads are automatic.** The framework creates savestates during replays when its
cost model says a save beats the frames it skips, and reverts children with them; a script
never sees a slot. The calls a script does make: `Load(frame)` to jump between candidates
(`BitFsPyramidOscillation_Iteration` loads each start frame it tries), `Rollback(GetCurrentFrame()
- 1)` to un-write the last frame (the double-turnaround workaround in
`BitFsPyramidOscillation_TurnAroundAndRunDownhill`), and `LongLoad(frame)` for a root's first
seek to its start frame (a long replay, uncached, with a save at the end). `Save`,
`OptionalSave`, `RollForward` and `Restore` are escape hatches for cases the automatic
management does not cover, and a script that uses one is worth a second look. The cost
model is on in normal use and is meant to be sound in general, so a script saves by hand
only where it is sure to beat the cost model's own saves, judged with the cost model on
(the maintainer, 2026-12-08). A script can be sure of that where it knows that several
sandboxes will come back to the frame it is on. The cost model cannot know that: it
judges by the replays it has seen, and saves on a stretch only from its second replay
on. The ending's probe and the probe that lists a squish cancel's bully pushes
(`BitfsScEndingPushes`) save the clean frame before their write (AGENTS.md, hard rule 1).
The replay check on the game saves at each point where its solutions part: with the cost
model's saves alone it took 19 to 35% longer on the game (ROADMAP 4.23, "Why the walk
saves by hand"). A load to a frame before the script's initial frame throws.
A script that reaches for `Load` or `Rollback` to undo its own trial is reaching for the
wrong thing (the maintainer, 2026-09-21): an ad-hoc body that returns false is reverted to
where it began, so a search keeps its cursor where the plan starts, tries each variant in
an `ExecuteAdhoc`, `TestAdhoc` or compare call, and applies the one to keep once
(`BitFsAreFixer` is the model: its cursor moves only by the plays it keeps, the landing's
and the turn's).

**Child scripts.** `Modify<X>(args...)` runs `X` and keeps its diff if it asserted, and the
cursor ends after the diff's last frame (by design: the common case is to keep going;
ROADMAP 3.1). `Execute<X>` runs it and reverts, returning the diff in the status for the
parent to `Apply` later or not (`BitFsPyramidOscillation` tries a whole oscillation this
way, then the same one with braking, and applies the faster). `Test<X>` is `Execute` with
the diff dropped from the status, the call for a query script: `GetMinimumDownhillWalkingAngle`
advances no frames at all and is only ever `Test`ed. A child that fails validation or
assertion costs its frame advances and changes nothing.

**Ad-hoc scripts.** `ModifyAdhoc([&] { ...; return ok; })` is the unit of "try these frames
and keep them if it worked": the lambda's writes persist if it returns true and are
reverted if it returns false, and `.executed` on the result says which. `ExecuteAdhoc`
reverts either way and returns the diff; `TestAdhoc` reverts and drops it. Each has a
second form, `ExecuteAdhoc<TStatus>([&](TStatus* status) { ...; return ok; })`, that carries
a status object out. Every move helper in the scattershot searches is a `ModifyAdhoc`, and
the one `ExecuteAdhoc` in the tree is a metric script looking fifty frames ahead
(`BitfsDrMetrics::CalculateOscillations`): the frames must not survive, so it is the right
call. Ad-hoc bodies capture what they need; when the logic needs a validity check of its
own, a result type or a second caller, it has outgrown a lambda and becomes a class.

**The compare family** runs a candidate over a parameter sequence and keeps the best
(`Script.compare.hpp`; the roles are concepts in `ScriptCompareHelper.hpp`, so a callable of
the wrong shape leaves no viable overload at the call site rather than an error inside).
The ad-hoc form the scripts use:

```cpp
auto result = ModifyCompareAdhoc<AttemptDrStatus, std::tuple<int8_t, int8_t>>(
	[&](auto iteration, auto& params)               // generator: fill params, false when done
	{
		if (iteration >= 33) return false;
		int16_t yaw = int16_t(marioState->faceAngle[1] + 512 * iteration * rotation);
		params = std::tuple(Inputs::GetClosestInputByYawHau(yaw, 32, camera->yaw));
		return true;
	},
	[&](auto status, int8_t stick_x, int8_t stick_y) // candidate: the tuple arrives unpacked
	{
		AdvanceFrameWrite(Inputs(0, stick_x, stick_y));
		status->relHeight = marioState->pos[1] - marioState->floorHeight;
		return true;
	},
	[&](auto incumbent, auto challenger)             // comparator: return the one to keep
	{
		return challenger->relHeight < incumbent->relHeight ? challenger : incumbent;
	},
	[&](auto candidate) { return candidate->landed; }); // terminator (optional): stop here
```

The generator fills a `std::tuple` per iteration and the candidate receives its elements as
arguments, so a generator that computes the stick pair hands the candidate `stick_x,
stick_y` (`BitFsScApproach_AttemptDr.cpp`). The status type is a small class of plain fields
(`AttemptDrStatus` there), `StatusField<X>` when the result is a child script's whole status
(`ModifyCompareAdhoc<StatusField<X>, ...>` with `status->status = Modify<X>(...)` in the
candidate), or `std::tuple<>` when only `.executed` matters. The container forms take a
container of tuples instead of a generator; the `Compare<X>` forms construct a script `X`
from each tuple instead of calling a lambda. Semantics: `Compare...` has `Execute`'s (nothing
persists, the winner's diff comes back in the status), `ModifyCompare...` applies the winner
(and avoids re-running it when it was the last candidate). The terminator is asked about
each candidate before the comparator, so a terminating candidate wins without comparison.
`Dynamic...` variants take a mutator, an ad-hoc lambda run through `ModifyAdhoc` between
candidates, for sequences like "turn around after *k* more frames of running"
(`BitFsPyramidOscillation_TurnThenRunDownhill_AtAngle`: the mutator writes one more frame);
their result is an `AdhocSubstatus`: the winner's status under `.substatus`, the mutations
that led to it as `nMutations`, and only those mutations persist. A comparator may set a captured
flag the generator reads to stop early; the scripts do, and it is clearer than a terminator
when the stop condition is about the pair.

**Metric scripts.** A metric script is a `Script` whose `CustomScriptStatus` describes the
game at one frame; the root records it after every frame advance and load, and
`GetMetrics(frame)` answers for any frame, past or future, by running it there in a reverted
sandbox and caching (ARCHITECTURE.md, "Top-level scripts, builders and metric scripts").
Writing one (`BitfsDrMetrics` is the model):

- Its status is the state at a frame: an `initialized` flag first, then the raw values it
  reads (position, action, speed, the pyramid normal) and what it derives (phase, crossing
  count, distance to a target). Its `execution()` reads the game, then reads its own
  previous frame with `GetMetrics(currentFrame - 1)` and carries running quantities forward
  (a phase state machine, an oscillation count): the recursion is linear because of the
  cache. It may advance frames to look ahead, inside `ExecuteAdhoc`; that multiplies the
  cost of every frame it is evaluated on, so look ahead only when the answer is used.
  `validation()` gates on the frames it applies to; `assertion()` says the state is valid,
  and a frame whose metric script does not assert stores a default-constructed state that
  is never recomputed, which is what the `initialized` flag detects.
- It is named once. A root or a scattershot stage names it as the second template argument
  (`TopLevelScript<Sm64Resource, BitfsDrMetrics>`, `ScattershotThread<..., Sm64Resource, BitfsDrMetrics,
  ...>`) and inherits `MetricScript` from it; a child script that reads metrics declares
  `using MetricScript = BitfsDrMetrics;` once; a metric script names nothing and reads its
  own state. `GetMetrics(frame)` then names nothing at the call; `GetMetrics<T>(frame)` asks
  about a named one, and throws if the root's is another type.
- Its constructor arguments come from the builder, `.ConfigureMetricScript(args...)`, and it
  needs a default constructor too.
- `GetMetrics` returns a reference into the root's table. A write at or before that frame
  (`AdvanceFrameWrite`, `Apply`, `Rollback`) invalidates it, so copy it (`auto state =
  GetMetrics(frame);`) when it has to outlive one, and bind a reference only to read at once.

Two uses beyond derived quantities (the maintainer, 2026-09-16): a raw variable at a past
frame, read from the metric instead of by rewinding (every committed metric status carries
Mario's position, action and speed for that reason), and a look into the future, worth it
when the decision is worth the sandboxed run to that frame. Everything a search's state
bin, validation, fitness and solution test need about the game is read from the metric
script; that is what lets a bin describe progress no single frame shows and a fitness use
a look-ahead computed once.

A result that is costly to work out and that several pellets of a search need, such as a
search of the frames ahead, belongs in the metric script as well (the maintainer,
2026-12-06). It never goes into a member of the stage's script: a script keeps nothing
from one pellet to the next, even where that would change no answer (hard rule 3). The
framework keeps the metrics of a block's frames for every pellet of a shot. So a result
stored in such a frame's status is worked out once for all the pellets that begin there.
Two things to know when writing one:

- Work it out under a condition. The root runs the metric script after every frame a
  script advances, the frames of a move's trials among them. A costly result with no
  condition is worked out far more often than it is read. Choose the frames on which a
  move will read it, and leave it empty on every other frame.
- The table shares a frame among pellets only when the frame is the block's or one before
  it. A frame that a pellet makes itself is worked out in that pellet, also when another
  pellet of the same shot makes the very same frame.

The ending's falls are the example. `BitfsScEndingMetrics` searches them only on a
departure that the fall is the next move from (`fallNext`), and the stage's moves read
them from that frame's status (ROADMAP 4.27, "The dive in the fall, built").

**Simulating the part of the game that matters.** It is often worth simulating the subset
of the game's state machine that the task depends on: a new resource with that behavior,
and scripts run on it, to save on performance and to run scripts that jump around in time
more than the game allows cheaply (the maintainer, 2026-09-16). A resource is a class
deriving `Resource<TState>` over its own state type with `save`, `load`, `advance`,
`setInputs`, `addr`, `getStateSize` and `getCurrentFrame` (`MockResource` in tasfw-testing
is the smallest one; a skeleton generator is a Phase 5 item, ROADMAP.md); a save or a load
of a small state is cheap where the game's costs microseconds (a frame advance tens of
them, a rewind generally more; docs/performance.md, "What costs what"). `BitfsCorner` is
the example (ROADMAP 4.13): the pyramid corner of BitFS from the decomp's own text, on the
same structs and symbols as the game, so a script runs on it unchanged and a stage picks it
in `config.json` (README.md, "Configuration"); the pipeline replays every solution it finds
on the game before it counts. A script that wants what the game would compute one frame on
asks the resource it runs on, as a child script reverted with its frame:

```cpp
auto angles = Test<GetMinimumDownhillWalkingAngle>(roughTargetAngle, marioState->faceAngle[1]);
if (angles.validated) ... angles.angleFacing ...
```

On the corner that frame costs about 2 us; on the game, a frame and the sandbox's revert.
Until 2026-10-12 the same question was asked of `PyramidUpdate`, a stand-in resource with the
pyramid's tilt rewritten on its own state type, imported per call through
`ExportSave<PyramidUpdateMem>`, with a second rewrite in `tasfw-core/src/decomp`; both are
gone, the corner being the one home of the game's physics, held exact by the parity
harness (`test_libsm64_parity.cpp`). A new resource of that kind needs the same kind of
check before a search trusts it, and docs/decomp.md records what each copied file came from.

**Where the mechanics come from.** The decompilation is the reference for what the game
does: actions and their transitions, speed thresholds (a turnaround needs 16 speed), the
0.01 tilt increment, the 16-unit HAU quantisation of yaw, how the stick maps to intended yaw
and magnitude. The copied headers under `tasfw-core/inc/sm64/` are the vocabulary (the
struct fields, `ACT_*`, the trig tables); docs/decomp.md says which upstream revision each
came from. To see what the game is doing at a frame, use the scripts that look at it:
`dllcheck <dll> <m64> <frame> --trace [frames]` prints Mario, the camera and what a movie
carries between levels; `--objects` lists every active object with behavior, position and
home; `--levels` lists the frames a movie changes level, which is how a start frame is
found (docs/libsm64.md, "Checking a DLL"). The committed movies and their known states are
in AGENTS.md ("Repo map", `movies/`): the JP movie's frame 3330 (idle on the pyramid) is
where the libsm64 tests, the DLL benchmarks and the Tier D tilt-target workloads start.
The pipeline starts from the run before the movie's own dive onto the platform: frame
3279 of the track movie, which `config.json` names (its B press is at 3287), and frame
3250 of the JP movie it was made from.

## From a goal to a script and a run

1. **State the goal as a predicate and a cost.** What must be true of the game state at
   the end (an action, a position box, a normal within a window, a phase reached), read
   through `ReadState` or a metric; and what "better" means (fewer frames, more speed, a
   smaller error). The predicate becomes an `assertion()` or `IsSolution()`, the cost a
   comparator or `GetStateFitness()`.
2. **Decompose.** The primitive moves (one frame of a stick, a turnaround, a dive, a brake)
   are ad-hoc lambdas or small script classes; the composite that sequences and searches
   over them is a script class with the parameters it sweeps as constructor arguments and
   a compare call inside; anything derived about the game that more than one decision
   reads is a metric script. `BitFsPyramidOscillation` is the model of a deep composite: five levels,
   each a search over one parameter (start frame, turn angle coarse then fine, extra run
   frames), the innermost running downhill one frame at a time, the parameters threaded
   through one DTO. When the space is too large to sweep, or the goal is a route through
   it rather than one parameter, it is a scattershot search.
3. **Pick the start.** A frame of a committed movie (`dllcheck --levels` and `--trace` to
   find and inspect it), or a previous stage's solutions (`"input"` in `config.json`).
4. **Write it where it belongs.** Reusable scripts go in `tasfw-scripts/inc` with their
   definitions in `tasfw-scripts/src/<group>/` and the file added to the group's static
   library in `tasfw-scripts/CMakeLists.txt` (`tasfw-scripts-general` for primitives; a
   scattershot search links `tasfw-scattershot` too). A script only one stage uses can live
   in the stage's header under `tasfw-bruteforcers/bitfs-turnaround/src/`
   (`TiltTargetShot.hpp`, `ExportSolutions.hpp`). Match the file's
   formatting (AGENTS.md, "Conventions").
5. **Run it** (below), then **check it** (next section).

### Running a script

A script runs from a root: a `TopLevelScript<TResource[, TMetricScript]>` started through
`TopLevelScriptBuilder<Root>::Build(m64)` with one of `.Run(args...)` (a default-constructed
resource), `.ConfigureResource(LibSm64Config{...}).Run(...)` (the resource built from a
config: DLL path, country code, save mode), `.ImportResource(&resource).Run(...)` (a resource
the caller owns, reset to its start save on entry, how every tool, test and stage does it),
or `.ImportSave(ExportSave<...>(...)).Run(...)` (from another script's state); with
`.ConfigureMetricScript(args...)` before `Run` when the root names a metric script. The
root's `execution()` seeks with `LongLoad(startFrame)` and runs the script under test as a
child, and its results come back in the returned status, or through a reference the root's
constructor took (the tests do that for large results).

There is no general-purpose script runner. The ways to run a new script on the game:

- **As a stage of `bitfs-turn`**, for anything that is or feeds the pipeline. A stage type
  is one function `SolutionSet Run(StageContext&)` in `Stages.cpp` plus a row in
  `g_stageTypes` (name, description for `--list`, function); it reads its arguments from
  the stage's `args` with `ArgNumber`, `ArgBool`, `ArgString` after `RejectUnknownKeys`
  (and `ArgNumberOrTopLevel` for a number the config states once at its top level, such
  as the target normal: the stage's own value when its `args` have one, else the top
  level's),
  builds its run on `context.resources` (one `LibSm64` per thread, already constructed),
  and returns solutions as diffs plus named metrics (`ToSet`, with a `Metrics(...)`
  overload per solution type so a search's numbers reach the JSON and the next stage's
  `"input:<metric>"` and `"select"`). A plain script stage (`pyramid-osc-approach`) runs a
  root on `context.resources[0]` and returns its diff as one solution. Then a stage entry
  in `config.json` (`name`, `type`, `startFrame`, `input`, `args`, `scattershot` overrides,
  `select`; README.md, "Configuration"), `scripts\build.ps1 -Config Release`, and
  `bitfs-turn --stage <name>`, which reads its input from the file the input stage wrote
  last time (`--start <name>` runs from it on instead). `--list` shows the types, `--dry-run` checks the paths, the DLL and the layout
  without searching. A run without arguments runs every stage, for hours.
- **As a test**, for a script's logic and invariants: on `MockResource` when the game is not
  the point (`script_fixtures.hpp`: `RunRoot(resource, m64, [&](auto& s) { ... })` gives a
  root whose body is the lambda, `resource.checksum()` says whether two states are the same
  inputs applied in the same order, `resource.work` holds exact counts), and on the DLL
  under the `libsm64: ` prefix with `* doctest::skip(!HaveDll())` and `DllConfig(mode)`,
  `TestFrame()`, `Env("TASFW_M64")` from `libsm64_env.hpp` when it is
  (`test_libsm64_pyramid.cpp` is the end-to-end model: build the resource, load the movie,
  `ImportResource`, run, assert on the results). `scripts\test.ps1 -Config Release -Filter
  'libsm64*'` runs the group. A check of a pipeline stage on the game belongs in
  `bitfs-turn`'s own optional tests instead (`bitfs-turn --test`, `Tests.cpp`: doctest cases
  that load the config, build one resource on its first DLL with the cost model off and run
  the stage through `RunStage`), which neither CI nor the framework's suite runs (the
  maintainer, 2026-09-21).
- **As a benchmark**, when the script is a hot path or a fixed workload worth gating
  (docs/performance.md, "Tier C": `bench_framework.cpp` is the model, with the cost model
  off so counts are exact).
- **As a tool**, when it looks at the game rather than plays it (`dllcheck`, `m64splice`),
  or makes one movie out of another (`trackstart`).
- **As its own executable**, to test an idea: a new folder beside
  `tasfw-bruteforcers/bitfs-turnaround` with its own `main.cpp` and CMake target, added to
  `tasfw-bruteforcers/CMakeLists.txt` with one `add_subdirectory` line and linking the script
  libraries it needs (the maintainer, 2026-09-16). `bitfs-turnaround/CMakeLists.txt` is the
  model; its paths come from a config file, never from source (hard rule 5).

A script never carries a `main` of its own; the executable that runs it is a separate
target, so the script stays reusable.

### A scattershot search

Scattershot is not only for spaces too large to sweep: it is a proven algorithm, good at
finding near-optimal routes in SM64 in general (the maintainer, 2026-09-16; ARCHITECTURE.md,
"Scattershot"), so it is a fair first choice for a route, not a last resort. A search is
three types and a stage (ARCHITECTURE.md for the vocabulary):

1. **The metric script**, as above, with the fields the bin, validation, fitness and solution
   test read.
2. **The thread**, `class X : public ScattershotThread<BinaryStateBin<16>, Sm64Resource, XMetrics,
   XSolution>`, whose constructor takes the `Scattershot&` first and its own parameters
   after (they arrive from `.Run<X>(args...)`), and which implements:
   - `SelectMovementOptions()`: one weighted draw per decision from a braced list,
     `AddRandomMovementOption({{BasicMoves::MAX_MAGNITUDE, 4}, {BasicMoves::RANDOM_MAGNITUDE, 1}})`
     for the framework's three input groups (magnitude, yaw, buttons, which `RandomInputs`
     reads) and the same call over the search's own `public enum class CustomMoves`, a
     magic name like `CustomScriptStatus`; weights may depend on state and on
     `GetMetrics(GetCurrentFrame()).phase`, so a phase offers the moves that make sense in it.
   - `ApplyMovement()`: `if (CheckMovementOptions(CustomMoves::PBD)) return Pbd();` down the
     options, each move a `ModifyAdhoc` returning whether it applied, and the fall-through
     one frame of `RandomInputs({{Buttons::B, 1}, {Buttons::A, 0}})`. Its only randomness is
     `GetTempRng()` (hard rule 3: a block is reproduced by replaying this from its seed).
   - `GetStateBin()`: pack what distinguishes states worth exploring separately into the
     bits, `AddValueBits` for small integers (an action mapped to a few bits, a phase, a
     crossing count), `AddRegionBitsByRegionSize` and `AddRegionBitsByNRegions` for
     quantised floats (position, yaw, the normal), the `bitCursor` threaded through every
     call; an out-of-range value throws, which the search treats as an invalid state.
     Resolution is the search's central tuning: too fine and the block table explodes
     (`MaxBlocks` is a hard cap), too coarse and it cannot tell progress apart. The
     committed searches switch layout by phase, finer where it matters.
   - `ValidateState()`: reject what the search must never keep (off the platform, a wrong
     action, a metric gone backwards), and `GetStateFitness()`: what "better" is in this
     phase (speed, frames since a crossing, `-frame` for "sooner"). `IsSolution()` and
     `GetSolutionState()` say what a solution is and what it carries out (a plain struct of
     the numbers the next stage sorts by). `GetCsvLabels`, `GetCsvRow`, `ForceAddToCsv` feed
     the CSV the viewer plots live (`csvSamplePeriod` at 0 or more in the config enables it,
     and at 0 the CSV holds only the rows `ForceAddToCsv` forces; a stage's `visualize`
     block opens the viewer on it; README.md, "The viewer"). A categorical
     column is text where text makes sense (an enumeration's names, `true` or `false`,
     the action in hex with its name after it, `Sm64ActionName(action)`) and is named in
     the stage's `categorical` list, the one place the viewer reads a text; counts stay
     numbers.
3. **The solution type**, that plain struct, and its `Metrics(...)` overload in `Stages.cpp`.
4. **The stage function**, in this order:

```cpp
Configuration config = context.pipeline.ScattershotConfiguration(context.stage);
auto input = PipeIn<XSolution>(context.input);
auto solutions = X::ConfigureScattershot(config)
	.ImportResourcePerThread([&](auto threadId) { return &context.resources[threadId]; })
	.PipeFrom(input)
	.ConfigureMetricScript(metricArgs...)
	.Run<X>(threadArgs...);
return ToSet(context, solutions);
```

`ImportResourcePerThread` before `ConfigureMetricScript`: the bare builder's own
`ConfigureMetricScript` and `PipeFrom` have never been instantiated and do not compile
(ROADMAP 4.15); every committed stage uses this order. Solutions cross a stage boundary as
diffs only: the next stage's solution data starts default, and its scalar inputs come
through `"input:<metric>"` from the first solution, which `"select"` makes the best. The
search prints its status every `shotsPerUpdate` shots and, at the end, the line the perf
gates parse (`Found N solutions in N shots, N blocks, N scripts (N base-block validation
failures)`), then the stage summary (below). `dr-oscillations` shows a stage that runs the
search in a loop, one pass per oscillation, piping each pass into the next and rewriting
`config.MaxShots` between them.

## Checking a result

**It asserted, and its status says why.** The first check on any script is `asserted` and
the `CustomStatus` fields that explain the outcome; a script whose result cannot be read
from its status is not finished.

**Counts.** Every status carries `nFrameAdvances`, `nSaves` and `nLoads`, the stage summary
prints them summed over threads with the wall time (README.md, "Running the pipeline"),
and the Tier C and D rows gate them exactly (docs/performance.md). They are the measure of
a script's efficiency: how many frame advances per frame of output diff (Tier C's replay
ratio), and whether a change made them go up. Timings drift with the machine; counts do
not, once the cost model is off (`"costModel": false` in `config.json` for a diagnosis run,
`useCostModel = false` in a test or benchmark), so prefer counts when writing a test.

**Reproduction.** Game state is a pure function of the start save and the inputs (hard rule
1), and everything else rests on it:

- A script's result must be the same on a second run from the same state; the mock tests
  pin this with the checksum idiom (`Load(0); Load(f)` reaches the same checksum as the
  first pass through `f`; `test_script_saves.cpp`), the DLL tests by playing the movie
  twice and comparing Mario's state (`test_libsm64_smoke.cpp`).
- A deterministic search (`"deterministic": true`, a `seed`, a thread count) takes the same
  path and reaches the same counts on every run and every platform; `bitfs-turn`'s
  end-of-run line and the stage summary are the numbers to compare (the CI-sized Tier D
  workload, `perf\tierd-ci.json`, is the reference: identical counts on both game builds
  and four compilers).
- **Base-block validation failures must be zero.** A non-zero count means a block's
  recording did not reproduce its state: a non-deterministic `ApplyMovement`, a state bin
  that is not a function of state, a direct memory write, or a framework bug. It is never
  a rate to tolerate (hard rule 1); the failure handler dumps `error.m64` and says whether
  decoding itself is deterministic (ARCHITECTURE.md, "Sharp edges").
- A solution is only ever a diff. On a corner stage, the replay check keeps only the
  solutions the game reproduces (`VerifyOnGame`). A corner stage with
  `"replayOnGame": false` skips that check. Its solutions are then what the corner does,
  which the parity tests show to be what the game does (ROADMAP 4.13), but nothing in the
  run plays them on the game. A squish cancel's movie is made later, from its row in the
  solutions database, and is written only if the game reaches the row's state
  (`ExportRow`). So a movie is what the game does with those inputs either way.

**Exports.** Each stage writes `<outputDirectory>/solutions/<stage>.json` (frames as
`[frame, buttons, stickX, stickY]` plus the named metrics). No stage writes a movie (the
maintainer, 2026-12-07; until then a stage with `"export": true` wrote one for every
solution). A squish cancel's movie comes from the solutions database: the database viewer
or `sc_db.py m64` makes it, for a run that the official build made and published. For a
squish cancel of any other run, give `bitfs-turn --export-row` a solutions file that
holds that one solution (README.md, "Running the pipeline"). A solution of a stage
before the ending has no command that makes its movie (ROADMAP 4.44); its inputs are the
first part of the movie of any squish cancel found from it. Inspect a movie with
`dllcheck <dll> <m64> <frame> --trace`, or run `MarioTrace` on it; `m64splice` makes the
same movie for the other game version. A script's own `ExportM64(path)` writes the movie
up to its cursor.

**Tests.** A script's logic that does not need the game (how it sweeps, what it keeps, what
its status says) is tested on `MockResource`; what it does to Mario is tested on the DLL
under `libsm64:`, with the count assertions the mock allows (`resource.work`). Both
compilers (`scripts\test.ps1` and `-Compiler clang`). Anything touching `tasfw-core`
needs a test in `tasfw-tests` (AGENTS.md, "Verifying a change").

**Performance.** A script on a hot path (anything a search runs per shot, a metric script,
a primitive every composite calls) is measured: the suite's delta table for framework
changes, and for a script the stage's counts and wall time on a stated fixed workload
before and after. What the numbers must do depends on the context (the rules above): a
change that costs run time to save movie frames can be right in a TASing context, and one
that costs movie frames to run faster can be right in the brute forcer; report both sides
and say which the change serves. Rules of thumb (docs/performance.md): no allocation per
frame (a `std::vector` in a metric status is one), no I/O under a critical section, nothing
that adds a frame advance without a reason you can state, bound every loop (the framework
will not stop a runaway one: `for (int n = 0; n < 1000; n++)` is the committed habit), let
the cost model choose between a load and a replay (a rewind generally costs more than a
frame advance, and the choice is the framework's), and prefer a `Test`, a metric or a
simulation on a smaller resource to playing the game.

## The hard rules that bite while TASing

The full list is in AGENTS.md; these are the ones a script author meets.

- **Rule 1, purity.** Only inputs change the game. No store through a `ReadState` pointer,
  no file edited by hand (a splice is a script, `SpliceMovie`, and so is a change to a
  movie's route, `BitFsStartTrackPlatform`), and any desync is a root cause to find, never
  a rate.
- **Rule 3, determinism.** In a search, randomness is `GetTempRng()` and nothing else: no
  `rand`, time, thread id, or state that survives across pellets in a member. A state bin
  is a function of the game state and the metrics, nothing else.
- **Rule 4, the lifecycle.** Validation and assertion are sandboxed and may not rely on side
  effects; execution's diff is the only one that persists; results leave through
  `CustomStatus`.
- **Rule 5, no absolute paths.** A script that writes a file takes the path from its
  caller, which takes it from `config.json` (`outputDirectory`) or `Configuration`.
- **Rule 8, performance.** For the framework (`tasfw-core`, `tasfw-scattershot`,
  `tasfw-resources`) counts must not go up and time must not regress. For a script the
  rule is to measure and to choose with the context in mind (the rules above), since movie
  frames and run cost trade off; per-frame allocation and I/O under a critical section are
  bugs anywhere.
- **Rule 9, scripts do not touch the resource.** `ReadState` to read, `AdvanceFrameWrite`
  and `Apply` to change, `ExportSave` to hand a state to another resource; a script never
  holds the resource and never asks it for a slot, a mode or a baseline.
- **Rule 10, framework changes are designed first.** When the framework seems to lack
  something, that is the moment to bring it up, with what the concept is, who calls it and
  what it costs, not the moment to add a method to `Script`.

## Pitfalls

- `gMarioState` is `MarioState**`, `gMarioStates` is `MarioState*`. Mixing them reads garbage
  silently; `VerifyLayout`'s first check exists for this.
- The platform's tilt follows Mario by 0.01 a frame, so wherever he runs for long he climbs
  the slope it made for where he was: from a rest, straight at the center is uphill for
  good, circling wide stalls under 20 speed, and while he circles the direction to the
  center turns as fast as his face can. Speed on the pyramid comes from the oscillation
  stage's turnarounds, not from a run; a dive needs 29.
- Off the platform the pyramid tilts back toward flat by 0.01 a frame, and once Mario is on
  it again it tilts to the goal his position defines and carries him with it (tens of units
  for the resting tilts the setup uses), so where he lands is not where he rests.
- The tilt moves a full 0.01 a frame on an axis only while the goal is at least that far
  from the normal on it; nearer, the normal snaps to the goal, which throws the adjusted
  remainder error out by thousands of ULPs. So a script that has to keep the error (the
  oscillation stage, from the fixer's hand-over) must keep Mario's goal a full step from the
  normal on both axes every frame: five to seven units of position near the home, more
  further out, in either direction. From idle a stick gives him 8 speed at once, enough on
  a diagonal within about 200 units of the home; a released stick brakes only from 16
  speed; an axis's lead can only be reversed by moving the goal across the whole gap in one
  frame, which takes a margin already near one step and a pace of a step or more; and the
  platform's low side dips into the lava as it tilts, so a run that outpaces the tilt ends
  there. `Scattershot_BitfsDr::Steps` is that test in the game's own arithmetic and
  `StepFrame` the frame that passes it or its nearest neighbor that does.
- The full steps themselves are exactly reversible only for half of the values a normal
  can take: 0.01f added and taken away does not always round back across a float binade
  (0.25, 0.5), and where it does not, the adjusted remainder error, the residual after
  stepping toward the target, moves by an ULP or two, which the oscillation stage's exact
  conservation check rejects. So a rest the oscillations start from must have a normal
  whose lattice steps reversibly over the whole range they tilt through, on both axes,
  the final oscillation's crossing of the origin into the adjacent corner included;
  `BitFsAreFixer::StepsReversibly` is that test in the game's arithmetic, and the fixer
  accepts no other rest (`minNormal`, `maxNormal`, `farNormal`). Which errors survive is
  the target float's residue, not a matter of search: from the former x target -0.17944f every fourth
  (1, -3, 5, ...), on z every other (the even ones), so an exact match of that x float is
  impossible and `BitFsAreFixer::LeastError` says so; the fixer's validation refuses a
  tolerance the arithmetic cannot hold before any frame, and the stage prints the reason
  with the least error each axis admits. It never takes a neighbouring float instead: not
  within the tolerance is a refusal, and the target stays the config's (the maintainer,
  2026-10-06). A target the game itself reached through the same
  tilts is a survivor by construction; a decimal is not necessarily one. The error on an
  axis is set wherever the normal last snapped to the goal, so the oscillations need not
  start from a rest: the fixer sets x by a rest (the settle after a landing carries Mario by
  rounded amounts onto a staircase of rests about seven times coarser than the floats, and
  with only x to set about one rest in five near the x curve lies on it; any rest on that
  curve sets x, so the fixer picks the place along it from which the turn can set z) and z
  by the turn out of a run from that rest, where Mario's own position sets it, and hands
  over within 20 units of the diagonal, since the swings after the first cross at their
  usual rate from there and mostly not from 40.
- The first oscillation has a deadline. From the hand-over on, the axis of the normal
  that the leg runs against steps toward flat by 0.01 a frame, through the leg, the
  turnaround and the way back, until Mario is back past the equilibrium point on it, and
  the oscillation stage refuses a normal under `minAxis`. The fixer's hand-overs leave 25
  to 30 frames. A turnaround takes a frame for every 3.3 of speed while Mario faces
  downhill, and the way back 6 to 10 more. So the faster Mario is when the leg ends, the
  more frames the rest takes: `legExitSpeed` at 27.5 made every first oscillation need 19
  frames after the leg, and most hand-overs left fewer. Before raising a setting that
  makes a phase last until a speed is reached, count the frames it costs against the
  frames there are
  (`Scattershot_BitfsDr::FirstOscillationFramesLeft`; README.md, "The first oscillation's
  deadline"; ROADMAP 4.28, 2026-11-24).
- A `Surface*` (Mario's `floor`, `wall` or `ceil`, or any surface of an object) is good
  for one frame. The game rebuilds its surface pool every frame, and an object's surfaces
  take other slots whenever another surface object's collision loads or unloads, which
  happens at 1000 units from Mario: the other pyramid's crosses that distance right where
  the oscillations turn around. A pointer kept across a frame then points at a slot nothing
  reloaded, which still holds the old normal and the old object. Read the surface again
  after every frame (`GetMinimumDownhillWalkingAngle` does); never cache one.
- The top face is two triangles, and the game rounds their transformed vertices to shorts,
  so their normals differ by up to about 15 angle units. A facing that is just inside the
  downhill half by the floor one frame on (the look-ahead's triangle) can be outside it on
  the triangle under Mario's step, and the stick's rounding moves the facing a few units
  more; the slope then takes its gain away instead of giving it, 1.8 of speed a frame at
  the ending's tilts. `GetMinimumDownhillWalkingAngle` keeps the facing it reports
  `DownhillMargin` (64 units) inside the half for that; at the boundary itself half of the
  ending's run frames at the minimum angle were uphill (2026-10-13).
- The floor test runs on Mario's position and the triangles' vertices truncated to shorts,
  exactly. Against the face's float model (`BitfsScEndingMetrics::Face`) he can stand 0.45
  outside the edge and be on it, or inside it and be off: a NUT spot (the glossary), present
  at some tilts and not at others. And the pyramid's carry of a stopped Mario is not toward
  the edge everywhere: at the setup's normal it takes him outward on the far half of the +x
  edge and inward, 0.3 to 0.9 a frame, on corner 1's half, where the catch window is, so a
  wait for the displacement never takes him off there (ROADMAP 4.11, 2026-10-17). In the
  air a full stick across the facing moves him 10 a frame sideways at once; along it 1.5.
- A fall beside the squish edge is squished once the top is more than 78 above Mario. From
  the edge that is the seventh air frame (60 down after six, 84 after seven), and the tilt
  flattens a step on every one of them. Moving up the rising edge as he falls raises the
  top over him and gets him there a frame sooner, with the side a step steeper: the
  fourth example movie's fall (ROADMAP 4.11, 2026-11-20), and what the ending's
  `FALL_TO_CATCH` move searches for. A rule that predicts where a fall ends has to count
  the stick's reach, 10 a frame across the facing, not only the velocity it has at the
  step off.
- A falling Mario cannot move in under the pyramid's edge. Under the top, where a side
  face is a ceiling within 160 over the place a quarter step would take him to, the game
  does not take the step: his height alone changes and the fall loses its speed. Less
  than 78 under the top he lands on it instead. So he is squished where the sweeping
  edge comes over him, or where he came up to the edge and it came over him a frame or
  two later (ROADMAP 4.27).
- That stop depends on his speed. At 16 or under the fall's speed is set to 0: a ceiling
  stop (the glossary), and he is squished a frame later with no speed. Over 16 the same
  frame is a bonk. A bonking Mario is invulnerable, so no bully knocks him back and the
  squish is not cancelled. A fall that leaves the platform faster than 16 has to slow
  down in the air first: a full stick against his facing takes 1.85 off his speed a
  frame, the stick's 1.5 and the drag's 0.35 (ROADMAP 4.34).
- B on a frame of a fall is a dive in the air: 15 more speed along Mario's facing, 48 at
  the most, with his vertical speed kept and the air's controls as they were. Two of the
  game's rules decide whether a squish after it can be cancelled. At 26 of speed or more,
  either way, a dive is an attack: a bully pushes Mario out of itself and does not knock
  him back, so the squish is not cancelled. Under 26 it knocks him back as it does a
  falling Mario. And a side face that stops a dive makes it a bonk at any speed, where it
  only takes the speed of a fall at 16 or under. So a diving Mario is never under the
  pyramid's edge: he has to be beside it when the sweep comes over him. A bonk leaves
  Mario's facing as it was and turns his speed round: a dive's speed is negated, and a
  fall's under 38 becomes 8 backward (ROADMAP 4.27).
- A search on a grid of sticks finds other things when the grid is turned. A fall with
  hover frames is decided by its first stick. From one slow leave the fall's search found
  1,651 catches over 31 units of the edge at one turn of its 16 directions, and 10,310
  over 67 units at a turn a quarter of the way to the next direction. So a search that
  keeps one turn for a state covers that state less than its count of sticks suggests.
  The ending's search does keep one, taken from Mario's place, so that a frame's falls
  are the same however often they are searched and whoever searches them. The metric
  script can then search a departure once for all the pellets that begin on it. The
  ending's runs cover the ground through many departures, each with another turn
  (ROADMAP 4.27).
- After the departure, a landing back on the platform ends that fall: the next one starts
  from no vertical speed, and the tilt across the squish edge does not last a second
  fall. Two things look like a landing and are not. A hover (the glossary) is a frame in
  the air with the pyramid Mario's platform again; his fall goes on. A touch down on a
  NUT spot drops him again on the next frame with no step of his own. To tell a NUT spot
  from a spot his own speed steps him off, play a neutral frame in a sandbox and read
  his vertical speed. On a NUT spot the fall's first step runs on that same frame, so
  the frame ends with a fall's 4 taken off the speed he had. A step off the edge ends
  with the vertical speed at zero. Do not ask whether the frame ends in the air. A step
  off the edge does too, and a drop from a NUT spot can land him on a NUT spot again, a
  chain (`Scattershot_BitfsScEnding::OnNutSpot`; ROADMAP 4.11, 2026-11-23, and 4.56).
  A touch down on a NUT spot needs a frame on the platform before it, a hover or
  another such touch down: the pyramid carries Mario only when he was its platform at
  its update before as well, and the spot is there only through that carry. No landing
  from another frame was on one, in 2 million played on the game (ROADMAP 4.56).
- A landing keeps Mario's vertical speed until an action sets it to 0: VSC, vertical
  speed conservation (the glossary). A walk, a slide and a landing action that runs
  its step set it to 0. Standing does not. So a Mario who is dropped from a stop falls
  at whatever vertical speed his landing left him, not from 0. After a touch down on
  a NUT spot that is the fall's own speed, and the fall goes on. After a dive
  recover's rollout it is an upward speed, 98 landings in 100, so a drop from the
  landing stop rises first: a dive recover cannot land straight on a NUT spot
  (ROADMAP 4.11, "The NUT spot moves, counted").
- The face model's edge (`BitfsScEndingMetrics::Face`) is good to a unit, so a catch it
  reports within a unit of the edge may not be one. Where it matters, ask the game: play
  the next frame in a sandbox (`ExecuteAdhoc`) and see whether Mario is squished. The
  squish is set from his position at the frame's start, so a neutral frame tells what the
  probe's frame will do (ROADMAP 4.11, 2026-11-20).
- A `GetMetrics` reference dies at the next write at or before its frame; copy it.
- `ModifyAdhoc` reverts when the lambda returns false, and reports `executed == false`.
- Check `asserted`, not `executed`; a metric script that did not assert stores a default
  state, and `BitFsPyramidOscillation_GetMinimumDownhillWalkingAngle` asserts unconditionally
  (check `validated`).
- A comparator returns the pointer to keep (`const AdhocScriptStatus<T>*`), not `bool`; a
  terminator returns `bool`; a generator is `bool(int64_t, std::tuple<...>&)`. A wrong shape
  is "no matching overload" at the call, not an error inside.
- `Dynamic...Compare...` results are under `.substatus`.
- The `M64` a builder is given must outlive the run; a local `auto m64 = M64();` before the
  builder call is the committed idiom for the oracle.
- `BinaryStateBin` throws on an out-of-range value and the pellet is discarded as invalid;
  `MaxBlocks` throws when reached and the run stops.
- Piped-in solutions are indexed in 16 bits: at most 65534 per stage.
- `std::sqrt(float)`, not `std::sqrtf`: libstdc++ does not declare the `f` names in `std`
  (docs/compilers.md).
- A metric script's constructor runs deep inside a search; one that throws on bad
  arguments fails there, not at the config, so the stage checks them first (`RunScEnding`
  asks `BitfsScEndingMetrics::RoughTargetAngle` about the quadrant pair itself).
- The search runs `ValidateState`, `GetStateBin`, `GetStateFitness` and `IsSolution` in a
  reverted sandbox, so they may advance frames to look ahead and the cursor is unchanged
  after; but every frame they advance is paid on every candidate, and a metric with the
  look-ahead is cheaper when more than one decision needs it. The ending's squish probe is
  a metric's for that reason and for another: it writes game memory, which only a metric
  script's sandbox may, under the discipline of AGENTS.md, hard rule 1 (a save first, then
  written advances and reads only).
- The search checks a state only where a move ends. A move that plays several frames is
  checked on its last frame, so a rule about the frames inside it (a turnaround's, a
  flight's) is never asked of them unless something carries the answer to the end. Put
  it in the metric script, as a field each frame computes from the frame before, and
  let `ValidateState` read that field. The oscillation stage's rule that a turnaround
  runs uphill on every frame reads `BitfsDrMetrics`'s `turnaroundUphill` for that
  reason: a check of the one frame before the state never saw a turnaround that its
  move played whole (ROADMAP 4.26). A move that plays on past such frames, as the
  targeted oscillation does past its turnaround, reads the field itself and refuses.
- A trial that kills Mario ends at the first dying frame, never later (the maintainer,
  2026-10-12). `MarioDeath::IsDying` (`tasfw-scripts/inc/MarioDeath.hpp`) is a lava boost,
  health below one segment, a death action, or no floor under him; every search's
  `ValidateState` and every loop that advances until something happens check it and fail.
  A trial that plays on through the death wastes the frames (the ARE fixer's lava trials
  cost it a quarter of its frames before the rule) and, 48 frames later, reaches the
  level's reload, which the game plays and the corner resource refuses. The refusal is a
  backstop: a script that reaches it has a missing check, and the fix is in the script.

Known defects in the committed scripts, not to copy (ROADMAP 4.9): `CustomMoves::REWIND` is
checked by `Scattershot_BitfsDr::ApplyMovement` and offered by nothing; the fine angle sweep in
`BitFsPyramidOscillation_TurnThenRunDownhill` reseeds its uphill half from the coarse midpoint
(two more went with the dive-recover chain's searches on 2026-10-05, ROADMAP 4.11).
- A scattershot count from one seed is not a measurement: the `dr` stage's first crossing
  ranged from 0 to 31 in 3,000 shots over ten seeds of the same search, and a change to its
  moves shifted every draw after it, so three seeds told opposite stories. Compare a change
  against the unchanged search on seven or more seeds (a copy of the previous binary in the
  scratch directory runs them side by side), deterministic on, and read the death counts
  or the exported blocks, not only the solutions.
- A landing stop's first frame still carries the landing's speed: the game reads the stick
  before the stop zeroes the speed (check_common_landing_cancels, then stationary_ground_step),
  so a stick on that frame cancels the stop into a walk at that speed, in the landing's
  facing. A quickturn from a landing stop waits that frame and takes the stop's second
  (`Scattershot_BitfsScEnding::Quickturn`; a braking stop is at zero from its first). The
  ending's dive recover left its landings facing outward because of this frame (ROADMAP
  4.11, 2026-10-21); `bitfs-turn --test` pins it on the northeast movie's landing.
- A ground action that ignores leaving the ground does not fall off an edge the tilt is
  sweeping outward: a ground step past an edge more than 100 above the lava takes one quarter
  step past it and stops, and the edge, sweeping about 3.5 a frame, is under Mario again by
  the next frame. The standing punch is one: from a landing stop it moves 2 to 4 a frame
  beside the squish edge at the platform's height and never falls. Walking handles the
  leaving of the ground and falls at once, which is why the punch cancel, the punch's first
  frame and then a stick, leaves (`Scattershot_BitfsScEnding::PunchCancel`; ROADMAP 4.11,
  2026-10-21; `bitfs-turn --test` pins both on the northeast movie's landing).
- A dive slide up a slope is a brake that needs no input. A dive adds 15 to the forward
  speed, and the slide after it cannot be stopped or turned much: it loses about 7 of speed
  a frame at 46 and about 4 near 10 up the pyramid's top, a stick along it changes that by
  under 1 a frame, and a stick across it turns it by up to 3 degrees a frame. It curves down
  the slope as it slows. Where it runs off an edge it leaves in a fall, and with a facing
  that lags the slide's direction, so Mario may fall moving backward. Where the edge stands
  under 100 above the floor below, it does not fall: Mario steps down onto that floor in
  the same frame, on the pyramid onto the lava. A dive headed about an eighth of a turn
  off the steepest way up stays in the air for a frame or two within 4 units of the top;
  headed further up the slope it lands on its own frame. The ending's slide to the edge
  is built on this (`Scattershot_BitfsScEnding::DiveSlide` and `Slide`; ROADMAP 4.27,
  2026-11-24; `bitfs-turn --test` has a case on the southwest example's final run).
- Z on a run is a crouch slide only with the stick held and not back. The game reads the
  brake and the turnaround first (act_walking): with no stick the frame is the brake,
  and with the stick against the facing at 16 of speed or more the turnaround. The crouch
  slide is the dive's slide without the dive. Each frame it loses about a twelfth of its
  speed and what the slope takes along its path, so it slows by itself, by less the
  slower it is, and it leaves an edge in a fall with no stop before it. It is not a
  harder brake than a turnaround at a run's speed: from 33.9 across the pyramid's slope
  it loses 4.0, 3.9, 3.1 and 2.2 a frame where a turnaround takes 4.9 on every frame.
  Fast and straight up the slope it is: at 45.7 its first frame takes 6.0. On a landing
  stop's first frame a stick and Z are the run at the landing's speed and its crouch
  slide on the same frame, a stick held back the turnaround at that speed, and a stick
  and B the run's dive, at that speed plus 15, 48 at the most
  (`Scattershot_BitfsScEnding::CrouchSlide`; ROADMAP 4.33, 2026-11-30; `bitfs-turn
  --test` pins all of it on the southwest example).
- A rollout does not land sooner for a stick held back. It climbs 30 on its first frame
  whatever the stick, and is down again once the floor has risen to meet it. Up a slope
  the floor rises under Mario by his speed times the slope each frame, so a slower
  rollout flies longer. On the southwest example the same dives landed within three
  frames of the rollout with the stick held ahead, and flew past the edge with it
  neutral or held back (ROADMAP 4.33).
- A frame that follows another movie's Mario cannot be judged by the distance after that
  frame alone. The stick that closes a gap now by slowing Mario leaves him behind for good:
  a walk gains speed slowly and a slide not at all. `BitFsStartTrackPlatform` judges a
  frame by where the two Marios are and by where they will be six frames on at their
  velocities, plays the old movie's stick wherever another is not clearly better, and never
  changes a stick on a slide. Measured on the track movie (ROADMAP 4.28): judged by
  distance alone, Mario was 9 units off at the stages' start frame and a unit slower; with
  the look-ahead, 0.6 units off at the same speed. The velocity to look ahead with is
  `MarioState::vel`, not the facing and the speed: on a slide he faces one way and moves
  another.
- A landing on an edge from below and a slide's stop are thresholds, and a Mario a little
  behind falls on the other side of them. The pyramid movie's slide kick reaches the first
  pyramid's edge with 0.6 units to spare on the quarter step it lands on; a Mario 1.6 units
  behind lands on the next quarter step, 8 units further on. Its slide then stops on the
  frame its speed falls under 1, from 1.05; a Mario 0.2 slower stops a frame earlier and 6
  units short. Ground lost in the air stays lost, so a Mario following a movie into such a
  landing is held a little ahead of it (`SlideKickLead`, 1.5 units; up to 7 ahead lands on
  the same quarter step).
- The BitFS track platform counts the frames Mario is on it in a row, and starts when it
  has seen 21: he has to be within 4 units of its top at the end of each of them, so a
  dive or a rollout across it starts the count again. Once started it never stops (its
  parameters say so), so a movie either starts it or keeps off it (docs/libsm64.md, "A
  movie with the track platform started").
- What Mario touched within a frame is not in the game's state when the frame ends. The
  game keeps his floor, wall, ceiling and platform as the frame's last collision checks
  left them. His update makes checks before his action runs: it pushes him out of the
  walls near him, keeping none of them, and finds his floor and his ceiling. The action
  then moves him in up to four quarter steps, and each makes checks of its own. A punch
  and a bully's push make a wall check each besides. On the track movie he leaves the
  track platform on a frame that begins with him over it and ends with nothing of it under
  him. So a script cannot find out whether Mario touched an object by reading his floor
  and wall after every frame: it would miss that frame. For the track platform the corner
  resource keeps the answer itself, as a symbol of its own: `trackPlatformContactIndex`,
  the platform's index on the last frame one of his checks found one of its triangles, -1
  for none (AGENTS.md, the glossary). It is read with `ReadState` like any symbol. The
  game has no such symbol, so a script asks for it only where its stage says the resource
  has it, as the ending does (`BitfsScEndingArgs::trackPlatformContacts`; ROADMAP 4.28).
