# Controller bring-up — 2026-10-12

## Current input coverage

The [unified build](../BUILD.md#launch-the-release-build) uses native
XInput when `RECOMP_USB` is absent. The latest Combined benchmark used
replayed input. An earlier standard build reached Idrial with a physical
XInput controller. Test both sticks and release behavior on Combined.

Physical USB input previously exercised New Game, Attack, movement and
turning. The latest muted exploration run used replayed stick holds. It
showed camera clipping and difficult steering near banks and foliage.
Retest both physical sticks and release behavior before attributing those
symptoms to the controller. See [route evidence](NEW_GAME_TRANSITION.md).

## Selection clarified; New Game stall — October 23, 2026

User clarified that choosing Load earlier was the wrong highlighted item, not
a selection bug. Native menu movement/selection remains demonstrated. A later
explicit New Game selection freezes before gameplay; the logs show original
resource teardown and audio reinitialization. Captured muted PCM contains a
persistent exact 32-sample-period signal with a 19.5kHz dominant component.
See [transition evidence and limits](NEW_GAME_TRANSITION.md). Neither gameplay
nor a fix for the speaker/headset tone is established. Keep further tests muted.

## Muted native menu-input checkpoint — October 23, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** In bounded test
input-muted-1792800072915203400 the user explicitly reports "Menu responds"
after being asked to press/release D-pad and A. This establishes human-observed
menu response for this native adapter build, not original USB correctness,
New Game/gameplay completion, audio correctness or hardware fidelity.

The log confirms mastering-voice mute applied before source playback. Native
XInput opens port 0, token 70000001. Original caller C230E polls into guest
buffer 30B6A0; reports contain digital 0001 presses/releases and an A analog
value FF followed by release. The request asked for Down, but captured digital
0001 is Up: do not claim exact Down mapping was demonstrated. Original queue
sampling reaches count/index 15/15 at 38.985 seconds, UI clock 4060ms. Sampling
is external/read-only and non-atomic; it is not a measured A/V timing result.
Owned process stopped after human confirmation, 83.141 seconds; no relaunch.

Checkpoint SHA256:
7553BFB769B588540EB23C830712166100B314B59A28D598039C97F1E235BCDE.
Silently rerun tests: native input model 1,833 checks and USB 7,432 checks pass.
No generated-code probes are present. The working playback reference remains
unchanged. Raw logs/state samples remain ignored and private.

Earlier failed input test 82DF3EA1 and this build differ in the unsupported-
device-query snapshot safeguard, opt-in master mute, input observation and a
startup comment. Which difference explains restored response is unproven.
In particular muted success does not demonstrate that the reported tone is
fixed. Preserve both references, investigate safely muted audio data/menu sound
routes, and require a separately approved listening check before audio promotion.
No commit or push. New Game and physical hotplug/rumble remain unverified.

## Failed native-input test and muted follow-up — October 23, 2026

The user reported the menu appeared but input did not navigate in
native-input-1792539918810679100. Pressing a controller button produced a
constant high-pitched tone. The owned process was stopped; the user confirmed
the tone stopped. Native controller navigation remains unverified. Port opening
and synthetic-test success did not establish delivery to the game's consumer.
Do not perform another audible test until investigated.

A subsequent 60-second audit capture, audit-muted-1792761710123563400, selected
RECOMP_AUDIO_MUTE=1 and logged successful XAudio2 mastering-voice mute before
source playback. It recorded no unresolved-stub trace entries or indirect-call
misses. Menu arrival and button-triggered routes were not measured. Thus it
does not establish absence of later stub hits or explain the tone. Owned
process stopped; generated diagnostic stubs were restored and forcibly rebuilt
after an initial MSBuild timestamp-cache skip. Current clean candidate SHA256:
0A9CF5FA8DFE435B78D1E7857CE337B3174C2D34F9850DDCD5B768FE50A891D9.
Preserved playback executable remains unchanged. No audio/DSP guest processing
or synchronization semantics were altered by the opt-in host-output mute.

Follow-up observer THIRDAGE_INPUT_TRACE logs up to 64 changed native API reports
with caller, output address, token, packet and button/axis values. It injects no
input; raw output stays in private logs. The next test must remain explicitly
muted and compare actual API polls with the original game's consumer.

## Native gameplay adapter — October 20, 2026

**AUTHORIZED ARCHITECTURE CHANGE / IMPLEMENTATION / TEST RESULT:** User approved
native controller API replacement as the gameplay path instead of completing
USB bring-up first. Default mode now uses the existing Windows XInput backend;
RECOMP_USB selects original generated API bodies and the existing USB research
path. There is no automatic fallback or fault-triggered mode switch. General
event/wait semantics, DSP, rendering and audio output are unchanged.

Original ThirdAge call-site and XPP analysis identifies these wrappers:

| VA | API role | Stack argument bytes |
| --- | --- | --- |
| 239E2C (via 23AAF8) | XInitDevices | 8 |
| 23AAFD | XGetDevices | 4 |
| 23AB1F | XGetDeviceChanges | 12 |
| 23AFDF | XInputOpen | 16 |
| 23B035 | XInputClose | 4 |
| 23B041 | XInputGetCapabilities | 8 |
| 23B219 | XInputGetState | 8 |
| 23B28C | XInputSetState | 8 |

The gamepad device type is 239C14, demonstrated in original C25A0/C21F0.
Original state copying is a four-byte packet followed by 18 gamepad bytes;
native code explicitly serializes 22 bytes rather than memcpy of padded host
types. Capability output is 25 bytes; vibration feedback motors are at +42/+44.
Opaque generation-bearing host-side tokens replace original XPP handles; game
logic still executes unchanged above these API replacements. These results
establish the adapter boundary, not original USB or hardware correctness.

Independent implementation: no DOAXBV source was copied. Its native adapter was
a comparative design reference, not authority for ThirdAge addresses/layouts.
Capabilities currently advertise a standard full-featured gamepad profile;
event-backed asynchronous rumble explicitly returns invalid-parameter and logs
unsupported behavior rather than claiming completion. Polling-parameter cadence,
accessory devices, physical hotplug/reconnect, multiple controllers and rumble
remain unverified. No keyboard/SDL input backend was added.

The generator's existing _gen wrapper feature renamed call targets to the
original generated body, defeating interception of direct calls. The narrow
compiler correction separates body name from call_name, declares manual wrapper
symbols, and routes dispatch to those symbols without duplicate addresses.
Original _gen bodies remain emitted. Staged generation changed only private
recomp_0013.c and recomp_funcs.h; backups are in ignored
dump/analysis/native-input-20261020/gen-before. No temporary generated probes.
Compiler regression: 272 tests + 103 subtests pass, including wrapper call-name
routing. Native model: 1,833 checks pass for packed report bounds/bytes, all 256
digital masks, axis extrema, connection transitions, stale handles and capacity.
Existing USB Release suite: 7,432 checks pass. These are not full adapter ABI or
human-input verification. Separate Release gameplay build succeeds.

First visible native test native-input-1792539918810679100 uses isolated saves,
native file-handle logging, no RECOMP_USB and a 120-second maximum. Its initial
log records native mode active and port 0 opened with token 70000001. Human
navigation and the final startup/test outcome require separate recording.
Tested executable SHA256:
82DF3EA1EA5D593A0577ED08B27DD2801303B17FE090811671EA20BE05850928.
A subsequent source-only safeguard prevents queries of unsupported device types
from clearing the gamepad snapshot; that change is not in this running build.
Preserved playback executable remains SHA256
1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09.
No commit or push. Original USB/event-lifetime findings remain unresolved below.

## Live DMA/callback observation — October 18, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Opt-in
THIRDAGE_USB_DMA_OBSERVE wraps the existing physical-address kernel bridge,
calls it unchanged, and logs at most 32 USB-caller observations. It also adds
register/caller context to existing unresolved-call reporting. No guest memory,
register, completion or mapping is changed by the observer. Logging is an
observer effect; this is not a playback-performance comparison. No generated
sources were instrumented. The separate gameplay build succeeds and the
existing Release USB suite passes 7,432 checks.

The initial 30-second native capture controller-dma-observe-1792334202445217700
spent its bridge-log budget on earlier graphics calls. Its unresolved context
nevertheless identifies 23B60B, return 23B61C, request 00F7FE78 and completion
target 237170. Original 23B60F reads that target from request +8. It is a USB
completion field, not an established executable entry. No function seed added.

The filtered 20-second capture controller-dma-filtered-1792334364027545700
records MmGetPhysicalAddress input 800002BB and output 000002BB for both report
requests. Thus the earlier inference that the small CBP alone implies a corrupt
pointer is unsupported. Descriptor and buffer ownership/lifetime still require
validation; this observation does not certify the allocation or complete path.
Image destinations 286254, 28625C, 2862C4, 30A295 and 30A283 pass through the
same bridge unchanged. Both owned native processes were stopped.

Filtered diagnostic executable SHA256:
F01B38A035DD6685B3254C9C097BF4F1D03D43AD4E0B3E1380BCA16A5D85E0FD.
Initial unfiltered observer executable SHA256:
DC521C306E674B48CF0AA2552BB6D514B67152398DE02A274BE8CCAC16201AD9.
Preserved playback executable was rechecked unchanged. Observer is opt-in and
not a controller fix; no human navigation success or hardware claim.

**EXPERIMENT / IMPLEMENTATION / TEST RESULT:** The first DMA xemu pilot,
xemu-usb-1792334238965626000, repeatedly stops on the same execution breakpoint
before it is removed. Its capped observations cannot be counted as distinct
guest invocations. This also narrows the interpretation of repeated observations
in the earlier identification tracer; the separate human report of New Game
acceptance remains valid. The tracer now removes the current breakpoint,
single-steps its original instruction, then rearms within its bounded budget.
No guest instruction bytes or data are patched. Step-over stops/registers are
retained in the private JSON; timing is perturbed. Corrected run results must be
reviewed separately rather than inheriting the pilot's interpretation.

**HYPOTHESIS / unresolved:** Original 23B041 constructs a stack-local capability
request with completion 23E16B and an inline-initialized event, then waits via
23E17C. The host's ke_shadow_get_or_create_event reuses an existing handle by
guest address without rereading inline event initialization. Premature return
and reuse of the stack request is a candidate explanation for the later wrong
completion field. This is not yet demonstrated: compare wait/event generations,
completion order and request lifetime before changing event behavior. Do not
reset host events speculatively or force completion. No DSP/audio/render changes,
commit or push were made.

Corrected xemu trace xemu-usb-1792334397776526300 completed its 110-second bound,
stopped the owned process, and recorded 64 observations at each DMA site plus
startup finish at 55.648 seconds. Original report-buffer argument 800002BB and
physical result 000002BB are present, agreeing with the native conversion for
this buffer. This narrows the original low-address suspicion; it does not prove
all DMA semantics, controller delivery or timing. Other virtual-to-physical
results differ (for example image VA 286254 maps to physical 336254 in xemu);
the host's separate image backing remains an implementation-specific model.
No claim of globally identical memory maps is made.

The corrected capture has step-stop/register records and alternating sites,
unlike the pilot's immediate duplicate stops. Caps can still omit later traffic;
64 observations do not constitute complete startup coverage. The field named
`request` in this capture is merely a read at EDI: inside 241431 EDI points to a
remaining-count variable, not a USB request. Do not interpret that field as an
URB dump. The sidecar now labels future output `edi_memory` explicitly. Human
input was not requested or newly verified in this run. Event-generation/lifetime
analysis remains the next discriminating experiment; no event fix implemented.

## Targeted Ghidra follow-up — October 18, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The user reports no input in
`controller-callback-1792293192289413600`. Identification progress did not fix
navigation. The owned native process was stopped; no relaunch occurred. The
same log records unresolved target 00237170 and report TD CBP 000002BB (both
class GET_REPORT and interrupt endpoint 1). Their causal relationship is unknown.

**VERIFIED GUEST EXPECTATION / original executable analysis:** Read-only Ghidra
12.1.3 exports of the existing mapped image confirm the original identification
callback at 23EAC7 and its completion at 23E783. Original XPP instructions at
24156D copy request field +18 into the buffer cursor; 241583..24158D pass that
cursor to 241431. That helper calls the MmGetPhysicalAddress import at 24143A,
returns its EAX while updating the cursor/remaining byte count, and the caller
uses the returned physical address for TD CBP at 2415DE..2415E3. This identifies
a concrete source-to-descriptor observation path, not the cause of 000002BB.
The generated helper retains the physical-address result in EAX; static review
alone does not prove live register or buffer ownership correctness.

The original XBE section table places 237170 inside D3D virtual span
226660..239B38, beyond its FC0C file-backed bytes (ending 23626C).
The mapped image therefore contains zeros there. A naive read using a raw-file
offset beyond that section's raw size would read unrelated later file content;
it is not executable evidence for this target. Ghidra's speculative decompile
at 237170 is invalid as a recovered function and must not justify a seed.
Runtime allocation, corruption, or target derivation remains unresolved.

Private exports: `dump/analysis/ghidra-targeted/controller-20261018.txt` and
`controller-dma-20261018.txt`, using existing MovieClockReview.java with
`-readOnly -noanalysis -max-cpu 2`. The database changes were discarded. Ghidra
has imperfect inferred signatures here; original instructions establish the
register/stack and EAX-return details above. Input XBE SHA256 remains
A45CA85284A12B86877EBE37E9E86741F166207BFC5A4355DF990FA341A2485D.

Next discriminating comparison: observe request +18, the cursor supplied to
241431, MmGetPhysicalAddress argument/result, and final TD CBP at equivalent
controller-report milestones in native execution and xemu. Separately identify
the caller/source of 237170. Do not invent a low-address mapping or seed an
unproven callback. No runtime/generated-code changes or probes were made in
this follow-up. Preserved playback executable SHA256 was rechecked unchanged:
1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09.
No live test, new listening result, hardware validation, commit, or push.

## Recovered original class callback — October 17, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Review of the existing
`controller-mixed-1792291341681518800.err.log` finds an unresolved indirect call
to 0023EAC7 immediately after SET_CONFIGURATION. This is a more direct stopped
guest transition than speculation about later report polling. Earlier notes
that configuration succeeded remain valid; successful configuration did not
establish successful class-driver invocation.

**VERIFIED GUEST EXPECTATION / original executable analysis:** 23EAC7 is an
independent entry after the preceding ret 8 at 23EAC4, spanning 340 bytes/91
instructions through ret 4 at 23EC18. It constructs the XID request at
23EBBB..23EBE8 (request type C1, request 6, value 4200, length 10 hex) and submits
through original 23D440. It is not a host replacement or forced identification.
Original listings stay private. Firmware/peripheral semantics are not proven.

Added only this observed entry to config/seed_functions.json. Standard staged
discovery adds one function, removes none; common ABI entries are unchanged.
Generated source diff is limited to recomp_0014.c, recomp_funcs.h and dispatch;
the new body contains no unsupported-instruction placeholders. Existing
unsupported/TODO content elsewhere is unchanged, not certified correct by this
increment. No generated-code probes or hand-written substitute were added.
Previous generated sources and all staged analysis/output are preserved under
ignored dump/analysis/usb-callback-20261017.

Compiler suite: 271 tests and 103 subtests pass with the existing Python 3.14
pytest installation and project Capstone, plugin autoload disabled. Initial
venv-only discovery could not import pytest. Two standalone compiled fixtures
also lacked the pre-existing g_current_guest_function diagnostic declaration;
adding those declarations restored compilation without production changes.
These test-environment/fixture failures are not callback semantic failures.

Gameplay rebuild succeeds, SHA256
9E3766E2C4A82A47023D22F19CF3F2A712E957F6A361F679898F5EFE78D1C5FD.
Focused USB Release suite still passes 7,432 checks. The single bounded run
`controller-callback-1792293192289413600` records original XID request
C1/06/4200 and both eight-byte descriptor replies, capability requests and
interrupt endpoint-1 transfers. This confirms progress past the formerly
unresolved callback. A class request A1/01/0100 is also present; support and
payload ownership require follow-up. No human input success claimed pending
this run's result. The main
preserved playback reference remains byte-identical. No DSP-model, ACK,
passthrough, playback/renderer logic, commit or push changed in this increment.

## xemu working-input reference — October 17, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** In bounded xemu run
`xemu-usb-1792292615600518400`, the user reports selecting New Game and input
being accepted. This establishes a working emulator/controller route for this
test, not input support in the recomp, original-hardware behavior, or gameplay
beyond the reported selection. xemu SHA256:
7DA537938EA2AC09F894186BA793C9AE51DFF37C95903B0002273B8D363818B7.
Original guest, software-FPU configuration, snapshot HDD and separate EEPROM
copy; sparse hardware execution breakpoints, no guest memory/register patches.

The original startup-finish callback is observed at 53.187 seconds, followed by
60 seconds of resumed execution for human testing. The owned emulator stopped
without relaunch. The preceding pilot stopped at that callback after 52.266
seconds and was inadequate for human menu/input verification; it is not an
input-failure result. Private logs/configs/EEPROM copies/JSON remain local.

Trace coverage is limited: four observations each at class-driver selection
23CACA and indirect class-driver call 23CAE9, then the startup callback. The
chosen configuration/XID sites were not observed in that coverage. USB
breakpoints were removed for the final human-testing window; later controller
arrival/identification was therefore not covered. Absence of XID observations
does not establish that xemu bypassed or omitted XID. This trace does not yet
identify the first matching post-configuration divergence against the recomp.

Next comparison should retain bounded USB identification coverage through
controller arrival, record device identity, and compare equivalent guest
milestones. The current recomp stops after SET_CONFIGURATION 1 without observed
identification/report transfers; human navigation remains unverified. No runtime
implementation change was made during this emulator comparison.

## Mixed-bank payload follow-up — October 17, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** User reported no input in
`controller-dma-1792291097529879200`. Its first device-descriptor IN transfer
targets physical 00286254, unlike the contiguous ED/TD/setup allocation near
004F7000. The all-contiguous payload assumption from the preceding increment
is SUPERSEDED; its descriptor-bank finding remains supported.

**VERIFIED GUEST EXPECTATION / original executable analysis:** XPP 23CB36..23CB5A
checks the reply bytes at 286254/286255/28625B for descriptor length, type and
endpoint packet size. This is a game global inside the loaded data section,
not evidence of contiguous ownership. Writing the other bank leaves the guest
validation input unchanged and explains the first observed retry boundary.
It does not prove all later USB paths or hardware-equivalent DMA semantics.

**Implemented / synthetic test result:** The loader now retains exact spans of
successfully loaded XBE sections and exposes a read-only ownership query. USB
payloads inside one such section resolve to low RAM; descriptor/HCCA accesses
and other supported contiguous payloads retain explicit contiguous backing.
No zero-content heuristic or hardcoded ThirdAge address threshold is used.
Failed payload resolution no longer reports a successful copy. Pool/stack DMA
ownership, cross-page TD geometry and full hardware error semantics remain
outside this narrow implementation claim.

7,432 checks pass Release/Debug, including low-image versus contiguous payload
selection, alias/bounds rejection and zero-filled-low-buffer write isolation.
Release gameplay build succeeds, SHA256
B5F66D0D3BABE2E79381C1A620BD3D72DEC4A5EE8392A3BBD332F4228CE021CA.
The single bounded native-logging run `controller-mixed-1792291341681518800`
now passes the earlier retry: SET_ADDRESS 1, the complete 32-byte configuration
descriptor across four replies, and SET_CONFIGURATION 1 are recorded. Physical
navigation and final input-report delivery remain unverified pending this run's
user/trace result. Original playback binary unchanged; no audio/DSP/rendering
logic changed, no generated probes, commit or push. Private logs stay local.

## USB physical-bank correction — October 17, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** User reported no input in the
preserved guard-corrected build. Trace `controller-visible-1792290754139822300`
reads zero endpoint descriptors at physical 004F7940/004F7970 and eventually
stops for pending SF status. The owned test was stopped; no input success.

Read-only, 12-second probe `usb-backing-1792290995763333000` independently samples
both banks and the guest controller context. Low-RAM descriptor words are zero;
the same offsets in the separate contiguous bank contain nonzero descriptors.
Context 80000784 holds the guest HCCA pointer into that bank. Original XPP ISR
24055B..2405F1 defers most interrupt work via KeInsertQueueDpc; it is not required
to clear every status directly. This is original guest sequencing evidence, not
hardware interrupt timing or proof that the bank mismatch is the only defect.

**Implemented / synthetic validation:** OHCI DMA reads, writes and payload spans
now explicitly use xbox_GetContiguousMemoryBase, resolving physical addresses
and the already accepted contiguous aliases to that bank. There is no low-RAM
fallback. Null/zero, overflow, out-of-bank and out-of-window requests reject.
The helper does not establish arbitrary pool-backed DMA support or allocation
lifetime. 7,416 checks pass Debug/Release; separate gameplay Release builds.
Preserved main playback executable remains byte-identical. No DSP/audio/renderer
or guest-generated-code edits were made.

Candidate SHA256: BA98B65985F1CEC26E0DF1685753EADBCE5D0DB7D8EC147F937C60179857E4D8.
The single live test `controller-dma-1792291097529879200` now records actual
GET_DESCRIPTOR SETUP transfers and eight-byte endpoint-zero replies, unlike
the prior zero-descriptor run. Initial requests repeat; enumeration completion
and physical navigation remain unverified. The test is bounded at 110 seconds,
native file logging, explicit isolated test saves, no relaunch. Its final result
must be recorded separately. Private probe/log/JSON artifacts remain in dump/analysis.

Launch-location caveat: the preserved executable derives the project root by
ascending from its own location. Launching the archived migration copy directly
failed to find the XBE. A byte-identical copy in build-gameplay/Reference restored
its expected two-level layout. No game inputs were changed or relocated.

## Tested guard correction — October 13, 2026

The matched playback investigation reproduced managed-redirection startup/audio
failure and normal playback with native file handles. See
[comparison](PLAYBACK_MATCHED_COMPARISON.md); earlier audiovisual failures below
are historical and do not establish a USB cause. Future live tests use native
file-handle logging, not PowerShell managed stdout/stderr redirection.

The OHCI safety guard now observes delivered status **after** the guest ISR:
acknowledged events and idle ticks reset its streak; only still-pending delivered
sources count toward the existing >200 repeated-observation bound. It does not
clear guest status, increase the bound, or force enumeration. It is a host
diagnostic correction, not a new hardware timing model.

Standalone USB tests pass 7,403 checks in both Release and Debug. Coverage:
all 256 digital masks, analog byte positions, signed-axis extrema/endianness,
report length/bounds, held/released state, disconnected neutral reports, basic
descriptor requests, recurring acknowledged interrupts, genuinely unacknowledged
interrupts, partial acknowledgements and idle reset. The input backend is stubbed
in these tests; physical host-to-title delivery remains unverified. No report
serialization implementation changed.

Gameplay Release build succeeds, SHA256
`65B661EA874E19C6FB4BFC9702C09A437AD7A0083DEEE3BF0FDF25ABECBE349A`.
The earlier matched new-build binary is preserved privately as
`dump/analysis/playback-reference-new-1CE9F899.exe`, byte-identical to its recorded
hash. The comparison harness pins that preserved copy, not the evolving controller
build. The original `build/Release` executable remains unchanged. No live test
of the new guard has yet been launched; no physical navigation success claimed.

Remaining gaps are unchanged: ISR serialization with KeSynchronizeExecution,
actual host-presence/hotplug, coherent frame counter and descriptor backing,
rumble output and human-confirmed title navigation. No gameplay or save/load
success is established. Playback/DSP/renderer/IRQ/voice/pacing code untouched in
this controller increment. No commit or push.

## Preservation and test configuration

The preserved `build/Release/third_age_recomp.exe` remains unchanged, SHA256
`1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09`.
The separate Release gameplay build is SHA256
`1CE9F89984BBA83955806D67900081A132E4386BD8C39AEF0A03AA3BDBA32D62`.
It wires the existing opt-in USB model into startup and MMIO dispatch. No
controller gameplay success is established. DSP acknowledgement/passthrough
remain enabled; the experimental DSP research overlay is not selected.

Tests use `THIRDAGE_SAVE_DIR` pointing to the ignored private analysis test-save
directory, not personal saves. Runs are bounded and never automatically retried.
Interactive launches must use normal window visibility, not `WindowStyle Hidden`.
Earlier hidden launches were unsuitable visibility tests even though the runtime
reported successful window creation.

## Observations

- Host XInput slot 0 was connected at inspection time. Human input delivery is
  not yet verified.
- In the normal-window USB-enabled test, the user saw a white screen, repeated
  audio, and no menu before the two-minute limit. The owned process stopped.
- The guest registered USB vector 1 at routine `0x0024055B` and serviced root-hub
  and start-of-frame interrupts. The trace later reached
  `Data/Movies/logo/logo.vid`; drawing continued. These are startup milestones,
  not proof of correctly displayed movies, controller enumeration or playback.
- The worker reported status `0x00000004` repeated 200 times and stopped.
  Source inspection shows the guard compares status values across iterations,
  while each iteration also raises a new start-of-frame event. It does not
  establish whether the previous event was acknowledged. The diagnostic's
  assertion "without being cleared" is therefore not supported by its logic.
  This does not establish the cause of the audiovisual failure.

## Required next comparisons

### USB-disabled control result

The same gameplay executable, isolated save directory and two-minute bound,
with `RECOMP_USB` absent, also produced user-observed delayed video and looped
audio. Its trace reached `Data/Movies/logo/logo.vid`. The owned process stopped
at the bound. Menu completion was not demonstrated. USB is therefore not
required to reproduce these audiovisual symptoms; this does not establish
that USB has no additional defects or identify the playback root cause.

Next isolate the rebuilt runtime from the preserved executable, and measure
audio submission cadence and actual startup milestones. Host contention and
test-save/cache differences remain uncontrolled relative to older working
runs. Do not attribute the regression to DSP execution: experimental execution
was not enabled in either test.

Compare the same gameplay build and isolated saves with USB disabled, using
equivalent startup milestones rather than duration alone. If failure persists,
investigate build/runtime, save/cache and host-load differences before blaming
USB. Independently test interrupt acknowledgement tracking before replacing its
guard. Do not raise its threshold or suppress interrupts merely to obtain a menu.

Remaining input gaps include actual host-connect/disconnect handling, endpoint
report validation, ISR coordination and title-observed navigation. New Game,
exploration, combat, transitions, save and load remain unverified.
