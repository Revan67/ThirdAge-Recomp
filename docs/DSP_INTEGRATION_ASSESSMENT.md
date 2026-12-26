# DSP replacement integration assessment — 2026-10-12

See the [December 26 command-service scope](DSP_EXECUTION_PLAN.md#gameplay-build-scope-december-26-2026)
for the live subset in the scripted builds. The assessment below predates it.

## Scope note — 2026-11-02

This dated assessment describes the original-DSP lane, not a mandatory path to
native-game completion. Consult the [active playability roadmap](PLAYABILITY_ROADMAP.md)
before acting on its older next-step recommendations. Native service alternatives
may be assessed for required game-visible semantics. Existing removal/profile
gates remain intact pending explicit review; no replacement is implemented or
validated by this note. Historical evidence and assumptions below are preserved.

## Latest natural-command follow-up

I: [command/sidecar trace](DSP_COMMAND_SIDECAR.md) establishes natural command
and effects parameter operand consumption, local original clear and private
reverse59E2 writeback. Earlier missing-command-edge statements are historical
for the prior cleared-input replay. Live GP/CPU ACK remains unintegrated;4BD0
stops unchanged and49E2 remainsNO-GO. No hardware or real-DSP playback claim.

## Subsequent shadow-input evidence

I: [live input trace](DSP_LIVE_INPUT_TRACE.md) supersedes earlier offline zero-input
claims only for the explicitly selected shadow mode. Two captured frames produce
different nonzero GP-requested DMA copies. No direct instruction-operand reads or
DSP effects output demonstrated. Live bypass and stop on control expansion remain.

## Decision

**STOP further offline control/timing expansion.** No 49E2 implementation is
recommended now. The first missing end-to-end edge is live VP mixbins →
GP-visible sample memory → original GP execution. Advancing a zero-input private
VM to another control does not close that edge. No runtime implementation follows
automatically from this assessment.

**Classification:** I = implementation/test result; P = original-executable
platform evidence limited to guest operations/expectations; M = model assumption;
U = unresolved. None of the DSP models is hardware-validated.

## Concrete signal/control map

All source paths below are relative to `D:\Dev\ThirdAge`; functions/addresses
identify exact evidence. Each row classifies its node AND outgoing edge.

| Node → next node | Classification and evidence | Connection / limits |
| --- | --- | --- |
| Game audio producer → original linked DirectSound voice setup | U for exact movie/music producer call sites; P for original DSOUND command setup at 21E8A4/21E8AC and audio allocation/setup at 223122 onward (`docs/AUDIO_OWNERSHIP_AUDIT.md`) | Full game-decoder-to-voice call chain not recovered in this assessment; do not substitute another game's path. |
| Guest voice state/payload → VP decoding | I: `vendor/xboxrecomp/src/apu/apu_vp.c`, `voice_word`, `voice_get_samples`, `get_data_ptr`, `voice_process` | Voice table at VPVADDR + handle*NV_PAVS_SIZE uses explicit voice_memory bank. SSL descriptors at VPSSLADDR + page*8 select stream segments; nonstream data uses VPSGEADDR. PCM/ADPCM decoding, resampling, envelopes/gain contribute floats. Payload/SSL domains retain separate backing limitations. |
| VP decoding → host float mixbins | I: `apu_vp.c:1152`, `mcpx_apu_vp_frame`; `apu_core.c::se_frame` | Local float[32][32] initialized per subframe, voice routing accumulates bins. Live monitor nonzero evidence below supports active VP-derived output, not every individual bin or original numerical fidelity. |
| Host float mixbins → GP-visible memory | I: source-demonstrated missing edge; `apu_dsp.c::mcpx_apu_dsp_frame` | Stub uses floats for monitor mixdown; does not publish them into `d->gp.dsp->core.mixbuffer` or an executing DspExec. Host aperture X:C00 / offset 5000 and interpreter X:1400 aliases exist separately; alias support alone is not data publication. Float→24-bit conversion, bin layout, publication and ownership are unverified. |
| GP-visible memory → original GP execution | I: live path absent; `apu_dsp.c`, `dsp_exec.c`, `tests/dsp_interpreter/program_probe.c` | Live states allocated and PRAM loaded; frame callback runs no interpreter. Optional bootstrap probe runs private PRAM-only copy and discards it. Offline experiment is another private VM, not live state. |
| Original GP → six output scratch rings | P: GP P:9E..CB, P:44..46; I/M: opt-in replay increment 31 | Six 32-word 59D2 requests from 1400/1440/1420/1480/14A0/1460 to rings 8000..AFFF. Offline copies/writeback verify only under explicit timing/bit models, with zero source samples. No live DSP-derived output. |
| GP scratch output → EP scratch input | U: required physical backing/handoff not proven | GP/EP have different SG tables. Equal logical offsets do not establish shared physical pages. Six GP rings are not automatically the EP input. EP code requests scratch reads through command helpers; matching producers/consumers and coherent frame lifetime still need tracing. |
| EP input → processing → FIFO0 | P: original EP P:324..439, P:1D3/P:2B1/P:2E1; I: `apu_dsp_fifo_transfer.h` | Five 256-word scratch requests into X:000/100/200/300/400; recovered stereo output control 400603/count 1001 reads X:400/500, 256 stereo frames. Synthetic FIFO transport exists; original EP execution still faults at CA and has no live input/output binding. |
| EP FIFO → host PCM monitor | U/I: no live consumer; `apu_dsp_fifo_transfer.h`, `apu_core.c::mcpx_apu_monitor_frame` | Diagnostic FIFO ring storage/pointers are caller-bound only. Current host monitor receives bypass PCM, NOT FIFO output. FIFO readiness, consumption, pacing and reset/interrupt coordination unintegrated. |
| Host PCM monitor → XAudio2 → audible output | I: `apu_core.c::mcpx_apu_monitor_frame`, `apu_xaudio2.c::xa2_submit_samples` | Eight 32-sample slices form 256 stereo frames, accumulated to backend buffer size (observed 1024), 48kHz signed 16-bit; SubmitSourceBuffer accepted. Historical user listening confirms preserved path, not DSP replacement. No fresh listening/A/V comparison this assessment. |

### Current connected path versus target

```text
Current: guest voices/payload → VP floats → DSP-stub mixdown → monitor → XAudio2
                                      └─ forced guest command clear
Target:  VP floats → GP-visible words → original GP → shared transport → EP
                         GP command DMA writeback → CPU poll (separate branch)
         EP → FIFO → monitor/backend → audible output
```

I: these are implementation/dependency maps, not a hardware block diagram.
The CPU ACK is a control branch; it is not intrinsically an EP→CPU→audio serial
stage. No genuine GP/EP result currently contributes to the proven audible path.

## CPU → GP input and zero-transfer explanation

**I, source-confirmed:** `DspExec` is calloc-initialized. `program_probe.c` imports
only 2048 PRAM words initially. Scratch captures are bound to private DMA backing,
not loaded as live mixbuffers. No VP frame is supplied. GP mixbuffer sources
therefore remain zero in the observed six-copy replay. The replay's explicit
comparisons verify zeros in source and destination. This is a disconnected
offline producer, not evidence that movie/menu audio is silent or that output
should be zero on Xbox.

**I/U:** Live host mixbins exist and are consumed by bypass. No source path in
the reviewed frame pipeline publishes them to GP storage. Live GP nonzero input
has NOT been demonstrated. Exact upstream game decoder/callers and all physical
sample banks remain incomplete; current logs do not identify raw sample buffers.

## GP → CPU acknowledgement (independent of audible output)

**P, original code evidence:** CPU 21E8A4 selects shared command offset 810;
21E8AC publishes command 3; 21E8AE waits for zero. Original GP descriptor X:6
reads six words at scratch 800 into X:0..5. P:5C calls that transfer, then tests
X:4. Command bits select program/resource DMA work at P:68..94. P:96..98 clears
X:4; P:99..9B submits reverse descriptor X:18 to copy the command block back.
Local X:4=0 alone is NOT CPU-visible completion. Evidence: private Ghidra
`dump/analysis/dsp-ghidra-gp-command.txt`, audit's recovered acknowledgement section.

**I, preserved substitute:** `src/main.c` defaults RECOMP_APU_DSP_ACK to
804D0810. `apu_dsp.c::dsp_ack_frame` clears any nonzero configured guest dword
once per APU frame, without checking resource DMA, GP execution or result.
Observed commands 3 and 2 are cleared. Do not infer command-2's full original
semantics from the command-3 static analysis.

**U, removal gate:** Need original command consumption, requested program/data
copies, original P:96 clear, reverse 59E2 DMA to the SAME CPU-observed backing,
and evidence the CPU poll resumes due to that write (not forced ACK). Current
captures already have X:4's shared command zero because preserved ACK ran;
replaying those cannot establish authentic command handling. Requires observing
publication before the compatibility clear or an isolated owned command capture,
not injecting a success command or removing the baseline workaround now.

## GP → EP and 49E2

**P:** GP P:12..1D builds X:1E using output helper then replaces its control with
49E2; count 280 hex, source unified 1560, scratch offset B000. P:48..4A requests
it AFTER P:37 effects call and P:44 six-ring list. Current offline experiment
stops at this descriptor: `401E 49E2 280 1560 B000 0 B000`.

**I:** Under existing descriptor field interpretation it is format-2 linear
output, 640 DSP words / 2560 bytes, requested extent B000..B9FF. These fields
and placement suggest a further output block; its consumer and hardware effects
are U, not proven EP handoff. Current frozen backing ends at AFFF. 49E2 is
rejected, NOT automatically accepted as the supported circular 4BD2 profile.

**Decision:** Implementing it would only enable another private output request.
It does not supply VP input, bind live GP/EP state, resolve EP CA, consume FIFO,
or establish early command ACK. Original command handling at P:5C..9B precedes
49E2, so it is not shown necessary to prove the first authentic command clear.
Map its consumer/backing later; do not approximate it now.

## Bounded live observation

**OBSERVED / I, not hardware validation:** Existing Release executable, SHA256
`1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09`.
No rebuild or source instrumentation. Existing RECOMP_AUDIO_TRACE enabled for
one sampler-owned run, environment restored afterward. Private artifacts:
`dump/analysis/dsp-integration-assessment-20261012.{json,err.log,out.log}`.
Queue reaches 15/15 at 38.421s, UI 4020ms; process stops at 46.450s without
relaunch. Logs explicitly report GP/EP bootstrap loaded but execution/reset
unimplemented. Forced ACK messages include command 3 and command 2.

Voice samples show six active voices, no software mixer voices. For example
err.log line 651: guest_peak=13152, output_peak=13152, mixer_voices=0, submitted=1;
line 1101: guest_peak=12733, output_peak=14219, submitted=1. Peaks are measured
after bypass at monitor/backend, not inside GP. These support live nonzero
VP-path delivery to XAudio2, NOT real GP reads/EP processing or fresh listening.
CPU IRQ/voice-table/pacing fixes are preserved. Device submission success is not
proof of speaker output or synchronization. Raw per-bin capture was not added.

Source snapshot SHA256 (current source reviewed separately from existing binary):
apu_dsp.c `A22F980EB7EBC580C5A1F0335D820780CA86B9A9A06866BF5230A0701A104D1E`;
apu_vp.c `1FD43FB11C68E7B07288FB7EAE5731A9A2E73ED24562978A162A2D26A7936643`;
apu_core.c `CBC9135205AAA260D63BFD263234C9733E7185A254C0E77F62FBC0697E821523`.
No claim of an exact rebuild from all current dirty sources.

## Minimum replacement gates and recommended next target

**Recommendation, not implemented:** Capture ONE nonzero VP frame at the boundary
between VP and stub under the existing APU lock, including bin identity/frame
sequence and exact samples. Verify float→DSP24 conversion/bin mapping separately,
then expose that frame to a shadow GP VM, preserving the bypass and forced ACK.
Trace original reads of the same words and compare resulting ring bytes to
those words. This addresses the demonstrated missing producer edge; no new
register profile is required merely to establish input publication/read evidence.
Any frame stimulus remains explicitly modeled until verified.

**U / ACK removal gate:** Separate original pending-command capture and reverse
writeback provenance; do not count a compatibility-cleared header as success.
**U / passthrough removal gate:** persistent GP/EP state, verified shared backing,
real frame/interrupt coordination, original EP progress past CA, actual FIFO
production/consumption, sustained DSP-derived host samples, then listening/A/V
and representative workload checks. Incorrect audio can establish a connection;
zero transfers and source-code wiring alone cannot justify removal.

**M retained:** counter, halt/frame, clear-bit controls and seven descriptor
cycles plus one cycle/payload word remain hypothetical. **I retained:** synthetic
success and bounded offline progress. **U retained:** hardware timing, useful
GP audio, authentic CPU completion, live GP→EP and DSP-derived audible output.
No controls expanded, compatibility removed, generated probes added, commits or
pushes performed in this assessment. Further offline approximation: NO-GO until
a demonstrated end-to-end dependency justifies it.

## Existing PCM handoff audit

The live runtime calls VP and the compatibility DSP mixdown once per
32-sample slice. The latter overwrites the matching monitor slice using
bins 0/1, or parity-summed bins when the optional mixdown is enabled.
The monitor assembles eight slices into 256 stereo frames and appends
them to its existing backend batching buffer. Its guest-ready flag
currently means the compatibility path ran, not that a DSP FIFO committed
PCM. When muted, it explicitly zeroes the monitor buffer before batching.

The isolated FIFO16 transport publishes its ring cursor after copying the
entire transfer; it has no consumer or producer sequence number. A ring
cursor alone cannot distinguish a full wrap from no progress. For the
observed EP FIFO0 descriptor the 256 stereo frames are exactly one
existing monitor block. The scoped output boundary to evaluate is one
validated block per completed producer event, with reset invalidating
pending producer events. Preserve monitor/backend batching and measure
producer counts, consumption counts and sample data before changing
live routing. This is an integration recommendation, not established
hardware scheduling.

The existing Release gain differential passed 66,897 checks using the
captured effects program and bootstrap opcode. It compares one native
gain node to original-instruction execution on synthetic X memory only.
It gives no evidence of effect graph coverage, sustained live PCM or
audio/video timing. No runtime changes or game run accompanied this audit.

### EP fault and FIFO regression scope

The existing Release program probe with the approved single-frame
profile reproduced EP P:2F3 / FFFFCA=0 rejection at 62 completed
instructions, 340 modeled cycles and zero DMA serviced. The direct
disassembly places the CA write before D5/D4 configuration and D7
initialization. The fault happens before this execution can exercise
the downstream stereo FIFO descriptor.

The Release DSP-memory regression passed. Its 400603 / 1001 case
inserts synthetic X:400 and X:500 samples and deliberately writes a
1,024-byte block into a 34-byte ring. It checks the wrapped final image
and cursor, including unchanged bytes/cursor after rejected writes.
That establishes overwrite transport through repeated wraps. It cannot
establish retention of an entire frame for a consumer. A live producer
acceptance test needs room for the whole frame and must check exact
sample order, available bytes, reset, and overrun handling separately.

### Relocated GP B000 backing

All seven retained New Game captures with stable metadata agree:
GP entry 11 is 01704000/00000000, and its B000..B9FF request
resolves wholly and uniquely to allocation record 11
(VA 81704000, PA 01704000, size 1000). It is separate from
the command scratch allocation (record 12), table (record 13)
and appended effects pool. Original 22338E passes the address
of record 11 (225418) and count 1 to 21E95C, the GP append
wrapper. This corroborates the observed mapping. The old
joined fixture omits this page because it had no captured bytes
for it, not because the game left the descriptor unmapped.

The captures contain the GP table only. They carry allocation
records selected by the EP initializer, but do not read the EP
table entries or show an EP transfer consuming this page.
The next capture should read both active tables and correlate
the EP descriptor source with record 11 before claiming a shared
handoff. No 49E2 behavior was added.

### Record 11 has a guest voice consumer

Separate from any EP use, original 221D13 constructs a voice
sample pointer from record 11's VA plus (descriptor+D4 - 11)
times the size returned by 21F6A3. It passes that pointer and
size to 21D843 and reaches voice setup 221609. Caller 221E29
selects this route for descriptor flag mask 00180000 after its
earlier exclusions. The previous voice audit independently
identified the record 11 physical field in the VP slot 7FF
publication. Taken together with the captured GP SGE and the
executed 49E2 descriptor, record 11 is a GP output destination
with a statically identified CPU/VP consumer path. This does
not prove that those voices consumed a completed transfer in
the captured workload. Direct GP-to-EP consumption of this
same page remains open. Future traces should observe record 11
on the VP route as well as checking the EP table.

The special voice setup selects SGE 7FF explicitly. At 221DF03 the
guest copies the selected descriptor's +14 value to voice descriptor
+D4. The 221D13 path computes stride by calling 21F6A3 with 32 samples.
The common branch returns 32 times the format object's +14 field.
Format tag 0069 instead shifts the sample count right by six before
multiplication, so this call yields zero on that branch. This proves
the arithmetic, not the format tag that a record-11 voice uses at
runtime. At 221629, 221609 takes the low 12 bits of the assigned
buffer VA and combines them with SGE 7FF as the hardware base field.
The useful dynamic markers are the selected format tag, the original
voice index at descriptor+D4, the computed stride and VA at 221D53,
and the 7FF base after 221663. That combination can establish the
actual sample width and whether the voice addresses touch the
B000..B9FF output extent.

The retail XBE's format template at 2247A8 begins with little-endian
WAVEFORMATEX fields tag 1, channels 1, sample rate 48000, average bytes
per second 192000, block alignment 4, bits per sample 24, extra size 0.
Original 21DECE selects this address for flags & 182000, which includes
the 180000 record-11 branch. This establishes the format supplied at
construction. The GP descriptor source is X:1560 = X:1400 + 11*32,
and count 280 hex = 20*32. Under the already used bin-major 32-sample
interpretation, its source covers bins 11..30. With four bytes per
sample the 128-byte stride for a 32-sample voice corresponds to its
buffer offset formula (voice index minus 11) times stride, and twenty
such slices occupy exactly B000..B9FF. This correspondence supports
GP-to-VP feedback. A live trace still needs to confirm active voice
indices, the resulting format state and byte interpretation, and
whether the voices fetch after a completed transfer. It supplies no
new definition of 49E2 or EP involvement.

### VP feedback packing audit

Under the existing descriptor field interpretation, 49E2 selects
format 2. The isolated format-2 encoder stores a 24-bit word in
bytes 1..3 and zero in byte 0. The current VP S24 branch instead
loads a dword and normalizes its low 24 bits. For example, input
7FFFFF would encode as bytes 00 FF FF 7F, and the S24 branch would
interpret the low three bytes as signed FFFF00 (-256). The S32
branch instead normalizes the entire left-aligned dword. This is a
conditional implementation mismatch: the actual container/sample
bits of the record-11 voice still need observation. A 24-bit guest
format template alone is insufficient to pick a runtime decode branch.

The S24 and S32 branches both call ldl_le_phys, which reads the low
RAM view. The ordinary signed-16 candidate's VA-proven backing
selection is specific to that branch, and record 11 is a separate
contiguous allocation. A live feedback test should record slot
7FF, its backing and the active sample/container bits, then compare
raw four-byte GP output to VP input and decoded sample. Do not
globally change S24 packing or assume 49E2 support from this audit.

A bounded muted gameplay build with both VP feedback probes compiled in
recorded A input and a second GP/EP bootstrap. Neither the special
buffer setup at 221D32 nor the slot 7FF base publication at 221663
logged an event during the 75-second window. The launcher stopped
its process at the deadline. The build retained the ordinary voice
backing fix and the generated source was restored after linking.
This negative trace covers the stalled native route only. It cannot
establish whether the voices are created after original command-3
completion. The next meaningful dynamic comparison is on a reference
route that gets past that boundary.

A 240-second xemu software-FPU reference run observed startup and
relocated command-3 completion. The user saw the intro video running.
Neither 221D32 nor 221629 was reached in the captured interval. Thus
completion and the reported movie can occur without an observed special
record-11 voice setup on this route. In-engine progression and matching
audio during the remainder of this particular run were not independently
verified. This reduces the priority of the feedback voice probes for
the New Game gate. Their use on other workloads and the EP consumer
remain open. The owned emulator stopped at the bounded limit.

### Command-2 sequencing and 49E2 — December 3, 2026

**VERIFIED / IMPLEMENTATION / TEST RESULT:** The native and xemu command-2
payloads both complete in a fresh diagnostic bootstrap frame, with the
effects program preloaded. Original DMA nodes 6, C and 18 execute in order
(59E0, 59E0, 59E2), copy all 132 words to X:B2..135, and write back the
cleared header at P:121 after 6,449 instructions. In the separate continuous
replay, publication of native command 2 at the P:171 command-3 handoff leaves
it pending across the first 45 effects descriptors. The original stream
reaches P:12B and faults at 49E2 before revisiting the command slot. These
results establish a sequencing dependency in the replay, with the existing
offline timing and frame assumptions.

**COMPARATIVE IMPLEMENTATION NOTE:** xemu's non-interleaved outbound
four-byte DMA branch writes the DSP word directly for format 2, despite the
format's debug label. Our existing experimental format-2 transport left-aligns
24-bit words. The source implementations give different byte predictions for
nonzero samples. The mapped B000 page establishes where to observe, not what
packing hardware uses. A reference trace with nonzero source words and the
corresponding post-DMA B000 bytes is the discriminating measurement. Keep
49E2 rejected under the current profiles.

**Reference capture feasibility:** The installed xemu binary matches the
previously traced SHA-256 (7DA53793 prefix) and exposes no host symbols to
llvm-nm. The existing GDB sidecar stops the Xbox CPU and samples guest
addresses. It does not stop the host DSP at the boundary of a particular
DMA. Upstream trace events expose DSP instruction PCs and peripheral
register activity, but no matched source and destination payload event.

A private instrumented xemu build should sample the exact X:1E descriptor
tuple before its non-interleaved copy, save the 640 original source words,
then read back the same 2,560 scratch bytes immediately after the scratch
write callback returns. Bound output to the first matching transfer with
at least one word that distinguishes the two encodings, retaining the
frame and descriptor identity. A guest breakpoint snapshot or all-zero
copy cannot distinguish packing. The available Debian WSL toolchain has
Git, GCC, Ninja and pkg-config, but Meson was not found on PATH. No
emulator was launched and no 49E2 acceptance was changed.

**Verified debugger address derivation, December 4, 2026:** In the pinned
xemu v0.8.136 Windows debug PE (EF80E4A9 prefix, matching PDB GUID
63B9B2BA-C0D6-4BBB-BBD6-91C6F5376E6F age 1), the debugger stop belongs at
image RVA 3B1539, immediately after the scatter-gather memcpy. Require the
GP caller at 3B1624 and the outbound linear DMA return at 4D9ED5, then
verify the descriptor tuple. The DMA frame's RBP+10 holds the DMA-state
pointer. Its first field is the DSP core pointer. The actual
dsp56k_read_memory disassembly and PDB agree that X:1400..17FF maps to
core+12190, so X:1560 begins at core+12710. Read all 0xA00 bytes there
separately from the copy's staging buffer. The latter can confirm memcpy,
but cannot independently establish the source-word encoding.

`research/compare_xemu_49e2_capture.py` compares the raw words with the
post-copy bytes as two independent inputs. Direct, left-aligned, zero-only,
mixed, malformed-length and out-of-range synthetic cases passed.
No xemu or game run was needed, and no 49E2 behavior was enabled.

### Private instrumented xemu build — December 7, 2026

The official v0.8.136 source archive (SHA-256 92A09305 prefix) built
successfully with two jobs in the disposable ThirdAge-Xemu WSL distribution.
The Windows build and existing Debian distributions were not modified.
The source hook reads GP words and immediately samples scratch after the
original write callback. It logs at most one nonzero full match.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The first bounded WSLg run used
llvmpipe and reported a PipeWire configuration error. The user reported a
black screen or no visible window. The X11/D3D12/PulseAudio retry logged
the Radeon RX 9070 XT through WSLg, and the user heard intro audio, but
the window remained minimized. Neither run emitted a complete trace.
Both owned runs stopped at their bounds.

The incremental build (binary SHA-256 7C19780F prefix) adds one bounded
descriptor-hit marker before filtering out zero-only transfers. This
distinguishes a tuple mismatch or unreached path from a matching transfer
with no discriminating samples. The marker build has compiled and linked;
its live result is pending. The offline log comparator accepted a complete
synthetic trace and rejected incomplete, reordered and duplicate data.
No 49E2 change was made to the recomp.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** The Wayland/D3D12 configuration
with a 640x480 window restored visibility, and the instrumented xemu build
logged an exact 49E2 tuple hit. A second bounded run with keyboard explicitly
bound to port 1 (capture.kc7IJ78I) registered the user's New Game input
and the user observed Eregion loading and the cinematic. The trace again
logged at least one exact descriptor match and no nonzero exact-match
capture through process shutdown. The hook logs only the first hit, so
it does not establish how often the descriptor ran or whether it ran
during a particular guest milestone. This is xemu evidence only; sample
packing and hardware semantics remain undetermined.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** In bounded xemu run
capture.yCcyczqn (instrumented binary SHA-256 CF87D2C7 prefix), the exact
49E2 tuple processed at least 8,192 zero-only source transfers. The hook
read back 35 destinations (first three, then every 256 through 8,192).
Every sampled 2,560-byte destination was all zero. The readback buffer
started at A5 bytes, so a missing read would not appear as a clean zero
destination. No nonzero match was captured before shutdown. This run has
no synchronized New Game or cinematic timestamp. The previous run
established cinematic progression separately. These are xemu observations,
not proof of hardware timing or the encoding of nonzero words. The existing
recomp 49E2 NO-GO remains in place.

**VERIFIED / IMPLEMENTATION / TEST RESULT:** The authorized offline
zero-only 49E2 fixture accepts only GP X:1E with all seven descriptor words
matching the observed tuple. It keeps the existing descriptor timeline,
checks all 640 DSP words at service time, and performs a real SG copy to
the private page before reporting end-of-list. On the joined Release
replay, the first effects frame reached P:650, then 49E2 replaced exactly
2,560 sentinel bytes with zeros at P:121. The rest of the page was intact.
The VM advanced to the next frame wait at P:2B with the captured command 2
still pending. The existing profile supplies one frame event.

A separate replay injected one nonzero DSP word and verified rejection
with the destination sentinel bytes and pending command unchanged. With
the opt-in disabled, the original 49E2 rejection remained at P:12B. No
second frame event was delivered, no packing rule was selected for nonzero
samples, and no live runtime or playback behavior was changed.

**VERIFIED / IMPLEMENTATION / TEST RESULT:** The explicitly authorized
`--zero-49e2-second-frame` joined replay supplies one additional modeled
frame at P:2B after the exact zero-only 49E2 scratch transfer completed.
The same GP VM then processes the captured native command-2 request:
nodes 6 / C / 18 with controls 59E0 / 59E0 / 59E2, all 132 decoded words
at X:B2..135, and the original reverse-DMA header clear at P:121.
Completion occurred after 22,403 instructions and two modeled frame
events. The one-event control still leaves command 2 pending and the
nonzero injection still rejects before modifying destination. The replay
stops at private writeback, before executing the second effects frame.
Live frame delivery, live command-2 writeback, cinematic entry in the
recomp and audible playback remain untested by this increment.
