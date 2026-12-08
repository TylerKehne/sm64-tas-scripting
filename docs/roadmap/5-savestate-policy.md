# Phase 5: a savestate policy the run chooses

The detail of the Phase 5 item "A savestate policy the run chooses" of the
[roadmap](../../ROADMAP.md): what the design discussion settled before the item was tabled.
The item itself says where the work stands. A number such as 3.2 or 3.11 in this text names
a roadmap item.

From 3.11, tabled in Phase 5 on 2026-09-13. What the design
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
