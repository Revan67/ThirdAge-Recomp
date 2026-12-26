# New Game transition / tone investigation — October 23, 2026

## Current route

The [unified combat replay](GPU_EFFECTS_COMPARISON.md#optimized-replay-with-screen-effects)
showed Berethor, Wraith Thrust and Idrial with the scoped
[vblank handoff](#opening-party-and-vblank-publication). The separate
muted exploration diagnostic reached the roadside chest in Eregion.
See [the exploration run](#muted-exploration-beyond-the-clearing-af5wzc_9)
and [the xemu comparison](#muted-new-game-through-idrial-comparison).
The earlier transition stalls below refer to the builds under test then.

## Bounded follow-up: guest-state snapshot

**OBSERVED / IMPLEMENTATION / TEST RESULT (2026-10-23):** User completed the
requested selection in `new-game-watchdog-relaunch-1792802233046071600`, using
the unchanged F5C1D3DC diagnostic executable, native input and mastering-voice
mute. Existing RECOMP_GUEST_SAMPLE=80,70 collected 8,996 observations: 4,498
each at function markers 35EF9 and 222EDA. These are entry markers, not sampled
instruction pointers; a marker can remain stale after a return. They do not
prove execution is stuck inside either function.

The 180-second watchdog captured main-thread ESP=00F7FE34, EAX=3, ECX=0,
EDX=8640D2DC, EBX=81708810, ESI=8170B5C0, EDI=8172CD04 and marker 222EDA.
Guest stack contains return 21EA2E at FE60, then 21C64A, 21C79C and 21D125.
Generated-source inspection places 21EA2E after the call to 21E747, the
previously researched audio-payload publication path. This narrows the next
original-instruction inspection; it does not establish the current native PC,
an infinite transform loop, or a DSP-completion fault. GPU USER PUT/GET agree
at 0009E704, which alone does not rule out other rendering dependencies.

Launcher metadata confirms watchdog exit code 3 after 180.094 seconds, without
outer termination. No relaunch is scheduled. The earlier unattended 150-second
run also ended via watchdog and recorded identical registers/ESP/marker; its
selection/milestone was not human-confirmed, so it is not an equivalent-route
control. The older 240-second New Game launcher's metadata is now available:
it confirms outer bounded termination, superseding the earlier uncertainty
about why that process disappeared. No runtime code or DSP behavior changed.

## Original-instruction follow-up — October 24, 2026

**VERIFIED GUEST EXPECTATION / original executable analysis:** Read-only
Capstone 5.0.9 disassembly of the pinned retail XBE confirms 21E89F pushes 3,
21E8A1 pops EAX, 21E8A4 adds 810 to EBX, 21E8AC writes EAX to [EBX], and
21E8AE/21E8B1 repeatedly compare [EBX] against zero and branch back while
nonzero. This is an original guest command-completion wait, not an invented
translation gate. The generated body retains volatile MEM32 reads here.

**IMPLEMENTATION / TEST RESULT:** main.c defaults RECOMP_APU_DSP_ACK to the
single startup address 804D0810. apu_dsp.c's compatibility dsp_ack_frame only
clears the configured addresses; it does not discover a relocated command
block. The relaunch log confirms that single address was configured and that
startup commands 3 and 2 were acknowledged there. The New Game watchdog instead
records EBX=81708810 and EAX=3, with a stack consistent with the enclosing
21E747 call. That is a concrete address mismatch with the preserved fallback.

**HYPOTHESIS / unresolved:** The main thread is spinning at 21E8AE on the new
command slot. Register/stack consistency strongly supports this, but the
watchdog does not capture native RIP or the pointed-to dword. Before claiming
the exact stall instruction, obtain either native-PC attribution or a bounded
read-only observation of 81708810 together with the execution location. A stale
function marker alone is insufficient. The audio tone's cause remains separate.

No extra ACK address was added, no completion was forced, and no DSP model was
changed. A dynamic forced-ACK workaround would still not execute the command
or establish correct output. This finding therefore identifies a compatibility
baseline limitation, not completion of the real DSP replacement.

## Observed failure

### Synthetic session-lifetime regression (2026-10-24)

**IMPLEMENTATION / TEST RESULT:** Added session_lifetime_fixture to isolated
tests/dsp_interpreter/bit9_experiment_test.c (vendor-relative). Debug and Release
each pass3,776 checks. The fixture uses synthetic descriptors/data and the
already-approved GP59E2 experimental profile unchanged. It does NOT execute
original firmware, model MCPX reset, or write live memory.

The regression demonstrates that dsp_exec_reset(vm) leaves the separately owned
McpxDspDmaProbe running/next/backing fields unchanged. Interpreter reset alone
therefore does not invalidate an outstanding external DMA request. Explicitly
revoking the old offline map makes attempted service fail without EOL, transfer
count advancement, or modifications to old/new command slots. A fresh private
VM/controller mapped to a different physical table can then transfer synthetic
zero data only to the new slot; the old slot remains3. This is a shadow-host
ownership contract, NOT an authentic original-command completion result.

No new reset/counter/DMA timing model or live integration was added. Still
required: an original-program reset-aware shadow session using observed reset
events and current owned backing, with stale pending work invalidated and no
implicit fallback. Do not present the synthetic fixture as completion of that
next experiment. Preserved playback, gameplay executable and pinned replay
harness hashes remain unchanged. No game launched, commit or push.

### Reset/backing follow-up (2026-10-24)

**VERIFIED GUEST EXPECTATION / original XBE instructions:** Targeted Capstone
reads at223122..223260,223261..223404 and222CD5..222DD9 show GP reset writes
at22320E (`[FE83FFFC]=EDI`) and223254 (`[FE83FFFC]=3`); EP reset writes
at223272 and2233F8 (latter value3). The GP allocation helper publishes the
physical table address at222D64 (`FE802040`) and its computed table limit
at222D6E (`FE8020D4`), with a later limit update at222DCE. These are original
requests/order within inspected routines, not hardware reset semantics or a
complete live transaction trace. The original XBE identity remains pinned above.

**IMPLEMENTATION / TEST RESULT:** apu_dsp.c::mcpx_apu_dsp_mmio records reset
writes, invalidates bootstrap_loaded for low reset bits!=3, and reloads PRAM
when those bits transition to3. It has no persistent executing diagnostic VM
to reset/resume. mcpx_apu_set_dsp_memory invalidates both bootstrap flags but
is called at initial host setup, not per guest allocation. The physical
addresses in tables can move within that backing; relocation alone does NOT
require changing the host bank base. Separately owned appended pool pages do
require independently established range resolution/lifetime. Do not conflate
those two requirements or claim the observed low command region is misbacked.

Minimum next experiment is reset-aware SHADOW execution using the captured
request and validated owned spans; no CPU-visible writeback promotion yet.
Persistent interpreter state, reset events, invalidation of outstanding DMA
references and live CPU/device synchronization remain integration requirements.
Do not implement a new timing/control profile merely to accommodate reset.

research/compare_dsp_command.py makes the payload comparison repeatable,
validating original-request extents, artifact sizes/hashes and header metadata
before comparison. Actual captured-input run reproduced zero differing bytes
for all three spans; eight ownership/request tests still pass. The comparison
does not replay anything or establish full-state equivalence. No runtime code,
generated game code, DSP models, acknowledgement configuration or baseline
executable changed in this follow-up. No game launched.

### Relocated payload comparison (2026-10-24)

**OBSERVED / IMPLEMENTATION / TEST RESULT:** User selected New Game in single
muted `new-game-dsp-payload-1792870582367443000`. At observer40.068s scratch810
again resolved to81708810 and contained3. The extended read-only sidecar saved
one original six-word header and requested program/resource spans. Allocation,
table and payload double reads agreed; this is not global atomicity or a lease.
Header (hex): `0 4E0 1B98 678 3 0`. Program source818,4992bytes; resource
source1B98,6624bytes. All three artifacts are byte-for-byte IDENTICAL to their
corresponding slices in historical natural-command-a-final/low.bin. No replay
inputs were mutated or replaced. Private source artifact prefix is the run's
`.mapping.jsonl`; binaries and allocation/SG records remain excluded from Git.

SHA256 header30D47EB4C32570E504ED2614B4690374D559AD41175DC1970F07A6BA5E36DEA0;
program1C3B25324C4CDCA08DDD5DF855B25865F46CC91F54D5674CE685D6325551D48D;
resource5FE075B4206AE23036F5A89925985D6F6864F19E5A1CC90112057F5CBD7DDA9B.
The relocated request is not distinguished by THESE payload bytes. This does
not establish full-machine equivalence: PRAM/reset state, other scratch regions,
VP frames, physical ownership/lifetime and scheduling were not compared.

Eight synthetic sidecar tests pass, including separately owned cross-page
reads, malformed SGE/extents and bounded original request sizes. One capture
attempt per process, no retry-until-stable selection, no guest write or ACK.
Source/runtime executable unchanged. After successful comparison, orchestrator
explicitly stopped owned PID13884 after checking its executable path; do not
interpret its eventual launcher exit as natural guest completion. No relaunch.

**Next integration question:** the existing model-assisted replay consumes the
same observed command/program/resource bytes and produces only private backing
completion. Establishing CPU-visible completion still requires persistent original
GP execution with validated relocated backing and reset/lifetime coordination;
adding the new address to the compatibility ACK list would not establish this.

### Live relocation observed (2026-10-24)

**OBSERVED / IMPLEMENTATION / TEST RESULT:** In muted run
`new-game-command-map-relaunch-1792870268550083300`, the user reports pressing
New Game multiple times. The read-only observer initially resolves scratch810
to CPU804D0810, value0. At observer-relative38.957s it records original GP
table record13 relocated, firstSGE=01708000, owner record12 with
VA81708000/PA01708000/sizeC000. Scratch810 therefore resolves to CPU81708810,
which contains3; the separately observed old CPU804D0810 slot contains0.
GP table record13 is VA81714000/PA01714000, size1060. Before/after allocation
records and first SGE compare equal, as do command double reads. These are
non-atomic observations, not leases, physical-hardware validation, or proof
that the exact native instruction pointer is21E8AE.

The startup address mismatch is now directly observed in this route, rather
than inferred solely from watchdog registers. It links New Game publication to
the original DSP scratch command path. Original GP execution is still absent
from the live playback mode; this capture does not demonstrate real completion
or distinguish every possible additional gameplay blocker. No extra ACK,
guest write, gate bypass, DSP model or playback modification was introduced.
Observer output is change-only; a missing line alone is not a continuous
coherence guarantee. Run completion metadata must be checked separately.

### Replay cross-check and integration boundary (2026-10-24)

**IMPLEMENTATION / TEST RESULT:** One fresh manual replay of the pinned
historical `natural-command-a-final` manifest completed evidence collection in
`dump/analysis/dsp-research/natural-command-a-final-1792870432528806300`.
The pinned worker/harness accepted all identities. Original command reads,
effects consumption, X4 clear and private reverse writeback were observed again;
live CPU-visible writeback remains false. Stop remains P64E after15,818
instructions/35,724 modeled cycles, node1CD/control4BD0/source5B20. This is the
earlier STARTUP capture, not the new New Game payload. Existing counter/halt,
DMA control and hypothetical timing assumptions are unchanged; no new profile
was enabled and no unsupported operation treated as success.

**Source boundary:** apu_dsp.c::mcpx_apu_dsp_bootstrap copies PRAM and marks
bootstrap_loaded. The live frame path remains stub mixdown plus compatibility
ACK; it does not invoke the diagnostic VM as a persistent GP. dsp_resolve uses
the configured dsp_memory bank, whereas the external observer independently
resolves original allocation records. A successful observer read is not evidence
that a live DSP interpreter consumed that backing. main.c configures DSP backing
from voice_bank; mixed-owner scratch growth still requires its own validation.

Next discriminating input is the relocated six-word header plus the original
program/resource spans and their allocation/table identity. Current observer
captured only the command dword, so it cannot establish New Game program size,
resource parameters, or equivalence to the historical replay. Do not inject
historical parameters, implement another ACK, or integrate live completion
based solely on startup shadow success.

After observation finished, the orchestrator explicitly stopped owned PID48280
after verifying its executable path. Launcher metadata records163.703s and
exitFFFFFFFF. Its outer_termination=false refers only to the launcher's timeout
branch; it does NOT mean the process exited naturally. Observer exited0 at
120.084s. No automatic relaunch or runtime behavior change.

### Command mapping observer prepared (2026-10-24)

Existing original GP trace and historical natural-command shadow replay already
establish the handler: descriptor X:6 reads scratch800..817 into X:0..5;
P:66/P:84 choose program/resource loads; P:98 clears X:4; descriptor X:18
with reverse59E2 writes the six words back. See DSP_COMMAND_SIDECAR.md for
the original instructions, historical private-backing completion and unchanged
experimental assumptions. This is not newly demonstrated live execution.

research/observe_dsp_command.py is an attach-only, bounded read-only observer
for the existing diagnostic executable. It reads original GP allocation record
13, its first SGE, and resolves scratch810 through a unique allocation owner;
it separately samples the two observed CPU slot addresses. Missing/ambiguous
ownership fails rather than masking a physical address into an assumed bank.
Before/after metadata and command equality are recorded, not called atomicity.
No guest write, DSP execution, ACK, automatic launch or native-PC claim.
Four synthetic ownership tests pass (relocation, non-contiguous pool mapping,
missing/ambiguous owner and extent bounds). Windows live-attach operation and
New Game mapping are not yet validated at this preparation checkpoint.

User confirms native menu navigation/selection works, and clarified that earlier
Load selection was simply the wrong highlighted item, not a mapping glitch.
In new-game-muted-1792800930250842700, the user selected New Game and reports
the display froze without launching gameplay. Input trace shows D-pad 0002 and
0001 presses/releases and A=FF/release reaching original caller C230E/output
30B6A0. Do not reinterpret this failure as absent host-controller delivery.

The original game then accesses its save-storage directory, frees menu resources
and re-registers audio interrupts/reloads GP/EP bootstraps. These are logged
transition steps, not proof of a completed scene load. Later kernel summaries
continue on a worker stack but show stable counts for several other imports;
GPU work counts cease advancing. There is no unresolved-indirect-call/exception
message establishing the cause. The process was already absent when the user
reported the freeze, so no live thread stack was captured. Completion/termination
metadata for this launcher was not available; do not assume that elapsed bounds
prove why the process disappeared.

## Captured tone: direct numerical evidence

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Captures record successfully
submitted XAudio2 source PCM before the explicitly muted mastering voice.
Output format is 48kHz stereo signed 16-bit little-endian. No sound was replayed.
Code never substitutes samples or changes guest DMA/IRQ/completion behavior.
The raw file is bounded to 90 sample-seconds, created exclusively, and retained
only in ignored project analysis. Logging/disk writes can perturb timing.

Two captures contain a persistent high-frequency signal:

| Capture | Full one-second windows with sustained periodic highband output |
| --- | --- |
| menu-tone-muted-1792800566747631200 | seconds 68 through 89 |
| new-game-muted-1792800930250842700 | seconds 41 through 89 |

In the first capture's steady affected windows: left-channel dominant FFT bin
is 19,500Hz, RMS approximately 0.4677 full scale, about 21.875% of samples at
absolute magnitude >=32767, and approximately 51.15% of spectral power above
15kHz. Both channels repeat exactly at lag 32 samples (also 64/128/256/1024).
Lag 16 matches only 25% of stereo frames in the sampled affected window.
This establishes periodic submitted PCM, not the original game's intended sound
or the physical speaker output. The user's earlier report locates the audible
tone in speakers/headset, not the vibration motor.

research/summarize_pcm_tone.py produces private *.metrics.json from those files,
including input hashes and one-second measurements. NumPy 2.3.5 from the existing
bundled Python was used; no installation. A synthetic quantized 19.5kHz signal
with exact 32-sample period verifies dominant-bin/period detection and zero
near-rail fraction for that fixture. This is one synthetic validation, not an
exhaustive spectral-tool suite. FFT windows are indexed by submitted sample
count, not precise wall time; input logs use GetTickCount64 and the capture logs
its initial tick. Queueing/observer effects limit fine alignment.

## Correlation and unresolved mechanism

Voice-start logs show voices 64..67 restarted with EBO=31, LBO=0 and looping
formats after audio reinitialization; later summaries show four active static
voices. Their 32-sample extent matches the observed output period. This is a
strong candidate source, not yet a demonstrated per-voice contribution: final
mixed PCM alone cannot attribute every sample to a specific voice or backing.

Source review also finds voice_resample currently ignores rate and static
sounds fetch through SGE while streams use a different path. Neither gap alone
explains the sustained 32-sample output or New Game stall; do not change either
merely because it is incomplete. No [APU-TEST] activation was logged, and no
caller of the standalone test-tone function was found in the inspected source.
The captured 19.5kHz periodic signal is not evidence for that 440Hz helper.

Next discriminating capture: retain read-only main-thread/guest-frame state at
the actual stall, inspect the repeated voices' source bytes/SGE ownership and
audio-reset/completion sequence, and compare the same transition in original
guest execution. Do not expand DSP models, force ACKs or bypass transition gates.
The tone and stall may share a reset/backing fault, but causality is unproven.

## Preservation and current scope

Diagnostic build SHA256:
F5C1D3DC52E1305B3D2B81C80E736896665CDBA2ED71214220248AE862C2A5C2.
It adds opt-in bounded PCM/voice observers and input-report tick timestamps.
Silent APU monitor regression target rebuilt: 5,455 checks pass. This does not
validate the new capture failure branch or audible playback. The build emitted
an existing shared-intermediate-directory warning; no unrelated cleanup done.
The preserved playback reference and human-confirmed menu-input executable
remain separate and untouched. No general synchronization, DSP models,
ACK/passthrough, renderer or guest gates changed. No commit/push.
# Audio milestones for the New Game comparison

**Bound voice backing smoke test.** Private `vp-bound-1795996119350640100.err`
records 256 fetched S16 samples at the same 32 locations in the
`0172C22C–0172C26B` span after the second GP load. The temporary gameplay
adapter supplied the original VA at ordinary input SGE publication. All
256 fetched samples were zero and matched the contiguous view. The earlier
low-RAM path returned 120 nonzero samples at the corresponding locations.
The run was muted. This verifies the four voices' fetched samples in that
run. Audible output, other formats and live command completion remain open.
The harness stopped after capture.

**Voice backing comparison.** Private `vp-banks-1795975534066745100.err`
compares the existing low-RAM fetch against the contiguous view at the
same resolved addresses. All 256 observations cover the same 32 S16
locations at `0172C22C–0172C26B`. The actual low-RAM path yielded 120
nonzero observations. The contiguous view yielded zero for every sample,
consistent with the caller-supplied buffer's guest VA `8172C22C` traced
in the earlier run. This identifies the backing mismatch for the traced
loop. The probe did not redirect playback or identify the low-RAM writer.
Any runtime correction needs to preserve the domain of each SGE payload,
including legitimate pool-backed voices.

**Voice SGE publication.** Original `21F8FF` preserves the CPU source VA
at `[EBP+0C]` while iterating pages. `21F929` calls thunk `241B68`
(`MmGetPhysicalAddress`), `21F946` writes the selected slot to `FE820804`,
and `21F94F` publishes the translated address to `FE820808`. The recomp
maps contiguous VAs by subtracting `80000000` and passes lower VAs
through. Since the low guest heap begins at `00F80000`, the same numeric
page can refer to either backing. The APU handler receives only the
translated value. Preserve the original VA at publication and bind it
to the table and slot so the sample fetch can verify it against the SGE.
The separate `22304F` writer sets slot `7FF` from `22541C`, the
physical-address field of contiguous allocation record 11 at `225418`.
`21D13` uses the virtual-address field of that same record to construct
its special buffer pointer. This path already provides a VA/PA pair at
publication on the CPU side. It should retain that provenance separately
from the ordinary `21F94F` source VA. The tone capture used slot zero,
so slot `7FF` is outside the measured fault.

**Voice buffer producer trace.** Private `vp-producer-1795973847548612200.err`
records `221609` returning to `221D11` for four objects that share
descriptor buffer VA `8172C22C` and length 64 after the second GP load.
Before reload the same caller configured four objects sharing `804F422C`.
`221D11` identifies the `221CAE` mapping path. The mapped physical
address in the matching source trace is `0172C22C`. Original `21D843`
writes descriptor fields `+BC` and `+C0`. It either adopts a nonzero
caller buffer at `21D888` or allocates its own at `21D8A0`. The earlier
trace observed the resulting descriptor and cannot distinguish these
branches. A targeted capture at those stores, filtered to length 64,
would identify the supplying caller before mapping.

**Voice source capture.** In private run `vp-source-1795959766586602700`,
the second GP bootstrap fired and all 256 source samples were recorded.
The user reports that New Game was not pressed in this run. This capture
was triggered by the bootstrap count, which does not identify the menu
selection. It shows that the source tone can occur without that input.
Across frames 151600 and 151601, voices 64–67 each decode the same static
mono S16 loop from physical `0172C22C–0172C26B`, via voice SGE table
`016E0000` and buffer offset `22C`. Bin 13 amplitude is 0.046357 per
decoded voice and 0.046467 after routing in the matching frames. The tone
is therefore present at source decode. Several halfword pairs resemble
32-bit float or integer fields, but neither allocation identity nor the
writer of those bytes was captured. The scene-data hypothesis remains open.

**Follow-up xemu audio and command-2 capture.** In the instrumented xemu
v0.8.136 run, the user supplied screenshots of the menu, opening video,
and in-engine scene. The selected New Game text appears gold. The user
heard wind-like noise during the in-engine cinematic and continuing into
battle, with no dialogue or identifiable music. Battle UI, enemy, and
player attack effects were audible. The association with music remains
a hypothesis. The `21E931` breakpoint at 64.748 seconds captured the
528-byte prepared New Game parameter payload, identical to the first
startup update in that run. Private trace
`dump/analysis/xemu-usb-1795931070018753300.json`; the bounded run stopped
its emulator. This observes the pre-publication bytes under xemu.

**Muted voice contribution capture.** The run at private prefix
`dump/analysis/vp-tone-reload-1795911197909765800` collected 1,024 complete
frames after the second GP bootstrap. At frame 135815 the four monitored
voices have identical left-channel bin-13 complex coefficients and their
sum reaches 0.75037 peak amplitude before clipping (0.18759 each).
This establishes coherent addition at 19.5 kHz within the captured voice
mix. The capture is after voice decoding, filtering and routing. Source
bytes and allocation ownership were not recorded. The static PCM path
resolves BA plus CBO times block size via VPSGEADDR before reading physical
memory. A source capture should record that translation and the fetched
bytes alongside decoded samples to discriminate backing from processing.

**Unmuted confirmation.** With the GP locking build and XAudio2 active,
the user heard clean audio up to New Game and a high-pitched tone after
selecting it. The log records fresh GP and EP bootstrap loads after the
startup acknowledgements. The harness stopped the game at 90 seconds.
Private evidence prefix `dump/analysis/gp-lock-unmuted-1795910441805666900`.
The listening result ties onset to the transition in this run. This run
did not collect PCM or identify the voice, buffer, or mixer stage that
produced the tone. Use muted output for further source capture.

**GP locking smoke test.** The separate Release build with serialized GP
scratch base and limit stores reached the menu and accepted New Game.
The runtime logged fresh GP and EP bootstrap loads. At 40.763 observer
seconds, relocated command 3 was pending at `0x81708810`. Repeated reads
agreed on metadata, payloads, and the effects pool candidate. The harness
closed the still-running game after capture. This establishes progress
through the tested restart and request publication. Completion and the
opening cinematic remain unverified in this build. Private evidence prefix
`dump/analysis/gp-lock-smoke-1795910256438700200`.

**Deferred visual observation.** The user noticed that the selected New
Game highlight differs in color between the recomp and xemu. No matched
screenshots or color measurements were taken. Keep this as a presentation
comparison for later. The same recomp run accepted the selection and
published command 3.

- **DSP load.** The original CPU posts command 3 at `21E8AC`, polls at
  `21E8AE`, and exits the wait at `21E8B3`. The xemu run observed the
  relocated word cleared at the exit and a later update prepared at
  `21E931`. The recomp recorded the relocated word pending. The exact
  native instruction pointer remains unverified.
- **Opening video.** The user observed Gandalf's narrated cinematic after
  selecting New Game in xemu. The retained native trace records the earlier
  `logo.vid` open but has no later `.vid` path. The xemu DSP trace did not
  record the opening asset path, decoder entry or audio submissions.
  Match the first post-New Game movie open and first audio submission to
  the load completion milestone before attributing any fault to decoding.
- **In-engine audio.** The user heard neither music nor sound effects
  during the following in-engine cinematic in xemu, then heard sound
  effects without music in gameplay. The recomp's normal frame path runs
  `mcpx_apu_vp_frame`, `mcpx_apu_dsp_frame` and `mcpx_apu_monitor_frame`
  in order. A comparison needs voice activation and stream-buffer progress
  before effects processing, followed by the output samples, to distinguish
  absent inputs from a mixing or output fault. These listening observations
  alone do not locate the defect.


## Pinned voice-backing listening result

The unmuted pinned-runtime candidate used `research/build_voice_backing_candidate.py`
to publish the original sample VA at the guest scatter/gather table write. The user
reported no high-pitched tone and a persistent hang after selecting New Game.
The run logged zero decoded samples in the previously affected silence buffer.
The prior debugger capture identified the command-3 wait at `0x0021E8AE`.
This listening run did not independently sample the blocked thread. The next
comparison is to verify that wait on this candidate and trace completion back to
the current request owner. The preserved playback executable remains available.
The user also reported that the rest of the audio sounded fine in this run.

The audible trace records the controller A press followed by a second GP and EP
bootstrap. It records startup compatibility acknowledgements at `0x804D0810`
only. The audible run did not sample the relocated command word or the main
thread instruction pointer. For a matched capture, use the read-only command
observer and one post-hang thread stack on the same candidate process. The
observer's eight offline tests passed. Match the request owner and command word
to the captured wait before attributing the current hang to that boundary.

A matched muted retry recorded the A press and a second GP/EP bootstrap.
At observer-relative 42.893 s the stable double read found command 3 at
relocated VA `0x81708810` while startup VA `0x804D0810` held zero. The observer
recorded no subsequent change through its 120-second window. At 180 s the
watchdog on the same process sampled EAX=3, EBX=81708810 and ESP=00F7FE34,
matching the earlier command-wait signature. The watchdog reports a guest
function marker rather than exact native RIP. It exited the run automatically.

## Matched xemu New Game reference milestones

The two retained breakpoint traces from the same xemu binary agree on the
relocated event order: scratch pool growth at 222E02, command-3 publication
at 21E8AC, return from the command wait at 21E8B3, then command-2 preparation
at 21E931. Both command-3 observations use 833A8810 for publication and return.
The later command-2 observations have the same prepared six-word header.
The first trace has no payload digest for that update.

Both debugger-observed publish-to-return intervals are 0.015 s. The
return-to-update intervals differ (6.549 s and 4.391 s). These are
breakpoint-instrumented elapsed times and are unsuitable as timing
requirements. Use the order and owner as the matched comparison. Opening
movie stream creation and first audio submission still need independent
markers, because neither breakpoint trace ties those events to the update.

### Opening movie trace target

The retail XBE string Data/Movies/ is at 251168. The lift has direct
references on the paths returning at E086A and 1FBE57. The latter
constructs the path in a stack buffer and calls 1F95F0 with that path
at the call returning to 1FBE8B. Observe the built string at this
boundary as a path construction marker. Corroborate successful opening
with the file operation result, and first picture/audio independently.
The missing-file fallback string at 25124C is copied at 1BFA7D,
so an attempted .vid path alone cannot establish success.

A case-insensitive scan of available native diagnostic .err and
.err.log files found only Data/Movies/logo/logo.vid among movie paths.
The original asset begins with bytes 31 44 49 56. The existing xemu
audio mode observes only DSP sites; it cannot identify the opening
movie path from its current output. This remains a trace target,
not a claim that this exact path builder is used for the opening.

The 1F95F0 path calls a table lookup at E0970 and later enters
1F2DE0. In the lift, 1F2DE0 sets object+C0 to 1, calls 1A0E60,
and only when AL is 1 does 1F2DF5 set object+C0 to 2 and tail
into 1EA880. This is a preparation-state marker, not an open
status or a presented frame. Earlier startup traces already
validated 1A0B84 (buffer ready) and 193C50 (audio resource request)
on the logo movie. Add those to the matched capture alongside the
constructed path and actual file-open status. Request, ready,
backend submission and heard audio are different observation points.
Use the software-FPU reference configuration because the earlier
logo trace documented a fast-FPU resource-ID divergence.

The lookup and file-wrapper branches have distinct markers. In 1EA880,
E4230 returns a table index or -1. On the index route, 1EA8E2 sets
object+126 after the second lookup and 1DACB0 both succeed. On the
fallback route 1BFA50 passes object+D5 to D1DB0. Return site 1BFA67
tests AL and saves it at 311C45. A zero return replaces the path
with the missing-file fallback before another D1DB0 call. Trace
1BFA67 with the requested path and AL on the file-wrapper route,
or 1EA8E2 on the indexed route, in addition to tracking the actual
kernel open if one occurs. Static reachability does not establish
which branch the opening cinematic takes.

### Breakpoint retirement check

Decoded the saved xemu single-step packet EIP at byte offset 32 for
both reference runs. In the first recording, the 13.679 s startup
hit is still at 21E8AC after stepping and must not count as a second
command store. The 13.694 s step reaches 21E8AE. Both relocated
command-3 steps reach 21E8AE, with the later return hit stepping from
21E8B3 to 21E8B5. All captured 21E931 update hits, including the two
startup hits per trace, step to 21E938. The saved EAX for each update
plus 0x10 names the same command slot as the preceding load within
that session. This is evidence of instruction retirement, including
the two distinct startup update stores, but the recorder did not
read the updated slot after stepping or trace later command-2
consumption in the emulator. The payload artifact remains a
pre-store snapshot.

### Loading screen after real command-3 completion — December 3, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** In muted run
`gp-command-followthrough-1796354276885785400`, the guarded DSP writeback
published at 81708810 and the user saw the loading screen before the intro.
The trace shows successful e01c01.scx and e01c01.sas opens. No later movie
open appears during the 60-second follow-through. The owner stopped the
still-running process at the bound. During the observed stall the sampled
critical-section counts stopped advancing while KeInsertQueueDpc continued.
This preserves evidence of activity on at least one path without identifying
the main thread wait or establishing a deadlock. Earlier attrloop.vid
evidence came from a separate run and is not the New Game movie oracle.
The next discriminating observation is the main guest thread's stack or
native instruction pointer after the e01c01 loads, correlated with the
movie preparation and completion trace targets above.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Muted watchdog run
`gp-post-load-header-1796358994215008200` again published original DSP
command-3 completion, then opened e01c01.scx and e01c01.sas. The user
confirmed the Eregion loading screen and reported xemu normally advances
from it within about 5–10 seconds. At watchdog exit, the main guest marker
was 21E8E3, EAX=81708800, and its return address was 21F213. The live
header read at 81708800 was [32, 4E0, 1C60, 84, 2, 0] in hex.
The original 21E911 instruction polls header+10 until zero before
preparing another update. This locates the next blocked handoff at an
already pending command 2. The observed header matches the retained
xemu update geometry. Native payload equivalence and original command-2
transport in the retained VM still need validation. No command-2
completion or movie start was established.

### Muted live command-2 writeback — December 7, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** In run
`gp-live-command2-1796659550429385400`, the retained GP VM received the
current VP mixbins at APU frame callbacks. The first callback advanced the
remainder of frame one through 45 effects transfers, six ring transfers,
and the exact zero-only 49E2 copy, stopping at the original P:2B frame wait.
The bounded second callback supplied the modeled frame indication and
observed all three original command-2 DMAs. It verified all 132 loaded
words and published the DSP-produced command clear to 81708810 under the
device lock and the reservation for the known guest request/mapping writers.
The diagnostic accepts one update, remains mute-only, and leaves startup ACK
and output fallback in place. This does not establish hardware timing,
continued effects frames, or safety against arbitrary untracked guest writes.

The guest left the Eregion loading screen and successfully opened
Movies/e1c1f/e1c1f01.vid. The user did not see the cinematic. The first
subsequent unresolved dispatch was 001B2E20, followed by low target 000001A2
and 000DD900. The watchdog later found 81708810 pending with value 2 again.
The diagnostic does not service that subsequent update. The first invalid
call target and the later audio request must be investigated separately.
The watchdog ended the owned run. The preserved playback binary hash
remains 1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09.

### DisableActor dispatch and second GP update — December 7, 2026

**VERIFIED GUEST EXPECTATION / original XBE:** The padded entry 001B2E20
starts with an independent stack setup. At 002093CD the original guest
pushes it as a callback, then calls 001871F0 with strings DisableActor
and SSActor. The current lift includes the callback body after an INT3
padding span, without a dispatch entry for 001B2E20. Private seeded
discovery recovered 001B2E20..001B3395 as one function, 524 instructions.
The seed is staged only. In contrast, 000DD900 is an internal loop target
of the original function beginning 000DD8F0. Do not seed that address
or low target 000001A2 from the unresolved log alone.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The muted repeat reproduced
first command-2 publication followed by the unresolved calls. The user
briefly saw a partially loaded world before the run stopped. The observer
attached only after first publication and sampled a second pending update
on the relocated owner. It has the same six-word header as the first,
but 64 different payload bytes and 20 different decoded DSP words.
Stable bytes and mapping were observed across repeated, non-atomic reads.
The original handler completed the second payload in a fresh private
command-only bootstrap via nodes 6/C/18. Continuous live processing of
that later update remains untested. No later update was acknowledged.

### Opening cinematic confirmed — December 7, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The separate diagnostic build
includes the standalone seeded SSActor.DisableActor lift at 001B2E20.
The one-update diagnostic ended with another command 2 pending and did not
log reaching the callback. The two-update run
`gp-two-live-updates-1796664020474681500` ran both original command-2
handlers on one retained VM, across three modeled frame indications on
actual APU callbacks. Both intervening effects tails completed 45 effects
transfers, six ring transfers and one exact zero-only 49E2 copy. Both
command-2 results were published under the existing guard.

The marker confirms original DisableActor execution, with no unresolved
targets reported in this run. The guest then opened e1c1f01.vid and the
user confirmed the cinematic played. The user also provided a screenshot
of a brief intervening view with a character suspended against the sky.
Its origin and comparison with xemu are still open; the image records
the pre-movie view, not the movie frame. The watchdog stopped the test with
guest marker 0022C360 and 81708810 pending with value 2 again. This scope
completes two updates; the later request's caller and payload are unknown.
The test was muted. Generated source overlays were restored. The separate
diagnostic hash begins FEFEDDDC; the preserved playback hash remains
1D263A84. No commit or push.

### Three-update follow-through and GPU flush observation

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The muted
`gp-three-live-updates-1796665973906911300` New Game run published three
original command-2 writebacks. Each interposed post-frame 49E2 transfer
passed the exact zero-only check. At the watchdog, the command slot was
clear, PFB WBC was clear and USER PUT equaled GET. The main guest marker
was 00075960, with return address 000248E9 within the lifted decode path.
The movie file opened and GPU draws continued. This does not establish
completion of the movie or arrival in the first playable scene.

The separate bounded `gp-three-cinematic-follow-1796666807932570200`
run received no New Game input and cycled through attract and title
scenes. Guarded updates succeeded for relocated owners 820E0810 and
82AB8810 as well as 81708810. At cutoff the guest marker was the original
WBC poll routine 0022C360, PFB WBC read 00010000 and USER PUT/GET were
000DCE84/000DC5A0. The peek at the earlier owner 81708810 was zero;
it is not a reading of the active relocated owner. This is one sampled
GPU wait on the attract route, not a demonstrated permanent deadlock or
New Game regression. The owned process stopped at the watchdog.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The longer muted New Game
run gp-three-cinematic-follow-1796671889197223900 accepted A input, loaded
Eregion, published three guarded DSP updates, executed DisableActor and
opened e1c1f01.vid. The user confirmed the cinematic was playing during
the run. At the 220-second watchdog the slot 81708810 was clear, while
the main guest marker was WBC poll 0022C360, PFB WBC was 00010000 and
USER PUT/GET were 000014F8/00001020. This reproduces the single-sample
GPU wait signature on the actual New Game route with clear command 2.
Neither movie completion nor playable-scene entry was demonstrated.
The watchdog stopped the owned diagnostic.

### NV2A worker snapshot during the in-engine cinematic

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Muted run
gp-nv2a-drain-1796672805963270900 exited attract mode, accepted New Game,
published all three guarded command-2 updates for owner 82AB8810, and
opened the opening movie. The user reported reaching the following
in-engine cinematic and supplied a screenshot showing a distorted,
isolated model against the sky. The screenshot establishes the visible
presentation defect; its rendering or scene-state cause is unresolved.

At the 190-second watchdog the guest was in WBC poll 0022C360 with
bit 16 set. The NV2A worker was inside nv2a_pb_consume, only 16 ms into
the current submission. It was executing NV097_ARRAY_ELEMENT16 at
internal cursor 0004BA50, ahead of the published GET 00047670 and before
submitted PUT 0004F2CC. The worker clears WBC on its next outer poll
and publishes GET only after the synchronous batch returns. Draws
continued through 197,600 near cutoff, with no reported stream fault.
This sample shows active batch execution, not a demonstrated permanent
stall. The watchdog peek at 81708810 refers to an earlier owner and is
not evidence about active owner 82AB8810 at cutoff. The captured snapshot
does not establish playable control or explain the distortion.

### Eregion cinematic geometry rejection

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The earlier xemu reference
shows Berethor on visible forest terrain in the in-engine cinematic.
The native screenshot shows a comparatively isolated model and sky
with the expected terrain absent. These are corresponding scene
milestones, not matched animation frames. In the muted native geometry
trace gp-cinematic-geometry-1796681027271488700, all three guarded DSP
updates succeeded and e1c1f01.vid opened. After the stable movie interval,
181,968 of 199,650 additional eligible batches were rejected in the
projective fixed-function bucket. No vertex-program, combiner, skinning,
incomplete-matrix or unknown-mode rejections were counted in this interval.

**IMPLEMENTATION EVIDENCE:** The fixed-function renderer only enables an
unskinned composite transform with a complete matrix/state and a constant,
positive W. The above counter classifies otherwise-complete fixed draws
which fail that predicate and then fail the coordinate fallback. The
renderer uses XY-only rasterization and affine UV interpolation, with no
general homogeneous clipping or depth test in that triangle path. The
xemu fixed-function path performs the homogeneous projection and carries
depth through to the backend. This explains a large observed class of
dropped geometry and is consistent with the missing terrain, but does not
attribute the isolated model's shape to a specific matrix, depth or clip
error. Next measure the composite W row, vertex outputs and depth/clip
state at corresponding draws before choosing a rendering change.

The native GPU worker was active 47 ms into a batch at cutoff, with its
internal cursor ahead of published GET. The owned process stopped at the
watchdog and the rendered geometry was not modified by the counters.

**REFERENCE CAPTURE:** A six-minute muted xemu 0.8.136 run recorded 26
framebuffer images, including the main menu, the prerecorded opening, and
two frames of the in-engine forest scene with visible terrain and foreground
branches. The indexed-draw log reached its 4,096-entry cap during startup,
before the forest scene. Those images establish the reference appearance,
but the accompanying log cannot establish draw correspondence for that scene.
A later diagnostic build adds an opt-in file trigger to reserve capture
capacity. This change is confined to the diagnostic overlays.

**WINDOWED MATCHED-SCENE CAPTURE:** Muted xemu and muted native runs both
passed the opening movie to the in-engine scene. Xemu framebuffer images
show Berethor, terrain and foreground branches. The native framebuffer
capture shows the sky with terrain absent. Both diagnostic traces recorded
4,096 unique draw fingerprints. Joining primitive, index count and index
sequence hash yielded 720 shared keys, including consecutive triangle strips
with 3,794, 2,162 and 672 indices in both streams. No full fingerprint
matched when the raw composite matrix was included. These are corresponding
indexed draw candidates from the same scene, with camera frame, vertex
contents and the per-draw rejection outcome still unverified. The native
projective-rejection counter continued increasing after the movie. The
next discriminating comparison is to dump vertex positions and clip/depth
state for the identified strip sequence at a matched camera frame.

**TARGETED STRIP CAPTURE:** In sequential muted runs with xemu windowed,
the 3,794-, 2,162- and 672-index strips shared one closely aligned camera
state (xemu occurrence 21, native 13 for all three). All 24 sampled raw
positions, the composite Z and W rows, viewport offset and scale, and
the 32,16,576,448 clip rectangle matched bit for bit. Composite X/Y rows
differed by up to 1.786e-6 per element when scaled by max(1, abs(x), abs(y)).
This is a near-matched camera state, without a verified shared frame number.
Both inputs requested depth test and write with GEQUAL and clip range
0 to 16,777,215. Guest depth state is distinct from native rasterizer behavior.

The native diagnostic reported fixed=0, normalized=0, screen=0 for all
three draws. Offline dot products using the shared W row gave both
positive and negative W in each sampled strip. The strip samples span
approximately [-14.30, 14.56], [-30.82, 14.50], [-27.80, 10.76] respectively.
The constant-W eligibility check rejects these draws before rasterization.
Any perspective implementation needs clipping for primitives crossing the
near plane, plus correct depth and interpolants. No renderer behavior was
changed in this capture. The comparison sidecar is
research/compare_eregion_strips.py. Raw screenshots and logs are private.

**CAMERA ALIGNMENT RECHECK:** Comparing archived strip groups with a shared
matrix within each run found no bit-identical composite matrix across the
688 xemu and 1,436 native groups examined. At the closest shared camera
state (first occurrence of all three strips in both traces), only two
matrix words differ, each by one representable float step. The Z and W
rows match exactly, as do all 24 sampled object-space positions. An offline
row-dot evaluation of these samples produced identical Z and W in both
traces and a maximum divided X/Y difference of 0.000218. This evaluation
uses host double arithmetic and does not measure GPU raster output.
The strip trace records draw occurrence rather than a guest camera update
identifier. A future exact-frame capture needs a guest camera sequence
time or update index correlated with each draw in both runs. A host flip
counter can group draws within one run but cannot establish this alignment.

**GUEST MATRIX UPLOAD TRACE POINT:** In executable sections of the original
XBE, the little-endian 16-word method header 0x00400680 occurs at 0022E75C
and 0022E77C. Both are immediates in 0022E670. At the corresponding
0022C3E0 calls (guest return 0022E767 or 0022E787), EDX holds the method
header and ECX holds the source for the matrix upload. One branch calls
0022CB10 first, while the other uses the device state at ESI+0x980 directly.
0022E880 calls this through its dirty-state update path. These are
static trace targets. The Eregion execution branch and its camera
sequence time still require live correlation. Capture the input and
output of the composition branch alongside the guest caller and draw
fingerprints to locate the two one-step matrix differences.

**MATRIX COMPOSITION CAPTURE INPUTS:** For the computed upload, break at
0022CB10 with guest return 0022E759. The guest stack at entry contains
destination, left and right matrix pointers at ESP+4, ESP+8 and ESP+12.
They resolve at this caller to the destination on the stack, the
intermediate matrix on the stack, and device state at ESI+0x980.
The routine implements each output element with separate packed SSE
multiplications and left-associated additions. Capture both operands
before the call and the 16 output words at the subsequent upload.
Use return 0022E767 or 0022E787 at 0022C3E0 to distinguish composed
and direct uploads. No archived strip record contains those caller
or operand fields. Identical operands with different output would
justify testing execution of the matrix routine, while different
operands would move the comparison upstream. Neither is established.

**LIVE XEMU UPLOAD TRIAL:** The bounded windowed run with SDL dummy audio
verified the computed-upload breakpoint at 0022E762. It selected New
Game and delivered both A pulses. The opening movie continued after
the second pulse. Five bounded debugger windows recorded 806 complete
upload records with one distinct matrix, the opening movie's transform.
The operands in the sampled computed records reproduce the observed
upload using separate float32 multiplies and additions. The 480-second
launcher terminated xemu before the debugger recorded a forest matrix.
This validates the breakpoint and operand layout for the movie path.
It leaves the forest branch and exact camera frame unverified. Do not
arm a per-upload debugger loop across the movie on a repeat. Observe the
first non-movie draw or upload in the renderer, then collect guest-side
samples within the in-engine interval. Capture AIVnP500 remains local.

**FOREST UPLOAD CORRELATION:** A new muted and windowed xemu run enabled
passive strip logging and armed the guest debugger only after all three
target strips appeared. The bounded probe recorded 69 computed uploads
from 0022E762. All 69 results were reproduced bit for bit from the
captured operands using separate float32 multiplies and additions. After
transposing the upload's word layout, 21 uploads covering three distinct
matrix values exactly matched the matrices logged at the target draws
during the same run. The new capture contained 19 consecutive strip
groups and independently reproduced the earlier closest camera match
against the archived native sample at 1.071e-7. This links the xemu
forest draws to the computed upload branch and establishes the layout
normalization for the next native probe. Guest camera update identity
and the native upload operands remain unverified. The owned run exited
cleanly. Raw capture cQ3kZuNm remains local.

**NATIVE UPLOAD TRIAL:** The isolated builder now supports
`--trace-eregion-matrix`, using `THIRDAGE_TRACE_MATRIX` and the existing
draw-arm marker to reserve the bounded records until the movie.
An initial smoke run exhausted the record limit before that marker
was added. After gating, the muted capture 6kveb_b3 logged 127 complete
computed uploads. Offline float32 replay reproduced all 127 bit for
bit. The closest pairing against the three xemu camera matrices with
verified upload operands had scaled output delta 0.000693115, with
identical right operands and seven differing left operand words. This
pair lacks a shared guest clock and does not isolate a defect in the
left operand producer. The native launcher used general draw tracing
but omitted `THIRDAGE_DRAW_VERTICES=1`, so that run cannot independently
tie the uploads to all three strip records. Include the vertex flag
and the two normal A inputs on the next run. The diagnostic processes
were stopped and the playback binary hash remained unchanged.

**NATIVE STRIPS WITH UPLOADS:** Muted native run lnoj0_q1 enabled both
matrix and vertex tracing. It selected New Game and skipped the movie
with ordinary A inputs. The closest draw-only match against windowed
xemu capture cQ3kZuNm used occurrences 13/1 for all three strips, with
all 24 position samples identical and scaled camera delta 0.000262018.
Within-run joins from the transposed guest matrix upload to the three
draws yielded three xemu groups and five native groups. The closest
upload-linked group used occurrences 4/1, identical right operands,
seven differing left words, and scaled delta 0.00069311542. Neither
comparison establishes a shared guest camera update or distinguishes
elapsed camera motion from an upstream difference. Capture files and
the private check-eregion-uploads.py verifier are local. Both diagnostic
processes have exited.

**UPSTREAM TRANSFORM SOURCES:** Original code at 0022E6C4 multiplies
the device matrices at offsets DE0 and C60, in that order. Its output
is the left operand later passed to the composite upload. The render
setup branch at 000CFFCA copies C60 from the matrix at
`MEM32(MEM32(MEM32(0x27B5D8)) + 4) + 0x40` and DE0 from
`MEM32(MEM32(0x27B5D8))`. The runtime branch used by the target draws
has not been verified. At the closest upload-linked pair, the left
operand is affine in both traces. Its last row differs from
(10.20022583, 35.74348831, -277.28488159, 1) in xemu to
(10.20021057, 35.78612137, -277.28500366, 1) in native.
The observed difference is already present before composite
multiplication. That does not establish which upstream matrix moved,
whether both captures represent the same guest update, or whether
the result contributes to a visible rendering fault.

**GUEST CAMERA CLOCK LEAD:** The original executable registers the
script function named GetScaledElapsedTime_Camera at 001BB3D0. Its
camera path (mask 2, index 1) loads the float at 002F5108, multiplies
it by the float at 002F512C, and writes the script result at
001BB439. At 0020213C the game refreshes the bank containing that
camera value from 002F50D8 and the adjacent domain fields. The scale
is sourced from 002FD288 or an override at 002F5130 on that path.
These addresses give a guest-side timing sample to pair with the
matrix upload. The product has not been shown to be a unique camera
frame ID or the phase of the Eregion camera sequence. Trace its
consumer or a sequence accumulator before using it as an exact
cross-run match key.

**CAMERA CLOCK CLASSIFICATION:** The original registration places
GetScaledElapsedTime_Camera under TimeManager, alongside realtime,
combat and all-domain variants. The mask-2 setter at 000E31AC
stores a target and step coefficient at 002F50DC and 002F50E0.
The update at 000FF8EE through 000FF942 moves 002F50D8 toward that
target by a step proportional to the update interval and clamps at
the target. The main loop snapshots 002F50D8 to 002F5108. This
establishes 002F5108 as a timing scale feeding the script's elapsed
time calculation. It cannot identify a position in a sequence.
For the transform source, the relocated XBE data initializes
0027B5D8 to 003023B8, so the live pointer at 003023B8 and the
writers of the object it references are the direct trace leads
for the render branch at 000CFFCA.

**ACTIVE VIEW OWNERSHIP:** The original XBE has 003023B8 in zero-fill
data. The direct writes identified through its published address at
0027B5D8 include clear at 000C30D0, table selection at 001A41E0,
initial view publication in the block 001FC948, and clear in the
block 0020DC6F. At 001A41E0, the argument selects a 0x1C-byte row
at 002F1AA8. The game saves the row pointer at 002E1A5C and index
at 00291174, then publishes the row's view pointer. Thus the index
identifies a view slot. It does not count updates. Both matrix
probes now record the slot, row pointer, published view pointer,
and raw timing inputs. The isolated native Release build passed.
The new fields still need live verification and an upstream
sequence accumulator remains unverified.

### Eregion renderer investigation backlog

- Verified source and trace basis: the three matched strips contain both
  positive and negative W. The earlier constant-W gate rejects them.
- Implemented and tested offline: the isolated clip helper transforms into
  homogeneous window coordinates and clips against the eye and four screen
  boundaries, interpolating raw UVs at generated vertices. The eye guard is
  a numerical choice. It is not a hardware precision claim.
- In progress: connect clipping to the indexed fixed-function rasterizer,
  carry reciprocal W for texture interpolation, and implement guest zeta
  range, compare, clear and write for the validated surface format. Xemu
  applies guest Z cull/clamp to interpolated depth, so screen clipping alone
  is insufficient. Preserve the affine route and playback reference.
- Pending: replay the captured strips, compare a muted Eregion candidate
  with the windowed xemu series, and check menu/movie regressions. Track
  remaining geometry, texture, and timing differences separately.

**OPT-IN RASTER PATH:** RECOMP_NV2A_PROJECTIVE=1 routes complete unskinned
fixed-function batches with non-affine W through homogeneous screen clipping
and reciprocal-W UV interpolation. Default software rendering continues to
use the prior gate. This candidate has no projective depth implementation
yet. The reference traces identify pitched Z24S8 (surface format 0x128),
GEQUAL, and a guest zeta offset of 0x0035C000 at the sampled camera. The next
step is to verify the zeta DMA span and apply clear, interpolated Z range,
comparison and write using that backing. Xemu's Z24S8 clear consumes the
high 24 bits of the clear value and the low byte for stencil.

**ZETA CANDIDATE:** The opt-in projective path now resolves the guest
Z24S8 surface through RAMHT and a direct DMA descriptor. It rejects spans
outside the descriptor or allocated contiguous guest RAM. The path applies
guest rectangle clears, linearly interpolated depth, range cull/clamp,
comparison and packed depth write while preserving stencil on depth-only
operations. Affine and programmable draw paths still use the prior raster
behavior. Push-stream regression suite passed 1,590 checks, including span
boundary cases. Transform and clipping regressions passed, and the isolated
Release build succeeded. Muted startup reached the main-menu artwork with
no zeta span rejection logged. This smoke test did not select New Game and
does not verify successful Eregion depth writes or occlusion.

Next: produce a bounded repeatable New Game input sequence at the existing
native input boundary, add resolved span and depth pass/reject counters, then
verify the cinematic against the windowed xemu reference and inspect any
remaining presentation or gameplay gaps. Keep the known-good build separate.

**MUTED LIVE PERSPECTIVE CHECK:** The diagnostic A replay delivered one
pulse at the verified New Game menu and a second after the movie was
visibly playing. The guest progressed through the normal input bridge,
three GP updates, and the in-engine cinematic. A preliminary attempt
confirmed startup zeta writes but the replay was missing from the binary
because DisableActor replaced its overlay map. Building and checking the
corrected combined binary fixed the test harness.

The live trace resolved handle A, physical 0035C000, pitch 2560, with a
640x480 checked extent. In the cinematic interval both accepted and
rejected depth tests accumulated by millions, and depth writes advanced.
The three target strips matched all 24 sampled vertices at their first
occurrence in each run with a maximum scaled matrix delta of 1.071e-7.
Exact full camera equality was still absent. The replay candidate captured
forest geometry and Berethor where the baseline showed sky, but showed
obvious texture streaks and lacked the reference scene's appearance.
Depth writes prove execution, while the final compositing remains open.
Raw evidence is in the ignored cinematic-draw-native-b3h0o984 directory.

Next: log matched UV/channel format, texture address mode and fixed-function
texture coordinate generation at the three strips. Test the observed
pre-sampler zero-clamp of negative coordinates against the guest address
mode. If it does not account for the artifacts, compare indexed topology,
texture-stage transforms and culling before making another rendering change.

**SIGNED UV EXPERIMENT:** The three target strips use a stage 0
texture (format 0x0C) with wrap on U and V. In their first eight vertex
samples, negative U/V counts were respectively 2/5, 4/1 and 2/4. The
old rasterizer pinned negative projective UVs to zero before wrapping.
An opt-in signed sampler (RECOMP_NV2A_SIGNED_UV=1) passes repeat, mirror
and clamp edge tests, and the muted native run visibly removed the
strongest bands in the forest. The untreated and treated frames are
from corresponding cinematic portions, without a verified shared frame.
Dark patches and character presentation still differ from the reference.
The initial paired xemu UV attempt booted windowed but missed its short
keyboard presses. The bounded controller-poll diagnostic will allow the
reference UV/channel state to be captured without relying on key timing.

**PAIRED UV CHECK:** The windowed muted reference replay reached the
in-engine scene. Stage 0 UV values match bit for bit at all 24 sampled
indices. Both renderers agree on stage 0 activation, wrap on both axes and
format 0x0C. The first two strips use 256x256, the third uses 128x128.
Xemu reports the stage 0 texture matrix disabled for all three. The input
UV and address-mode comparison therefore supports the sampler explanation
for the strongest bands. It does not establish exact texel contents,
filtering, lighting/fog, or back-face coverage. Next compare those inputs
and test the actual active state before choosing a second visual fix.

**PAIRED TEXTURE AND RASTER STATE:** The muted windowed xemu and native
replays both reached the forest. On the first occurrence of each target
strip, the complete compressed base-level hashes matched:
3,794 = 7b033f315e685ee6 (32,768 bytes), 2,162 = 049a87251db8368b
(32,768 bytes), 672 = d40bbcbab33a47e3 (8,192 bytes). This measures
the uploaded base levels, without checking decoded texels or other mips.

Both streams set filter 02062000, requesting tent magnification and
tent/tent mip minification. The software projective sampler currently
uses point samples from the base level. The three target strips had
fog, fixed lighting and face culling disabled in both streams, so those
states are not explanations for these particular draws. Blending was
enabled on native; its factors and equations remain unmeasured here.
Next test BC1 mip spans and decode, add a separately controlled filtered
sampler, and compare the in-engine output. If large patches persist,
trace the blending and per-vertex diffuse/combiner output on those
materials. Raw captures remain local.

**BC1 FILTER EXPERIMENT:** Under RECOMP_NV2A_BC1_FILTER=1 the projective
candidate validates the mip-chain span inside allocated contiguous memory,
uses padded BC1 block dimensions and computes texture-coordinate gradients
from reciprocal-W interpolation. For the observed 2D zero-bias tent/tent
state it samples texel centers and blends between mip levels. Synthetic
checks cover minimum block size, out-of-bounds rejection, the wrap seam,
and blending known colors across levels. The first replay selected no
filtered samples because the dimensionality predicate used PGRAPH rather
than the guest method bit position. Correcting it enabled the path.

The corrected muted replay reached the forest. From the latest pre-skip
report to a later cinematic report, filtered samples rose from 23,902,282
to 45,171,751 and minified samples from 100,800 to 12,425,683. The forest
still has large dark patches, so using the requested filters does not
resolve the remaining presentation issue. These screenshots are not
exactly frame-aligned. Next compare diffuse vertex inputs/outputs, blend
state and alpha/combiner parameters for the affected materials, including
the native renderer using one flat diffuse color per triangle. Raw
diagnostics remain local. No promotion to the playback build.

**ALPHA AND DIFFUSE CHECK:** On the three corresponding strips the xemu
control word 3b065400 and native methods agree on enabled alpha comparison
GREATER with reference zero. Native blend methods request SRC_ALPHA,
ONE_MINUS_SRC_ALPHA, and ADD. The paired packed combiner control, shader
and final words match. The opt-in projective alpha path now discards before
both color and depth writes. The muted replay reached the forest and
recorded 2,062,726 discards. Geometry and uneven shading still visibly
differ from xemu. The frames are not exact camera matches.

All 24 diffuse samples match after converting the native normalized
RGBA back to packed ARGB. The first two strips' samples have alpha 128
and varying RGB. The 672-index strip includes both 0 and 128 alpha.
Xemu's CONTROL_3 shade-mode bit selects smooth; native currently picks
the first vertex color for a whole triangle. This is a verified input
versus implementation gap. Next carry diffuse RGBA through clipping and
interpolate it with reciprocal W before running the combiner and alpha
comparison. Validate flat-mode compatibility and compare the same Eregion
sequence. Raw logs and images remain local.

**SMOOTH DIFFUSE CANDIDATE:** RECOMP_NV2A_PROJECTIVE_DIFFUSE=1 now
carries diffuse RGBA through homogeneous clipping and interpolates it
with reciprocal W on projective draws when SET_SHADE_MODE selects smooth.
The combiner and alpha test consume the per-fragment result. The flat
mode retains the original first-vertex path. The transform suite passed,
including a clipped alpha edge and unequal reciprocal-W test, and the
isolated Release build succeeded.

The muted run advanced through the overhead forest shot, Berethor's
close-up, and a ground-level horse shot. The report exceeded 134 million
smooth fragments. The terrain shows smoother transitions, while the
close-up still shows vertical texture stretches and missing face detail.
This run ended during the in-engine cinematic, before the first battle.
The periodic frame images are scene references without exact camera
alignment. Next capture the producing draws at selected character
pixels, compare their format, UV outputs and colors against windowed xemu,
and measure renderer cost before relying on longer gameplay captures.

**CHARACTER PIXEL PROVENANCE:** The diagnostic-only sparse map records
the last RGB-changing 32-bit raster write at each sampled coordinate,
paired with each BMP by filename. The muted run captured overhead,
close-up, and ground-level shots. On frame018, horse pixels around
(80,224) trace to a programmable BC1 triangle draw with 2,838 indices
and index hash 43422a05deb21cc6; adjacent tack/body pixels identify
765f3886ec618e74, 8e819577302fa298 and 7891d5c55e01384e, also
programmable BC1. The stage is active even though raw attribute 9 has
no declared components, consistent with UVs supplied by vertex output.
Nearby trees use the fixed-function path. The close-up at frame033
is dominated in the map by later low-alpha draws, e.g. the 48-index
dd7a5e9540df1b95 BC2 pass covering face and armor sample positions.
The last-write map cannot identify the underlying close-up material
through those blended writes.

The programmable path consumes post-divide screen-space XY from
the shader and currently rasterizes UVs affinely, with no programmable
depth path. In the corresponding xemu source, the programmable shader
adapter reconstructs homogeneous position using output W so that the
backend can interpolate correctly. Next retain opaque material writes
alongside the final blended writers and capture oPos, oT0 and the
program identity for the actor signatures, including matched xemu
inputs. Test the verified programmable differences before extending
the renderer. Raw samples are private. The replay stopped during the
cinematic, without testing the first battle.

**PROGRAMMABLE MATERIAL CAPTURE:** Windowed muted xemu and muted native
matched the three horse/tack indexed draws by count and hash. The full
22-token programs agree on every draw, starting at slot 12. Native
captured output masks oPos=f, oD0=f and oT0=c. Across 24 sampled vertices
at the first occurrence, oPos.w ranges from 11.9253 to 14.1098 and all
24 oT0 V components are negative. Eight U components are negative on the
2,838-index draw. This proves the native programmable point path loses
real wrapped UV inputs and ignores varying W. The xemu probe records
program tokens, without reading GPU-executed outputs.

The second pixel layer retains the last fully opaque source write
alongside the final RGB-changing write. On the close-up frame032 it
attributes face sample (320,144) to programmable BC1 draw 684/511eb77bb36a756d
and armor (368,256) to programmable BC1 draw 972/a43f576481810fa9.
Other character-region signatures include 366/c266c2012094b232 (BC1) and
264/c955fc8c58297ba5 (BC2). These samples are not material identification
by asset name. Raw data stays local.

A standalone conversion helper now reconstructs homogeneous clip inputs
from vertex-program screen output and passed XY rounding, depth and W
preservation checks. It is not yet used in rasterization. Next feed
verified programmable results into the proven clipped path, preserving
unsupported output handling and protecting 2D overlays, then compare the
face and armor close-up and continue to battle verification.

**PROGRAMMABLE PROJECTIVE CANDIDATE:** RECOMP_NV2A_PROGRAM_PROJECTIVE=1
routes depth-tested programmable draws with complete oPos through the
same clipping and rasterization path. It reuses vertex-program outputs
for coordinates and diffuse and rejects unsupported explicit non-unit
texture Q. Depth-disabled programmable draws keep the old route. The
transform suite and all 1,246 interpreter checks passed, and the
separate Release candidate built successfully.

In the muted replay, frame032 shows recognizable eyes, face, chainmail
and armor that were stretched in the previous close-up. The opaque-source
map attributes face (432,160) to 1932/19413f34ecaa5584 and armor (480,256)
to 972/a43f576481810fa9 through the new programmable projective route.
The point of comparison is the same scene shot, without exact camera
or draw-order alignment. Earlier frames where the horse was absent did
not establish a persistent regression, since it appears later in the
overhead and close-up sequence. This is progress toward correct Eregion
presentation. The CPU path remains slow and the first battle has yet
to be verified. Measure renderer hotspots and preserve the same
visual acceptance captures when optimizing. Raw artifacts remain local.

**PROGRESSION CHECK:** The projective candidate ended at its configured
455-second watchdog, exit code 3. The late captures were still in the
in-engine cinematic. The last periodic report logged 2,984,910
programmable projective input triangles and zero rejected shader outputs.
The actor fix is visible, but this run is not battle evidence or a
playability performance pass. Next measure per-batch vertex reuse,
zeta/fragment cost and repeated BC1 decode work. Cache immutable outputs
only within a draw batch, and validate the visual result against frame032
before rerunning the longer New Game progression test.

**RENDER CACHE CHECK:** RECOMP_NV2A_RENDER_CACHE=1 retains prepared
programmable vertices only within a batch generation. The BC1 cache
keys decoded blocks by the exact eight bytes read and decodes that
same snapshot on a miss. Transform and interpreter suites passed,
including cached/uncached texel equality and changed guest block bytes.
The isolated Release build passed.

The cached muted replay preserved the corrected Berethor close-up.
Periodic capture of that shot was 146.21 seconds after the movie skip
marker, versus 159.59 seconds in the earlier uncached run. Neither
shot is frame-exact, so the difference is directional only. The last
report had 6,137,638 vertex hits and 2,827,712 misses, and 1,033,248,442
BC1 hits and 13,722,654 misses. Late reports showed roughly four flips
per ten seconds. The 455-second watchdog again ended the run before
battle. The sampled timing overlay now builds separately and reports
vertex execution, BC1 sampling, clipping, and projective raster time.
Use phase deltas rather than cumulative averages, and treat nested
BC1 time as part of raster time. Then target the dominant measured
cost before another long progression check.

**SAMPLED RENDER TIMING:** The cached, muted profiling replay reached the
corrected character close-up. Across a three-report interval around that
shot, QPC sampling estimated 8.729 s in projective rasterization, including
1.395 s in BC1 filtering, 0.119 s in the vertex interpreter, and 0.073 s
in clipping. An earlier three-report forest interval estimated 10.595 s
in projective rasterization, including 1.598 s in BC1 filtering, versus
0.119 s in the vertex interpreter and 0.054 s in clipping.

Reports are nominally about ten seconds apart. This is sampled per-call
wall time, not a full CPU attribution, and BC1 is nested inside raster.
The measurements rule down additional vertex and clip micro-optimization
as priorities for these intervals. They leave much of the total elapsed
time unattributed. The expanded diagnostic includes both legacy raster
and the complete draw batch. Compare these nested totals, then instrument
the pushbuffer worker and guest coordination if a large gap remains.
Do not infer that the existing menu-oriented D3D11 path can replace the
validated 3D/software state. The owned replay stopped after profiling,
before battle. Raw logs stay local.

**DIRECT PUSHBUFFER TIMING:** A periodic whole-batch sample estimated
more batch time than elapsed wall time. Whole-batch and triangle
timers now accumulate every call. In a 30.245 s forest interval,
pushbuffer consumption occupied 30.160 s, including 12.196 s in draw
batches (10.564 s projective raster and 1.094 s legacy raster).
BC1 filtering was estimated at 1.630 s within raster. Method inventory
was estimated at 0.466 s. These nested measurements leave about 17.5 s
inside pushbuffer consumption outside draw batches and inventory.
The owned muted capture is recorded locally in
`cinematic-draw-native-d6q6leoo`. The next diagnostic breaks out time
by pushbuffer method at the same cinematic milestone. Menu timing
cannot substitute for that forest comparison.

The per-method replay advanced through the verified New Game menu and
opening movie into the forest. Across three forest reports (30.331 s),
pushbuffer consumption was 30.227 s and draw batches occupied 11.140 s.
Method 17FC, including begin/end and draw work, measured 12.329 s.
Packed indices (1800) took 6.329 s across 1,433,198 calls, and inline
vertex data (1818) took 3.823 s across 844,032 calls. Method times include
their callees. Approximately 7.65 s remained outside these three methods
and estimated inventory, before accounting for other methods.

The candidate caches the launch-time PB method trace, vertex shader
trace and per-method verbose flags. The comparison must repeat the muted
movie-to-forest path with the same timing overlay and report both
per-call costs and scene progress before attributing a speedup.

**CACHED TRACE FLAGS CHECK:** A second bounded muted run used the same
timing overlay, menu input and movie-skip milestones. Three forest
reports spanned 30.414 s. Packed indices took 0.0614 s across 2,922,808
calls (0.021 microseconds per call versus 4.416 before). Inline vertex
data took 0.0404 s across 1,959,552 calls (0.021 microseconds per call
versus 4.529 before). The comparison includes timer overhead and does
not claim frame-exact scene equality. Draw batches increased from
88,598 to 202,599 per interval. The worker still spent 30.279 s on
pushbuffer work, of which 28.104 s was in draw batches. Projective
rasterization occupied 24.610 s of that batch time. Optimizing the
packet diagnostic lookups exposed raster throughput as the dominant
remaining cost for this scene.

The muted candidate progressed through the corrected close-up to a later
shot containing a translucent, sword-bearing figure. The 455 s watchdog
ended the process with exit code 3 and guest function 00113560. No
battle interface or playable combat was verified. The final screenshot
and method trace remain in the ignored cinematic-draw-native-oh6p7rua
capture. The next comparison should match this later shot against xemu
to distinguish intended transparency from compositing artifacts.
For throughput, profile depth and coverage rejection, texture sampling
and blending separately inside projective raster before changing them.

**RASTER LOOP EXPERIMENT:** Moving invariant edge and depth-range
calculations out of the pixel loop and replacing floor with nonnegative
truncation passed the isolated Release build and 65,745 offline depth
rounding comparisons. The muted runtime reached the forest. Over 30.673 s
the candidate measured 24.633 s projective raster, 199,808 draw batches
and 56 flips. The preceding launch-flag-cache capture measured 24.610 s,
202,599 batches and 54 flips over 30.414 s. These are comparable phases,
with different camera frames. There is no demonstrated throughput gain.
The experiment was reverted in source and the owned replay stopped.
Next isolate coverage, depth rejection and fragment output costs before
choosing a different optimization.

**FRAGMENT COMBINER COST:** The muted forest timing overlay samples
combiner evaluation and alpha/depth/color output at independent
pseudorandom positions. The initial 30.421 s window recorded about
15.010 s estimated combiner time across 304.194 million calls, plus
6.295 s estimated fragment output and 3.658 s estimated BC1 filtering.
These are nested in batch/raster work and extrapolate timer overhead
on short calls. They are useful for ranking costs, with limited
absolute accuracy.

A candidate skips half-stage products and maps that have no destination,
and computes the mux selector only when a written sum uses it. Existing
combiner tests passed 1,106 checks. A local differential harness checked
262,144 seeded half-stages, comparing every written channel bit for bit.
The muted live run reached the forest. Its 30.160 s interval contained
301.768 million combiner calls with an estimated mean of 45.2 ns versus
49.3 ns in the prior interval. These windows have comparable combiner
call counts and different camera frames. The per-call result is
directional and does not establish equivalent-frame speedup.

**MATCHED COMBINER SPECIALIZATION:** A 128-entry histogram keyed by
active combiner program words, excluding constants, sampled fragment
calls in the muted forest. The opening transition exercised a five-stage
program. Six consecutive forest reports contained exactly one sampled
program, a single stage with both RGB and alpha writing 2*T0*diffuse
to R0 and the final combiner copying R0. The capture had no table drops
in these reports.

The candidate selects the direct four-channel calculation only when
every active word matches. Other programs still use the generic
evaluator. The combiner suite passed 1,208 checks, including bitwise
output comparisons for that program and a nonmatching control case.
The isolated Release build passed. The first three high-count intervals
in each run containing only that program measured 45.21 ns per
combiner call before specialization and 18.28 ns after. The estimates
include sampling overhead and the scenes are phase-matched. This is
a per-call improvement rather than a frame-exact throughput result.

The specialized muted replay reached the translucent sword-bearing
figure at 269.18 s after the movie-skip marker. An earlier cached
playback candidate captured the same recognizable shot at 353.66 s.
The bitmaps differ, so this is a shot-level timing comparison.
In the specialized run, dumps 041 through 051 are byte-identical.
The final nine pushbuffer reports show unchanged consumption counters
over about 81 seconds. The 455 s watchdog exited with code 3, recording
guest function 00113560. This establishes a held frame and stopped
pushbuffer progress after the shot. Playable combat remains unverified.

Both captures also show repeated unresolved transfers to 00113500 and
000001B0 around this boundary. Neither is an entry in the original XBE
jump table used by 00113560. The original table at 001135B4 contains
00113572, 001135B0, 001135B0, 00113572, 0011359E, 00113593 and
00113586. Generated code loads that table from guest memory and
dispatches out-of-list values through the indirect tail-call path.
The captured stack repeatedly contains return address 0012C18B,
which follows the call from an eight-byte record iteration loop.
These facts identify where to trace; they do not establish that this
table produced the invalid targets. Next capture the live selector,
table word, pre/post-call ESP and register state, plus the first
invalid indirect transfer's origin. Do not seed either invalid value.

**FIRST UNRESOLVED ENCOUNTER CALLBACK:** In both failed captures,
001B7E70 is the first unresolved transfer, before 00113500 and 000001B0.
The XBE has nine CC bytes at 001B7E67 through 001B7E6F, an independent
stack-argument prologue at 001B7E70, and a return at 001B7EEF before
the next function. Its error string identifies GetActiveEncTemplateID.
The existing lift merges this body into 001B7C10. The isolated builder
can expose the already-lifted body at the verified entry via
--eregion-enc-template-entry. The optional --trace-eregion-transfer
logs the first unresolved targets, unexpected selector table words,
and register/stack imbalance at the record iterator. Both overlays
are temporary. The guarded DSP and baseline playback executables
remain separate.

The first trace build exposed a cleanup bug in the builder. The
temporary overlay loop shadowed the saved original for recomp_0013.c.
The chunk was recovered from the identical copies in the October 20
and 23 local generations, whose neighboring recomp_0014.c also
matches the current generation. The original pre-overwrite hash
was unavailable. The cleanup variable is now distinct and the
subsequent full candidate build preserved the recovered chunk's
SHA-256 7F0265B69774E3220CE85FBA4C7E97789D1AA95C677D17C88CADD5A3E078F616.

**FIRST BATTLE ARRIVAL:** The XBE registration sequence at 00208F30
pushes 001B7E70 and names GetActiveEncTemplateID via 0024DCBC. In the
muted callback-enabled replay, the cinematic advanced beyond the held
frame and the first encounter rendered. Frame 050 shows the combatant,
initiative portraits and HP/AP labels. Nearby images show missing
command text or camera views without the HUD. No battle inputs were
sent. The trace recorded zero unresolved indirect calls and no
EREGION-TABLE or EREGION-RECORD mismatches. The 455 s watchdog ended
the diagnostic, with continuing flip calls in the last reports and
guest function 0022C360 in its final sample. These observations
verify arrival and rule out the previous missing-entry stall in this
run. They leave battle presentation, input, results and progression
open. The next test should compare the first command-ready view with
windowed xemu and exercise a normal battle input with a bounded trace.

**FIRST BATTLE REFERENCE:** A windowed xemu 0.8.136 run used a disposable
snapshot, SDL dummy audio, and ordinary controller A pulses at the main
menu and prerecorded movie. The short capture exhausted its screenshot
quota in the cinematic. An isolated xemu build extended the quota to
100 at a four-second cadence without changing emulation or replay
semantics. The second run captured the green encounter transition, then
Berethor facing two enemies, Attack highlighted, Taunt Foe and Skip,
HP 177 and AP 65. The first sampled command view occurred 52.41 s
after the movie-skip marker. That includes host/emulator overhead and
sampling cadence. The owned xemu process exited through its loopback
monitor.

The old native diagnostic dumps the active render surface, which can
be sampled before frame completion. The separate --capture-presented-frames
overlay uses xbox_FramebufferDumpBmp on the already-latched 640x480
window pixels. It captures at most 120 frames on the window thread at
four-second intervals without changing guest frame decisions.
The ordinary native replay still has two A pulses by default.
THIRDAGE_DIAGNOSTIC_BATTLE_A=1 allows one additional armed pulse after
a verified command view. Raw images and local launch scripts remain
in ignored analysis directories.

**COMPLETED BATTLE FRAMES:** The muted native replay captured latched
frames through the 455 s watchdog. Presented frames 092 through 094
and 112 show the same red-clad combatant and matching portrait, no
visible enemies in the battle camera, and persistent blank command
rows, hint content and HP/AP values. The combatant animates. This
rules out mid-frame capture as the sole explanation for the blank HUD.
Xemu has Berethor, two opponents and populated values at the first
command-ready view. The native frames did not show a command-ready
menu, so the third A pulse remained unarmed. There were no unresolved
indirect calls. The watchdog sampled 0022C360 and exited with code 3.

The next matched trace should compare GetActiveEncounterID (001B7EF0)
and GetActiveEncTemplateID (001B7E70) output before the first battle
menu. The former directly reads 00328FCC. The latter calls 00135B60,
which follows the list at 00327F90, matches the active ID in the pointed
record, and produces a template result. Capture the IDs and first
record matches on both paths before changing scripts or rendering.

**MATCHED ENCOUNTER GETTERS:** The windowed muted xemu run broke once
at each getter result, then detached and reached Berethor's command
menu. The muted native replay logged the same sites under the same
ordinary New Game and movie-skip inputs. GetActiveEncounterID returned
0000083D on both. GetActiveEncTemplateID returned 00000876 on both,
after walking lists rooted at 00957A50 in xemu and 01598A20 in native.
The differing roots are runtime allocations, and the values agree.
The native run still rendered the divergent actor and empty commands.
Neither getter result accounts for that difference.

The guest script registers StartEncounter at 001B7C10. At original PC
001B7E28 it calls 00137F60 with the converted argument on the guest
stack. That routine checks its current context and can dispatch through
the manager at 00328F20, slot +3C. The next matched capture should
compare the argument, gate outcome and manager dispatch before tracing
actor binding and command construction. An optional
--trace-encounter-start build overlay records those native events for
the specific caller. No battle input was sent during the getter trace.

**START HANDOFF TEST:** The windowed muted xemu run reached the
command-ready battle view without hitting original PC 001B7E28.
The muted native run reached its incomplete battle view without a
script-specific 00137F60 entry event. These observations cover the
watched StartEncounter edge. They do not establish that other
battle initialization paths were absent. Both runs were stopped
after capturing their respective battle views.

**MANAGER REFERENCE:** A second xemu capture stopped at the confirmed
GetActiveEncounterID read, with ID 0000083D, manager 0032A1B8 and
vtable 0024C248. An 18-second post-getter probe did not hit the four
lifted sites that write the global address literally. The original
vtable is mapped from XBE bytes; its entry at +00 is 001DDEC0, and
slot +3C is 00013D40. The lifted code at 00137CB9 also publishes
0032A1B8 indirectly through ESI, then tail-dispatches through slot
+00. Probe the publication and actual initializer rather than
assuming the literal global writes enumerate all transitions.

The isolated native manager-trace Release build passed. Its
getter and bounded explicit publication probes are available
with --trace-encounter-values --trace-combat-manager. Native manager
values are still pending.

**MATCHED WIPE MANAGER:** The native trace observed publication at
00137CB9, initialization at 001DDEC0, and the active ID getter at
001B7F3D with manager 0032A1B8 and vtable 0024C248 each time. That
matches xemu at the getter. The initializer selects a wipe resource
through 001DDDC0, whose XBE literals include Wipe01 and TrollWipe.
The update routine can publish the next manager via the pointer
in EDI at 001E7FD4.

The extended windowed, muted xemu reference verified the handoff at
001E7FD4 and initializer 0020B030 with manager 0032A18C and vtable
0024CAE8. It recorded checkpoints 0020B0AB, 0020B0B0, 0020B0B5 and
0020B0BC. The four words at 002824C8 were FFFFFFFF, 00000000,
00000000, 00000003 at all four points. The words are a narrow state
sample. They have not been established as a complete combat roster.
The xemu debugger detached after those six post-getter stops.

**FIRST DIVERGENT BATTLE HANDOFF:** The rebuilt native comparison
again logged 00137CB9, 001DDEC0 and 001B7F3D with the same wipe
manager and the same active and template IDs. It reached the
incomplete battle view. Through the watchdog exit, there was
no native event at 001E7FD4 or 0020B030 and no COMBAT-SETUP record.
The compiled executable contained both manager and setup probes.
Xemu took both sites and executed the setup checkpoints. This
locates the observed divergence before the normal battle manager
initializer. It does not establish which wipe gate is responsible,
or exclude an unobserved alternate publication path.

The isolated Release build with --trace-combat-wipe passed. It
samples the early-return result, the manager flags and the pending
encounter state at the three original wipe update branches
001E7E06, 001E7E92 and 001E7FAF. The next comparison must capture
those inputs in both paths and follow the first missing flag to
its producer. No completion flag was forced and no battle pulse
was armed.

**MISSING WIPE EVENT:** The windowed muted xemu trace recorded the
wipe flags progressing from zero through 00010101,00000101 to
01010101,00000101, then taking 001E7FD4. The latter flag transition
is byte +7 of manager 0032A1B8. It was visible at guest elapsed
4.67084. The native trace reached 00010101,00000101 at guest elapsed
20.52685, with the same low-byte update return, count 1 and pending
FFFFFFFF. The flag-change probe saw no +7 transition before the
watchdog. The reported elapsed values are snapshots on flag change,
not the elapsed value at termination.

A separate read-only xemu breakpoint at original PC 000F1267
identified the write to manager +7 with return address 0010BBEE.
The original call at 0010BBDE's block dispatches vtable slot +78
for subtype 2. The XBE has a direct call at 00137F24 from the
type-11 case. The dispatch table lists 00137F10 for types 3, 10
and 11, and the lifted 000E8510 scans that table by record type.
This identifies the normal event path for the missing transition.
It does not yet establish whether the native side fails to create,
queue, or dispatch the event. The isolated Release build passed
with --trace-combat-wipe-event, which observes type 11 at the table
dispatcher and the two handlers without changing their behavior.
Both muted references and the native trace exited.

**WIPE EVENT PRODUCER:** The first native run with event probes spent
part of its watchdog window in the title idle trailer. It reached
wipe initialization and the initial zero flags only. Its lack of
type-11 events is inconclusive at that coverage.

The xemu flag-writer breakpoint captured the original dispatch
stack 0010BBEE, 00328F20, 00137F29, 000E853F, followed by the
record pointer and the 00189A75 return to the immediate submitter.
The record begins 00000AF0, 00000002, 0000000B. The stack record's
caller return 001A04D0 matches the original call from producer
001A0480 into 001899E0. The producer checks bit 0 at object +84,
reads the payload pointer at +A0, emits the record, and sets
bit 0 after submission. This is the identified production path
for the reference event. It does not establish the purpose of
the guard or why the recomp misses the transition.

The expanded --trace-combat-wipe-event build passed Release.
It records the producer guard, payload pointer, subtype submission,
dispatcher and handler under encounter 083D. The local muted
launcher has a 570 s guest watchdog and 595 s host bound to allow
the event window after startup. No game timing or event logic
was changed. All previous owned runs have exited.

**LONGER NATIVE REPLAY AND TRIGGER CALLER:** The 570 s muted replay
recorded no WIPE-PRODUCER or WIPE-EVENT messages. After the normal
wipe flag sequence diverged, the native +7 flag did eventually appear
at guest elapsed 50.12661, consistent with the original threshold
50 branch. The native run then published manager 0032A18C and entered
0020B030. The setup sample at 002824C8 through 002824D4 read
FFFFFFFF,00000000,00000000,00000008 at all four matched checkpoints,
versus FFFFFFFF,00000000,00000000,00000003 in xemu. The fourth word
is the candidate-list count read by 001FA9B0 and written by
0015FFF0 as it appends qualifying object pointers. The candidate
list precedes the filter inside 001FA9B0. It is not the final active
combatant count. No command-ready frame or battle input was verified
after the native fallback.

The xemu Trigger producer's caller return is 00014A79, from
00014A40. The observed Trigger object had flags 00000004 and a
non-null payload. The caller checks the float argument and object
flags before dispatching an indexed callback via 002772F4 + index*64.
Index 17 addresses 00277734, which contains 001A0480 in the XBE's
Trigger descriptor. The two lifted calls into 00014A40 use return
addresses 00190620 and 001906E4. The next native Release candidate
build passed with a bounded index-17 dispatch probe for the object,
guard, time and payload. This will determine whether Trigger delivery
fails before 00014A40 or inside it. Both owned processes exited.

**BATTLE CANDIDATE REFERENCE:** A separate muted, windowed xemu run
repeated the normal wipe handoff and stopped at 0020B0AB immediately
after original enumerator 0015FFF0. Its three entries, in order, had
object +70 and +88 values of 00000104/08000004, 00000183/48000004,
and 00000182/48000004. The trace labels +70 as id, but the original
code compares it against the generation word of an object reference.
Treat it as a reference-validation value and do not use it alone to
identify the same actor across runs. The debugger detached cleanly
and the owned xemu instance was closed through its monitor.

The original call immediately following this sample is 001FA9B0.
It calls 001FA940 for each candidate and appends to the separate
list at 002824C8+6C only on a nonzero low byte of the return value.
The corresponding count at +68 is available at 0020B0B0, before
001211E0 and 001DD530 consume the setup. The +0C count alone cannot
establish how many actors pass the filter.

**MATCHED PREFILTER OBJECTS:** In the muted native candidate
478BDE71ABCDC47393EFEB95A68C3E59149FF86E699D81374C539659D04E60D0,
the eight +70/+88 pairs were 103/08000004, 183/48000004,
182/48000004, 104/08000004, 105/08000004, 106/08000004,
107/08000004 and 108/08000004, in hexadecimal. The three pairs
shared with xemu also have the same 00C41000 address displacement
between runs. All three reference candidates are therefore accounted
for before filtering. The five additional entries share 08000004 flags.
Their effect on selection is unverified, and the earlier xemu Trigger
handoff and later native fallback sample different guest times.

The native run again showed no index-17 Trigger dispatch, producer,
or submitted wipe event in the scoped probes. The +7 flag appeared at
guest elapsed 50.15988 before the battle manager was published.
The watchdog exited the owned run with code 3. No battle input
was sent. The next diagnostics sample the +68 list at 0020B0B0,
the group and +C4 count after 001211E0, and the +120 count after
001DD530. The probes read guest state without changing it.

**FILTER IS EMPTY IN THE WORKING REFERENCE:** The additional probes
built successfully in the isolated Release image and were absent from
the restored generated sources. The muted, windowed xemu run recorded
zero at +68, +C4 and +120 after each of 001FA9B0, 001211E0 and
001DD530. A separate paused read at the visible Berethor Attack HUD
still had all three counts zero. At that later milestone, 00328F20
had advanced to 0032D490 and 002824CC held 00CBE4D0, the reference
candidate with +70 equal to 104. At the initial four setup samples
002824CC had been zero. This rules out using a nonempty +68 list
at those sampled sites as a criterion for command readiness.

Next, capture the original write to 002824CC and the later manager
publication, then compare those writers and inputs in native. The
lift has multiple stores to 002824CC, so static cross-references
cannot establish which one ran in the reference. Compare the five
extra prefilter entries at the writer or at the earlier Trigger
boundary before attributing gameplay impact. The current native
watchdog reported 0022C360 as the last guest function. That helper
asserts and polls the NV2A write-back bit. The watchdog sample alone
does not establish a stuck bit or a GPU cause for the battle gap.

**OBSERVED ORIGINAL BATTLE WRITERS:** Armed two guest write watches
after 0020B0BC during the muted, windowed xemu reference. Both
watchpoints were accepted and fired. The first watch stopped at
0020B29B after the 0020B298 block stored ESI=0032D490 to the
manager slot 00328F20. The actor slot was still zero. The next watch
stopped at 001FEF8C with EAX and 002824CC both 00CBE4D0.
Its stack held return 0020B2A2 below the saved registers and arguments,
matching the new manager's initialization through vtable slot zero.
This pairs the manager publication with the actor assignment through
001FEF10; it distinguishes this route from the other stores found
by static search. The debugger detached and the owned xemu run exited.

The native diagnostic observes the preceding 0010AEF0 return at
0020B27D, the proposed manager at 0020B298, and the three actor
selection inputs/returns at 001FEF52, 001FEF66 and 001FEF82.
These points distinguish a missing transition from a null or different
actor result without changing any guest state.

**NATIVE BATTLE HANDOFF MATCH:** In a separate 570 s muted replay,
the original wipe fallback published manager 0032A18C, then the
0020B298 block published 0032D490, as in xemu. The 0010AEF0
gate returned 1. In 001FEF10 the index was 0, the comparison values
were both 63 hex, and the actor result was 018FF4D0. Its generation,
flags and 00C41000 displacement match original actor 00CBE4D0.
This run had exactly the three reference prefilter objects, in
reference order. The prior eight-entry native observation remains
valid for that run; the surplus is not a stable reproduction condition.
The +68, +C4 and +120 counts at the four setup checkpoints agreed
with the xemu snapshot wherever measured.

The raw render-surface dumps advanced through several forest views
after publication, but the completed-frame series had reached its
120-image cap before the handoff. No command-ready frame or battle
input was verified. The watchdog ended the test with code 3 and
again reported 0022C360 as the last guest function. The next
diagnostic build extends the completed-frame cap to cover the full
bounded run, so command readiness can be checked after actor
selection before instrumenting another guest gate.

**FIRST NATIVE COMMAND INPUT:** The extended completed-frame capture
ran muted using candidate SHA-256
9D7AE51C2D342664E242B21E2E790C819B151DA5C3E0E38D9DBB65F1B64AAED2.
After the elapsed fallback, it published 0032D490 and accepted index
zero with both comparison values 63 hex. This time 001FEF10 returned
01900320, the first entry with +70=103, and the eight-entry prefilter
list recurred. The earlier three-entry run selected 018FF4D0 (+70=104)
at the same index. Original xemu selected its corresponding +70=104
actor. The selection call is through the separate object at 00316628.
Matching the selected pointer to slot zero in both native samples
does not establish how that object's list is populated.

Latched frames 121 and 122 showed Idrial, Attack/Spirit Powers/Skip,
HP 157, AP 74, and two opponent initiative entries. After the visible
Attack menu, the existing third A pulse went through ordinary native
input sampling. The trace logged both press and release. Latched frame
127 showed the Ringwraith Shadow Captain target name and target arrows.
This verifies command-to-target selection in the muted diagnostic.
No target confirmation or attack execution was attempted. The camera
did not show the enemy models in this sample, and the target overlay
contained a solid green panel. The watchdog ended the owned run normally
with its diagnostic exit code 3.

Next compare the live vtable, indexed actor-record input and population
path behind 00316628 at the matched 001FEF82 return. Check the actor
list before the wipe fallback and before selector invocation to separate
producer order from selection behavior. Then verify target confirmation,
attack result and state progression on a bounded replay. Keep the
confirmed command-to-target result distinct from completing the battle.

**LIVE ACTOR SELECTOR:** Muted, windowed xemu broke at 001FEF71
and followed the indirect slot +10 on object 00316628. The live
vtable was 0024C87C and the target was 00017770. Its stack input
was index zero and its return was 00CBE4D0. The first three table
records held 00CBE4D0/104, 00CB80A0/183 and 00CB55B0/182, matching
the pointer/generation pairs in the reference prefilter capture.
The probe read only the object prefix, so the total table count
was not measured in this reference run.

Original callback bytes at 00017770 agree with the lifted bounds and
flag tests. The function rejects a negative index or an index at least
the count at +304, reads the pointer at +10 plus 24 times the index,
and returns it only when it is non-null and actor +88 bit 27 is set.
Original code 001214A0 invokes 00121390 for this object during battle
setup. That routine sorts the 24-byte records using comparators
00121270 and 00121290, with generation and actor +8C tests governing
the count between those two operations. The new diagnostic snapshots
the input and both sort stages as well as the lookup. The remaining
question is whether the native slot already differs before sorting or
diverges during filtering or ordering.

The diagnostic input overlay supports an explicitly selected four-pulse
mode via THIRDAGE_DIAGNOSTIC_BATTLE_A=4. The fourth pulse must be armed
at a visible target-selection menu. Existing replay limits are retained
for other settings. This enables a target-confirmation test without
bypassing the guest command path. The xemu process exited cleanly.

**FIRST NATIVE ATTACK AND ENEMY TURN:** Muted candidate
8F137C171D8395EB863CD2D38858D3CDE9756BF0469C8392A725599BCB0AD93F
recorded a three-entry table at the first 00121390 entry with
generations 103, 183 and 182. Both sorts preserved that order and
count. The same vtable 0024C87C and three entries were present
immediately before index zero retrieval at 001FEF71. Thus the actor
difference precedes the observed sorts and callback. The eight-entry
prefilter observation and the three-entry actor table describe
different structures and can coexist.

The first two A pulses followed the same menu/movie milestones.
The third opened target selection, confirmed visually in frame 124,
and the fourth confirmed the Ringwraith Shadow Captain. The input
log records both press and release. Frames 129–131 showed Idrial's
Attack impact, the enemy model and the result Immune. Frames 134–141
showed the enemy Wraith Thrust turn, including the attack windup.
Idrial still showed HP 157 in the last sampled HUD. The watchdog
ended the owned run with code 3 and last guest function 000FF770.
Enemy damage resolution, return of player control, and battle
completion remain unverified.

Original disassembly/lift identifies 001EF540 as a table rebuild
candidate. It clears destination +304, enumerates object references,
checks generation and +88 bit 27, and excludes type +78 equal to
0D when +E14 bit 8 is set. Accepted entries are initialized through
001E7520 and counted at 001EF644. 001EF4B0 can also append records.
Compare those original writer inputs and call sites in both runs
before changing actor membership or order.

**ORIGINAL SLOT-ZERO WRITER:** A read-only xemu write watch on
00316638 was armed from boot in the muted, windowed reference.
The watch caught a kernel zero and a guest zero during initialization.
The first populated value was 00CBE4D0, generation 104, under
encounter 083D. It stopped at 001E7599 immediately after the pointer
store, with EDI holding the actor and a 001EF614 return on the stack.
At that point the table count was still zero. This verifies that the
reference adds Berethor as the first entry during the 001EF540 rebuild.
The watch was removed and the owned reference exited.

The isolated native build logs generation, type, flags, type-specific
flags and current ordinal at 001EF5E1 for validated enumerator
references, and the actual slot-zero write at 001E7597, including
the writer's caller. Compare those two observations before changing
guest behavior. They distinguish different enumerator order from
an earlier inclusion or exclusion difference.

**MATCHED REBUILD CHECKPOINTS:** Muted, windowed xemu entered
001EF540 with destination 00316628 and caller return 00205987.
Breakpoints at 001EF5E1 (valid reference) and 001EF614 (record
initialized) paired for exactly three actors. The sequence was
104/type 0008/flags 08000004, 183/type 000D/flags 48000004,
and 182/type 000D/flags 48000004. The two type 000D actors
both had +E14 equal to 08000050 and passed the bit-8 check.
The count at 001EF669 was three. No 103 record reached the
valid-reference checkpoint in this execution. This does not
establish whether the actor was missing earlier, absent from the
enumeration, or rejected by reference validation.

**NATIVE REBUILD INPUT DIVERGENCE:** Muted candidate SHA-256
09BE789896B56AE13C47D98FDA83B8CC1FFC08A2E05766CE91DAEDE681B8E481
entered the validated-reference checkpoint with generation 103,
type 0008, flags 08000004 at ordinal zero. The slot-zero writer
recorded 01900320 from caller 001EF614. The next two generations,
types, flags and type-specific fields matched xemu (183 and 182).
Generation 104 did not reach the checkpoint in this rebuild.
The writer ran before the recorded +7 wipe fallback. The native run
was stopped after the paired evidence, with no battle input sent.

This places the observed player difference before the rebuild's
type and flag decisions. Both player records passed the same branch
and both references contained three records after the first sort.
Next inspect the per-group object enumeration feeding 0014B020,
including the group records selected by 00135E10 and the pointer and
generation values before 001EF5E1. Also capture the callers that
initialize the two actors before enumerating them. A missing record
and a rejected stale reference remain separate explanations.

**RAW REFERENCE LIST:** In the muted, windowed xemu comparison,
the 00205987 rebuild read registry base 00C4DE10, stride 272,
and registry count three. 0014B020 returned three list entries,
first index zero and last index two. At 001EF5B4, before the
rebuild's generation check, every reference stamp already matched
its actor. The three stamp/generation pairs were 104, 183 and 182
in that order. Thus the reference supplied Berethor before the
rebuild validated its raw list.

Original static analysis resolves the 0024D574 predicate at
0014AE20. It checks the registry wrapper's actor pointer and stamp
and requires positive actor +8C before accepting this caller's
mode. As the filter may clear a stale pointer, the native overlay
captures candidate fields before predicate execution and its
original return afterward, as well as the raw list supplied to
the rebuild. That will distinguish a missing registry actor from
predicate rejection. The xemu process detached and exited.

**REGISTRY ALREADY DIFFERS:** Muted candidate SHA-256
FAC1ED0E3F075A9705A09A9F44D8CA29CE912D440E15F7D615B2F6267147EA55
recorded registry base 0188EE10, stride 272 and count three. The
predicate saw generation 103, 182 and 183 at registry wrappers
0188EE10, 0188EF20 and 0188F030, respectively. All three reference
stamps matched and the predicate accepted all three. The resulting
raw list was 103, 183 and 182. Each wrapper address has the same
00C41000 displacement from the corresponding wrapper in xemu.
The first wrapper binds 103 in native and 104 in the reference.
The two enemy bindings agree even though the iterator orders them
differently from registry storage. The native process was stopped
after this scoped capture. No combat input was sent.

The observed mismatch predates the registry predicate as well as
the rebuild and sorts. Next observe first-wrapper +88/+8C writes
and their original callers, from initial population to the rebuild.
Compare the binding arguments or upstream actor selection before
considering a change to encounter initialization.

**REFERENCE PLAYER BINDING CALLER:** In a muted, windowed xemu run,
the watch on first-wrapper +88 (00C4DE98) observed a zero during
registry initialization and another zero before encounter 083D.
The populated Berethor binding stopped at 00136EC3 immediately
after storing EDI=00CBE4D0. EBP pointed at the first wrapper.
The stack held returns 001AF40A and 001C274A. The original
00136E60 routine stores the pointer at +88 and copies the actor's
generation into +8C. Its caller 001AF400 forwards the actor
provided by the 001C26A0 traversal.

For a missing or stale existing binding, the traversal reads
wrapper +70, checks its index against 003197D8, and retrieves
the pointer from 0031A374 plus 32 times the index. The reference
watch proves the resulting actor and caller chain. It did not
capture the lookup index itself or the earlier writes to +70.
The native diagnostic now observes the index and resolved actor
at 001C273D and the slot-zero binding inputs at 00136EBF.
The next matched capture should compare the index and table
entry before tracing the write that established their values.

**REFERENCE BINDING INDEX:** The muted, windowed xemu watch on
first-wrapper +70 saw the registry initialization store zero and
then 0014CFB2 store zero for encounter 083D. The latter stop
reported 001DDCDF in the stack, and the original lift shows a
call to the containing routine at this return. At lookup 001C273D
the wrapper resource was 0872, the index was zero, and the
returned actor was 00CBE4D0 (generation 104). The index write,
lookup result and earlier pointer-store trace now establish the
reference inputs at this boundary. The xemu debugger detached and
the owned run exited.

**MATCHED INDEX, DIFFERENT ACTOR TABLE VALUE:** The muted native
candidate 2767AA65413C810CD3829170CCA2EE3F5467B4004AA3DA75B6F3D73441C78DF3
looked up resource 0872, index zero at 001C273D, exactly as xemu
did. Native resolved 01900320 (generation 103) and passed it to
the 00136EBF binding block through return 001AF40A. Xemu returned
00CBE4D0 (generation 104) at the same lookup. The wrapper's
assigned index therefore agrees. The difference exists at
0031A374 before binding. The owned native run stopped after
capturing the lookup and write with no battle input sent.

Static lift identifies an insertion path in 001206F0. At 001207CC
it stores ECX at the selected 32-byte record's +BA4 pointer
field. The table object for the observed lookup is 003197D0,
so that field of record zero is 0031A374. One caller,
001A4E40, traverses the linked list rooted at 0029B8A4 through
actor +60. It appends type-8 actors with +88 bit 27 set, up to
six, through 001A4E89, and can also append resource-only
entries through 001A4EBC. The captured lookup does not establish
which writer populated the live slot. Watch 0031A374 in xemu
first and match the confirmed writer and input order in native.

**REFERENCE TABLE REORDER:** A muted, windowed xemu write watch
on 0031A374 captured the initial insertion at 001207D6. It
populated slot zero with 00CBF320, generation 103 (the Idrial
actor), with return 001A4E93 in the stack. A later watch stop
at 0019A85E replaced that pointer with 00CBE4D0, generation
104 (Berethor). Both writes occurred before encounter 083D was
active. The linked list contained the same type-8 generation
sequence 103 through 108 at both stops. All six had +88
flags 08000004, so the earlier observed discrepancy is not
explained by reference insertion putting Berethor first.

The later writer is inside 0019A780. Its original code visits
the 32-byte party records and, when a record's +5 bit 0 is
clear, finds a later record with that bit set and swaps the
records. The native diagnostic observes the routine's caller,
initial record flags and swap decision before it modifies the
table. The xemu watch did not read the pre-swap flags, and the
native compaction call and inputs remain unverified. The
owned reference run exited cleanly.

**MISSING PRE-MOVIE PARTY DEACTIVATION:** The original 0019A780
entry trace showed the initial 001A4EED call with all six entries
in generations 103 through 108 and flags 01. That matches the muted
native trace. A second original call, return 0020314E, came
before encounter 083D and before the opening movie. At entry
its slot zero (103) flag was 00 and slots one through five
remained 01. The original routine swapped slots zero and one.
The native pre-movie trace, candidate SHA-256
E472D075CFD3387CF0B032C79CC0EBF0ADC36C5DA6ABF388F450564F5DE3A88E,
recorded only the initial call before e1c1f01.vid opened.
It showed no swap before the owned run was stopped.

The original 002030C0 code looks up a named party entry, then
clears that entry's flag bits zero and one for the disable case
at 0020313F, immediately before invoking the compaction routine.
This is the caller that reached the watched original swap.
The native observation alone cannot distinguish an absent
002030C0 invocation from one that returns before 0020313F.
Next capture the xemu function's caller and name/enable arguments,
and compare the native entry and named lookup result before
changing game behavior. No original game state was forced.

**MISSING SCRIPT SENDMSG EVENT:** The muted, windowed reference
called 002030C0 from return 00206272 with party object 003197D0,
name fewj and enable zero. The original named lookup returned
index zero and then the flag write passed through 0020313F.
A separate reference breakpoint at 002060F0 captured event B54,
subtype zero, type 73 hex and the same name argument. The stack
identified submit return 0018D393 in 0018CFE0. The original
XBE registration table at 00249684 pairs that function with
SendMsg. Its B54 range at 0026F06C dispatches to 002060F0,
and type 73 selects the deactivation case at 0020624E.

Muted native candidate SHA-256
A62E6E658CA4557CC44A78EC8A4715CB9DA33F53EA5A2B281A21F4CE60B59E96
recorded initial party order and opened e1c1f01.vid. The new
B54 submit, handler, toggle and flag probes emitted no records
before this milestone. The owned run stopped there. No behavior
change or playback replacement was made. Compared with the
reference, the first observed difference is at or before
SendMsg's submission. Next compare the reference script VM
call site and the arguments on entry to SendMsg; absence of
B54 alone cannot distinguish a missing invocation from a
parse, argument, or early branch difference in that function.

**SCRIPT CALL DIVERGENCE:** In the muted, windowed xemu
reference the B54 SendMsg invocation returned to 000DE61C,
the script VM's indirect native-call bridge. The five typed
arguments had tags 1, 2, 2, 2 and 3. The middle numeric values
were 2900, 0 and 115, corresponding to the emitted ID, subtype
and type. The captured script/native stack also contained
0018B54C and 00076A26. Immediately preceding calls included
IDs 1900 and 1901 through the same VM bridge.

Muted native candidate SHA-256
42D263D98834B1B1D03FB6BA41091E4B43A1CA27BA25327C52754F96D82BA7BD
recorded 96 SendMsg entries through movie open. It reached the
same VM bridge and emitted the same 1900/1901 message family.
None of those sampled entries contained the second argument
2900, and the explicit 2900 entry check was exempt from the
general trace cap. There was no B54 preparation or submission
during that pre-movie interval. This places the difference
before the observed SendMsg parser/dispatcher for the missing
call. It does not establish whether script control flow skips
the call or reaches a call site with a different argument.
Compare the script program counters and branch inputs around
the common 1900/1901 sequence in both paths. Both processes
exited, the generated sources were restored and the playback
reference hash was unchanged.

**SCRIPT LOOKUP TRACE TARGET:** The saved return 0018B54C follows
the dispatch helper at 0010E1D0. At 0018B532, its EDI lookup input
is copied from the wrapper's entry argument at ESP+0xC. In the
helper, the current table descriptor supplies the searchable row
count and row pointer at descriptor +0 and +4. It passes the key
and 8-byte row width to 0020E810 with comparator 000F53A0. These
are lookup inputs and descriptor identity. They are distinct
from the script bytecode position. Capture the wrapper opcode,
caller, key, selected descriptor and row on both runs at the
common 1900/1901 call family, then correlate the VM closure and
the missing 2900 invocation. This defines an upstream comparison
before choosing a behavior change.

**MATCHED SCRIPT PC AND VARIABLE NATIVE REPRODUCTION:** A muted windowed
reference trace at SendMsg verified the call chain through 000DE61C,
00175913 and VM call return 00174D73. The interpreter frame gives the
next instruction and the prototype's code base. The seven 1900/1901
calls used PCs 6, D, 14, 1B, 22, 29 and 30 in the code beginning
0000000C,0000000B,8001DAC6,7FFFFFC6. Message 2900 followed at PC 6
in the different code beginning 0000000C,0000000B,8002D4C6,7FFFFFC6.

The muted native E41CCC0E build reproduced both prototypes and those
calls at matching bytecode indices. It emitted five 2900/type-73
events before the movie. The first matched fewj, cleared its flags,
and swapped slot zero with source index one. The earlier muted
42D263D9 build did not emit any such event before the same movie
open, despite opening the same SCX paths in both captures. This
establishes that the missing-party-event path is conditional across
observed runs. Timing, allocation and any other runtime conditions
behind the variable result remain unverified. The observations do
not support a general SendMsg or bytecode execution fix. Owned
reference stopped after the pre-movie trace. Private logs are
capture.2NKJG7LC and cinematic-draw-native-x3u575i8.

**EARLIEST OBSERVED MESSAGE SEQUENCE SPLIT:** Aligning the two
native pre-movie traces by argument tags and the exact type-2
numeric words, with guest pointers ignored, yields 77 matching
SendMsg records at the start. Both runs have seven message-2600
calls before movie open, including three of subtype 1/type 7.
In the run lacking B54, two of those type-7 calls appear
before the matched 1900/1901 family. In the run emitting B54,
the same typed argument pattern appears twice after B54.
This is an ordering difference. The argument names and causal
relationship remain unverified. The original A28-A8B dispatch range
maps to 001C8250. For subtype 1/type 7, the handler reaches
001C0920, which copies the name string and calls 000E3ED0 and
001AE050. Capture those two message name arguments and their
upstream caller before changing party dispatch.

**REFERENCE PARTY BINDING REPRODUCED:** After the normal movie-skip
input, the same muted E41CCC0E run entered encounter 083D/template
0876. Wrapper resource 0872 at slot zero bound generation 104
(Berethor), with HP 177. Both enemy slots were populated, generations
183 and 182. This matches the reference opening composition and
demonstrates that the earlier Idrial path is variable. The owned
native run was stopped during the original wipe after collecting
the binding. Command readiness and a full battle remain unverified
on this run. The prior successful muted Idrial attack remains a
separate verified observation.

**SAME NATIVE BINARY, BOTH OUTCOMES:** A fresh muted launch of
E41CCC0EC0241E50527656A86F8DE3136297A5FC5ACCD618882C104E2634D9DB
opened the same movie with 88 SendMsg records and no pre-movie
2900, party toggle or slot swap. Prior capture x3u575i8 used the
same executable and recorded 93 calls including five 2900
events. A typed-argument and bytecode-position comparison matches
the first 77 SendMsg entries. The no-toggle capture next has
two 2600 subtype-1/type-7 calls at prototype prefix
0000004B,800002E7,0000004B,7FFFFFC6, PC 14, opcode 00030002.
The subsequent nine entries match, including 1900/1901. The
toggle-producing capture then emits the five 2900 calls followed
by the two 2600 calls at that same PC. The no-toggle capture ends
its pre-movie message stream at the shared 1901 call. This
reproduces branch variability without a new executable and
refines the earlier 2600 finding to an ordering difference.
Compare the parent script call or scheduler inputs before the
first differing call. Private repeat capture vsej3q47 was stopped
at movie open, before a first-battle observation was possible.

**REFERENCE PARENT SCRIPT:** In muted windowed xemu capture H6gzhEEs,
the 2900 call at PC 6 was inside a child called by VM return
00174D73. The parent code prefix was
0000000C,80000227,0000004C,0000000C and the call instruction was
PC 8 / 00008002. The preceding 1900/1901 prototype instead
entered through 0017ADD5 and the protected callback return
000FAF8B. Native diagnostic 252C0BDA in capture 4emiq2po reached
movie open without B54. It reached the 1900/1901 prototype from
0017ADD5 and the two earlier type-7 message-2600 calls from
outer code 0000000B,800002A7,0000000B,00000007 at PC C. This
distinguishes the missing outer script call from the shared
entrance callback. The builder now also selects the confirmed
parent fingerprint for the next native comparison. That latest
adjustment is syntax-checked and awaits a build and live trace.
Both owned processes exited.

**PARENT BRANCH CONFIRMED IN THE OMITTING RUN:** Muted native
5BF2B43B, private capture 4hb8wxqf, entered the same outer script
that xemu uses to invoke the deactivation. Native executed PC 0
(0000000C), PC 1 (80000227), then PC B (00000000) and reached
movie open with no 2900. It entered this parent via a further
script with prefix 0000000B,0000000E,7FFFFFC6,800002E0 at PC D.
Original bytecode dispatch maps 0x0C to 00174E57, which reads a
constant symbol and calls lookup 000FA2B0. Opcode 0x27 maps to
00175416. It pops the typed value and jumps on tag 1 to PC B
for this operand. The XBE's lookup default at 00249328 is tag
1 with payload zero. The skipping native run therefore took the
tag-1 branch, while the reference reached the child call at PC 8.
A lookup miss is one possible route to tag 1. The symbol and
actual lookup result provenance remain unverified. The next
guarded native probe logs the tested value and the key's first
16 payload bytes. That probe is syntax-checked and awaits build
and live confirmation. The owned runtime was stopped.

**ONE-SHOT ADVENTURE CALLBACK:** Muted windowed xemu capture
UIfBT750 identifies the first 16 bytes of the tested global as
gAdventureCallba. The matching table node had tag 5 and a
nonzero closure payload at the child call. Muted native
1ECAE772, capture fwn84657, explicitly tested tag 5 for that
same name prefix at PC 1, fell through to PC 2, called the
deactivation script at PC 8 and emitted all five 2900 events.
Both runs were stopped after the diagnostic milestone.
After the child returns, the native parent executes PC 9
(00000044) and PC A (00000013). The original handlers push
one tag-1 value at 00174D7A and store to symbol constant zero
through 0013FF00 at 00174F68. This is a one-shot consumer of
the same global tested at PC 1. It remains unknown whether
a missing initialization, prior clear or another table context
explains the tag-1 outcome in the earlier run. The next native
overlay filters the symbol at 0013FF00 and records the incoming
write, context, table and name. It awaits build and runtime
verification. Neither playback nor guest behavior was changed.

**LATE CALLBACK INSTALL PROVEN:** Muted native D30C24D2 in private
capture h3faakle confirmed the full name gAdventureCallback. Its
initialization script (prefix 00000030,00000013,00008030,00000053)
wrote tag 1 at PC 1B6. The pre-movie parent then read tag 1 /
payload zero and jumped to PC B. At that point the context,
table, and key matched those of the later install. The installer
script (prefix 0000004B,0000000E,7FFFFFC6,80000123) wrote tag 5
at PC 7, after the parent had returned and before the 1900/1901
entrance messages. Movie open then occurred without deactivation.
For this observed failure, the closure was installed too late
for the consumer. The producer-versus-consumer order explains
the skipped call in this run. It does not yet explain why the
order changes. The builder now recognizes the installer script
for a caller trace. Compare the installer and consumer ancestry,
including the already identified native protected callbacks,
before changing dispatch or scheduler behavior. The owned process
was stopped at movie open and no guest state was forced.

**SUCCESSFUL ORDER AND CALLER IDENTITIES:** Muted native
E50F56E5 (private capture _vvtvobj) reproduced install before
consume. The installer is called at PC 11 (hex) from script
prefix 0000000C,00000044,7FFFFFC6,800111C6 and writes tag 5
at its PC 7. The 1900/1901 entrance callback then runs through
the protected-call return 001856F1 inside original 00185450.
The consumer follows from outer script prefix
0000000B,0000000E,7FFFFFC6,800002E0 at PC D, the same owner and
PC observed in the late-install run. It reads the same table
and key as the install, executes the deactivation, and writes
tag 1 at its PC A. The older, late-install trace reached the
installer's parent script for its SendMsg calls only after the
same consumer had already returned. This narrows the problem
to relative invocation of the outer scripts. It does not yet
establish the event source, queue rule, or native runtime defect
that changes their order. Track the entry of both outer scripts
and the resource/boundary that publishes their closures. The
owned muted diagnostic stopped at movie open.

**DISTINCT ORIGINAL DISPATCH PATHS:** The muted native 6641CE05
run (private capture j14wmzu_) reproduced late installation. The
consumer's outer script entered through protected return 00185D52
in 001857F0. The installer owner later entered through 001856F1
in 00185450. Static code shows direct calls to 001857F0 from
001899E0 and 00189890, each supplying a message record. In the
late-install capture, a SendMsg with ID 2000, subtype 0 and type
67 immediately precedes the consumer outer script entries. The
causal association with that specific message remains unverified.
The isolated builder now records ID 2000 at 001857F0 so the next
comparison can tie the parent to an actual submitted record.
The muted run opened the movie and was stopped. No scheduling
or guest state behavior was changed.

**DIRECT MESSAGE RECORD REQUIRED:** Muted native capture d5ihinyz
reproduced late callback installation. A message-2000 record with
type 67 entered the original handler immediately before the two
consumer-owner script entries. The exploratory unwind from the
interpreter to the saved record pointer yielded inconsistent words
and did not prove the trigger. The suspect event field was removed.
The replacement probe is at the original protected invocation in
001857F0 where EBP is the live record and EDI identifies the script
call arguments. It records the event and selected closure together.
Original XBE strings corroborate the two dispatch roles:
001857F0 uses Lua_HandleMessage_Table and 00185450 uses
Lua_RunScript_Table. No message or guest scheduling was changed.
The run was stopped at movie open. The replacement probe is
syntax-checked and still needs a live comparison.

**CONSUMER EVENT IDENTIFIED:** Muted native 215919D0, private
capture 0_inw_8p, recorded the live message and handler closure at
the protected dispatch call. The outer consumer prototype
0000000B,0000000E,7FFFFFC6,800002E0 ran under message 0xAF0 (2800),
subtype 1/type 0 immediately before its call to the callback
consumer at PC D. That dispatch occurred after closure installation
in this run, and the callback executed and cleared normally.
Message 2000 separately entered the dispatcher, but it was not
the observed invocation of this consumer. The next guarded probe
records the native return address when the original 001899E0
submission receives 2800 subtype 1/type 0. This will narrow the
producer rather than modifying scheduling on an assumed race.
The owned muted run stopped at movie open.

**DIRECT 2800 PRODUCER:** Muted native EF86229A (private capture
dcvc0pl3) reproduced the late installer. Several native callers
submit 2800 subtype 1/type 0. The invocation that reached the
consumer's PC D and tested gAdventureCallback followed the
direct submit return 0019B215 inside 0019B170. The nearby
001AF8E7 invocation entered the same Lua handler without that
PC D callback. 0019B170 resets fields of its input object,
calls 00137B30, then directly submits 2800. The XBE contains
the function pointer at 0024C1A8, giving a concrete indirect
call lead. The later return 001CF427 also dispatched 2800 but
did not re-enter the callback consumer in this capture. This
rules out treating all 2800 messages as equivalent and identifies
the producer to trace against the installer. The installer-side
caller probe required a corrected patch anchor and was not in
this run. It is now staged and syntax-checked. The owned
diagnostic stopped at movie open without changing playback.

**STATE ENTRY VERSUS TIMED SCRIPT:** Muted native 48463660
(private qtky745v) captured both origins on the late route.
Original state method 001AF7C0 invokes 0019B170 through its
vtable address 0024C1A8, with return 001AF969 and object
00328F20. That state entry submits the consumer event while the
guest dispatcher counter is 1. The callback installer then
runs under request 012F through return 00189CB1, with counter
2. It installs the closure in the same table/key the consumer
already read. These counter values are dispatcher iterations,
not host seconds or proof of exact camera synchronization.

Original 00189BE0 traverses 0x1C-byte entries from the table at
002F7ADC. It subtracts the current scaled delta from an
entry's timer at +0xC, reloads it from +4 when due, and checks
the virtual result and selector before invoking the primary
script at +0x10. The secondary call at 00189CB1 invokes the
entry's +0x14 request after a return-value comparison. The XBE
references this timer handler at 0026E758. The captured 012F
installer uses that secondary call path. Next compare the
active timer entry, result and gates against the original
state entry in xemu and in both native orderings. This supports
tracing the real readiness boundary without adding a delay or
forcing the callback. The muted run exited at movie open.

**SAME-BINARY ZERO-DELTA SPLIT:** Both muted native captures use
A771F33DF90DFFDED9E144D11CEAB8F2E99AB3CF5C3930AEC06EE3B60D49BE8E.
In 8z_q0zyy, timer request 012F is enabled with zero remaining
and reload values at dispatcher iteration 1. Delta 3C88AB86
(0.01668335) makes the timer due. The virtual gate returns zero,
the selector is zero, and primary script 0130 returns 1 against
threshold 0. The secondary installer then runs before state
entry. In hc2m4f24, the same entry at iteration 1 receives
delta zero. The original comparison treats the timer as not due
at equality. The state entry then consumes tag 1. At iteration 2,
delta 3D88AB86 (0.0667334) makes the entry due and the same gates
pass, but installation is late. Both tests stopped at movie open.

The timer consumes 002F5100 times 002F512C. On 0020213C's update
path the scale is copied from 002FD288 unless the explicit
002F5130 override is nonnegative. Original 0011F640 computes
002FD288 from the difference between the current guest vblank
count at 0030AF68 and the previous sample at 002FD284. Its
per-count multiplier is 3C88AB86. Reset and clamp paths also
exist. The failing capture proves zero input at the timer.
It does not prove which clock path produced it. Next trace
current/previous counter, reset flag and published scale at
the matched state transition in native and xemu. Verify whether
a zero update is valid there before changing host pacing.

**CLOCK PROBE COVERAGE:** Muted native diagnostic 95751D49
reproduced the zero timer delta and empty callback at iteration 1.
The installer ran at iteration 2 and the opening movie file opened.
The earlier idle trailer consumed the first input pulse. A second
pulse at the menu started New Game. Earlier clock samples confirm
that equal current and previous vblank counts with reset clear
produce zero. The shared report cap was exhausted by the
002022A6 update caller before the critical transition, so these
samples do not identify the source of this specific timer delta.
The next diagnostic reserves separate clock budgets for 001C0ACA,
002022A6, and other callers.

Windowed, muted xemu played the opening movie during the bounded
reference probe. Neither selected breakpoint (00189C9D for request
012F or 0019B170) produced a qualifying hit. This attempt did not
establish a matching script milestone. Anchor the next reference
probe to the observed 2900 callback before comparing its clock path.

**FIRST EREGION CLOCK SAMPLE CAPTURED:** Muted diagnostic 07F97843
(private yqo03ts2) recorded caller 0019872F reading vblank 0xC7B
after 0xC7A with reset clear. Clock output was 0.0166833512 s. The
next timer record has that same delta at dispatcher iteration 1.
The 012F installer ran before 0019B170 entered at iteration 1.
The first 001C0ACA sample of this transition followed both events.
The New Game owner published command 3 and three live updates, and
the opening movie file opened. This run establishes the positive
clock path. The origin of the earlier zero at the same timer
remains unverified. Compare the 0019872F sample and the preceding
writer to 002FD284 on the zero route.

Rebuild with --locked-gp-snapshot together with the GP publication
and shadow options to reproduce the guarded New Game path. The
first rebuild omitted that switch and stopped at the relocated GP
request after the shadow parsed it. That run cannot be used as a
clock comparison. Both owned runs were stopped, and the preserved
playback executable checksum matched.

**SAME-BUILD CLOCK DIVERGENCE CONFIRMED:** Muted 07F97843
(private 1xh3ytgk) records 0019872F sampling 0xD43 with
previous 0xD43 and reset clear. The published delta is zero,
and the iteration-1 timer receives zero. The state entry then
reads tag 1. The next 001C0ACA sample is 0xD47 against 0xD43,
publishing 0.066733405 s. Iteration 2 receives that delta
and runs the now-late 012F installer. The movie file opened.
Compared with yqo03ts2, the same diagnostic therefore diverges
at the original clock's input before the timer runs.

0019872F is the return from the clock call in 001986C0. It follows
the guest indirect call through 00241A80 with selector 6. The
lifted source shows one direct write to 002FD284, in 0011F640.
Next compare the earlier clock caller and the vblank delivery
around that indirect call in both runtimes. Equal samples prove
the cause of the zero delta. They do not establish a lost IRQ or
justify changing timer comparison, forcing delta, or delaying entry.

**ORIGINAL WAIT BOUNDARY:** XBE instructions at 00198712 clear
the embedded event signal field directly, then 00198724 calls
KeWaitForSingleObject with object [00238938]+0x1DBC, wait reason
6, mode 1, alertable 0 and no timeout. The return goes directly
to 0011F640. The native bridge creates a host event from the
guest header on first use. Once a shadow exists, the bridge
waits on the host event and does not reread the guest signal
field. That is a concrete semantic difference to measure.

Original D3D code in 00231BE0 increments its vblank count,
signals an event at context+0x194 through 00231CA8, then calls
the registered callback. The registered game callback 000BF1E0
copies its first argument word to 0030AF68. Confirm the signal
object identity in a live trace before attributing the zero
sample to a stale shadow signal or to a host waiter running
before callback publication. The candidate overlay now has a
bounded wait-return probe for the object, pre-wait signal and
vblank, return status, and post-wait vblank. Syntax checked.

**WAIT RETURN OBSERVED:** Muted diagnostic D0442BC8 (private
dos_5_16) observed object 0023824C and wait status 0 twice.
The guest SignalState was zero at the pre-clear probe in both
cases. At startup the count was E before and after the wait
and previous was E, yielding zero. At Eregion the count was
DB2 before and after the wait and previous was DB1, yielding
one vblank. The installer ran on iteration 1 and the opening
movie opened. Therefore even a successful Eregion transition
does not require a count change during the measured wait. The
positive delta was already available before the wait.

XBE initialization at 0022C571 stores 00236490 at 00238938,
which independently accounts for the captured event address.
Next correlate the signal on that exact object to the wait and
callback on a single sequence. The current probe places no
timestamp or producer marker inside the wait, so it cannot
distinguish a remembered signal from a new signal followed by
later callback publication.

**SIGNAL SITE CORROBORATED:** An earlier native IRQ trace preserves
a guest stack inside KeSetEvent with return 00231CAE and first
argument 0023824C. This identifies the signal on the same object
as the observed wait. At this original signal site the event is
D3D context+0x194, so the incremented D3D count at context+0x1C0
is at event+0x2C (00238278 for this capture). The instruction
stream increments that count before signaling, then invokes the
callback after signaling. These are separate steps.

The wait-return probe now records the D3D count alongside the
guest-published count and event type. A D3D count ahead of the
published count at return would identify an in-flight publication.
Equal counts at return would require tracing the signal history
before attributing the wait to an earlier event. The revised
probe is syntax-checked. No ordering change is applied.

**ZERO ROUTE WITH BOTH COUNTERS:** Muted build A3A3B2CA
(private ktp0mobj) returned success from the 0023824C wait with
guest event type 0 and pre-clear SignalState zero. At Eregion,
the D3D producer count and the published callback count were
both C96 before and after the wait. The clock's previous sample
was also C96. Iteration 1 received zero, the timer ran at
iteration 2, and the opening movie file opened. Earlier startup
showed the same counter relation at C. These samples show no
publication gap at the measured wait returns. The exact signal
history and original xemu dispatcher behavior remain open.

**HOST EVENT PERSISTENCE — VERIFIED IMPLEMENTATION / TEST RESULT
(2026-12-12):** The pinned bridge creates a manual-reset host event
for guest event type 0. It reads the guest SignalState only when
materializing the shadow. Once mapped, KeSetEvent signals the host
handle and KeWaitForSingleObject waits on it. The store at 00198712
clears guest memory directly and does not reset that handle.

A standalone Windows test created both event types initially clear,
signaled each once, cleared a separate guest-state word, then polled
twice with timeout zero. The manual-reset handle returned success twice
and timed out after ResetEvent. The auto-reset control succeeded once
and then timed out. This confirms that the retained-signal mechanism
is possible in the current bridge. It does not identify the exact
SetEvent consumed by the captured Eregion wait or prove retail timing.

For a discriminating live check, correlate the host handle's set/reset
history with the direct guest clear and successful wait on 0023824C.
Compare the same guest wait in windowed, muted xemu. Keep the timer,
party callback, and presentation gates intact while measuring.

**LIVE EVENT CORRELATION (2026-12-12):** Muted A3A3B2CA with
RECOMP_SYNC_TRACE=1 (private o4asx6t5) materialized event 0023824C
as type 0, then repeatedly signaled the same host handle. At Eregion,
the wait returned success with D3D and published counts both EAF
before and after, previous clock sample EAE, and guest pre-clear
SignalState zero. The adjacent KeSetEvent log records on that handle
bracket the wait record by one 15 ms signal interval (lines 5594,
5626, 5648). The timer received one vblank and the movie opened.

This live sample supports retained host signaling on the on-time
route. The wait probe records after return and the bridge logs after
SetEvent, so adjacent lines alone do not timestamp the wait entry.
Hold runtime changes pending a matched xemu wait trace or an isolated
diagnostic that records the signal generation at both wait boundaries.
The owned run was stopped and the working playback hash matched.

**TIMESTAMPED WAIT (2026-12-12):** Muted diagnostic C2A6ECB4
(private wl6h9p29, THIRDAGE_EVENT_TRACE=1) recorded both sides of
SetEvent and WaitForSingleObject using the same QPC clock. The previous
set on the same handle ended at 10407923721119. The Eregion wait began
at 10407923727976 and returned success at 10407923727988. The next set
began at 10407923909570. The wait therefore succeeded between signals.
Both vblank counts were E2A, with previous sample E29. The timer ran on
iteration 1 and the movie opened. This verifies consumption of an already
signaled host event in the observed on-time route. It does not determine
whether retail behaves this way or whether it causes the visual flash.
The temporary bridge overlay was restored by the build driver.

**REFERENCE WAIT BREAKPOINT NEGATIVE RESULT (2026-12-12):**
Windowed, muted xemu 0.8.136 (instrumented fc24584c build, private
eregion-wait-ref.6S2JW3) reached the menu, accepted one replay A
pulse and reached the in-engine cinematic. The 45-second probe
armed 00198724 and 0019872A after the menu and recorded neither
address. This run provides no matched wait semantics and does not
prove those addresses cannot execute in the reference. The frame
series was sampled at four-second intervals, so it cannot rule out
a short pre-intro flash. The owned xemu instance exited.

The next reference probe should include an independently verified
New Game milestone as a positive debugger control, then identify
which waiter or state-entry route that invocation actually uses.
Do not use this negative trace to justify a runtime timing change.

The next xemu wait probe includes one-shot positive control 00206272,
the return from the previously observed pre-movie 002030C0 party
deactivation. It records armed sites and explicitly reports which
were observed on a bounded timeout. A control hit with no wait-site
hit would confirm debugger visibility on the New Game route, while
leaving the original wait path unanswered. The updated sidecar
passed Python syntax and command-line checks.

**REFERENCE POSITIVE CONTROL MISSED (2026-12-12):** Windowed, muted
instrumented xemu accepted replay A at the photographed main menu and
reached the in-engine cinematic (private eregion-wait-ref.K4Uoww).
The 60-second probe confirmed all three breakpoints armed, then
reported no hits at party deactivation return 00206272 or wait
boundaries 00198724/0019872A. With the positive control absent, this
capture cannot distinguish a different guest route from missing
debugger visibility. The owned xemu instance was closed.

**REFERENCE DEBUGGER VISIBILITY CONFIRMED:** Muted windowed xemu
(eregion-wait-ref.01g0uw) passed guest instruction-byte checks at
00198724/0019872A and stopped at SendMsg 0018CFE0. At that stop
the original event 0023824C had type 0 and SignalState 1.
Neither wait boundary nor the party deactivation return was
observed in the 30-second sample. The first replay pulse had
already advanced the run into the in-engine cinematic before
the probe attached, so this validates debugger visibility and
address identity for that phase only. It cannot classify the
earlier pre-movie route. Arm before input on the next menu run.

**MATCHED XEMU WAIT (2026-12-12):** The windowed, muted reference
(private eregion-wait-ref.h1XNi9, instrumented xemu 0.8.136)
verified the original instruction bytes and armed all four sites
before releasing one New Game pulse from the photographed menu.
Hits arrived in order: SendMsg 0018CFE0, wait entry 00198724, wait
return 0019872A, party deactivation return 00206272. At wait entry
guest event 0023824C had type 0 and SignalState 0, D3D and callback
counts E8B, and previous clock sample E8B. At successful return the
signal state was 1 and both counts were E8C, with the previous
sample still E8B. At party deactivation the dispatcher was on
iteration 1. The subsequent frame series showed the intro movie.

This establishes the reference wait advanced through a fresh guest
vblank on the observed route. The timestamped native diagnostic
demonstrated a successful return between event signals, and the
zero-delta native route observed no vblank advance across its wait.
Debugger stops can perturb timing, so compare event and counter
ordering rather than elapsed duration. The causal link to the
brief world flash remains unverified. No runtime behavior was
changed and the owned reference was closed.

**GUEST EVENT CLEAR EXPERIMENT (2026-12-12):** Isolated diagnostic
000B8FFC (private cinematic-draw-native-_s8b7k97), muted, with
THIRDAGE_MIRROR_EVENT_CLEAR=1. The overlay mirrors the direct clear
in 001986C0 to ResetEvent on the existing 0023824C shadow. The guest
store and host reset are serialized against SetEvent for that object.
The experiment is opt-in and scoped to this call site and object.
The original wait and game gates still execute.

ResetEvent succeeded. A fresh SetEvent fell inside the successful
wait interval, and both D3D and published vblank counts advanced
E03 to E04. The first timer update received 16.68 ms. The installer
ran before the consumer at iteration 1, the consumer read the
closure, and the party swap put generation 104 in slot zero.
The opening movie file opened and played visibly.

The framebuffer burst captured 180 samples from Eregion loading
into the film. Samples 0–2 show loading, 3–39 have all-black pixels,
and 40 onward show the film fade-in and opening landscape. No
sky-only character frame was visible in the burst. The samples
are taken on the presenter loop and can miss an intervening guest
frame. This is one successful run, and the earlier unmodified
diagnostic also had a reported flash-free run. Repeat validation
and a same-build control are needed to establish the visual fix.
The owned run stopped and the preserved playback hash matched.
The build driver restored the temporary runtime and lifted sources.

**SAME-BUILD MUTED CLEAR ON/OFF (2026-12-12):** Both runs used
diagnostic 000B8FFC with the same flags and fresh private saves.
With mirroring off (wx7dr_2d), both vblank counters stayed E52
through the wait, with previous sample E51. With mirroring on
(3bi6s1ms), the host reset succeeded and both counters advanced
DFE to DFF across the wait, with previous sample DFE. Both timers
received 16.68 ms on iteration 1, installed the closure before
state entry, and the consumer read the closure. Both played the
opening movie.

Each run captured 180 framebuffer samples. Both showed loading
for samples 0–2, followed by all-black samples (3–34 off, 3–36 on)
and the opening landscape fade-in. Neither sampled the pre-intro
world flash. The paired observation reproduces the difference in
wait semantics, while this pair does not distinguish callback
timing or visual outcomes. The off condition is known to take a
late branch in earlier builds, but did not do so in this pair.
Sampling can miss a transient guest frame. Both owned processes
were stopped and the preserved playback checksum matched.

**VISIBLE NEW GAME TIMING (2026-12-12):** Sequential muted runs
with one input from the main menu and no guest breakpoints. Native
000B8FFC with event mirroring on (private rh41_gnw) used 10 Hz host
window capture and JPEG write times relative to the replay marker.
Windowed xemu running the private timing variant (7LNWv2) used
internal framebuffer samples about every 100 ms and monotonic
timestamps for both replay delivery and the samples. The Windows
capture of the WSLg window was black and that earlier xemu trial
was excluded. No gameplay runtime changes were made for timing.

Native showed the menu at 0.784 s and the first visible Eregion
title/spinner at 0.878 s. Its last black sample was 2.474 s and
the first visible movie image was 2.584 s. Xemu showed the menu
at 0.936 s, the loading spinner at 1.051 s, and the first visible
Eregion title at 1.152 s. Its last black sample was 7.357 s and
its first visible movie image was 7.471 s. Using the first loading
indicator, the sampled loading-to-intro intervals were 1.706 s
native and 6.420 s xemu. Using the first legible Eregion title
instead makes the xemu interval 6.320 s.

These are single-run wall-clock observations at roughly 0.1 s
sampling. Different capture paths, capture overhead, native input
polling after the marker, and the WSL software renderer limit the
comparison. They do not measure original Xbox timing. Both owned
processes exited and the working playback checksum matched.

**BERETHOR FIRST TURN (2026-12-12):** Muted diagnostic 6E3D2CF2
(private x9f2qxmg) used the guest-clear experiment and opt-in sequenced
controller replay. The pre-rendered intro played, then ordinary A
skipped the rest of that movie. The in-engine forest cinematic
advanced through the Ringwraith confrontation. The user estimated
1–10 FPS by eye. Frame cadence was not measured in this run.

Encounter 083D resolved template 0876, and the battle HUD became
command-ready by sample 126 after first appearing with blank fields.
Berethor showed 177 HP and 65 AP with two enemy slots. Pulse 4 opened
target selection, and pulse 5 confirmed the Ringwraith Shadow Captain.
Samples 134–136 showed Berethor's attack and the Immune result.
Samples 139–141 showed the enemy Wraith Slash windup. The 570-second
diagnostic watchdog ended the process with exit code 3. Enemy damage,
return to command selection, and the battle outcome were not observed.
A subsequent completion run needs a combat observation budget that
starts at battle handoff, since most of this deadline elapsed in
startup and the in-engine cinematic.

The replay overlay adds bounded, explicitly sequenced A, B and D-pad
commands only when THIRDAGE_DIAGNOSTIC_COMMANDS is set. All pulses
used in this run were A. The preserved playback executable checksum
matched and the build driver restored temporary source overlays.

**SEPARATE COMBAT WINDOW, TAUNT FOE BLOCKER (2026-12-12):**
Muted 6E3D2CF2 (private ddg3y4ha) used a bounded 620-second startup
window and a separate 420-second combat window armed at the visible
Berethor command menu (present127). D-pad Down selected Taunt Foe.
A opened target selection, and a second A confirmed the Ringwraith
Shadow Captain. The first unresolved call was 001B2530 seven log
lines after target confirmation. Repeated calls to 00000001
followed while the target screen remained visible. The owned
game and frame recorder were stopped before the combat deadline.

The original XBE contains instructions at 001B2530, after an INT3
boundary, and an immediate reference from 0020941E. The current
generated dispatch and declaration table have no entry for it.
Validate the original registration and entry boundary before
lifting it. The later 00000001 target is a separate observation
with unproven causality. This run did not finish the fight. The
working playback checksum matched.

**TUTORIAL EVENTREGISTRATION VERIFIED (2026-12-12):** The North
American XBE registers the Tutorial table at 00209400. At 0020941E
it passes 001B2530 as the stack argument, EventRegistered at
0024D8AC in EAX, Tutorial at 0024D8CC in EDX and the VM context
in ECX to 001871F0. The non-null table path creates a closure,
stores the pointer from EBP at 001872A2 and inserts it through
00140010. The callback starts after INT3 padding, reads its
context from the first stack argument, and has a plain RET at
001B2838 with EAX=1 on the normal return. The adjacent independent
Tutorial.RegisterEvent entry starts at 001B2870 and is registered
at 00209408. Both boundaries were seeded for disassembly. Only
EventRegistered was added to the isolated diagnostic dispatch.

The one-function lift spans 001B2530 through the boundary at
001B2870. All 15 referenced generated declarations exist. Release
candidate B40E2C07 built with the opt-in callback overlay and the
same muted gameplay configuration. The build restored the generated
dispatch and working playback checksum matched.

**TAUNT RETRY WITH EVENTREGISTERED:** Muted B40E2C07 (private
6ufip6ud) reached the Berethor command menu and used the same Taunt
Foe → Ringwraith Shadow Captain inputs as ddg3y4ha. After target
confirmation, 001B2530 entered from 000DE61C with VM context
010810A0. The next unresolved target was 001B2870, the separately
registered Tutorial.RegisterEvent callback whose address had only
served as a recovery boundary for the lift. Repeated unresolved
00000001 calls followed and the target screen remained visible.
The battle did not advance to a Taunt result. This verifies that
the original EventRegistered entry ran and establishes the next
missing callback; it does not establish the cause of the trailing
invalid calls. The owned game and recorder were stopped, and the
working playback executable checksum matched.

**TUTORIAL.REGISTEREVENT AND DIRECT-CALL AUDIT (2026-12-12):**
Original 00209408 pushes 001B2870 and passes the RegisterEvent
string at 0024D8BC in EAX and Tutorial at 0024D8CC in EDX to the
same closure-registration routine 001871F0. The entry reads the
first stack argument and normally returns EAX=1 with a plain RET
at 001B2B76. Its adjacent independent boundary, 001B2BB0, is
registered separately as SSActor.DisableActorCollision at
002093E3. The isolated lift stops at that boundary. It is not
part of RegisterEvent and was not added.

Original disassembly traversal from RegisterEvent found 15,
20 and 32 unique direct CALL targets at depths one through
three, respectively, with every target represented in generated
dispatch. The apparent header-only omission 000FA650 has a
generated body in recomp_0007.c and a dispatch row. The depth
audit scans static CALL sites, not reachable branches, tail
transfers or later VM callbacks. The callback's normal path
calls 000EC700 to OR a selected event bit and passes its result
to 001837E0 before returning. Diagnostic build 1DB55930 adds
only both verified Tutorial entries alongside the existing
diagnostic overlays. The final source overlay was restored.

**TAUNT FOE RESOLVED, FOLLOWED BY ENEMY DAMAGE:** Muted 1DB55930
(private vasz9rbq) reached Berethor's command menu after a later
movie-skip press. The outer startup reservation kept the run bounded.
A separate 180-second combat observation timer started at the
verified command menu (taunt-092). After confirming the Ringwraith
Shadow Captain, the original EventRegistered callback ran once and
RegisterEvent ran twice, each from 000DE61C with the same VM context.
No unresolved indirect call was logged through the observed enemy
turn. Taunt Foe displayed and reduced Berethor's AP from 65 to 60.
The following Nazgul Scream dealt 177 HP and reduced Berethor to
0 HP (post-taunt.png). The run was stopped after that capture to
run the xemu graphics comparison separately. A battle outcome or
post-defeat progression was not observed.

**FIRST BATTLE PRESENTATION COMPARISON:** Sequential muted runs
used native 1DB55930 and windowed instrumented xemu 0.8.136
(private eregion-taunt-ref.blORD0). Matched opening command views
show Berethor at 177 HP and 65 AP with the same two enemy slots.
Xemu shows all three actors in a wide shot, a waterfall and a
white translucent selection ring. Native shows a closer view of
Berethor, with the enemy models out of frame and a black quad
behind the white selection effect. The same Attack target
(Ringwraith Shadow Captain) is visible with an orange target ring
in xemu (22-53-01). The prior native Attack target sample
(x9f2qxmg, present131) shows the name and turn-order marker but
only Berethor in the visible world. Camera and compositing remain
distinct suspects. Phase-aligned stills do not identify the draw
or state that first diverges.

The xemu replay's direction used its Up bit instead of Down, so
the command remained Attack. The successful native retry used
Taunt Foe. Xemu Attack showed Immune, and both runs then showed
Nazgul Scream taking Berethor from 177 to 0 HP. Xemu proceeded
into a letterboxed scene after 0 HP. The native run was closed
after the damage frame, so native post-fight progression remains
unverified. The xemu scream includes a pronounced green glow.
The available native and reference samples are not matched to
the same action frame and should not be used to isolate that effect.

**BATTLE CAMERA, RING AND POST-KNOCKOUT COMPARISON (2026-12-12):**
Sequential muted native 1DB55930 (private 1rwwvv84) and windowed
xemu 0.8.136 (private QIxzMG) both reached the opening command
menu. Native frame battle-021 and xemu 23-39-22 show the same
177 HP, 65 AP and Attack focus, but different views. Xemu frames
all three actors and draws a translucent white ground ring.
Native frames Berethor close-up and draws opaque black behind
the white ring. Xemu arm logging covered both camera and small
blended batch metadata. Joining the indexed traces by primitive,
index count and index hash yields 200 shared keys among 848 native
and 576 xemu keys. None share an exact composite W row across the
sampled occurrences. This identifies different submitted transform
values at the sampled phase. A shared key alone does not prove a
common object or a common guest camera update.

The xemu small-draw sample contains SrcAlpha/InvSrcAlpha and
SrcAlpha/One pairs. Both factors are implemented in native
blend_argb. The samples are not pixel-attributed to the ring and
do not exclude a wrong guest state, texture alpha, combiner
output or another factor on the exact draw. Next isolate the
draw touching a ring pixel and compare RGBA before blending.
Keep the camera upstream investigation independent of that draw.

Native executed Taunt Foe, then Wraith Slash took Berethor from
177 to 0 HP. Samples 112–151 at approximately 1 Hz show the
fallen actor, a black fade, and a return to the forest view with
Berethor upright and no battle HUD. No Idrial scene was visible
in that sequence. In the xemu run the attempted direction input
did not yield a matched Taunt sequence: the reference executed
Attack, displayed Immune, then Wraith Thrust reduced HP to 0.
It proceeded to a letterboxed scene that shows Idrial holding a
sword (23-40-09), followed by the bright river effect. This
confirms the reference has a post-knockout cinematic; matching
the exact combat action and tracing the scene trigger remain
open. Native movement control after the fade was not tested.
No unresolved native indirect call was logged through the sampled
post-battle window. Both owned processes were stopped and the
working playback checksum matched.


**MATCHED ATTACK AND IDRIAL HANDOFF (2026-12-12):**

Observed implementation/test result. The muted native diagnostic
(1DB55930, private of8vas2u) and muted, windowed xemu 0.8.136
(private 58ZQP4) both selected Attack against the Ringwraith Shadow
Captain and showed Immune. The enemy action differed. Nazgul Scream
in native and Wraith Thrust in xemu both took Berethor from 177 to
0 HP (native battle-284, xemu 23-57-10). Both faded out. The first
visible post-fade difference was the scene itself. Xemu presented a
letterboxed Ringwraith shot (23-57-15), then Idrial with her sword
(23-57-25). Native returned to the forest view with Berethor upright
and the battle HUD gone (battle-301 through after-036). No Idrial
shot was seen in the sampled native window. Movement was not tested.

A bounded xemu guest probe armed before confirming Attack recorded
132 stops and detached. Both runs executed the matching handler
(prefix 0000000B,0000000E,7FFFFFC6,800002E0) for 2800/2/2,
then 2800/14/14, then two Tutorial.RegisterEvent calls, then
2800/2/2 again. Xemu's probe also recorded three other handler
closures for each matching dispatch. The native filter records only
the named 2800 closure, so those other closures have no paired
measurement. During the post-defeat sequence, xemu recorded
SendMsg at guest 0018CFE0 from script prefix
0000000B,0000000E,80000286,80000BA0, first at VM PC A with
numeric args 2600,0,7 and a tagged final argument, then at PC 3D
with numeric args 3100,1818,0,0. Subsequent 3100 dispatches carried
1819 through 1824 in the observed log. The 256-entry native SendMsg
budget was exhausted before Attack. The prior native Taunt run
with the same diagnostic executable did record that exact PC 3D
call, so it cannot by itself establish scene activation.

The first mismatching script operation remains open. A paired probe
should filter on the four 2800 handler closures and the two tracked
SendMsg PCs independent of the startup log budget, then compare
what consumes those messages and whether the cinematic camera and
actors become active. The changed enemy action and debugger stops
limit claims about combat determinism and timing. No runtime change
or playback regression test was performed. Both runs ended and
the preserved playback executable retained its SHA-256.


**EXTENDED MUTED NATIVE RETEST (2026-12-13):**

Observed implementation/test result for diagnostic 1DB55930
(private 53efdugx). Attack targeted the Ringwraith Shadow Captain
and showed Immune (extended-160). Nazgul Scream reduced Berethor
from 177 to 0 HP (extended-193). The fade was visible at
extended-206. By extended-213 the forest view showed Berethor
upright without a battle HUD. The run continued without input to
the planned limit. The final sample (extended-545) was 351 seconds
after the observed 0 HP frame. Comparison of the forest background
across all 333 one-second samples from extended-213 through
extended-545 found a maximum mean RGB channel difference of 0.87
on the 0–255 scale at the sampled background points. Spot checks
showed idle character motion. Idrial's cinematic did not appear
during the observation. Movement control was not tested.

This Attack run logged the same 2800 handler and two tutorial
registrations as before. It also logged the exact xemu PC 3D
SendMsg call with numeric args 3100,1818,0,0. The native SendMsg
trace emitted 182 reports, below its 256-entry budget. It did not
show the xemu PC A call from that prototype or the xemu 3100
follow-ups for 1819 through 1824. Compare the branch leading to
PC A and the receivers of the shared 1818 message. The trace
does not establish which missing operation activates the scene.

Both owned processes ended at the test limit. The working playback
executable retained its SHA-256. No runtime changes were made.


**5849 XBE MATCH AND POST-KNOCKOUT SCRIPT GATE (2026-12-13):**

The North American retail XBE (SHA-256 beginning A45CA85284A12B86)
has seven embedded library records. XAPILIB, D3DX8, DSOUND,
XBOXKRNL, LIBCMT, D3D8LTCG and XGRAPHCL all report 1.0.5849.
The XAPI and kernel header pointers reference those same table
entries. The local December 5849 archive matches that build number.
The local 5849.16/17 archives identify later packages in the same
family. This establishes a build-number match, without establishing
binary identity to a particular archive or hardware behavior.
Archive inspection was limited to the file listing.

Observed implementation/test result. Muted windowed xemu 0.8.136
(private qLvGlw) and muted native trace build 413B7044 (private
qe9pd21w) used Attack against the Ringwraith Shadow Captain and
reached 0 HP. Xemu displayed Nazgul Scream and native displayed
Wraith Slash. The native trace build reproduced the return to
the forest after the fade.

The xemu capture identified the original bytecode at PC 3 of its
post-defeat handler. The native prototype has the same bytecode
prefix. A read-only inspection of its live constants identified
the field at PC 1 as misc and the string pushed at PC 9 as igc01a.
The original opcode dispatch sends PC 3 through 001752FA and
000DE0C0. The comparison falls through if the fetched value equals
numeric 11 and jumps to PC 33 hex otherwise. Xemu reached PC A and
called SendMsg with 2600,0,7 and a string argument. The equality
follows from the captured branch and original instruction
semantics. The xemu string itself was captured as a tagged
pointer. Native logged misc=2 on the invocation that sent
3100/1818. It jumped to PC 33 and skipped the earlier call.
Native also logged other invocations with misc values 2002 and 3.
The evidence does not identify the producer of the xemu value 11
or establish whether an equivalent invocation was lost or delayed
before reaching the native handler.

The original XBE table maps 3100–3199 to fallback 001C0630.
Both runs reached that receiver with 3100/1818/0 and found a
matching node at 001C0678 in the registry headed by 00311CA4.
Mode 0's original path constructs a descriptor and calls
001C0270. The live probes establish the lookup, without
establishing equivalence of the subsequent effect. Xemu repeated
the successful lookup for 1819–1824. Native logged only 1818.
The earlier 2600 range maps to fallback 001C8250 in the original
table, whose 2600 type-7 branch passes the string to 001C0920.
That earlier fallback was established statically. The live trace
did not sample entry to it or the subsequent resource request.

Next trace the original producer or dispatch that supplies misc=11,
paying attention to whether it schedules an additional invocation.
Keep the observed shared 3100/1818 receiver as a control. Both
owned runs ended. Temporary generated probes were restored and
both the working playback and prior gameplay diagnostic executable
hashes matched. Private traces and SDK material remain local.


**MISC=11 COMBAT EVENT ORIGIN AND NATIVE DIVERGENCE (2026-12-13):**

Observed implementation/test result. The muted, windowed xemu
reference used Attack against the Ringwraith Shadow Captain.
Private atZzZp caught the original stack at PC A and PC 3D.
Private TpONak then directly observed the producer and field
writer. At the battle exit, 0017E2F0 switched owner 00328F20
to the mode whose entry is 00205E10 (return 0017E35F).
At 00205F33 the original code loads 11.0 from 00259994.
It submits message 2800/1/0 via 001899E0 (return 00205F5C),
with 41300000 as the first word of messageData. The combat
handler at 001E764E sees the same word and converts it to
integer 11. The original call chain includes 001DD8E0,
001A4F76 and 0019AC60. The live probe caught the action-11
forward at 0019ACA4 and the 41300000 misc write at 001855C5
from return 0019ACBE. Original PC A subsequently sends
2600/0/7. Xemu also emitted and forwarded the separate
later 2800/1/0 event with payload 2 from 0019B215.

Muted native diagnostic 673DAB1B (private y_2ot6_7) used
the same Attack and target. Wraith Slash depleted 177 HP
(misc-140) and the run returned to the forest (misc-155).
Native reached 0017E2F0, elapsed 1.0000001 against limits
0.5 plus 0.5, switched at 0017E34B, and called 00205E10.
At tick 1908 it submitted 2800/1/0 with first payload word
41300000 from the same 00205F5C site. The native decode
probe at 001E764E saw the same event and leading word.
There was no action-11 forward at 0019ACA4. The later code-2
event from 0019B215 reached that forward normally, and its
script invocation emitted the shared 3100/1818 message.
This supersedes the hypothesis that native never produced
misc's source event. In this run the first bracketed
divergence is after decode and before forwarding.

The retail jump table at 001E778C maps decoded event 11 to
001E766F. That path calls 0010BB80, exits early if its low
return byte is nonzero, or calls 0014B4D0 before forwarding
at 001E7709. This is a static candidate branch for the
observed drop. Its actual branch result and the exact
inputs at the native event (0026B0A4, 00328FC8 and 00328FD9)
were not captured. A read-only native mode sample showed
selector zero near the transition but is not synchronized
to that gate. Next sample both runs at 001E7674 and confirm
001E7681/001E7709 and the forwarding result. No branch or
guest state was changed. Owned processes exited, and both
prior executable hashes matched. Generated overlays were
restored after building the diagnostic.


**ACTION-11 EARLY-EXIT GATE COMPARED (2026-12-13):**

Observed implementation/test result. The muted windowed xemu
reference (private baFfX0) and the muted native diagnostic C994BE09
(private ihyoboum) used Attack against the Ringwraith Shadow
Captain. Native Nazgul Scream reduced HP to zero (gate-196),
then the forest view returned (gate-223).

The exact action-11 stop at 001E7674 matched in both runs:
AL=0, selector [0026B0A4]=0, result [00328FC8]=0, and flag
byte [00328FD9]=1. Both reached 001E7681 after calling
0014B4D0. Xemu additionally hit 001E7709 with EBP=11.
On that unconditional continuation, the original code calls
001DD8E0 with the action code. Native emitted no action-11
record at the existing downstream 0019ACA4 probe. The later
action 2 reached that probe and produced the shared 3100/1818
message. This rules out the early exit at 001E7674 as the
reason for the missing native forward in this run.

Next pair 001E7709 and entry to 001DD8E0, then trace the
recipient and vtable target at 001DDA29 and the guard inputs
before 0019ACA4. The native intermediate edges were not
directly sampled here. Both runs and the capture helpers
ended. Temporary source probes were restored after the
diagnostic build. Both preserved executable hashes matched.


**ACTION-11 RECIPIENT AND ZERO-FLAG LIFT DEFECT (2026-12-13):**

Observed implementation/test result. Muted windowed xemu (private
LwFBep) and muted native diagnostic 8C1FDDE2 (private mpwza8ic)
used Attack on the Ringwraith Shadow Captain. Both entered
001DD8E0 with action 11 and passed the 001DDA29 recipient
dispatch with one list entry, vtable 0024D468 and target
001A4F30. In both runs the chained recipient was null and
vtable slot +0x10 pointed to 000ECDC0. At return 001A4F63
xemu observed AL=1 and native observed AL=0. Native consequently
arrived at 0019AC60 with forwarding disabled and missed
0019ACA4 for action 11. The later action 2 forwarded normally.
The native screen returned to the forest after 0 HP (private
recipient-193 and recipient-217).

Original x86 establishes the branch contract. JE at 000ECDE4
consumes ZF either from CMP EAX,11 at 000ECDD5 or from the
SUB EAX,6 result at 000ECDE1, depending on the predecessor.
The native lift emits a fallback _flags condition at ECDE4,
initialized to zero and never assigned in this function.
A fresh isolated lift of the 48 original bytes with the
current compiler reproduced the same fallback. A private C
harness tested the existing lift over 20,001 inputs against the
original branch contract and found two mismatches, 11 and 2008.
An isolated variant saving ZF from each predecessor matched all
20,001 inputs. This validates the local correction shape.
Compiler integration and live cinematic playback remain untested.

The xemu sidecar printed placeholder zeros for some guard reads
through 0xD0-range addresses outside its read helper's bounds.
Those fields are excluded from the comparison. The executed
forwarding site and the AL return at 001A4F63 were directly
observed. No runtime behavior was changed. Both test processes
ended, generated overlays were restored, and both preserved
executable hashes matched.

### 2026-12-13 — Mixed CMP/SUB zero flag and Idrial cinematic

The original callback at `0x000ECDC0` joins a CMP and a SUB at the JE at
`0x000ECDE4`. The generated branch previously read an unassigned flag value.
The lifter now preserves each predecessor's zero flag for a shared equality
branch. Nine focused flag-join tests passed. The C emitted for the original
callback matched 20,001 reference inputs, including actions 11 and 2008.

The isolated muted diagnostic relifted this callback. After Attack and 0 HP,
the trace recorded AL=1 at `0x001A4F63` and action 11 forwarded at
`0x0019ACA4`. The capture shows the Ringwraith at frame 75, Idrial with
her sword at frame 90, and later shots through frame 123. This verifies the
cinematic starts and advances. Its completion, audio, and rendering parity
remain unverified. Both preserved playback executables matched their
pre-test SHA-256 hashes.

### 2026-12-13 — Muted Idrial cinematic exit

The same isolated fixed diagnostic was rerun with controller command replay
enabled. Wraith Slash reduced Berethor to 0 HP. The scene advanced without
skip input through Idrial reviving Berethor and the subsequent effects.
Capture `handoff-078` shows the letterbox gone and the camera behind
Berethor. This view persisted through `handoff-088`. The D-pad test pulse
was queued but the trace never showed it being consumed. During the stall
the log repeatedly reported an unresolved indirect target of `0x00000001`
with the same call counter. Its caller and the source of the target remain
undetermined. The cinematic exited visually, but playable control was
not demonstrated. The run was muted and used isolated saves.

### 2026-12-13 — Post-Idrial indirect transfer and renderer controls

Observed in two muted runs of the same fixed diagnostic. The iterator
`0x0012C140` calls `0x00113560` at `0x0012C186`. In both runs
selector zero read `0x00000001` from the guest switch table at
`0x001135B4`. Original XBE instructions at `0x0011356B` index that
table by selector times four. The original first word is `0x00113572`.
At the first invalid transfer, words 0, 2, 4, and 6 held 1. The out-of-list
lifted tail transfer then repeated with ESP falling by 8 per iteration.

Both runs logged a missing `0x001B38A0` callback immediately beforehand.
Original registration at `0x00209353` supplies this address with the
name SetChoice. The original body is preceded by 16 INT3 bytes and ends
before the next function. The lift contains the body behind padding
inside an adjacent function, without a dispatch entry. This establishes
a missing callable entry, while its connection to the table writes remains
unverified. A debugger watchpoint showed the table intact during Idrial
and did not capture the writer. Direct stores through another RAM view
remain possible and were not measured.

The repeated run explicitly enabled PROJECTIVE, PROGRAM_PROJECTIVE,
SIGNED_UV, PROJECTIVE_ALPHA, PROJECTIVE_DIFFUSE, BC1_FILTER and
RENDER_CACHE under RECOMP_NV2A. That restored terrain and recognizable
character materials relative to the flags-off run. The battle camera
and black quad behind the selection ring remain visible discrepancies
(check-441 and check-463). The post-cinematic call failure reproduced
with rendering restored (exit-161). Timestamped flip reports in the
Idrial segment advanced from 3099 to 3184 over 40.158 s (2.12 guest
flips/s). These are flip submissions, not display FPS. Prior scoped
forest profiling measured 24.610 of 30.414 s in projective CPU
rasterization. The latest run did not reprofile raster stages.

### 2026-12-13 — SetChoice dispatch retest

The separate muted diagnostic (SHA-256
`12CA9F6CB7A010FDFC22C32E9CB7DA710508F60FE9CB9656997187B17092585D`)
exposes the original lifted SetChoice body as a callable entry at
`0x001B38A0`. Generated overlays were restored after building. The
first attempt omitted the prior guarded GP build option and stopped
at New Game. The matched diagnostic restored that option and kept the
same explicit graphics settings and isolated saves.

The first encounter started with Idrial in the active slot. Wraith
Thrust reduced her to 0 HP, action 11 ran, and the cinematic advanced
to the exploration camera behind Berethor. At the handoff SetChoice
ran from `0x000DE61C`, returned EAX=0, and advanced ESP from
`00F7FD18` to the expected `00F7FD1C`. The four previously corrupted
table words were intact at entry and return. The next unresolved call
was `0x001B3620`, registered as DisplayStatementPopup by the original
XBE at `0x00209369` using the name at `0x0024D938`.

The table at `0x001135B4` then again had 1 in slots 0, 2, 4, and 6.
Live read-only polling corroborated the corrupted values from the
dispatch trace. The camera stopped advancing, and a queued 1.4-second
left-stick pulse was never consumed. SetChoice resolves its own entry
but does not restore exploration control in this run. The sequence
identifies the next missing callback, with the writer of the table
still unresolved. Both baseline playback executables retained their
pre-run SHA-256 hashes.

### 2026-12-13 — DisplayStatementPopup and first exploration control

The separate muted diagnostic (SHA-256
`3900191FC1C168725D6CC427D3EF39FE70112DDE5F59A336FDF71995077BF6D9`)
adds the original lifted DisplayStatementPopup at `0x001B3620` beside
SetChoice. The popup body starts after four INT3 padding bytes at
`0x001B361C`. Its final error path calls `0x00187A40` and would next
reach the INT3 padding at `0x001B3890`. The diagnostic explicitly
traps that unexpected return. The observed normal returns did not
reach it. The build restored temporary generated overlays.

The run followed the same Idrial-active opening encounter as the
SetChoice-only retest. After action 11 and the cinematic, the popup
ran from `0x000DE61C`, returned EAX=0 and advanced ESP from
`00F7FCA0` to `00F7FCA4`. The previously corrupt table words were
intact on return. Read-only samples of all seven entries at
`0x001135B4` matched the XBE through the observed movement. The run
logged neither an unresolved call nor a table-transfer mismatch.

Adventure Mode and Scenes tutorials displayed, followed by Quest
Journal updated and an Epic Scene prompt. D-pad Down selected No
(check-1040), and A dismissed the prompt (check-1059). Two separate
left-stick pulses were polled at Y=26000. Berethor moved relative to
the forest path and nearby vegetation (check-1078 and check-1096).
This establishes the return of basic exploration control for this
muted diagnostic route. Audio, saves, and later progression were
outside the test. Both working playback executables retained their
pre-run SHA-256 hashes.

### 2026-12-13 — Eregion route toward the Elven Outpost

The isolated muted route diagnostic (SHA-256
`AEFE9EE1BD7834F4F92EF6732B01A661A91D0D2AEE5458473EF8A1B3123C9FF8`)
retains the SetChoice and DisplayStatementPopup entries and adds
bounded directional stick replay. The input-only host pulse limit
was increased from 64 to 384 in the owned process. No game state
or playback executable was changed by that adjustment.

New Game advanced through the opening encounter and Idrial cinematic.
After dismissing the Adventure Mode prompts, movement continued
past the initial clearing into the forest. The furthest identified
landmark was a visible chest across a ravine or water channel
(check-1942 and check-2016). The tried approaches did not reach it.
The run continued to consume controller pulses, and no unresolved
indirect call or Eregion table-transfer failure appeared in the log.
This records a route-limited result. It does not establish a
collision, presentation, or progression defect at that landmark.

The first Orc encounter past the cinematic and the first save point
were not reached. No gameplay save was observed in the isolated
UserData directory. The owned game and recorder exited and the
two preserved playback executables retained their original hashes.

### 2026-12-13 — Tutorial frame pacing by phase

Observed implementation result from the muted, renderer-pinned
`cinematic-draw-native-s1q_wqwn` diagnostic. Screenshot timestamps select
phase windows. Rates use the first and last timestamped flip reports
inside each window. Draw totals use the most recent draw counter logged
at each report, quantized in steps of 200. A draw is a nonempty
draw_primitive batch, which is distinct from a triangle or a displayed
frame. The window capture sampled at 1 Hz.

| Phase | Captures | Report interval | Guest flips/s | Approx. draw batches per flip |
| --- | --- | ---: | ---: | ---: |
| Early in-engine forest | check-083 to check-125 | 30.21 s | 2.52 | 9,282 |
| Opening forest | check-125 to check-230 | 90.92 s | 1.63 | 16,345 |
| Late opening cinematic | check-230 to check-304 | 70.63 s | 2.12 | 16,805 |
| First battle HUD | check-337 to check-441 | 90.43 s | 2.95 | 7,336 |
| Idrial cinematic | check-546 to check-600 | 40.16 s | 2.12 | 20,379 |

The opening forest interval contained individual report-to-report rates
between 0.99 and 2.39 guest flips/s. Earlier independent forest timing
measured 24.610 s of CPU projective rasterization over 30.414 s. The
latest phase decomposition supports prioritizing the software renderer
during the cinematic. It does not directly allocate raster costs across
these five windows. The Idrial instrumented run also had a debugger
attached, which limits direct throughput comparisons.

The timing overlay already distinguishes BC1 sampling, combiner evaluation,
fragment output, vertex execution and clipping. It does not independently
time coverage/depth rejection or perspective interpolation. Before choosing
another optimization, collect a low-instrumentation phase control and
compare nested timings under the same flags and milestones. Use the early
in-engine forest as the first capture boundary so the profiler need not run
through the entire combat route. Keep output checks on the same draw state
and avoid repeating the earlier invariant-hoist experiment that showed
no measured throughput gain.

### 2026-12-13 — Matched muted opening forest profile

Sequential native runs used the same pinned renderer switches, isolated
saves, normal New Game and movie-skip inputs, and the 5 Hz viewport hash
sampler. The control was the Eregion route diagnostic (AEFE9EE1). The
profile (41E0A54A) adds the existing NV2A render and pushbuffer timing
overlays. Low-resolution viewport comparisons suggested corresponding
shots, then visual inspection confirmed the rear horse close-up and
Berethor falling. The endpoints are shot-aligned.

| Run | Matched capture window | Wall time | Guest flips/s in inner report window | Observed viewport changes/s |
| --- | --- | ---: | ---: | ---: |
| Control | check-0132 to check-0203 | 70.99 s | 1.54 over 60.57 s | 1.59 |
| Profile | check-0135 to check-0216 | 81.00 s | 1.37 over 61.11 s | 1.38 |

Viewport hashes count visible image changes at the sampler cadence, up
to five per second. They are distinct from display FPS. The profiling
window took about 10 seconds longer for these landmarks. This includes
possible instrumentation overhead and shot alignment variation.

In the profile's 61.13 s report interval, pushbuffer execution occupied
60.81 s, including 51.19 s in raster batches and 44.53 s in projective
triangle rasterization. Method 17FC measured 56.88 s inclusive. Packed
indices (1800) and inline arrays (1818) measured 0.17 s and 0.13 s.
Within the render work, sampled estimates were 18.34 s for fragment
output (alpha/depth writes, blending and color writes), 16.51 s for
combiner evaluation, and 6.02 s for BC1 filtering. These estimates
are nested inside rendering and include timer overhead. Vertex VM and
clipping were estimated at 0.65 and 0.38 s. About 44% of counted depth
tests rejected in each run (44.9% control, 44.3% profile). The timer
does not isolate the wall cost of coverage or depth rejection.

All 184,160 combiner samples in the matched profiling reports selected
the single-stage double-modulate signature already eligible for the
specialized evaluator. The largest remaining measured areas are
fragment output and this hot material path. Compare fragment state
variants and exact output before changing alpha, depth or blend math.

Ghidra export 00228000 shows the guest emitting begin/end and packed
index headers. The original XBE corroborates writes or construction
at 00228071 (0417FC), 002280A1 (40001800 plus count), and 0022829D
(0417FC with zero stop payload). The native runtime consumes these as
17FC and 1800. This establishes the original packet structure. The
static evidence does not attribute the sampled forest batches to
this specific emitting caller.

Both diagnostics ended after the forest landmarks. The original
playback and gameplay binary hashes matched, and the build driver
restored its source overlays. Neither run assessed audible playback.

### 2026-12-13 — Offscreen D3D11 forest draw comparison

A muted New Game diagnostic replayed the opening forest horse batch
(index hash `43422a05deb21cc6`, 2,838 submitted indices, 2,802
post-clip vertices submitted to D3D11). The replay shared the software
vertex and clipping results and copied the pre-draw color and depth
surfaces into an independent D3D11 context. The software batch still
owned the visible frame. This draw used point-sampled BC1, perspective
interpolation, double modulation, alpha test, and greater-or-equal
depth test with writes enabled. The first probe exposed a mismatch
in its sampler restriction. A second run reached the hardware device
but the HLSL compiler rejected a reserved identifier. The final
shader compiled for both Shader Model 4 stages.

The hardware D3D11 replay succeeded on adapter vendor `0x1002`. On the
608 x 464 comparison surfaces, both paths changed color and depth at
the same 48 pixels. At 47 pixels, all four color channels were within
two 8-bit levels of the software output. At 47 pixels, depth was within
two 24-bit units. The sums of absolute differences were 45 across
color channels and 610 across depth values. These are changed-pixel
counts from one draw, with relatively little visible coverage in this
frame. A wider-coverage comparison and the remaining pixel differences
must be examined before enabling visible GPU rendering. The
one-shot device setup and readback did not measure frame-rate gains.

Local repro uses `dump/analysis/build-forest-gpu-native.py` and
`dump/analysis/capture-forest-gpu-native.py`, which are ignored alongside
the logs. Select New Game in the muted diagnostic and skip the
prerendered opening movie to reach the batch. The observer emits
`[FOREST-GPU]` lines and the build driver restores its temporary overlays.

### 2026-12-15 — Wider offscreen D3D11 horse comparison

Observed implementation/test result for the same opening forest horse
batch (`43422a05deb21cc6`). A muted diagnostic compared successively
larger software footprints, starting above the prior 48-pixel sample
and stopping at the first footprint above 1,000 pixels. The software
renderer retained ownership of the frame. The AMD hardware replay ran
for 12 selected footprints. Three comparisons each had one changed
pixel on the software path only, with zero GPU-only changed pixels.
The other nine had identical changed-pixel footprints.

In the largest comparison both paths changed color and depth at the
same 1,123 pixels. At 1,120 pixels, every color channel was within two
8-bit levels. All 1,123 depth values were within two 24-bit units.
Earlier 835- and 985-pixel samples each had one shared pixel whose
depth differed by more than two units. The source of those differences
remains open. These runs establish one batch's behavior under several
camera views. Visible GPU composition and frame-rate gains remain
unmeasured.

Local evidence is in the ignored `dump/analysis/forest-wide-r2dzc1xf`
run directory. The bounded run stopped after the largest comparison.
Both preserved executable hashes matched the previous checkpoint.

### 2026-12-15 — Horse-draw pixel outliers

Observed implementation/test result from an additional muted run.
The diagnostic reproduced the 12 prior footprint comparisons and
saved their post-clip vertices, starting surfaces and differing
pixels for local replay. The same 2,838-index batch had 258
post-clip vertices in the largest sampled view.

All three software-only pixels landed exactly on a submitted
triangle edge or vertex in the captured screen coordinates.
At (332,270) and (387,302), the two large shared-pixel depth
differences each matched a different submitted fragment's depth.
The software winner was at the edge and the GPU depth matched an
interior fragment. This distinguishes the observed changes in
coverage from large errors in interpolating a single fragment's
depth. The software edge predicate includes zero in both winding
cases. These comparisons establish current renderer behavior for
the captured draw.

The largest view had three color outliers and identical depth at
all three locations. The reconstructed U coordinates on the
triangles matching those depths were -4.0007, -17.0001 and
-26.0013 texels. This supports testing point-sampling precision
at integer texel boundaries. The GPU-selected texel and the exact
source of the coordinate discrepancy remain unverified.

Packets and analysis stay local in the ignored
`dump/analysis/forest-detail-apgoe38x` capture and
`dump/analysis/analyze-forest-gpu-outliers.py`. The run stopped
and both preserved executable hashes matched. Visible GPU
composition was outside this probe.

### Offline point-sampler A/B

The previous D3D11 source reproduced the saved GPU color and depth
outputs byte-for-byte on all 12 captured horse draws. The updated
offscreen shader floors interpolated coordinates in texel units,
applies the captured address mode, and loads the level-zero BC1
texel directly. The linear-sampling branch retains its previous
coordinate path.

The new point path changed exactly 17 color pixels across the 12
captures. Every changed pixel was a previously recorded color
outlier, and every one moved to within two 8-bit levels per channel
of the software reference. Depth was byte-identical to the previous
GPU replay for every capture. The three software-only coverage
pixels and the two previously attributed triangle-edge depth
differences remain open. This tests the point path for these saved
draws on the same host GPU. It does not measure live presentation,
speed, or original hardware behavior. No game process was started.

### Offline triangle-edge coverage control

The Direct3D [triangle fill rule](https://learn.microsoft.com/en-us/windows/win32/direct3d11/d3d10-graphics-programming-guide-rasterizer-stage-rules)
assigns exact shared edges using the top-left convention. A local
integer edge test on the captured geometry classified every
depth-matching software fragment at the five known outliers as
excluded by that rule. Their coordinates were already on the
1/256-pixel grid used by the calculator. At the two pixels changed
by both renderers, the test admitted an interior triangle whose
calculated depth matched the GPU result. At the other three
locations the GPU kept the original depth.

An independent D3D11 shader control used clip W=1 and reconstructed
perspective interpolation explicitly in the pixel shader. Across
the same 12 replay packets it kept the GPU changed-pixel footprint
identical and reproduced the same GPU depth at all five outliers.
Some other depth values changed, so the control stays diagnostic.
Together these results support fill-rule attribution for the five
captured outliers. They establish software and D3D11 behavior under
this replay, with original Xbox fill behavior and visual impact
outside the test. The control does not change the active renderer.
No game process was launched.

### Muted GPU composition probe

The opt-in composition diagnostic ran the software horse batch as a
control, then copied the successful D3D11 result into the same
guest color and depth surfaces before later draws. It did so for
eight increasingly large samples of the verified batch. The existing
framebuffer path then submitted the matching color surface at
FLIP_STALL, where the diagnostic captured eight completed frames.
The forest and horse are identifiable in sample 049. None of the
first 32 exact GPU-versus-software color witnesses in each sample
retained its exact GPU value at flip. Later writes or compositing
can change these values. The snapshots therefore do not establish
which pixels in the completed frame depended on the GPU contribution.
A matched flip capture with and without GPU writeback, or a
later-writer trace, is needed to resolve that question.

The software batch took 0–1 ms at the probe's millisecond clock
resolution, while the one-shot D3D11 path took 56–61 ms including
device and shader setup, uploads, draw and readback. The diagnostic
executed both backends, so these measurements neither isolate
hardware draw time nor establish a frame-rate gain. Sustained
acceleration needs reusable GPU resources and a path that avoids a
synchronous readback for each draw.

Local capture: ignored `dump/analysis/forest-compose-z6_9iubb`.
Both playback executables matched their prior hashes. The diagnostic
closed after eight flip captures and the build restored its overlays.

### Matched GPU writeback at the forest flip

One diagnostic executable ran with GPU writeback off, on, and then
off again. All three runs were muted and executed the same offscreen
D3D11 replay. Eight samples were matched across all runs by their
post-clip vertex, BC1 texture and pre-draw color/depth fingerprints.
Each comparison used the corresponding 608 x 464 surface immediately
before its normal FLIP_STALL presentation.

The first off/on comparison changed 152,976–195,288 RGB pixels per
frame. Repeating the off run changed 152,603–192,332 RGB pixels per
frame versus the first off run, despite matching all eight draw
inputs again. Alpha was identical across both comparisons. The
difference extended across the viewport, well beyond the sampled
horse batch. No exact GPU-only color witnesses survived to the flip
in the on run. The repeated control establishes large downstream
frame variation with writeback disabled. These captures cannot
isolate a visible GPU writeback effect or establish finished-frame
parity. To distinguish that effect, the later draws and their inputs
must be matched or observed from the same starting state.

Ignored local evidence: `forest-match-ai39df3g` (off),
`forest-match-pumb1i82` (on), `forest-match-0bock972` (repeat off)
under `dump/analysis`. All owned diagnostic processes stopped.
Both preserved playback executable hashes matched the earlier
checkpoint.

### Software renderer parity — biased BC1 filtering

The captured 2,838-index horse batch `43422a05deb21cc6` programs texture
filter `0x02063eec`. In the pinned xemu 0.8.136 OpenGL reference,
`pgraph/gl/texture.c` applies the minification and magnification fields
independently of the signed LOD bias. The maps in `pgraph/gl/constants.h`
select trilinear minification and linear magnification for this word.
`pgraph/texture.h` interprets its low 13 bits as a signed value divided
by 256, which yields -1.078125. This is reference implementation
evidence linked to a captured native draw.

The software BC1 path previously rejected this otherwise supported
filter profile because its validation included the bias bits. The
candidate admits the same min/mag combination with signed bias and
adds the bias before clamping LOD. Other BC1 format and address
constraints continue to apply. Topology and transform suites passed,
including the captured negative bias, zero bias, and a positive bias
that crosses the magnification/minification boundary.

The muted software-only test logged eight occurrences of the exact
horse batch with 600 filtered fragments total. All eight sampled
occurrences resolved to the base mip in the software LOD calculation.
The previous GPU point-sampling comparisons remain useful replay
controls but do not represent xemu's requested sampler for this draw.
Exact reference-frame color, depth and texture output remain to be
compared at a matched camera state. The run is local under ignored
`dump/analysis/forest-software-2d19k3fx`. Both playback executable
hashes matched and the diagnostic process stopped.

### Software versus xemu — horse draw boundary capture

A windowed xemu 0.8.136 OpenGL probe and the muted software diagnostic
each captured seven occurrences of index signature `43422a05deb21cc6`.
Both recorded color and Z24S8 before and after the draw, along with
vertex-program constants. The exact filter word `0x02063eec` and clip
rectangle (32, 16, 576, 448) match. The captures store xemu's internal
TEXFMT register and native's guest method word, respectively. The xemu
SET_TEXTURE_FORMAT handler repacks the low format fields into a
different layout. Color format and mip fields match for this BC1
texture.

The first occurrence on each path changed pixels with the same
bounding box (94–169, 218–242) in guest surface coordinates. Xemu
changed 45 pixels and software changed 48, including all 45 reference
locations. At those shared pixels, 30 depth values were within two
24-bit units, six RGB results were within two levels per channel,
and pre-draw RGB agreed exactly at one pixel. Of the 17 constant
vectors read by this shader, eight matched exactly for that pair.
Slots 97 and 98 differed slightly and several vectors in slots
146–155 differed. For example slot 154 was approximately 0.01136 in
xemu RGB and 0.04545 in native RGB. Across all seven-by-seven pairs,
no pair matched all 17 vectors. The pixel comparison establishes
different draws under different submitted inputs. Trace the writers
of the differing constants or replay identical vertex inputs,
constants and pre-draw buffers before attributing the RGB residual
to rasterization.

Local captures: `xemu-0.8.136-source/horse-pixels.ABasUAtk` and
`forest-pixel-phkrwrku` under ignored `dump/analysis`.
Both processes stopped and both playback executable hashes matched.

### Forest horse — diffuse constant upload trace

The original XBE bytes at `0x000CEED7` confirm that the guest calls
`0x0022A8D0` with 40 dwords and starting constant slot 146. The
preceding LEA at `0x000CEEC1` supplies the object block at +0x430,
so slot 154 is at +0x4B0 in that object. The Ghidra export shows the
callee writing the constant-load method followed by incrementing
constant data packets. This is a verified guest upload path for the
slot range. The captured method sequence fits that path; the trace
does not identify the caller that supplied each live packet.

In muted xemu and native traces, the raw input words exactly matched
the renderer-stored vectors for all ten slots on each of the first
eight horse draws (80 vectors per runtime). Slot 154 already differed
at upload on the first draw. Its red component was approximately
0.01136 in xemu and 0.05682 in this native run, compared with 0.04545
in the earlier native capture. The unchanged shader uses slot 154
in the calculation that feeds diffuse RGB. All ten vectors then
matched bit-for-bit from native draw 3 and xemu draw 5 onward in
this trace. The captured startup differences are guest inputs and
vary with the sampled phase. Neither capture isolates which producer
or timing dependency selects the first value.

Local evidence: ignored `dump/analysis/forest-upload-6we1eonw` and
`dump/analysis/xemu-0.8.136-source/horse-upload.c9njNWQs`.
The xemu retry used a focused A press during the opening movie after
the automated pulse missed the skip. Both diagnostics stopped and
the preserved playback executable hashes matched. No renderer
behavior changed in this increment.

### Slot 154 — native guest source and transform

Original XBE bytes and the Ghidra export establish a path through
`0x000D6A00`: copy the working block from the pointer at
`0x0030AF70`, call `0x000C45E0` at `0x000D6A58`, and pass the
prepared stack block in EAX to `0x0001F740` at `0x000D6B94`.
The latter copies ten vectors to `[0x0027EB90]+0x430`. For slot
154 the exact vector offset is +0x80 into the block, or +0x4B0 into
the render context. The caller then invokes the upload dispatcher
`0x000CED00` at `0x000D6BB5`.

A muted native diagnostic observed all four boundaries for the first
eight horse draws. The transform return, prepared vector, queued
upload vector and raw PGRAPH upload agreed bit-for-bit. On the
first draw the source RGB vector was (0.125, 0.125, 0.125) and
`0x000C45E0` produced approximately 0.05681818 in each channel.
The transform output/input ratio was approximately 0.45454544
across the eight corresponding RGB samples. The first three
native source vectors changed across the samples and the third
held through sample eight. This puts the observed native
variation upstream of the guest transform. The corresponding
xemu transform inputs and the earlier writer of the source
coefficient block remain unverified.

Local evidence: ignored `dump/analysis/forest-producer-znxwmd7u`.
The build restored its temporary probes and the diagnostic stopped.
Both known-good playback executable hashes matched.

### Slot 154 — xemu guest transform comparison

A muted, windowed xemu 0.8.136 run used read-only guest breakpoints
at `0x000D6A58` and `0x000D6A5D`, immediately around
`0x000C45E0`. It recorded 120 entry/return pairs before the
trace cap. In the first horse draw the uploaded RGB vector
matched a captured transform return bit-for-bit. That return was
0.06811363 in each channel, from 0.14985 at entry with the guest
divisor field set to approximately 2.2. The earlier native
trace gave 0.05681818 from 0.125. Both observed first-draw
input/output ratios were approximately 0.45454544.

One slot-154 input vector was shared across the wider xemu and
native transform traces. It yielded three bit-identical output
vectors in both traces under sampled conditions. The same
slot vector can produce different outputs at different calls,
so matching slot 154 alone does not match the full transform
state. The xemu trace cap prevented matching the later horse
uploads back to their particular transform calls. The
breakpoint run perturbs execution and cannot settle timing,
camera parity or the cause of different early guest inputs.

Local evidence: ignored `xemu-0.8.136-source/horse-rsp.8UBxS8Hj`
under `dump/analysis`. The reference exited and both playback
executable hashes still matched. No renderer behavior changed.

### Forest lighting coefficient — producer and vblank dependence

Original XBE bytes verify the call from `0x00199CCC` to
`0x0015E0D0`. The caller passes object+0x1D0 as the coefficient
destination and object+0x310 as the persistent accumulator. The
slot-154 vector is +0x80 into each block. In the producing routine,
the clamp at `0x0015E77F` loads the guest elapsed-time value
`0x002FD288`, scale `0x00272ED8`, and the original constants
29.969997 and ±0.05. The existing clock investigation traces
`0x002FD288` to the vblank count delta and its reset/clamp paths.

A muted xemu probe recorded 14 producer entry/return pairs and
192 transform entries. At two initializations the slot-154
accumulator advanced from zero to 0.14985 per RGB channel with
elapsed time 0.1000000015 s and scale 1. The increment matches
the guest clamp, and the transform consumed the same vector
from the same respective owner. The first captured horse upload
again contained the expected transformed value, 0.06811363.

The matched native draw signature consumed 0.125 per RGB channel
for its first sample, with elapsed time 0.08341676 s and scale 1.
That coefficient also agrees with the size of the guest clamp
for its measured inputs. Its transform and upload remained
bit-exact, at 0.05681818. Later native draws used the 0.1 s clock
cap and settled on the same uploaded RGB vector as the later
xemu draws. The new observations explain how different guest
time inputs can produce the early lighting differences. The
native probe did not read the accumulator before the production
call. The xemu guest breakpoints affect timing, so the traces
do not establish an uninstrumented clock difference or justify
a pacing change. Compare raster output on settled lighting at
a matched camera state or with identical draw replay inputs.

Ignored local evidence: `forest-light-clock-ycgry_17` and
`xemu-0.8.136-source/horse-clock.F0mkSfQ1` under
`dump/analysis`. Both muted diagnostics exited, and both
playback executable hashes matched. Renderer behavior is unchanged.

### Same-input BC1 sampler comparison

The closest settled-lighting captures have all ten diffuse coefficient
vectors equal, but differ in all four transform vectors at slots
97–100. They cannot serve as a pixel-exact frame pair.

An offline test supplied identical BC1 bytes from local packet 102
to both sampler paths. The xemu reference linked the pinned 0.8.136
build's S3TC decoder and uploaded its decoded texels as RGBA to
Mesa 25.0.7 llvmpipe, matching xemu's 2D texture upload path.
The native side used its software BC1 sampler, repeat addressing
and level zero. The comparison covered 147,456 texel-center
samples (all exact), 147,456 fractional samples (123,602 exact),
and 258 post-clip UVs from the capture (211 exact). Every fractional
and captured-coordinate component agreed within one 8-bit level.
Alpha was exact throughout. A control that uploaded compressed
BC1 directly to Mesa had up to two levels of error and did not
exercise xemu's decoder path.

This isolates base-level texture lookup for one material. It does
not measure implicit gradients, other mip levels, shader inputs,
depth, coverage, or a finished frame. Local programs are ignored
under `dump/analysis/forest-sampler-xemu.*`. No game process was
launched. Both preserved playback hashes matched.

### Same-input OpenGL coverage and depth comparison

A headless llvmpipe replay used the saved post-clip horse vertices,
starting color and Z24S8, and xemu's BC1 decoder for 12 captured
draws. It retained the point-sampled state of the saved software
control for this geometry and depth test. This isolates triangle
coverage from live camera state and does not test the current
biased BC1 path or xemu's full vertex pipeline.

The OpenGL replay reproduced all five previously identified
triangle-edge differences versus the software control. Three
pixels retained their original depth, and two selected the same
interior fragment depth seen in the D3D11 replay. Nine draws had
exact software changed-pixel coverage, and the other three each
had one software-only pixel. The software coverage mask was
reconstructed from the stored D3D11 before/after surfaces and
explicit software outlier records, which record all coverage
disagreements. The software depth comparison for the five known
edge pixels uses their explicitly stored depths.

The native renderer now has an opt-in
`RECOMP_NV2A_PROJECTIVE_EDGE_RULE=1` control. Depth-tested
projective triangles use a winding-aware top-left rule for
samples exactly on an edge. The normal setting retains existing
coverage. An offline probe ran the same predicate on the five
saved edge locations, excluding all 24 triangles matching the
software edge depths and retaining the two verified interior
winners. The topology and transform suites passed and
`xbox_kernel` compiled in Release. This increment launched no
game process and did not verify live frame composition.

Local diagnostic sources and outputs remain ignored under
`dump/analysis`. Both playback executable hashes matched.

### Live software edge-rule A/B

Two muted runs used the same native diagnostic executable, with
`RECOMP_NV2A_PROJECTIVE_EDGE_RULE` set to 0 and 1. Both captured seven
horse draws. Six pairs matched all 17 used vertex-program constant
vectors. The first pair differed in three vectors and was excluded
from causal pixel attribution.

At three previously identified pixels in the six matched pairs,
the starting color and depth were identical between runs. The
rule-on outcomes matched the prior same-input OpenGL depth:

| Capture | Pixel | Rule off Z | Rule on Z | OpenGL Z |
| --- | --- | ---: | ---: | ---: |
| 023 | (262,263) | 182760 | 159463 | 159463 |
| 036 | (332,270) | 179627 | 178899 | 178899 |
| 049 | (387,302) | 183618 | 182350 | 182350 |

At the first coordinate, rule-on retained the original surface
value. At the other two it selected the interior triangle.
There were no additional differences in this set where a pixel
had equal starting color and depth and either draw changed it.
Some starting values differed in every pair, and the rule
was enabled for the preceding draws too. The comparison supports
the three specific coverage decisions under the live route.
It does not establish full-frame or broader draw parity.
Working playback remains on its previous binaries and the rule
stays opt-in.

Ignored local captures: `forest-edge-ab-5lg0e2oo` (off) and
`forest-edge-ab-90r45i8o` (on) under `dump/analysis`. Both
processes stopped and the playback executable hashes matched.

### Software color write mask

The original XBE emits NV097 method `0x0358` with zero at
`0x000D1919` and `0x001843AF`. At `0x001843CB` and
`0x001843D6` it selects `0x01000000` or `0x00010101`, then
emits the selected value at `0x001843E3`. In the pinned xemu
reference this method independently enables alpha, red, green
and blue writes. The software renderer previously left the
method unhandled.

The opt-in `RECOMP_NV2A_COLOR_MASK=1` path honors the mask after
blending, preserves disabled packed ARGB8888/RGB565 channels, and
leaves accepted depth writes independent of the color mask.
Clear operations use their existing clear-specific flags. The
topology and transform suites passed with tests for zero,
alpha-only, RGB-only, fully enabled and RGB565 masks.
The Release renderer and isolated diagnostic built successfully.

The muted run reached horse draw 102 after processing 1,209
mask commands. Fragment instrumentation saw RGB-only writes
and no alpha-only, depth-only or other partial mask writes
through the measured route. Against the earlier mask-off,
edge-rule-on capture, all seven horse draws matched in all
17 used vertex constants. Post-draw RGB and Z24S8 surfaces
were byte-identical across all seven. The stored alpha
surfaces differed, as expected when honoring RGB-only.
This establishes the exercised mask behavior on this route.
Depth-only and alpha-only live passes and downstream alpha
consumption remain unverified. The option stays disabled
by default.

Ignored local capture: `dump/analysis/forest-color-mask-yeewtuz9`.
The diagnostic closed and both known-good executable hashes matched.

### Software constant-alpha blend

A muted method audit through horse draw 102 observed additive
source-alpha/inverse-source-alpha and source-alpha/one, consistent
with the existing xemu forest/battle samples. It also observed
122 additive batches requesting source factor `0x8003` and
destination zero before the first horse draw. The software
renderer previously returned the unscaled source for this
unsupported factor. The audited clears used color mask zero or
all four channels. This route supplies no partial-color clear
coverage.

The opt-in `RECOMP_NV2A_CONSTANT_ALPHA_BLEND=1` path tracks
`SET_BLEND_COLOR` and uses its alpha byte for the constant-alpha
factor under explicit ADD. The known startup route processed
1,074,599 fragments at alpha 180/255 through that path, with zero
fallbacks counted at the observed source factor. The muted
diagnostic still reached the first forest horse draw.
The topology and transform suites passed and the Release
renderer built. In a headless same-input test against
llvmpipe's GL_CONSTANT_ALPHA/GL_ZERO, 65,464 of 65,536 8-bit
source/constant combinations matched exactly, and every
channel was within one level.

The runtime probe confirms the factor is exercised. It did not
capture a matched xemu frame for the affected startup batches,
so their visual parity remains unmeasured. Other blend equations
and factors have no new support here. The option remains off
by default. Ignored captures: `forest-blend-audit-86qmk8km`
and `forest-constant-blend-hmrf6yd8` under `dump/analysis`.
Both tests closed and playback executable hashes matched.

### Matched loading-ring draw and immediate diffuse color

A muted xemu 0.8.136 capture and a muted native capture intercepted
the first constant-alpha loading-ring draw before and after its
color writes. Both used primitive 6, BC1 and constant alpha
180/255. The before RGB matched on all 1,929 pixels changed by
both renderers. xemu changed 2,365 pixels in total. Native changed
1,929 within the same bounding box (x 475–559, y 348–437).

xemu decodes SET_VERTEX_DATA4UB component zero from the low byte.
The native immediate diffuse path fed the same packed word into
the D3DCOLOR array decoder, which takes red from the third byte.
The opt-in RECOMP_NV2A_IMMEDIATE_RGBA=1 selects the existing
RGBA-byte decoder for immediate diffuse. The default and array
decoder are unchanged.

On the shared pixels, mean RGB changed from (50.71, 25.19, 25.15)
to (25.15, 25.19, 50.71), versus xemu (24.34, 24.37, 49.15).
Exact RGB matches increased from 87 to 215, and matches within two
levels per channel increased from 100 to 420. The worst channel
error dropped from 123 to 83. The pixel footprint is unchanged
by this correction. Capture sampler state and sample positions
before attributing the remaining difference to filtering, input
interpolation, or raster coverage.


### First-battle actor and HUD comparison after shared entries

The saved muted xemu Attack-target frame at 22-53-01 shows
Berethor in the scene, in the turn-order portraits, and on the
command HUD with 177 HP, 65 AP and Taunt Foe. The corresponding
shared-entry gameplay frame present123 shows Idrial in the
scene, portraits and command HUD with 157 HP, 74 AP and Spirit
Powers. The target is Ringwraith Shadow Captain in both. The
model, stats and available command all differ with the selected
actor. The earlier native route already showed the same Idrial
result before the eleven entries were added.

The earlier matched original and native binding traces located
the difference before HUD presentation. Both use encounter 083D,
player wrapper resource 0872 and party index zero. The original
first inserts Idrial (generation 0x103) in party record zero,
then uses a pre-movie SendMsg 2900/type 0x73 to deactivate fewj.
The existing party compaction puts Berethor (generation 0x104)
in record zero. The wrong-actor native trace missed that
pre-movie message and selected generation 0x103 at the matching
lookup. The enemy bindings agreed. This identifies a combatant
selection discrepancy in that observed native route.

The current isolated diagnostic restores the existing optional
host event reset and traces the original party write and swap.
The separate tutorial regression executable had neither the
reset implementation nor its environment option. Both current
muted probes observed 0020313F and slot-zero generation 0x104
before opening e1c1f01.vid, with mirroring off and on. The on
run recorded successful resets of the existing event object.
The off run also reached the correct party order. The paired
pre-movie observation therefore does not establish that the
reset prevents the intermittent wrong-actor route.

Both current runs stopped at the 70-second post-movie-entry
bound before a matching encounter lookup and HUD frame. The
combatant/HUD comparison above uses the already captured first
battle frames and matched binding trace, not a new HUD capture
from the on/off pair. The two owned native processes exited.

### Matched muted reset-on and reset-off first battle HUD

Two sequential fresh-save runs used the same isolated shared-entry
diagnostic, SHA-256 3BBA9A403A142EDE852DBAD976C7F271746E21C8B74E0C63CE49F93BF6E00A9C.
Both had a bounded 720-second startup-to-command budget.
Both reached the populated command HUD without battle input.

| Event reset | Encounter player binding | Verified command HUD | Elapsed |
| --- | --- | --- | --- |
| Off | Resource 0872, index 0, generation 0x104, HP 177 | Berethor, 177 HP, 65 AP, Taunt Foe | 473.6 s |
| On | Resource 0872, index 0, generation 0x104, HP 177 | Berethor, 177 HP, 65 AP, Taunt Foe | 477.6 s |

In both logs, five SendMsg 2900 calls carried subtype zero and
type 0x73 before the opening movie. The first call led to the
deactivation write at 0020313F, slot zero became generation 0x104,
and the callback returned before movie entry. Both encounter
lookups returned actor 018FF4D0. The reset-on trace confirms
successful host ResetEvent. Both New Game wait returns had a
published vblank count one above the previous sample. Neither
run showed Idrial in the battle HUD. This pair measured the
successful path in both modes and did not reproduce the
intermittent failure.

Private captures are party-hud-reset-0-mt5oynju and
party-hud-reset-1-i0kg_0p9 under dump/analysis. Both contain
first-command-hud.bmp and the callback/binding trace. Both owned
processes exited, and the pin and preserved playback hashes matched.

### Repeated muted callback-miss comparison

Four additional sequential trials used the same isolated diagnostic
and fresh save directories. The order was reset off, on, on, off.
Trials with the deactivation callback stopped at movie entry.
Trials missing it continued to the captured first command HUD.

| Reset | Published vblank delta at New Game wait return | Pre-movie SendMsg 2900/type 0x73 | Result |
| --- | --- | --- | --- |
| Off | 0 (B9D to B9D) | 0 | Bound generation 0x103, Idrial HUD at 465.3 s |
| On | +1 (B9F to BA0) | 5 | Berethor in slot zero before movie, stopped at movie entry |
| On | +1 (BA6 to BA7) | 5 | Berethor in slot zero before movie, stopped at movie entry |
| Off | 0 (BA5 to BA5) | 0 | Bound generation 0x103, Idrial HUD at 457.3 s |

Both misses bound actor 01900320 via resource 0872/index zero,
and both captured command HUDs showed Idrial with 157 HP,
74 AP and Spirit Powers. Each logged a later SendMsg 2900 of
type 0x66, distinct from the missing pre-movie type 0x73.
Across the earlier matched pair and these repeats, the observed
miss count is two of three reset-off trials and zero of three
reset-on trials. The zero-delta and missed-callback association
reproduced in this sample. The sample does not establish
elimination of the intermittent failure in reset-on mode.

Local captures are the four party-repeat-reset directories under
dump/analysis. The two reset-off captures include
first-command-hud.bmp. All owned processes exited and working
playback hashes matched.

### Scoped reset enabled in the separate gameplay build

The isolated gameplay executable enables the existing scoped
host reset for guest event 0023824C by default. Its guest clear
site and SetEvent synchronization are unchanged. The run kept
THIRDAGE_MIRROR_EVENT_CLEAR unset and audio muted. The host reset
succeeded, the New Game wait advanced one published vblank, and
five type-73 SendMsg 2900 calls preceded movie entry. Encounter
083D bound generation 0x104 with 177 HP. The first populated
command HUD at 442.0 seconds showed Berethor with 177 HP,
65 AP and Taunt Foe.

The replay continued through Attack, the scripted defeat,
Idrial's revival scene, the tutorial popups, and the Quest
Journal notification. It declined the optional Epic Scene
and verified movement from before and after exploration frames.
The owned process exited. Private captures are in
dump/analysis/party-reset-default-tutorial-l3lbbwpe. The tested
separate executable SHA-256 is
04ED35DEFE2C3A62CC2E01CE602EEC14483A8171E5F8ABDCDE47A028B3046539.
The XboxRecomp pin and both baseline executable hashes matched.

## Forest to Idrial comparison, stereo diagnostic

Private native _p5tbh3e and xemu avclock.DgzPodrw (0.8.136, WSL,
windowed, SDL dummy, disposable disk snapshot). The earlier IoIxrA3N
tap was after the VP monitor cleared its bins. Discard those bin data.
Corrected probe copied one 32-frame block per eight directly after
voice dispatch, plus 256-frame monitor output, QMP clock samples,
GPU flip writes and approximately one image per second. Native images
are about two seconds apart. Native played Gandalf in full. Xemu
skipped the latter portion at 382 to retain battle time. Both used
Attack and targeted the Shadow Captain. IDs below are zero-based
image ordinals. Match by event, not elapsed host seconds.

Event | Native | Xemu
---|---|---
Horse and ambush | 163–182 | 383–457
Transition | 183–192 forest then sky-like ground | 458–464 leaves then fade
First HUD | 193 empty until 208 | 465 Attack already visible
Attack selection | 208–216 black quad, close Berethor | 465–483 wide waterfall, both enemies, white then orange ring
Attack / Immune | 217–218 | 484–489
Nazgul scream / zero HP | 219–222 | 490–502 bright green effect
Idrial visible | 227 | 515

No comparable green burst in sampled native images. Sparse samples
cannot rule out a shorter effect. Native 194–208: 59.81 presents/s,
worst 40.31 ms, guest time ratio 1.001. Xemu 484–492 elapsed seconds:
16.31 flip writes/s and sampled guest ratio .986. Xemu slows in effects
(.66 sampled ratio during 510–522 s). The native ~30 s gap before
commands is not explained by slow presentation or a stopped global
clock. First trace battle setup, camera ownership, actor animation
and command availability around the leaf transition. Check recurring
audio events on the same game steps. No causal link established yet.

research/d3d12/compare_battle_audio.py NATIVE XEMU reconstructs the
same dry stereo matrix for both. At command selection native 208–214
RMS -19.4/-20.3 dBFS vs xemu 465–473 -25.5/-24.4. Bin 10 was -21.4
vs -20.5, while rear bins were -22.5/-23.2 vs -33.7/-31.5. During
scream native 219–223 -13.6/-13.0 vs xemu 490–502 -15.8/-14.9.
At Idrial 224–229 -16.8/-15.4 vs 505–518 -32.0/-34.7. Earlier
reports of missing emulator music/dialogue remain relevant. These
are scene samples, not matched waveforms. Xemu monitor mixes the
voices separately and clears speaker feeds before GP. Its volume
is not a retail calibration target. No adjustments based on it.

## Battle initialization pair — timed script and event trace

Private captures avclock.BUGr0yiK (windowed xemu, dummy audio, snapshot)
and usb-tutorial-5kknxg1r (separate muted native build). Both skipped
Gandalf in this pair. Replay research/d3d12/battle_init_report.py with
the two directories. Diagnostic probes at 000DE619 read the guest function
pointer before the VM call and selected argument slots. Independent entry
probes record game events. Xemu TCG and native generated probes were
isolated in scratch copies. Xemu stack reads outside the probe's low
memory range yielded zeros, so use register and VM context values there.
Times are guest vblanks relative to GetActiveEncounterID, not wall time.

Milestone | xemu | native
---|---:|---:
Active encounter and template queried | 0 | 0
SubscribeToEvent for 2159, events 14/17/2007 | 53 | absent
Second 2600,1,7 SendMsg | 53 | 599
Three delayed messages 1093/1094/1096 | 236 | 1198
SwitchToCombatCam, leading number 2164 | 236 | absent
ShowCombatHUD wrapper 00015D60 | 255 | 1201
001E7FD4 then 0020B030 | 284 | 3002
First visible commands, approximate shot | 157 | 74

Both issue 501/340/1/5 before the subscription gap. Both read active
encounter 0x83D at HUD. The native HUD-to-setup interval is 1801 blanks
versus 29. The regular 599/599/1801 spacing suggests timeout behavior.
No timer expiry was directly observed. Earlier script slots beyond the
known signature are not interpreted. XBE registers SwitchToCombatCam
at 00208F72 with target 001B7840. Xemu reaches the target body. Its
original code calls 001899E0 with ESI=300 and ECX=42 at 001B7AC6.
The native generated registration code retains both callback addresses
001B4540 and 001B7840 but neither appears in its dispatch table. Neither
was seen requested through the instrumented native call site. Adding
entries alone is therefore unproven. Camera switch request observed,
final camera object ownership not established.

Between query and 0020B030, original event callbacks for weapon trail
on/off (001E8400/001AF980) occur 5/3 times native and 0/0 xemu. Xemu's
first on/off pair is after setup at +309/+382. Audio play (0018BED0)
occurs 52 vs 7 times. All 52 native calls return to 00127F5A, and two
ESI values account for 27 and 24. Repeated event pointers are visible.
The count covers a longer guest interval and does not establish duplicate
playback, event identity by sound, or a faulty mixer. Next compare script
registration and invocation around the first event subscription, then
follow message 300/42 and test the manager readiness gates independently.

### Battle callback registration and leaf transition comparison

**Original executable evidence.** In the A45CA85284A1 XBE, 00209264
and 00208F72 supply SubscribeToEvent (001B4540) and SwitchToCombatCam
(001B7840) to 001871F0. The targeted decompilation agrees with the XBE
on both bodies (689 and 711 bytes through RET). Local branches remain
inside the respective boundaries before 001B4800 and 001B7B10.
SubscribeToEvent reaches the bitset helper 00137090. SwitchToCombatCam
submits 300/2164/42 to 001899E0. That request alone does not prove
which camera subsequently owns the view.

**Isolated recovery.** The pinned sweep covered the bytes in larger
spans starting at 001B4060 and 001B72D0 but omitted standalone dispatch
entries. The isolated Release probe added both entries without splitting
those spans. It recorded both registrations, including reinstallation,
but neither VM request at 000DE619 nor either body during battle entry.
No unresolved lookup for these callbacks was observed. Recovery alone
did not restore the sequence. No event was injected.

**Paired muted observation.** Offsets below are guest vblank deltas
from GetActiveEncounterID, with origins 6534 in windowed xemu and
5979 in native. Both submitted 501/340/1 and made 24 receiver visits
at 001C89C0. Equal counts do not establish identical receiver state.

| Milestone | xemu | Native |
| --- | ---: | ---: |
| Initial 2800 type 10 from return 0020416D | +1 | +0 |
| 2800 type 11 from return 001A04D0, subtypes 0/1/2 | +53 / +232 / +278 | absent through setup |
| VM prefix 80000006 8B 0E 80000006 | +54 | +598 |
| SubscribeToEvent for 2159, events 14, 17, 2007 | +54 | absent |
| 2800/1/0 from return 001C98F8 | +232 | +1197 |
| SwitchToCombatCam and 300/2164/42 | +232 | absent |
| Second type 10 from return 0020416D | +240 | absent |
| Setup 0020B030 | +280 | +2997 |

This agrees with the earlier native manager +7 timeout observation.
The original type-11 producer is 001A0480, called through descriptor
index 17 at 00014A40. The paired trace establishes ordering only.

**Numeric loop defect.** A third native probe at 00174D10 recorded
guest vblank 6583 (+598). At bytecode PC 4, opcode 800001AC, the three
typed number slots were 1, 3, 1 (start, limit, step). The next PC was
12, the return, skipping the body. The XBE jump table at 001756A0
maps opcode 44 to 00175481. Both COMISS paths (00175512 and 0017551D)
feed JBE 00175521. The first compares start against limit for this
positive step. The generated code stored the operands but tested an
unassigned fallback flag initialized to zero. The correct ordered
comparison accepts 1 <= 3. The isolated test at that join uses
!(_fca > _fcb) to include unordered JBE behavior for nontrapping
comparisons. No loop bound, table contents or message state changed.
The detailed probe later exited with C0000005 at guest address FFFFFFBE.
The cause of that fault is unresolved. The comparison below uses the
lighter paired message probe, without per-opcode logging.

**Correction result, isolated only.** With both entries retained and
only the comparison changed relative to the lighter diagnostic, the
native query at vblank 5981 was followed by three VM requests and
body entries at +598. The typed slots for 2159 and events 14, 17,
2007 matched xemu in order. At +1197 the VM requested SwitchToCombatCam,
entered the recovered body and delivered 300/2164/42 to 0020D250,
the same receiver as xemu. The second type 10 also returned at +1197.
This separates a dispatch coverage gap from a numeric loop translation
error. It does not show that the camera remained correct or that sound
levels improved. No change to the pinned compiler or playback binary.

Attack was visible with the Nazgul in frame. The user reported this
as their first sighting during combat. This is a visual milestone,
not proof that earlier builds never drew them. All three type-11
messages remained absent through setup (+2998). Audio play call counts
from query to setup were 6 in xemu, 44 in the paired native baseline
and 45 after correction. The windows are unequal and tests were muted.
Next compare index-17 object creation and traversal before 00014A40
on the first leaf transition, ahead of the delayed subscription.

### Leaf transition trigger creation and the resource-key branch

**XBE and targeted export.** The active-list walker 0001C050 calls
001903E0. A populated slot at 001904E8 has a template at [ESI-4].
The time window at 00190509/17 tests previous <= scheduled < next.
00190555 compares the owner value with the threshold returned in
XMM0 by 00014A00 (the decompiler's void prototype omits this).
0015B3F0 uses descriptor index 17 for Trigger. Its size callback
000DFA40 supplies B0 bytes and alignment 10 hex, 000DFA30 attaches
the payload at +A0, and slot 00277734 names 001A0480. These targets
were already present in the pinned dispatch table.

**Muted, windowed xemu.** Relative to encounter query 7119, index 17
crossed 1.0, 4.0 and 0.5 on the respective owner timelines. Each
0019056D return was nonzero and its object reached 00014A40 via
0019061B. Subtypes 0, 1, 2 of 2800 type 11 appeared at +58, +237,
+291, then setup at +293. Native with the recovered callbacks and
numeric loop fix had no populated index-17 visits through setup
(+3014). A second xemu capture (origin 7281) resolved Wipe_HOL01A
and Wipe_HOL01B from return 001D6BE8, entering 001CA470 with keys
36A5A77F/004312AF/0/0 and 36A5A77F/006A22AF/0/0. It reached setup
at +277.

**Branch test.** Both original OR paths at 001D0E3B and 001D0E44
feed JNE 001D0E48. Either nonzero low word is sufficient to attempt
lookup. Only a zero lower pair needs the upper-pair test. The lift
used an unassigned zero fallback flag at the join despite both
predecessors saving the OR result in _fa. In the isolated copy only,
using _fa != 0 retained the upper-pair check and actual resource lookup.
A C harness extracted both branch blocks and checked all combinations
of seven representative word values across four words and both paths
against the nonempty-key predicate. Baseline 96 mismatches out of
4802, candidate zero. This test covers the predicate only.

**Matched native diagnostic.** With only tracing enabled, query 5977
requested both named wipes at +0 and +1201 with the same keys as
xemu. Both reached 001D0E48 with nonzero OR results but neither
reached the lookup return 001D0E64. This run stopped after both
requests. The earlier +3014 run provides the full timeout baseline.

With the single branch correction (query 7285), both keys reached
001CA470 at +0/+343. Three distinct non-null creation returns reached
the initial dispatch site, crossing the same 1.0, 4.0, 0.5 schedule.
The original producer returned to 001A04D0 for all three messages.
No trigger, message, subscription or timer was synthesized.

| Guest vblanks after query | xemu resource probe | Native corrected |
| --- | ---: | ---: |
| 2800/0/11 and three subscriptions | 57 | 91 |
| 2800/1/11 | 234 | 341 |
| Camera request 300/2164/42 | 235 | 341 |
| 2800/2/11 | 275 | 372 |
| 0020B030 setup | 277 | 376 |

Captured native frames show the leaf wipe, dark transition and
Attack highlighted with the Nazgul visible. Muted tests establish
no audible quality result. Between query and setup, native audio
play calls fell from 43 in the trigger baseline to 5 vs 7 in the
xemu resource trace. The observation windows differ. The residual
timing difference, other restored effects and downstream battle
progression still need validation. The pin and playback binary were
unchanged. The fix remains in the isolated diagnostic only.

### Compiler integration and fallback audit

The pinned XboxRecomp working tree now recognizes two snapshot joins.
Same-width OR producers leave their result in _fa. A merged JE/JNE can
test that result even when different registers were written. COMISS
producers leave operands in _fca and _fcb. The shared JBE uses
!(_fca > _fcb), including unordered nontrapping comparisons. Mixed
operations, unknown predecessors and unrelated flags receive no new
inference. No guest addresses are hardcoded in either rule.

The tools/recomp pytest run passed 277 tests and 103 subtests. The
audit scanned the isolated gameplay generated chunks for commented
fallback conditions and retranslated every containing function against
the original XBE with the old and new merge logic. All 103 sites
reproduced. 22 changed in 19 functions (9 OR/JNE and 13 COMISS/JBE).
The isolated link uses those regenerated branch statements in seven
existing diagnostic translation units, retaining their instrumentation,
shared entries and recovered callbacks. No generated playback sources
were overwritten.

Of the 81 remaining sites, 67 occur in entry blocks, including 38
where a linear XBE decode begins with the conditional itself. Review
entry boundaries and incoming flags before inferring a condition.
Four additional non-entry sites involve loop instructions. Of the
other ten, four combine TEST and CMP (0009702C, 0013B41E, 001F08C1,
002159CC), two have multiple TEST sources (001F5252, 0023D897), and
0013CF39 merges COMISS for JB, a different condition. The remaining
blocks 000BB0CD, 001178F6 and 001AED0C need separate control-flow or
arithmetic review. This inventory counts generated sites, not confirmed
live defects. String-loop break checks using an assigned flag were
excluded.

**Muted tutorial validation.** The image-based menu detector did not
advance automatically. Manual diagnostic pad pulses selected New Game
and skipped the opening movie. Relative to encounter query 9463, the
three original type-11 messages arrived at +59/+238/+270. Subscriptions
ran at +60, the camera request at +238 and setup at +273. This is close
to the two xemu samples (+277/+293). The player reported smoother
combat animation. Attack and target confirmation, Berethor at zero HP,
Idrial's movie and revival, Adventure Mode prompts and forest movement
after declining the optional Epic Scene were observed. No audio quality,
save/reload or later progression claim. The owned process was stopped.

**Presentation follow-up.** Both xemu references include a fully black
sample between leaves and the battle reveal. Native shots 77 through
79 were all RGB zero, spanning about four seconds. Shot 79 was about
three seconds after setup. Sparse images cannot determine the exact
continuous black duration. Investigate reveal timing separately.
Present timestamps from shot 80 inclusive to 95 exclusive recorded
746 presents (24.80/s), 23.38/s for 80-88 and 26.42/s for 88-95.
Battle p95 interval 112.81 ms, maximum 391.07 ms. Forest shots 181-187
averaged 46.67/s including stationary time. These are traced run
measurements, not a steady 30 FPS or uninstrumented benchmark.

### Battle reveal and BC2 diagnostic

Two existing muted xemu captures (avclock.CzP0VBKT and avclock.1MHFX7iD)
each sample one black image at 1 Hz before partial visibility. Exact duration
is unresolved. Setup takes +277/+293 guest vblanks versus about +273 native.
In muted init_flat (97jujtz1), 27 black flips around 3.44-4.09 s from
1B7EF0 precede a separate 77 black flips (4079-4155, ~5.16-9.10 s).
On all 77, two opaque FF000000 triangles cover the playfield. Of 945
sample points, 439 are lit after triangle one and zero after triangle two.
Flip 4156 has 943 lit without this pair. Trace the guest fade owner and
blend state against xemu before changing visibility. Scene completeness
beneath the cover is unknown.

Muted present windows (shot indices, end exclusive) for original kiaaa1fx
versus checked BC2 e8yb167z show command 73-78 vs 64-66 at 18.84 vs
20.44 FPS and Wraith Terror 88-92 vs 73-76 at 5.25 vs 7.66 FPS
(p95 207.19 vs 146.30 ms). Separate runs, unequal duration, no frame lock.
The unchecked 97jujtz1 target window 69-109 held 20.04 FPS. Wraith Shout
116-119 reached 13.60 FPS and green aftermath 121-126 only 4.88 FPS
(max 322.31 ms) before Idrial's movie. Do not compare different attacks
as a speedup. Rejected broader GPU additive eligibility after color errors
up to 64 levels and visible artifacts despite matching depth/stencil.

### Muted New Game through Idrial comparison

Isolated y_4tb6cs, full opening movie. Reused windowed, muted xemu
avclock.DgzPodrw for visuals (late movie skip) and avclock.CzP0VBKT for
events. Match by milestone. Native flip samples are zero-based 80x60
color grids on 640x480 surfaces, capped before combat. Samples 2774-2881
show loading, 2882-2904 black, 2905 onward the landscape. No flip ID
gap or void scene in that transition. This verifies one run only.

Native / xemu screenshot indices (different sampling intervals):

- Forest ride and fall 182-192 / 400-430, then confrontation and leaves
  194-204 / 446-462.
- Attack HUD 208 / 465. Attack and Immune 226-227 / 485-488.
- Nazgul Scream, green burst and 0 HP 228-235 / 490-502.
- Sword and Idrial visible 243-245 / 512-515. No audio assessment.

Relative to 001B7EF0, the camera message arrived at +237 versus +235,
setup at +272 versus +277 guest vblanks. All 28 observed 001899E0
message triples in [+230,+620) match in order. Not a full payload
comparison. Native black intervals on the 945-point flip grid were
3.465-4.147 s and 5.305-9.157 s (25 and 70 flips). Each had two
opaque black triangles. Xemu screenshot 463 is black, 464 partially
reveals the scene, 465 shows commands. One-second snapshots cannot
establish precise xemu blackout duration.

**Mask A/B.** Same isolated init_maskprobe, muted, movie skipped.
kgbhoutc (default) recorded 446 large opaque black triangles with
NV097_SET_COLOR_MASK=0, depth test and depth writes enabled, stencil
disabled. Color writes were still effective. Both black intervals
repeated (28 and 75 flips, second 5.205-9.127 s). In myf_ed8x with
RECOMP_NV2A_COLOR_MASK=1 the observed 184 triangles had all color
channels disabled. Only seven black flips (9.362-10.901 s) remained.
Image 92 shows the forest through the leaves, 93 the HUD, 94 Attack.
This supports a color-write error in the delayed reveal. The two runs
are event matched, not frame matched. The global switch costs substantial
time (setup +735 vs full default +272), and eligibility checks reject
masked GPU paths. Do not promote it on this evidence. Next validate
zero-color writes with independent depth and stencil handling, retaining
GPU eligibility where supported. Mask-on testing stopped at the HUD.

### Muted exploration beyond the clearing (af5wzc_9)

Separate init_flat, private saves. Attack, Wraith Shout, 0 HP, Idrial,
Adventure Mode and quest prompts led to free movement. Declined optional
Epic Scene playback. The chest across the broken span (159) remained
unreached. Backtracking and following the uphill track triggered the
chest tutorial (306). The roadside chest showed an A prompt (589),
opened and displayed Berethor's 3rd Age Gondorian Scouting Shield (594).
No equipment or persistence claim. The route continued toward the fallen
tree and ended on the forest bend. No second battle or save prompt before
the run deadline. No unresolved call found. Only partition, cache and
title metadata files observed in the private save tree.

The host replay counter limit was raised from 64 to 384 in the isolated
process only after checking the matching link map, code and counter.
Selected stick holds were shortened via the host replay end timestamp.
159 pulses delivered. No guest state change by the test harness beyond
input. Left-stick-only turns repeatedly hit banks and camera clipping
(253, 515). Darkening near the chest (589) cleared after opening.
User reported clunky movement and a slowdown in the overhead fog shot
of mounted Berethor. Retest with continuous two-stick control before
attributing either navigation or camera problems to guest logic.

### Standard build transition checks

The first muted standard D3D12 run accepted native XInput, loaded the
forest after the movie skip and stopped at unresolved GetActiveEncTemplateID
(001B7E70). The next two targets were 00113500 and 000001B0. Neither
was promoted based on this sequence. The pinned compiler then generated
001B7E70 through 001B7EF0 as a separate body. The shared-entry stage
restored 11 alternate entries in eight intact owners. All eight generated
owner bodies matched the previous isolated shared-entry build.

An input-only replay link with those changes passed the earlier boundary
and failed first at SubscribeToEvent (001B4540), followed by 00175600
and an access violation. The comparison dispatch table predated the
separate battle callback recovery. Standard generation now includes
001B4540 and SwitchToCombatCam (001B7840) from the original registrations
documented above. No later fault target was assumed to be an entry.

The subsequent standard Release run with physical XInput passed both
failure points. Both regenerated callback bodies matched the earlier lifts
through their live instructions before padding, ignoring trace calls and
unused flag locals. The generated spans extend beyond that padding.
The Attack menu named Berethor at 177 HP. Two A presses were followed by
Wraith Thrust and the Idrial movie open. Idrial was visible confronting
the Ringwraith. No unresolved indirect call was logged. This was muted,
with Gandalf's movie skipped. The run stopped after the arrival check.

## Opening party and vblank publication

**Observed on Windows, 2026-12-26.** The scoped event reset was active
in the incorrect-party runs. It prevents a stale host signal, but a new
signal can also wake the game before the guest callback publishes the
new clock value.

The original D3D routine at 00231BE0 increments the producer count,
signals event 0023824C (return 00231CAE), then invokes the registered
callback (return 00231CD7). The game registers 000BF1E0, which writes
0030AF68. After the wait at 00198724, clock routine 0011F640 reads this
word and compares it with the previous sample at 002FD284. The timer
at 00189C3D requires a strictly positive elapsed delta when the
remaining time is zero. Earlier xemu traces established a fresh
published tick at this boundary. This is a host concurrency finding,
not a claim of Xbox hardware timing.

| Muted run | D3D count / consumed tick / previous tick (hex) | Request 012F | Before movie | First battle |
|---|---|---|---|---|
| Original successful ordering | 14AF / 14AF / 14AE | iteration 1 | five 2900 subtype 0 type 0x73 messages | generation 104, Berethor |
| Original failed ordering | 139D / 139C / 139C | iteration 2 | no matching messages | generation 103, Idrial |
| Scoped handoff | 1381 / 1381 / 1380 | iteration 1 | five matching messages | generation 104, Berethor |
| Scoped handoff without party probes | unmeasured | unmeasured | earlier Berethor draw pattern | Berethor HUD and attack, then Idrial arrival |

In the failure, the published word caught up by the timer check but
the consumed delta was already zero. The 0019B170 consumer ran at
iteration 1, ahead of installation. Resource 0872, index zero selected
the wrong actor. Compare the loaded clock value, not a second sample
afterwards. The successful original trace included an extra observation
at wait return. The failed trace and its corrected counterpart kept the
interval from wait return to clock load free of diagnostic logging.

**Implementation.** The standard build overlays in
[prepare_clean_audio.py](../research/prepare_clean_audio.py) use
[vblank_delivery.c](../src/vblank_delivery.c) to serialize resumption
of this successful wait with completion of the matching guest
notification. The publisher owns the lock from just before signaling
through callback return. The waiter acquires it only after the guest
wait succeeds. The existing clear and SetEvent lock remains separate.
No delta, party flag, message or script result is synthesized.

**Validation.** [The Windows regression test](../research/test_vblank_delivery.c)
places the wake before publication. The negative control omitted
the handoff and recorded 4096 stale reads in 4096 trials. The fixed
helper recorded zero. Unrelated events, other callbacks and a
non-successful status are excluded. Compile the test and
src/vblank_delivery.c with MSVC /std:c11 /I src from the project root,
placing outputs in an ignored build directory.

Both corrected muted replay runs matched Berethor's HUD portrait.
The diagnostic without party probes showed Berethor attacking, then
Wraith Thrust and Idrial facing the Ringwraith. The comparison used
the same experimental renderer. No physical-input, sound or sustained
frame-rate claim. These runs cover the observed race only.
