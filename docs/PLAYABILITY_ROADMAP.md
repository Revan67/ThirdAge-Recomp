# Native Windows playability roadmap

**Current rendering priority.** Compare completed D3D12 tutorial frames with
software output and xemu references, then verify consistent 33.33 ms frame
delivery and animation timing through battle and the return to exploration.
[Measurements](../research/d3d12/README.md) cover selected windows only.

Decision date: 2026-11-02. Planning realignment, not a new implementation result.
Inherits canonical GAME_RECOMP_PROFILE v1.2. The deliverable is the original
game playable as native compiled Windows code using legally supplied original
assets, not an Xbox hardware reproduction or whole-system-emulator launcher.

## Active gate — Tutorial rendering and frame pacing

The December 13 checkpoint established basic exploration after Idrial's
cinematic. Stabilize presentation from the opening forest sequence through the
first encounter, Idrial's cinematic, and the first Adventure Mode prompts
before expanding gameplay, save/load or subsystem work. Preserve the exact
working playback binaries and the separate muted route.

1. **Measure a repeatable baseline.** Pin the tested graphics options and
   use muted, isolated native runs and windowed xemu references. Match scene
   or command milestones and note party differences. Record distinct
   presented frames, guest flip submissions, host frame-time distributions
   and scene duration separately. Collect a low-instrumentation control
   before applying the existing render and pushbuffer timing sidecars.
2. **Isolate visible differences.** Attribute the opaque black area beneath
   the battle ring to a specific draw and compare its source RGBA, alpha/depth
   state, destination and blend. Trace the battle camera separately using an
   identified common draw at a matching camera update. Recheck forest geometry,
   character materials and tutorial text as each change is tried.
3. **Verify before moving on.** Repeat the matched route after each change.
   Require readable tutorial panels, correct ring compositing and useful battle
   framing, plus a repeatable cadence improvement in the slow scenes without
   new stalls or loss of input and cinematic-to-exploration progression. Set
   any numeric cadence target after measuring the reference and control.
   The next Orc encounter and first save point remain the subsequent route.

Existing evidence gives approximately 2.12 guest flip submissions per second
over one sampled Idrial interval. An earlier forest sample spent 24.610 of
30.414 seconds in CPU projective rasterization. These scoped measurements
do not establish display FPS or the bottleneck in every tutorial phase.
The [project status](STATUS.md) records the checkpoint scope.

## Broader playability acceptance routes

