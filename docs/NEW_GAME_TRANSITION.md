# New Game transition / tone investigation — October 23, 2026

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

