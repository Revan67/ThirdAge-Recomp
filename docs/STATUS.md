# Project status

## November 29, 2026 checkpoint

WinDbg sampled the native main thread in the translated DSP command-3
poll after New Game. The offline GP replay completes three effects frames
with the captured scratch pool and accepts the actual command-2 parameters
captured in xemu. Live command completion and gameplay remain pending.

The voice trace localized the high-pitched tone to four voices fetching
from low RAM at an address backed by the contiguous arena. A temporary
publication adapter selected the traced backing and returned zero for all
256 monitored samples in a muted run. The permanent guest publication
hook and listening validation remain open. See the
[transition evidence](NEW_GAME_TRANSITION.md) and
[audio candidate](NATIVE_AUDIO_CANDIDATE.md).

## Active direction — November 2, 2026

November3 candidate increment: native resource staging plus the first gain
processing node match isolated original-instruction comparisons. Subsequent
effects/live completion remain unimplemented; this is not a gameplay candidate.
See [scope, four-vector validation and limits](NATIVE_AUDIO_CANDIDATE.md).

Deliver playable native Windows execution with original legally supplied assets,
not original-Xbox hardware reproduction, under GAME_RECOMP_PROFILE v1.2.
The [active roadmap, acceptance routes and three bounded next tasks](PLAYABILITY_ROADMAP.md)
prioritize battles, exploration/progression, presentation/audio, controls and saves.
Native services are eligible for assessment; no replacement architecture or gate
removal is approved by this documentation change.

Current implementation evidence: preserved startup/movie/menu playback; native
menu navigation in a separate muted build; New Game stalls with command3 pending
at relocated DSP backing. Captured header/program/resource bytes match the older
startup request. Exact stall PC and tone causality remain unresolved; gameplay,
progression and save/load remain unverified. See [dated evidence](NEW_GAME_TRANSITION.md).
Hardware-exact DSP/counter/scheduler fidelity is not a project completion gate;
required resource results, lifetimes, synchronization, safe audio and timing still
are. DSP-specific removal gates remain pending review for a possible native lane.
Older dated updates below retain their original scope and are not current priorities.

October 23 controller checkpoint (implementation observation): the user confirms
the menu responds in a bounded, explicitly muted native-input run. Original USB
remains an optional research path. This does not verify New Game/gameplay or fix
the earlier button-triggered high-pitched tone; audible tests remain gated.
See [exact build, trace and limitations](CONTROLLER_BRINGUP.md).

October12 command follow-up (I/M): natural command3 and captured effects
parameters now influence original shadow GP instructions. Original X4 clear/
reverse59E2 update private backing, not live CPU memory. Stops at4BD0/P64E,
unchanged profiles;49E2 stillNO-GO. Manual bounded research worker ready for
offline use; main playback executable untouched. Eight Python tests/11 native
Debug+Release tests pass. [Evidence and launch instructions](DSP_COMMAND_SIDECAR.md).

October12 follow-up (I/M): two real VP captures produce input-dependent rings in
private GP-requested DMA. Direct instruction reads=0; 49E2 still rejected. Working
playback executable restored; 11 diagnostic tests pass Debug/Release. See
[qualified result](DSP_LIVE_INPUT_TRACE.md). Earlier zero-input findings below
are historical for the prior offline mode, not this opt-in shadow mode.

October 12 DSP integration assessment: **STOP further offline approximation
expansion.** Preserved live VP→stub→monitor→XAudio2 path produces nonzero PCM;
original GP/EP execution is disconnected. Offline zero transfers reflect absent
VP input, not silent game audio. Authentic CPU ACK, GP→EP handoff and DSP-derived
audible output remain unverified. 49E2 is a mapped dependency, not an approved
implementation target. Next recommendation is nonzero VP-frame capture and
isolated GP-visible input verification. No runtime change implemented.
See [integration assessment](DSP_INTEGRATION_ASSESSMENT.md) for per-edge provenance,
source identities, bounded run evidence and removal gates. Older updates below
are historical; they do not promote experimental timing into platform facts.

October 12 diagnostic update: opt-in effects MSB transport passes 1,731
synthetic checks; all five interpreter CTest targets and 277,153 broader DMA
checks pass both builds. Original GP/EP blockers remain unchanged (59E0/CA).
No real DSP playback, live integration or working audio/video change claimed.

Latest October 11 DSP experiment: one explicitly selected offline frame event
allows GP to read B3 and start original DMA control 59E0; GP then waits for
unprovided DMA EOL. EP faults at CA=0. Prior modes remain unchanged. 9,869
synthetic experiment checks pass Debug/Release. This is diagnostic progress,
not DSP playback or hardware timing validation; working playback is untouched.

October 11 offline halt increment: a separately selected experimental mode
parks original GP at P:2B and EP at P:2F3 without wake/frame/completion events.
Strict and counter-only modes retain their previous faults. Debug/Release
tests pass (9,420 counter/halt checks). This is not real DSP playback; preserved
movie/menu playback is unchanged. See [experiment](DSP_COUNTER_EXPERIMENT.md).

Reviewed October 9, 2026. This records the **menu/audio source checkpoint** and
its matching runtime submodule revision. Generated game code and user-supplied
assets remain local; fresh-clone generation is not yet turnkey.

## DSP investigation update (October 11, 2026)