The [coverage matrix](GAMEPLAY_COVERAGE.md#phase6-coverage-matrix) tracks the broader routes. Use isolated saves, identified builds, and equivalent state milestones.

1. **New Game and battle:** load the opening content without a hang; reach and
   finish the first battle with responsive commands, correct turn/result handling,
   readable characters/effects/UI and expected rewards/next-state transition.
2. **Exploration and progression:** move/camera/interact in the first accessible
   area, cross a loading boundary, trigger an encounter/event and continue beyond
   it. Extend coverage to later areas, party/ability changes, scripted events,
   battles and end-game progression before claiming substantially complete play.
3. **Presentation/audio:** preserve legal/movies/menu; validate scene geometry,
   textures, depth, animation, dialogue, music, effects and transitions. No
   sustained tone, repeated stale audio, unexplained silence, damaging clipping
   or accumulating A/V drift. Compare matched content milestones, not equal
   runtimes alone; exact hardware timing or bit-exact output is not required.
4. **Controls/saves/stability:** validate menu and battle selection, movement,
   pause and repeat/release behavior; document supported input devices. Save to
   isolated storage, quit/relaunch, load and verify position/party/progression.
   Exercise repeated scene/battle/save transitions without hangs, state corruption
   or resource growth; track route coverage, not a blanket stability claim.

See the [December 13 status checkpoint](STATUS.md#december-13-2026-checkpoint--tutorial-to-eregion-exploration). The first encounter's starting party can differ from the xemu reference. The next encounter, save/load and audible diagnostic playback remain open.

## Research triage and implementation choices

| Keep on the critical path when exercised | Defer unless a game-visible dependency appears |
| --- | --- |
| New Game audio-resource initialization, command results/completion and object lifetimes | Hardware-exact MCPX counters, cycles and undocumented controls for their own sake |
| Voice/sample backing, safe reset/teardown, stale-buffer/tone cause, resampling, audible effects and output pacing | Full GP/EP instruction/peripheral coverage beyond the selected implementation's needs |
| Required ordering, wakeups, callback/IRQ delivery, lock ownership and safe guest-thread execution | Full Xbox scheduler/IRQL/preemption reproduction without a demonstrated dependency |
| Correct scene/battle rendering, input and persistent saves | Original USB/OHCI fidelity while the validated native input route suffices |

Native/HLE command/resource services, host mixing/effects and Windows threading
are eligible alternatives to original DSP execution. Assess the smallest boundary
that preserves required data/results, error handling, lifetime and ordering;
do not select an architecture merely because it advances a poll. A native service
must do the required work before publishing completion. Unconditional ACKs,
discarded effects, silent unsupported-success, arbitrary delays and skipped guest
states do not meet acceptance. Emulation-derived components already working need
not be replaced. Preserve original assets; trace any derived conversion.

Bound each investigation to a named route risk and a discriminating outcome.
Stop at the first unsupported requirement and report it; do not turn every
hardware unknown into a prerequisite. Native acceptance establishes scoped
implementation behavior, not hardware truth. Consult shared Xbox research before
repeating platform work; other projects remain comparative evidence.

## Preserved gates and decisions requiring review

- Keep the known-good playback executable, proven rendering/output/IRQ/voice-table
  and pacing fixes, dirty work, private evidence and experimental modes separate.
  No automatic mode fallback or relaunch loops. Tone investigation stays muted
  until a safe, separately approved listening check.
- AGENTS.md's instruction to retain DSP gates remains in force; its existing
  governance inheritance already applies v1.2. No entry-guidance change needed.
- DSP_EXECUTION_PLAN and DSP_INTEGRATION_ASSESSMENT require original GP completion
  and EP/FIFO samples before removing their respective substitutes. Those remain
  gates for the **original-DSP replacement lane**, not mandatory proof of native
  game completion. Whether a validated native implementation can supersede them
  requires an explicit, scoped decision and alternative acceptance contract first.
  This plan does not remove or relax those gates, ACKs or passthrough.
- The prior user direction to replace forced ACK/passthrough with real DSP work
  and the newly eligible native approach need that decision reconciled. Existing
  49E2/EP-CA/profile NO-GO limits remain; no worker/model expansion authorized here.
- The October shadow-reset recommendation is retained as a research option, not
  the automatic next task. Hardware validation is not a native playability gate.

## Historical November 3 task plan

November3 assessment: task1's initial contract/choice packet is available in
[Audio-service decision](AUDIO_SERVICE_DECISION.md). Native resource/effects
service is recommended for bounded feasibility work; implementation and
alternative removal gates remain unapproved. Effects/parameter mapping is the
next discriminating question, not a relocated ACK. Tasks2/3 remain pending.

1. **Audio-service decision packet (offline, no runtime change):** map the
   observed startup/New Game command inputs, required outputs/effects, ownership,
   completion/error and reset ordering. Compare a scoped native service with
   interpreter integration; inventory unknown command2/effects requirements.
   Deliver one choice and proposed gate changes for review. Stop without inventing
   semantics or implementing a relocated ACK.
2. **Opening playable-route packet (offline first):** identify the original
   New Game-to-scene/battle transitions, assets/calls and arrival oracles from
   existing evidence. Define a bounded later test for first battle, exploration
   and a progression boundary, with rendering/input/audio checks. Deliver the
   first unsupported dependency and route checklist; no new test launch implicit.
3. **Native acceptance checklist (offline, no runtime change):** inventory current
   controls and save APIs/storage semantics; specify isolated save/relaunch/load,
   held/released controls and repeated-transition checks, plus safe tone/PCM and
   A/V promotion criteria. Mark all untested cases unknown. Stop at a reviewable
   checklist; request separate implementation/listening/GPU-test authority.

No runtime edits, worker execution, builds or new game/GPU tests were performed
for this realignment. Historical evidence and prior decisions remain intact.

### Open presentation defect — Eregion pre-intro world flash

Track the brief sky-only world frame with a suspended character between the
Eregion loading screen and the pre-rendered intro as non-retail behavior to
investigate and resolve. The exact matching retail frame has yet to be
captured in xemu. Compare the last loading frame through the first movie
frame on the same New Game route, including actor visibility and callback
ordering. The late party callback is a lead. Its link to this flash is
unverified. Close this item after the transition matches the reference and
the intro still plays. See [New Game transition evidence](NEW_GAME_TRANSITION.md).

On the muted 2026-12-12 run, the user reported no visible pre-intro
world flash. The trace from that run showed on-time callback
installation. This is one favorable observation. The defect remains
open pending repeat runs and a matched xemu transition.

### Open timing observation — New Game response

The user observed a visible delay between selecting New Game and the
transition in the muted diagnostic comparison on 2026-12-12. The rest
of the observed sequence looked good. Measure from accepted input to
the first Eregion loading frame, then from that frame to the first intro
frame, in the same route on native and windowed xemu. The user did not
quantify the delay or attribute it to either toggle setting. The duration,
reference difference, and cause remain unverified.

### Open presentation performance issue — Eregion in-engine cinematic

During the muted 2026-12-12 first-battle run, the user reported very low
frame rate in the forest cinematic and estimated 1–10 FPS by eye. The
scene still advanced. Measure distinct presented guest frames and host
draw cost on this same route, then compare against a low-instrumentation
build. The reported range is a visual estimate.

### Open presentation defect — first-battle rendering

The user reported incorrect gameplay rendering during the muted
RegisterEvent retry on 2026-12-12. The native capture separately
shows Berethor and the turn-order portraits while the initial
command fields are blank and enemy models are absent from the
visible camera. Compare the first command-ready view and the same
attack/target camera in xemu before deciding whether the mismatch
comes from submitted draws, camera state, or renderer output.
