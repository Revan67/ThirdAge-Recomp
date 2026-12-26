# Project status

## Unified combat checkpoint, December 26, 2026

The [Combined build](../BUILD.md#isolated-d3d12-combat-candidate) brings
the gameplay callbacks, guarded GP service, vblank ordering, disc read-ahead,
combat effects, vertex cache, strip collector and group-local material reuse
into one reproducible profile. The pinned XboxRecomp revision remains
`d6c032e16a0f247ff19e1171ed959229370400f5`.

The [muted replay](GPU_EFFECTS_COMPARISON.md#wraith-camera-cut-and-direct-vertex-collection)
showed Berethor's attack, Wraith Thrust, the fall and Idrial's arrival.
Attack through arrival averaged 33.30 FPS. The Wraith cut averaged 22.08
FPS and missed the 33⅓ ms budget on all 81 flips. A separate verification
run checked at least 33 million triangle decisions with no vertex mismatch.
Full-frame equivalence, listening and physical controller progression
through the next encounter remain open.

The local Combined executable before the packaging cleanup had SHA-256
`D2A60FEB493A7BE9BC3DB0BF944FE44E767BD39BCE71E322C3B22C5BF061041C`.
It is separate from the benchmark replay. A [clean export](../BUILD.md#validation-scope)
reproduced the generated sources and renderer definitions. The two playback
reference hashes were unchanged.

## Clean Windows build

The [standard Windows build](../BUILD.md) reached Idrial's arrival
in a muted Release test with native XInput. It includes the pinned compiler
fixes, guarded GP updates, scoped event reset, eight script callback seeds,
eleven alternate entries and hybrid D3D12 rendering. The tester selected
New Game, skipped Gandalf's movie and confirmed Attack. Berethor's HUD,
Wraith Thrust and Idrial facing a Ringwraith were visible. The remaining
117 stub definitions and existing recursion warning still need review.
Later exploration results below belong to the separate diagnostic.

## Opening battle party correction

A Windows event could wake the game before its vblank callback updated
the clock. The build now orders this wait after the matching notification.
Two isolated muted runs showed Berethor in the opening battle. The run
without party probes continued through his attack to Idrial's arrival.
See [the clock and party traces](NEW_GAME_TRANSITION.md#opening-party-and-vblank-publication).

## Prior checkpoint — Eregion exploration, December 23, 2026

The isolated muted D3D12 build completed the tutorial, returned to free
movement and displayed a shield reward after opening the roadside chest.
The chest across the ravine is a separate landmark. The run ended on the
forest path without reaching the next encounter or a save prompt. Replay
inputs and camera clipping limited navigation. Earlier USB movement and
the latest scripted route are distinct tests.

The pre-intro void scene was absent across 108 loading and 23 black frames
before the first landscape fade in one sampled run. The delayed battle
reveal improved with guest color masks enabled. That setting also slowed
setup significantly. It remains experimental. The opening battle matched
28 message triples in order against the recorded xemu window.
See [transition evidence](NEW_GAME_TRANSITION.md) and [coverage](GAMEPLAY_COVERAGE.md).

The [compiler patch](../research/xboxrecomp-flag-joins.patch) applies to
the existing XboxRecomp pin. The preserved executable remains unchanged.
Voice resampling and stereo limiting were tested separately. Combat balance
and synchronization still need listening checks.

## Earlier Direct3D 12 timing sample

The separate muted D3D12 diagnostic reached zero HP and opened Idrial's movie.
The Wraith confrontation missed the 33.33 ms budget in all 105 measured intervals.
Attack ready missed it in 20 of 1,096 intervals. The guest clock tracked wall
time in those samples. Individual animation tracks remain unverified.
See [D3D12 measurements](../research/d3d12/README.md) for comparison errors,
remaining visual differences and timing details. The exploration checkpoint
below was measured separately.

## December 21, 2026 checkpoint — USB controller through playable Eregion

**Observed implementation result.** The muted separate gameplay build accepted
physical USB-path input for New Game and Berethor's Attack. Forest terrain
was visible during the opening and first battle. After 0 HP, the launcher
started its separate 15-minute timer on opening e1c1idri.vid. Idrial's scene
finished, tutorial prompts cleared, the quest journal updated and Berethor
ran and turned on the forest path. Combat input was delayed. Audio and save
persistence were outside this test.

Local evidence and verified executable and launcher copies are under
`dump/analysis/usb-gameplay-930lqyo_` (copies in `checkpoint/`).
The launcher `research/run_usb_gameplay.py` uses the isolated
`shared-entry-party-trace` build. The copied script references the project
layout and must run from its original project location. The candidate
includes local runtime and generated changes beyond HEAD ecada8d8,
XboxRecomp d6c032e1. Gameplay executable SHA-256
`D2C2A7E4D2EBDBBDCACD8F3EE85F91E29E85666AC629B81A5CE090E1D0129860`.
Both preserved playback hashes matched. Keep this software-rendered
checkpoint as the comparison for future GPU work.

## December 13, 2026 checkpoint — Tutorial to Eregion exploration

**Observed in the muted native diagnostic.** New Game reached the first
Ringwraith encounter, accepted Attack and target confirmation, and continued
after 0 HP through Idrial's cinematic. The restored SetChoice and
DisplayStatementPopup entries ran at the handoff. Adventure Mode tutorials
and the Epic Scene prompt responded to input, and Berethor moved along the
forest path. All 112 jump-table samples matched the original XBE in the
popup retest. A follow-up reached a chest visible across a ravine without
reaching the next Orc encounter or the first save point. The passage itself
remains unverified.

The checkpoint is the separate muted route executable, SHA-256
`AEFE9EE1BD7834F4F92EF6732B01A661A91D0D2AEE5458473EF8A1B3123C9FF8`.
Both working playback binaries retained their prior hashes. Save/load,
audio, broader progression and presentation parity remain unverified on
this route. See the [current roadmap](PLAYABILITY_ROADMAP.md).

## December 8, 2026 checkpoint

The separate muted gameplay candidate reaches the opening movie, the in-engine
Eregion scene and the first battle presentation. A native trace reached the
battle initializer through the original elapsed-time fallback. The normal
Trigger event seen in the windowed xemu reference has not been observed in
the native trace. The candidate has not demonstrated a command-ready battle,
a playable turn, or progression.

At the three matched forest strips, raw position samples and the clip and depth
inputs agreed at closely aligned camera states. The opt-in renderer restores
forest geometry and writes depth. Presentation differences and slow rendering
remain. Audible playback through the guarded gameplay candidate is unverified.
The playback reference retains its documented hash. See the
[New Game transition evidence](NEW_GAME_TRANSITION.md) and
[gameplay coverage](GAMEPLAY_COVERAGE.md).


## December 3, 2026 checkpoint

A bounded unmuted gameplay-candidate run eliminated the previously reported
high-pitched tone, and the listener reported the rest of the audio sounded
fine. New Game still hung. A matched muted rerun caught command 3 pending at
the relocated slot and matched the earlier command-wait signature. The active
playback reference keeps its documented hash.

The publishing-thread shadow accepted the relocated command and staged
1,248 program words and 1,656 resource words in private host memory.
The original command handler has written back only to private scratch
in replay. Live installation, serialized ownership and completion to the
current request remain open. Track the evidence and next work in the
[native audio candidate](NATIVE_AUDIO_CANDIDATE.md) and
[New Game transition](NEW_GAME_TRANSITION.md).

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

## Historical direction — November 2, 2026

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

Evidence at that checkpoint: preserved startup/movie/menu playback; native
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

- Both script profiles prepare a guarded service for the relocated GP
  load and up to three live updates. The exact zero-only 49E2 restriction
  still applies. The remaining playback workarounds and GP/EP sample
  processing are tracked in the [DSP plan](DSP_EXECUTION_PLAN.md).
- The separate exploration diagnostic reached the roadside chest.
  Later battles and save/load remain unverified.
- Some draws still use software. Camera clipping, combat timing and
  shader fidelity need further validation on the active route.
- Explicit contiguous-memory backing is repaired for voice-table records.
  SGE/SSL/notifier/payload domains still need their own provenance audits.
- Voice resampling was tested separately. Combat balance and end-to-end
  audio/video synchronization remain open on Combined.
- EA-only audio roughness needs comparison with the original before changing
  the now-working general audio path.
- xemu fast-FPU mode changes an audio-resource identifier in this startup path.
  Use the documented software-FPU reference and compare equivalent milestones;
  do not copy that rounding bug or slow native playback to match a slow run.
- Generated code and private captures stay local. The standard physical
  controller test, Combined replay and exploration runs are separate results.

## Next milestone

Verify continuous movement and camera control, complete the next fight,
then save and reload in isolated storage. Keep the playback reference
and DSP removal gates intact. See the [roadmap](PLAYABILITY_ROADMAP.md).

## Publication checklist

For this checkpoint and future publications:

1. Review root and runtime changes separately; preserve existing unrelated work.
2. Exclude game dumps/assets, generated game code, Ghidra databases, logs,
   captures, saves, credentials and machine-specific configuration.
3. Preserve the pin for this checkpoint. If a later change needs a different
   runtime revision, verify that commit is reachable on the public fork first.
4. Check the clean build and local links. Publish only with approval.
5. Retain the [GPL and third-party notices](LICENSING.md). Review binary
   distribution separately from source publication.

## Evidence navigation

- [Front-end trace](FRONTEND_STATE_TRACE.md): latest findings first; older
  black-screen, missing-IRQ and timing diagnoses are historical.
- [Startup comparison](STARTUP_COMPARISON.md): emulator/native milestones and
  reference caveats; older sections describe older builds.
- [Working-audio checkpoint](WORKING_AUDIO_CHECKPOINT.md): first audible-audio
  milestone, before the later pacing correction. Preserve as a historical record.
- [Intake](INTAKE.md): original input and early bring-up findings, not current status.
