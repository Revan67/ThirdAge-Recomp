# DSP replacement integration assessment — 2026-10-12

## Current scope note — 2026-11-02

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
