# Native Windows playability roadmap

Decision date: 2026-11-02. Planning realignment, not a new implementation result.
Inherits canonical GAME_RECOMP_PROFILE v1.2. The deliverable is the original
game playable as native compiled Windows code using legally supplied original
assets, not an Xbox hardware reproduction or whole-system-emulator launcher.

## Active goals and acceptance routes

November3 follow-up: [phases4–6 preparation and coverage](GAMEPLAY_COVERAGE.md)
records the save-flush candidate fix, presentation safety checks and unverified
gameplay matrix. These later phases are not runnable-route passes while New
Game remains blocked. Do not infer progress beyond menu from synthetic tests.

Prioritize the following routes in order; none is currently a gameplay pass.
Use isolated saves, identified builds and equivalent state milestones, with
repeat checks and recorded regressions/deviations. Menu arrival is not completion.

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

Current evidence: preserved build reaches textured menu with historical listening
confirmation; native menu input works in a separate muted build. New Game stalls
with a relocated pending audio command and a captured high-frequency tone.
Battles, exploration/progression and save/load are unverified. See
[status](STATUS.md), [transition evidence](NEW_GAME_TRANSITION.md) and
[input scope](CONTROLLER_BRINGUP.md). No fresh validation accompanied this plan.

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

## Three bounded next tasks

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