Working playback remains on the preserved fallback, not real DSP output.
The isolated candidate now corrects GP-only mixbuffer aliases, supports bounded
resident SEN stacks, circular scratch/writeback transport and the original EP's
16-bit stereo FIFO descriptor profile. Debug/Release pass 45,217 interpreter,
66,441 planner and 277,153 memory/DMA checks each; Release game builds.
Strict original replay still faults at unsupported MCPX B2 before later paths.
An explicitly authorized offline counter experiment advances to unsupported
C4=1 writes: GP P:29 after 6,334 instructions; EP P:2F1 after 61. Neither run
reads B3 or services DMA. Its 9,176 synthetic checks pass Debug/Release, not
hardware validation. The Release game executable is unchanged. See
[counter experiment](DSP_COUNTER_EXPERIMENT.md) for assumptions and evidence.
Counter semantics, GP DMA bit 9, stack spill/fill, live frame/interrupt ordering,
coherent backing and FIFO consumption remain unresolved; no workaround removed.

A rebuilt preserved-path run completes startup at 38.447 seconds, stops at
46.474 seconds, and records zero full-queue rejections with three early empty
observations through 2,150 host audio submission attempts. No fresh listening
or measured A/V parity is claimed. See the latest increment in
[DSP execution plan](DSP_EXECUTION_PLAN.md) for exact build scope and evidence.

## Verified milestone

The native recomp progresses through loading ring, legal splash, EA, THX and
New Line videos to a textured main menu. The startup queue completes around
38 seconds on the development host. A subsequent listening run stays at the
menu for 30 seconds before stopping. The user reports clean THX, New Line and
main-menu music; EA has possible slight static that remains unclassified.

Rendering evidence includes completed-display-copy captures, not just reads
of in-progress guest surfaces. Double reads agreed in the inspected runs, but
the observer held no render lock and final-pixel parity with xemu is unverified.
No proprietary captures, logs or game code are included in the public docs.

## Verification

- Release game executable builds successfully.
- APU monitor/IRQ/backing/lifecycle suite: **5,455 checks pass in Debug and
  Release**; Release also passes with the old-wait fallback selected.
- Earlier renderer verification: vertex program 1,246 checks in Debug and
  Release; combiner 1,106 and framebuffer ownership 308 checks in Release.
  These are recorded runs, not a claim that every suite was rerun together.
- Same-build audio comparison at 400 submissions: old host wait has 130
  empty-queue observations versus five with the high-resolution wait, with
  zero full-queue rejections in both. The full corrected run stops accruing
  empty observations after startup and completes the menu transition.
- Extended listening run: startup completes at 38.375 seconds / UI 4040 ms;
  the process is stopped at 68.390 seconds. Last queue sample at 3,150
  submissions has four empty observations and zero full rejections.

The local-checks badge in the README reports this dated verification. There
is currently no GitHub Actions workflow or published release. Host timing is
not a cross-machine benchmark, and user listening is not bit-exact audio proof.

## Known limitations

- DSP replacement is underway: [inventory, evidence and removal gates](DSP_EXECUTION_PLAN.md).
  Tested host memory apertures and audited bootstrap transport are local;
  instruction execution and descriptor DMA remain incomplete.
- Gameplay and successful New Game transitions are not verified. Native menu
  navigation is demonstrated only in the separately identified muted build.
- General 3D coverage, perspective/depth/stencil behavior and full shader
  fidelity remain investigation areas; reaching the menu is not a playability claim.
- GP/EP DSP execution remains stubbed. The pre-existing title DSP doorbell
  workaround is not proof of real command execution or effects support.
- Explicit contiguous-memory backing is repaired for voice-table records.
  SGE/SSL/notifier/payload domains still need their own provenance audits.
- Full voice resampling and audio/video synchronization are unverified.
- EA-only audio roughness needs comparison with the original before changing
  the now-working general audio path.
- xemu fast-FPU mode changes an audio-resource identifier in this startup path.
  Use the documented software-FPU reference and compare equivalent milestones;
  do not copy that rounding bug or slow native playback to match a slow run.
- Generated game code and private analysis are intentionally absent from Git;
  fresh-clone generation/build reproducibility is still incomplete.

## Next milestone

Immediate priority is an evidence-backed solution to the New Game transition,
then **opening battle completion → exploration/progression → save/reload**.
Assess native audio-service and original-DSP approaches against required game
behavior before choosing implementation. Preserve playback and existing removal
gates pending explicit review. See [active roadmap](PLAYABILITY_ROADMAP.md);
no game/GPU test or worker run is authorized by this planning update.

## Publication checklist

For this checkpoint and future publications:

1. Review root and runtime changes separately; preserve existing unrelated work.
2. Exclude game dumps/assets, generated game code, Ghidra databases, logs,
   captures, saves, credentials and machine-specific configuration.
3. Review and publish the runtime changes to the public fork, then pin that
   reachable runtime commit in the parent repository. Do not publish a pointer
   to an unpublished commit or assume dirty submodule content travels with it.
4. Review the public docs and README, then commit/push only with approval.
5. Resolve the root-license choice separately; do not infer it from the runtime.
6. Add CI/release/license badges only when those underlying facilities exist.

## Evidence navigation

- [Front-end trace](FRONTEND_STATE_TRACE.md): latest findings first; older
  black-screen, missing-IRQ and timing diagnoses are historical.
- [Startup comparison](STARTUP_COMPARISON.md): emulator/native milestones and
  reference caveats; older sections describe older builds.
- [Working-audio checkpoint](WORKING_AUDIO_CHECKPOINT.md): first audible-audio
  milestone, before the later pacing correction. Preserve as a historical record.
- [Intake](INTAKE.md): original input and early bring-up findings, not current status.
