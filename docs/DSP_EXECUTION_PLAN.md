# DSP replacement: inventory and first increment

## Gameplay build scope, December 26, 2026

The [scripted builds](../BUILD.md#what-the-script-uses) enable a guarded
relocated command 3 and up to three command-2 updates. The exact, zero-only
49E2 restriction remains. The muted Wraith replay did not evaluate sample
output, listening quality or synchronization. No additional DSP controls
or changes to the playback removal criteria are part of this checkpoint.

## Scope realignment — 2026-11-02

The [native playability roadmap](PLAYABILITY_ROADMAP.md) controls project
priorities under GAME_RECOMP_PROFILE v1.2. This document retains the original-DSP
research/replacement lane and its historical evidence; complete GP/EP hardware
reproduction is not the game-delivery objective. Native command/resource/audio
services may be assessed as alternatives against required behavior, including
effects, completion, errors, ownership, pacing and reset ordering. They are not
authorized to report unconditional success or skip work.

Existing ACK/passthrough removal gates and profile NO-GOs remain unchanged.
Original DSP-caused completion/FIFO output is proof required for claims about
that lane, not automatic native-game acceptance criteria. A native replacement
needs an explicit reviewed alternative contract before any gate is superseded.
No runtime/worker/build/test action follows from this scope update. Hardware
timing and unrelated peripherals are deferred unless tied to a playable-route
risk. The latest New Game evidence is in [transition notes](NEW_GAME_TRANSITION.md).

## Thirty-third increment: natural command/effects input and sidecar (2026-10-12)

I: natural pre-ACK command3 reaches original P60/66/84 operand reads and both
command paths; captured resource parameters are directly read by loaded original
effects code. Original X4 clear and reverse59E2 clear the private cloned backing,
NOT live CPU memory. Stops unchanged at4BD0, P64E;49E2 remainsNO-GO. No new
models or compatibility removals. Eight worker tests and11 native tests pass;
manual-only offline worker validated with deterministic replays and kill-on-close.
See [command/sidecar evidence](DSP_COMMAND_SIDECAR.md) for provenance and limits.
GO for authentic shadow edge; next phase requires separate direction.

## Thirty-second increment: live VP shadow input (2026-10-12)

I: two natural live VP frames produce different nonzero GP-requested DMA ring
copies in a private VM. Direct instruction-operand reads remain zero. Existing
profiles reused unchanged after explicit user confirmation; no 49E2/EP CA
acceptance. Preserved playback executable restored. See
[live input trace](DSP_LIVE_INPUT_TRACE.md) for provenance, reproduction and
limited transport-level GO. Earlier zero-input findings describe the prior mode.

Ghidra DSP tracing and pinned external analysis references are recorded in
[`DSP_REGISTER_RESEARCH.md`](DSP_REGISTER_RESEARCH.md). Independent decoding
confirms the inspected GP threshold comparison returns to the same loop on both
outcomes; it is not a demonstrated startup/pacing gate in that region.

## Thirty-first increment: authorized exact GP 59D2 experiment (2026-10-12)

**Subsequent decision gate (2026-10-12): STOP approximation expansion.**
See [DSP_INTEGRATION_ASSESSMENT.md](DSP_INTEGRATION_ASSESSMENT.md) for the live
signal/control map and preserved-runtime observation. Live VP floats bypass
GP/EP and go to the monitor; offline VM imports no live mixbuffers. 49E2 is
mapped as a dependency, not an approved implementation target. Next recommendation
is a nonzero VP-frame capture/shadow-input boundary, not another unknown control.
No runtime change follows automatically from the assessment.

Source SHA256: descriptor header
`3FD838F986C0588423704CFB06782F29C706D0DC6441C18D7354542FB07DDAB0`;
gp_59d2_test.c `B722AFB54BFF77FB737EF809B0B6BC24274E330B8A51EDA98BC98EB7F2E3F8D8`.

**EXPERIMENT / MODEL ASSUMPTION:** User separately approved GP-only exact 59D2
behaving like accepted 5BD2, ignoring the unresolved bit-9 difference. Separate
`experimental_gp_59d2` flag and `gp-59d2-experiment-v1` CLI selection; existing
decoder wrappers/defaults/linear-only mode do NOT enable it. Requires GP bootstrap,
16KiB captured low scratch and 12KiB captured rings (six arguments). Includes
previously authorized counter/halt/single-frame/linear-bit9/timeline assumptions,
unchanged rates. This is NOT recovered hardware behavior or live DSP integration.

**IMPLEMENTATION / TEST RESULT:** GP 59D2 uses actual format-6 circular transport,
preflight, wrapping and offset writeback; EOL only after actual successful copy.
EP, 59D0, 59D3, 59D6, 49E2 and unknowns remain rejected. 3,779 synthetic checks
cover enable/disable, GP/EP, missing write permission, cross-page/multiple-wrap
copies, unchanged failure payload/offset/next, no status-read completion and
default-profile rejection. All nine CTest targets pass Debug/Release.

**OBSERVED / original offline replay, NOT hardware:** Both builds complete the
six-node list using paired `dsp-ring-owned-20261012-{scratch,rings}-03.bin`.
All six 32-word ring byte comparisons match original GP source words, and offsets
become 80 hex. Source words are all ZERO because VP/frame production is unbound;
these are not proven audible samples. Six-node EOL at 6,443 instructions /
13,442 modeled cycles. Total seven serviced transfers including initial header.
Next stops explicitly at 6,463 / 13,542, next PC P:12B, exit 5, next=1E,
status=400. Original descriptor:
`00401E 0049E2 000280 001560 00B000 000000 00B000`.
No forced ACK, ignored fault, extra frame event or fallback.

**UNRESOLVED:** 49E2 linear format-2 control (bit 9 clear) is outside current
authorization/profile; requested scratch B000 onward is also uncaptured/unmapped.
Original startup constructs this at P:12..1D and requests it at P:48..4A.
Next step is original-code/backing analysis, not automatic profile relaxation.
Strict timeline still rejects 59D2 at 6,397 / 13,168; EP still rejects CA at
62 / 340. Hardware meaning/timing, live coherence/events/FIFO, original CPU
completion and real DSP audible output remain unverified. Preserved game binary
unchanged; no live/listening/A/V test in this increment. No commit/push.

## Thirtieth increment: authorized DMA timeline experiment (2026-10-12)

### Frozen sparse backing foundation (2026-10-12)

**IMPLEMENTED / synthetic and offline validation, NOT hardware:**
`tests/dsp_interpreter/frozen_scratch.h` creates private copies of exact-sized
16KiB low scratch and 12KiB captured ring extents. Synthetic SG remapping binds
0000..3FFF and 8000..AFFF only; 4000..7FFF and B000 onward remain unmapped.
The table is read-only, payload copies writable, input buffers/files unchanged.
This is isolated ownership for frozen replay, not actual MCPX physical addresses
or a live allocation lease. Paired captures are non-atomic, not coherent frames.

Optional sixth argument to `dsp_program_probe <GP capture> gp
dma-timeline-experiment-v1 <16KiB scratch> <12KiB rings>` selects this fixture.
Existing five-argument replay retains prior backing. No decoder/control profile
expanded. Using `dsp-ring-owned-20261012-{scratch,rings}-03.bin`, Debug/Release
both still reject 59D2 at 6,397 instructions / 13,168 modeled cycles, next PC
P:12B, exit 5. This confirms no unsupported-control bypass; it does NOT show
original ring transfer or playback. Timing assumptions from increment 30 unchanged.

73,739 asset-free frozen-fixture checks pass each build: every captured/gap byte,
exact-size/null-input validation, page-crossing writes, source-buffer isolation,
table protection, range-end rejection and no partial writes across missing pages.
All eight CTest targets pass Debug/Release. No game launch or fresh listening/A/V
validation in this increment; preserved runtime untouched. Captures stay ignored.
Next: resolve 59D2 semantics or obtain separately scoped approximation approval;
current linear-bit9 authorization does not extend to circular controls.

### Allocation-owned ring capture follow-up (2026-10-12)

**OBSERVED / preserved-runtime external read-only capture, NOT platform proof:**
Private sampler `dump/analysis/dsp_baseline.py --name dsp-ring-owned-20261012
--seconds 55 --effects-capture --ring-capture` reads scratch 8000..AFFF through
GP SG entries and independently unique original allocation spans. Ten successful
12KiB samples across startup have identical SHA256
`F3CC103136423A57975750907EBC1D367E2985AC6338976D4D5A439F50323F4A`,
all-zero payload, and allocation/table metadata equal before/after reads.
SG entries 8..10 are decimal 5177344, 5181440, 5185536. Early pre-init samples
report missing table entries rather than inventing backing. Evidence/records:
`dump/analysis/dsp-ring-owned-20261012.json`; binary captures remain ignored.

Queue completes 15/15 at 38.344s / UI 4040ms; owned process stopped at 46.359s,
no relaunch. Game executable hash unchanged from increment 29. No fresh human
listening or A/V synchronization validation. Non-atomic metadata agreement is
not an ownership lease, coherence guarantee or proof of DSP-produced output.
Captured zero bytes are genuine observations, not permission to zero-fill gaps.
These extents can support a separately validated frozen backing fixture; current
replay still binds only 0000..3FFF and 59D2 remains rejected. Live playback and
all approximation profiles unchanged. No commit/push.

Follow-up original-code audit: 59D2 is the six-node mixbuffer-to-scratch ring
list, bases 8000..A800, each limit 7FF, count 20 hex. Current 16KiB backing
does not cover any of these rings. This is an independent missing foundation,
not permission to invent memory or expand unknown-control acceptance. Bit 9 is
clear in 59D2/59E0/59E2, set in the corresponding 5BD2/5BE0/5BE2 controls;
earlier 'bit-9 path' wording describes an unresolved difference. Details and
provenance in DSP_REGISTER_RESEARCH.md, follow-up circular output construction.

User approved an isolated deterministic transaction timeline. New offline
`dma-timeline-experiment-v1` retains existing counter/halt/single-frame/GP-bit9
assumptions and backing requirements; strict/immediate modes remain available.
Timing ASSUMPTIONS: observe START at an instruction boundary without charging
that instruction; seven modeled DSP cycles fetch a scratch descriptor, then
one cycle per payload word. Atomic actual copy/offset/EOL commit occurs at the
first completed-instruction boundary reaching that duration. Surplus cycles
are discarded at a node boundary. No host delays, PC/branch-dependent timing,
status-read progress or adaptive parameters. Freeze pauses, STOP cancels pending
timeline state, halt has no ticks/wake. Seven-word scratch descriptors only;
FIFO timing is not implemented. Snapshot descriptor is checked for mutation
before commit; serialized private backing only, NOT a live coherence model.

Debug/Release both pass the prior RUNNING and EOL waits: START accepted at
instruction 6,356 / cycle 12,998, descriptor fetched at 6,358 / 13,008, actual
six-word transfer completes at 6,359 / 13,012 (next PC P:121).
The next request starts at 6,395 / 13,158 and rejects original control 59D2
at 6,397 / 13,168, next PC P:12B, exit 5, status 400, serviced=1, next=25.
Descriptor words: `00002C 0059D2 000020 001400 000000 008000 0007FF`.
This is the previously identified unsupported circular bit-9 path, now reached
dynamically. 59D2 was NOT approximated; no CPU ACK or DSP-produced audio proven.

Seven test targets pass both builds, including timeline tests for read neutrality,
freeze, STOP/restart, no zero-tick progress, exact copy/EOL boundary, unsupported
control, missing backing and descriptor mutation failure. No live runtime changes
or new listening/A/V claim. No commit/push. Required next work: recover 59D2
semantics or seek separately scoped approximation permission, not silently extend
the GP 59E0/59E2 authorization. EP CA remains unresolved and rejected.

## Twenty-ninth increment: captured replay exposes service ordering (2026-10-12)

Implemented isolated GP `bit9-backed-experiment-v1` CLI mode requiring an exact
16KiB scratch capture. Four synthetic SG pages map a private mutable copy;
input files remain unchanged. Explicit post-instruction DMA service currently
models zero elapsed DMA cycles, NOT hardware timing or live integration.

Debug/Release agree: service after instruction 6,356, next PC P:11E; X[0..5]
matches captured header `32 4E0 1C60 84 0 0` (hex). Successful six-word copy
publishes EOL, clears RUNNING, advances next to 4006. At 100,000 instructions /
574,862 cycles GP waits at P:11E for D6 RUNNING, before its EOL wait at P:121.
Immediate service therefore misses the original guest's RUNNING observation.
This is a harness scheduling limitation, not evidence of MCPX timing. Original
capture command word is already zero; no command was injected or cleared.

Pinned xemu clears RUNNING after three control reads; inspected, NOT adopted.
RUNNING lifetime/asynchronous device scheduling remains unresolved. No arbitrary
delay, branch-dependent completion, original CPU ACK or DSP audio is demonstrated.
A separately authorized deterministic transaction-timing experiment is proposed.

Six CTest targets pass Debug/Release. Preserved playback reaches queue 15/15
at 38.438 seconds, UI 4040ms; owned process stopped without relaunch. No new
listening or A/V timing confirmation. Game executable unchanged, SHA256
`1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09`.
Probe source SHA256 `FAC879375A2691FBEDFC3C1096F1352F9B973DFFC38FB6103C9D976893374A58`;
private scratch-03 `A1C7F7F853F46524275463ADFB38BF1109D552EB455182012C2BE8EA175C912E`.
Capture is non-atomic; frozen replay proves no live coherence. Strict modes,
EP CA and 59D2 rejection, and live workarounds remain unchanged.

## Twenty-eighth increment: authorized GP bit-9 transport experiment (2026-10-12)

User approved exact GP 59E0/59E2 approximation. Implemented opt-in diagnostic
transport selection only, with actual SG payload copy before EOL. Defaults,
EP, 59D2 and CA remain unchanged/unsupported. 3,743 synthetic approximation
checks, six CTest targets and 277,153 broader DMA checks pass Debug/Release.
No original bootstrap execution under the approximation yet, no live binding
or original command-completion claim. Next is separately selected replay with
captured scratch backing and explicit service boundaries. Assumptions/source
identities: [experiment](DSP_COUNTER_EXPERIMENT.md). No commit/push.

## Twenty-seventh increment: primary DMA script and CA source audit (2026-10-12)

Inspected the original console DMA test script linked by Xbox DSP docs,
JayFoxRox/xbox-tools PR 60, pinned c7be10bd75f81eb327117c66a8c2dd6031b671ff.
It explicitly labels bit 9 unknown; no discriminating result corpus or CA
semantics obtained. DSP56301's CA PCI-status definition belongs to another
peripheral map, not MCPX. No script was executed and no validation changed.
Details: [register research](DSP_REGISTER_RESEARCH.md). Further GP progress
requires hardware evidence or separately authorized opt-in bit-9 approximation;
existing experimental permissions do not automatically authorize that change.

## Twenty-sixth increment: reject mismatched processor bindings (2026-10-12)

Added read-only interpreter processor-identity validation. Diagnostic scratch
service and the FIFO helper now reject a caller GP/EP flag that differs from
the bound VM, before descriptor/payload reads. This closes a preflight hazard
where caller-supplied GP limits could exceed an EP VM's memory. No title-run
occurrence or causal relationship to startup is established. Tests cover both
mismatch directions, unchanged DSP words, no VM fault/instruction execution,
no EOL/service/next advancement. 1,765 effects checks, all five CTest targets,
and 277,153 broader DMA checks pass Debug/Release. No live playback change,
unknown-register relaxation, launch, commit or push.

## Twenty-fifth increment: opt-in format-aware effects transport (2026-10-12)

Diagnostic-only `effects_msb` selection admits exact 4BD0/4BD2 with format-2
conversion. Default strict profile and live playback unchanged. 1,731 effects
transport checks and 277,153 broader memory/DMA checks pass Debug/Release;
all five interpreter CTest targets pass. Multi-wrap/cross-owner transfers,
actual offset writeback, failure rollback and post-copy EOL are tested.
Original bootstrap regressions remain GP waiting P:121/59E0 and EP faulting
P:2F3/CA. No unknown bit-9 acceptance, command ACK or original DSP sample claim.
Evidence/source identities: [ownership audit](AUDIO_OWNERSHIP_AUDIT.md).
No live window, listening check, commit or push.

## Twenty-fourth increment: padded sample-format helpers (2026-10-11)

Public RE examples distinguish format-2 MSB padding from format-6 LSB padding;
reference xemu conflates them. Added isolated exact byte conversions, not
descriptor/controller acceptance. 786,472 format tests pass Debug/Release;
all four registered CTest targets pass. Original effects offset helper also
shows 16-byte alignment and limit+1 wrapping. Data-dependent descriptor fields
are not yet a runtime descriptor capture. Next: format-aware transport tests;
unknown GP bit 9 and EP CA stay separate. Evidence and limitations:
[ownership audit](AUDIO_OWNERSHIP_AUDIT.md). Live playback unchanged, no push.

## Twenty-third increment: effects capture and entry-flow audit (2026-10-11)

One bounded preserved-playback run obtained nine identical 1,248-word effects
program samples via independently allocation-resolved scratch pages. Stopped
owned process at 46.438 seconds, no relaunch. Analysis-only, non-executed
composite at P:171..650 reveals local DMA helpers and controls 4BD0/4BD2;
these are an additional strict-decoder gap (difference from 5BD is bit 12).
No bootstrap helper references were reported in the analyzed effects listing;
indirect/execution coverage remains unproven. No unknown controls accepted,
original DSP execution claim, new listening result, commit or push.
See [capture provenance and exact findings](AUDIO_OWNERSHIP_AUDIT.md).

## Twenty-second increment: independent bit-9 constructor comparison (2026-10-11)

Read-only Ghidra plus entry-aligned interpreter decoding confirms the GP itself
contains 59E0/59E2 variable-count and 5BE0/5BE2 fixed-32-word constructors.
The GP circular 59D2 output also uses 32 words. Processor, direction and count
alone therefore do not establish bit-9 meaning. No analyzed caller was found
for fixed-count helpers; this is incomplete reachability evidence, not proof
of dead code. No DMA validation was relaxed. Private artifacts and exact
entries are recorded in [ownership audit](AUDIO_OWNERSHIP_AUDIT.md).
Next discriminating evidence is a caller/dataflow trace of the bit-9-set
helpers or independently documented controller semantics, not another replay
that ignores the bit. Working playback unchanged; no commit/push.

## Twenty-first increment: offline ownership-map foundation (2026-10-11)

Added a test-only explicit physical ownership map, resolving SG table and
payload ranges independently with access checks and overlap/overflow rejection.
33 synthetic checks pass Debug/Release, including mixed-owner cross-page
transport and no partial write when the second owner denies access. All three
CTest targets pass both builds. Caller-managed lifetime/serialization is still
required; no live backing binding or DMA acceptance changed. Reference xemu
leaves bit 9 explicitly unknown, so 59E0 remains unsupported rather than being
treated as 5BE0. See [ownership evidence](AUDIO_OWNERSHIP_AUDIT.md).
Working playback unchanged; no launch, workaround removal, commit or push.

## Twentieth increment: one explicit offline frame stimulus (2026-10-11)

User approved `single-frame-experiment-v1`, separate from all prior modes.
It asserts C5 bit 1/releases halt exactly once with no elapsed ticks or DMA
service. GP now consumes its frame event, reads B3 once and starts descriptor
6 with control 59E0. It waits at P:121 for real DMA EOL until the 100,000-step
bound (exit 3). EP faults at CA=0/P:2F3 (exit 2). Debug/Release agree;
prior baselines unchanged. 9,869 counter/halt/frame checks and both registered
CTest targets pass both builds. No unknown DMA acceptance, fake EOL/ACK,
automatic cadence, live changes, commit or push. Details/source hashes:
[DSP_COUNTER_EXPERIMENT.md](DSP_COUNTER_EXPERIMENT.md).

## Nineteenth increment: original post-halt dependency audit (2026-10-11)

Original GP JSR P:160 waits on C5 bit 1 and acknowledges it before the first
B3 read. Original EP's steady frame loop has the same bit-1 wait/ack, but its
initial halt resumes directly into unknown CA=0 at P:2F3. This separates halt
release, frame indication and a further peripheral boundary. Current host
reset handling does not implement these execution semantics. No invented
wake, frame bit, CA acceptance, cadence or command completion was added.
See [original-code evidence](DSP_REGISTER_RESEARCH.md). Next implementation
requires a justified frame-event contract and explicit CA investigation;
counter assumptions still lack a run reaching a B3 read. No live launch,
commit or push in this audit.

## Eighteenth increment: separately selected offline halt (2026-10-11)

User authorized modeling halt requests without generating wake/frame events.
`counter-halt-experiment-v1` completes exact C4=1 then parks; exit 4 is not
completion. Original GP parks at P:2B (6,335 instructions / 12,892 cycles), EP
at P:2F3 (62 / 340), identically in Debug/Release. No B3 reads or DMA service.
Strict/counter-only faults remain unchanged. 9,420 asset-free counter/halt
checks and both CTest targets pass in both builds. Live path is untouched;
no workaround removal, audio claim, commit or push. See
[full experimental assumptions and evidence](DSP_COUNTER_EXPERIMENT.md).

## Seventeenth increment: opt-in offline counter experiment (2026-10-11)

The user authorized an explicitly experimental counter approximation, not
forced completion or broader peripheral bypasses. Added an offline-only v1
profile, asset-free tests and bounded peripheral access tracing. Strict mode
retains both B2 faults. Experimental Debug/Release replays advance to GP P:29
after 6,334 instructions and EP P:2F1 after 61; both fault on C4=1. EP has
SEN set and SP=SC=2. Neither replay reads B3 or services DMA, so setup progress
does not establish counter timing or original output correctness.

9,176 counter-model checks pass in both builds alongside 45,217 core and
66,441 planner checks; both CTest targets pass in Debug/Release. Release game
build succeeds with the executable unchanged byte-for-byte. No live launch,
audio/video revalidation, workaround removal, commit or push in this increment.

Full assumptions, exact source/input hashes, reproducible commands, private
evidence and the initial EP C4/CA dependency are recorded in
[DSP_COUNTER_EXPERIMENT.md](DSP_COUNTER_EXPERIMENT.md). No counter assumption
is a hardware fact. Next boundary is actual halt/reset/frame coordination;
unknown C4/CA accesses remain faults, not a continuation mechanism.

## Sixteenth increment: resident stack and actual EP output profile (2026-10-11)

**VERIFIED (isolated implementation and synthetic tests):**

- Interpreter X:C00..FFF and X:1400..17FF mixbuffer aliases are GP-only.
  EP X/Y accesses now enforce the distinct EP bounds instead of exposing GP
  mixbuffer storage. Both GP alias views and all 1,024 words are tested.
- SEN accepts a coherent resident stack (SP=SC, depth at most 14), preserves
  24-bit SP/SSH/SSL, and handles single/double-frame calls and loops. Required
  spill/fill, stack exceptions, inconsistent/nonresident task state and
  unsupported stack forms still fault explicitly. DO/ENDDO, conditional calls
  and operand accesses preflight their stack boundaries before side effects.
  This supersedes the blanket SEN rejection in older increments, NOT the
  incomplete-spill/fill warning. Manufacturer APR20 section 3.3 distinguishes
  reaching SC=14 from another push at SC=14; the latter requires a spill.
  [APR20](https://www.nxp.com/docs/en/application-note/APR20.pdf).
- Diagnostic circular scratch transfers support the narrow 5BD0/5BD2 profile,
  inclusive byte limits, multiple wraps, all-segment preflight and descriptor
  offset writeback before next/EOL publication. Payload-only callers reject
  offset writeback they cannot perform. Original 59D2 remains rejected: bit 9
  is still unknown. Nonzero linear bases and out-of-ring initial offsets remain
  explicit adapter limitations, not claims of hardware illegality.
- Original EP code constructs a FIFO0 descriptor with control 400603, count
  1001 and DSP address 400: 256 stereo frames from X:400/X:500. A new isolated
  16-bit output helper and DMA-controller route interleave these samples,
  truncate to little-endian 16-bit values and commit the caller-bound FIFO
  pointer only after the entire payload transfer succeeds. Five-word FIFO
  nodes, including the last five P-memory words, and mixed FIFO/scratch chains
  are tested. Polls/freeze/STOP do not transfer or publish EOL. Unsupported
  controls, odd sample totals, unbound rings, invalid next nodes and late SG
  failures produce no payload/pointer/next advancement or successful EOL.

The DMA and FIFO helpers remain diagnostic, serialized and caller-bound.
There is no live FIFO consumer, device register binding, instruction scheduler,
physical allocation registry or DSP-to-host audio route. Wiki format/ring
descriptions are primary RE evidence with stated incompleteness, not silicon
equivalence. [DSP RE notes](https://xboxdevwiki.net/DSP).

**VERIFIED:** Final Debug/Release focused suites pass 45,217 core checks,
66,441 isolated stack-planner checks and 277,153 memory/DMA checks each.
Release game builds. Building the unrelated all-target Debug runtime hit
pre-existing /O2 versus /RTC1 flag conflicts; focused DSP targets succeed.
Rebuilt APU monitor/IRQ tests pass 5,455 checks in both configurations.
Existing Release renderer binaries rerun successfully: vertex 1,246,
combiner 1,106 and framebuffer ownership 308 checks; renderer sources unchanged.
Final original offline replay still faults explicitly at B2: GP P:23 after
6,331 instructions / 12,868 modeled cycles; EP P:D after four / 20. Modeled
cycles are not hardware measurements. No counter/frame event was fabricated.

**OBSERVED (preserved path):** A bounded rebuilt-game run reached startup
queue 15/15 at 38.447 seconds, UI 4040 ms, and stopped its owned process at
46.474 seconds without relaunch. Audio trace at 2,150 submission attempts:
zero full rejections, three empty observations, maximum host submission gap
21,980 microseconds. No new empty observation after startup. Private evidence:
`dump/analysis/dsp-final-preserved-20261011.{json,err.log}`. This run used the
final interpreter core before the later isolated FIFO-controller extension;
the Release executable was rebuilt afterward. No fresh human listening,
frame capture or measured audio/video synchronization result is claimed.

**OPEN / removal gates remain closed:** B0..B3 roles/rate/reload/wrap and
halt behavior; original GP DMA bit 9; real C4/C5 frame and interrupt ordering;
external stack spill/fill word order/backing; coherent pool/contiguous backing
and allocation lifetime; remaining AGU/SR/exception/pipeline fidelity; live
FIFO consumption and output pacing. Manufacturer stack diagrams were inspected
visually but do not establish external SSH/SSL order. Expanded register-source
audit is in `DSP_REGISTER_RESEARCH.md`. Forced ACK and GP/EP passthrough remain
unchanged because real original-command execution/output is not yet verified.

## Fifteenth increment: explicit physical bindings (2026-10-11)

Read latest shared Mercenaries reassessment: its twelve independent CMPU cases
now pass Debug/Release after explicit source-pin acceptance. Earlier unrun status
is superseded there; neither project claims silicon reproduction.

Added isolated `apu_dsp_physical_map.h`, included only by synthetic memory tests.
Caller-supplied physical ranges select exact backing and read/write permission.
Requests crossing bindings, overlapping owners (including partial overlap),
32-bit address overflow, invalid bindings and zero-length requests fail closed.
No masking, content-based choice or lookup-order priority is used. This is a
diagnostic mapping foundation, NOT an established MCPX map or live resolver.
Caller still owns range provenance, synchronization, allocation lifetime and
host pointer validity; the helper cannot establish these from numeric ranges.

Added 269 checks covering distinct/same-address banks, reversed ambiguous
binding order, permission/boundary/overflow rejection and unchanged fixture
bytes. Debug/Release memory suites pass 158,654 checks, rebuilding the corrected
CMPU core as a dependency. No real allocation ownership registry, page-lock
implementation, captured-table validation or live DMA mapping was added.
Existing bootstrap resolver, audio/video output and workaround behavior remain
unchanged. No game launched and no new audible/A/V verification claimed.

Next: recover scratch-table and payload allocation extents, then validate
captured descriptors with explicit proven bindings before live integration.

## Fourteenth increment: unsigned CMPU operands (2026-10-11)

Mercenaries' reported Ghidra/toolkit conflict prompted inspection of the
manufacturer manual, not adoption of another project's runtime policy.
DSP56300FM Rev.3 printed 13-49 (PDF index 318) specifies 48-bit unsigned
comparison, ignoring EXP for accumulator operands and left-aligning/zero-filling
24-bit sources. V clears; Z tests result bits 47:0; N/C follow standard rules.
The inherited interpreter instead sign-extended register sources, included the
destination extension, and read accumulator sources through a saturating
24-bit move. The diagnostic core now prepares full unsigned 48-bit operands,
preserves unrelated SR bits and both accumulators, and computes borrow/N and
48-bit zero without storing a subtraction result.

Asset-free synthetic matrix covers both processor configurations, destinations,
all five valid source forms, equality/borrow/high-bit/low-word cases and unequal
extension bytes. Debug/Release pass 35,197 core checks (34,300 added), plus
66,441 isolated planner checks. Two initial fixture encodings were incorrect;
they were corrected before these passing results. Toolkit bank b11's recorded
`cmpu_ext_ignored` case corroborates ignoring EXP, but its complete corpus was
not executed/reproduced here and its manifest was not newly verified.

Offline original bootstrap retains GP 6,331 instructions at P:23 and EP four
at P:D, explicitly faulting on unsupported B2 writes. Those paths do not yet
reach the corrected timing comparison. No game launched, counter fabricated,
or live playback workaround removed. Existing external source hash pins need
explicit reassessment before another project accepts this changed interpreter.

## Thirteenth increment: frame ownership audit and isolation tests (2026-10-11)

Source audit of ThirdAge's own runtime confirms `apu_core.c::se_frame` calls
VP, passthrough DSP, monitor, then increments `ep_frame_div`. The inactive
monitor-only path also increments the divider. Neither is evidence of a DSP
frame event. `apu_dsp.c::mcpx_apu_dsp_frame` performs legacy guest command ACK
and passthrough mixdown, without firmware execution or DSP-local status writes.
`DSPState.interrupts` has no producer/consumer binding in this APU source;
CPU IRQ publication instead uses PAPU ISTS/IEN in `update_irq`. The private
`McpxDspDmaProbe.status` is separate storage, not an alias of either status.

The diagnostic DMA service has no live APU caller. Accordingly there is NO
implemented live frame-event versus DMA ordering to validate yet. APU MMIO and
frame processing use the device lock, but that lock alone establishes neither
DMA ownership nor a coherent instruction-engine snapshot. The bootstrap probe
copies P only into a separate VM and destroys it; it is not the running DSP.

Added original synthetic tests to `tests/dsp_memory/test_main.c`: GP/EP empty
and pending C5 polling is observational; unsupported C4 halt is rejected and
does not raise readiness; selective frame/EOL/error acknowledgments preserve
other bits; repeated frame ACK does not rearm; DMA STOP does not consume a
fixture frame event or service a node. Pending status is explicit test-fixture
assignment, NOT a production event mechanism or evidence of hardware cadence.
Debug and Release each pass 158,385 checks (8,220 added).

Live runtime/output/rendering and ACK/passthrough workarounds are unchanged.
No game window launched or listening/A/V parity claimed. Next: establish actual
MCPX frame-source and halt/wake semantics, plus coherent DMA backing/ordering,
before binding any event producer to execution. Original EP's separately
confirmed elapsed-time failure path is recorded in `DSP_REGISTER_RESEARCH.md`.

## Twelfth increment: EP/SZ storage and resumed verification (2026-10-11)

The execution-approval service is available again. The previously pending
15-frame nonextended stack and undefined-SC tests pass: 958 core checks and
66,441 isolated planner checks in both Debug and Release before EP/SZ changes.
This supersedes the pending-verification notice in the eleventh increment.

EP and SZ now have 24-bit MOVEC storage/readback and diagnostic disassembly
names. Hardware-reset modeling preserves their prior contents, following
DSP56300FM Rev.3 sections 4.3.2 and 5.4.3.3, which state they are not initialized
by hardware reset. Fresh diagnostic allocation is zeroed host policy, NOT a
silicon power-on-value claim. SC/SP still reset independently. SEN remains
explicitly rejected: register storage does not implement stack spill/fill.
VBA remains unsupported and still overlaps the inherited internal LC-save slot.

After replacing EP/SZ rejection tests with positive full-width/reset tests,
897 core checks and 66,441 planner checks pass in Debug and Release. The reduced
core count reflects removed rejection cases, not lost coverage of an intended
unsupported path. 150,165 memory/DMA integration checks pass both builds.
Release game build succeeds. Offline original firmware retains the same B2
faults: GP 6,331 instructions at P:23; EP four at P:D. No fabricated counter,
frame event or completion was needed to establish these diagnostics.

Default playback and its workarounds are unchanged. No game window was launched
in this increment; no fresh audible playback or A/V timing result is claimed.
Next: resolve stack spill/fill backing/order and boundary semantics before
enabling SEN, and continue tracing the MCPX-specific B0-B3 peripheral behavior.

## Eleventh increment: stack counter, frame width and isolated planner (2026-10-11)

The diagnostic instruction core now stores the five-bit SC register and updates
it on stack pushes/pops, including calls, returns and explicit SSH accesses.
Writing SP does not recompute SC. Nonextended SSH/SSL storage now preserves
24-bit halves instead of truncating them to 16 bits. Synthetic tests check
full-width readback, SSL access without a pop, and balanced SC updates.
Manufacturer reference: DSP56300FM Rev.3 sections 5.4.2/5.4.3. Recorded toolkit
stack cases provide corroborating evidence, not a replacement for those rules.

`dsp_stack_plan.h` is an isolated candidate transition planner, not connected
to DSP instruction execution, memory or playback. It plans single/double-frame
operations, logical depth, resident occupancy, ring-slot wrap and EP movement.
A synthetic frame oracle checks LIFO behavior across depths 1..128 and both
operation widths. Invalid states and capacity/address limits fail without
publishing partial plans. These tests demonstrate model consistency, NOT
MCPX spill/fill parity. External SSH/SSL word order, boundary behavior, memory
preflight, task-switch SC writes, exception delivery and cycle timing still
require verification before integration. SEN remains explicitly unsupported.

Debug and Release passed 67,243 combined checks after SC/frame-width changes
(66,441 planner checks and 802 core checks). A subsequent test-only edit splits
those printed totals and adds a 15-frame nonextended stack case plus undefined
SC rejection. Its initial misplaced insertion was corrected by inspection.
**That final test edit has not been built or run:** the execution approval
service returned an account usage-limit error before launching the build.
No new game regression or rebuilt memory/DMA integration result is claimed.
The latest original-bootstrap replay before the frame-width change retained
GP's 6,331-instruction and EP's four-instruction B2 fault points.

Working playback, forced ACKs and GP/EP passthrough are unchanged. Next action
when execution approvals are available: rebuild/run both focused test suites,
then recheck original bootstrap replay before extending stack backing.

## Tenth increment: zero-repeat correction and stack-enable audit (2026-10-11)

The recorded MCPX GP corpus cases `b2/rep_zero` and
`b4/rep_{reg,aa,ea}_zero` show that a zero REP count skips the following
single-word instruction. The inherited core instead ran it 65,536 times.
The diagnostic core now skips it and restores the saved LC. Synthetic tests
cover all four sources, unchanged body/flags for zero count, and exact repeat
counts one through four. This is supported by recorded GP hardware evidence;
EP silicon behavior and full instruction parity have not been reproduced.
Corpus, metadata and result hashes for banks b2/b4 match their manifests after
normalizing the checkout's Windows CRLF line endings back to committed LF.

Original EP startup at P:14/16 initializes EP=BE0 and SZ=20, then at P:17
sets OMR bit 20 (SEN). Stack extension is therefore explicitly requested by
ThirdAge. The inherited OMR write path discarded that bit while reporting
success. OMR operands now retain their full width until validation; unsupported
mode bits fault before changing OMR or carry. Both BSET and long MOVEC paths
are tested. **Stack extension is NOT implemented by this correction.**

809 interpreter checks pass in Debug and Release. Original GP replay still
stops at B2 after 6,331 instructions; EP still stops at B2 after four.
The working playback route has not been switched to diagnostic DSP execution.
150,165 memory/DMA checks also pass in Debug and Release after rebuilding with
the final OMR guard. Release game build succeeds. One bounded regression reaches
startup queue completion at 38.446 seconds, UI 4040 ms; its owned process stops
at 46.480 seconds, eight seconds afterward, without relaunch. This supports
preserved startup progress, not a fresh human listening result or measured A/V
sync. Renderer sources and generated game code were not changed.

Manufacturer-authored DSP56300 Family Manual revision 3.0 is available locally
in ignored `.tools/reference-manuals/DSP56300FM-rev3.pdf` from the Bitsavers
archive. Sections 4.3.2, 5.4.2/5.4.3 and Appendix A.2.5 document EP, SC, SZ,
spill/fill and stack-extension delays. NXP's current Rev.5 download failed
locally; web-indexed manufacturer sections corroborate SEN and register widths.
The private Python environment now has pypdf for research extraction only.
Manual SHA-256: `064a1bdda0ca987e856760f29c83ed9cf2aadb1396d3415accc64c7b76bfec19`.

The newer toolkit's `docs/LIMITATIONS.md` also lists stack extension as
unimplemented. Its instruction goldens remain useful; adopting that core alone
would not implement ThirdAge's requested stack behavior. Required next work:
manual-backed stack state/spill/fill and memory preflight tests, followed by
original-code call-depth tracing, alongside the unresolved MCPX counter map.
No timer value, frame event, command completion or guest gate was fabricated.

## Ninth increment: offline original boot and register audit (2026-10-11)

The offline `dma-probe` option now attaches the candidate DMA controller to a
private copy of the original GP/EP bootstrap. STOP, FREEZE and UNFREEZE have
explicit candidate state transitions, with regression coverage that stopped or
frozen transfers do not copy payload or publish completion. No scratch backing,
frame events, counter values, output or IRQ delivery is injected by this probe.
These candidate command semantics remain unverified against MCPX silicon.

GP executes 6,331 instructions (inherited cycle count 12,868) and faults at
P:23, opcode 07F432, writing X:FFFFB2=FFFFFF. EP executes four instructions
(inherited cycle count 20) and faults at P:D on the same write. These counts
describe offline replay only, not live startup progress or hardware timing.
150,165 memory/DMA checks pass in Debug and Release. The focused Debug target
builds; building all unrelated runtime targets in that test tree encounters
existing /O2 versus /RTC1 option conflicts.

Audit also found zero-width entries in the inherited 56001 register table for
56300 EP, SZ, SC and VBA. MOVEC previously reported success while discarding
their values; ThirdAge initializes EP/SZ later in EP startup. All four MOVEC
forms now fault explicitly for missing register entries before memory/EA side
effects. 715 interpreter checks pass in Debug and Release, including 24 new
cases spanning four missing registers and six instruction directions/forms.
VBA's architectural encoding also conflicts with the inherited internal
LCSAVE slot. Real 56300 control-register, stack and AGU semantics remain work.

The pinned DSP toolkit includes corpus snapshots documented by its author as
captured on real MCPX GP silicon. Provenance, corpus and hash manifests are
available locally; the Rust emulator itself has not been built or treated as
an oracle. These records offer instruction validation without our own console,
but do not establish B0-B3 peripheral or cycle semantics. See register research.

Neither forced ACK nor GP/EP passthrough has been removed. Working playback
has not been changed by this increment; no new listening or A/V sync result
is claimed.

## Eighth increment: interpreter-issued diagnostic DMA (2026-10-11)

`apu_dsp_dma_probe.h` is a test-only peripheral/controller candidate connected
to synthetic interpreter programs, not original firmware or live playback.
Instructions can submit a descriptor through D4 and start via D6. Status reads
are observational: twenty repeated reads leave the pending transfer untouched.
An explicit service operation validates/fetches a descriptor, stages payload,
performs the SG transfer and then advances the chain. Only terminal successful
transfers publish candidate EOL. Failed mappings preserve payload and next
pointer, with no successful EOL. Unknown registers/configurations fail.

150,153 memory/DMA/integration checks pass in Debug and Release; 547 standalone
instruction checks still pass. Tests include GP/EP two-node chains, no premature
EOL, X-memory payloads and DMA-loaded previously-unloaded executable P words.
The controller's status-bit model follows the observed firmware protocol but
is not hardware-verified. Its failure latch, one-node-per-service granularity
and 4096-node diagnostic budget are explicit harness policies, NOT hardware
timing or reset semantics. No original program is attached to these handlers.
Counter, halt/frame scheduling, FIFO, interrupts and guest ownership remain.

Research found [xqemu issue 240](https://github.com/xqemu/xqemu/issues/240),
whose author independently suspects X:`FFFFB3` is a timer and explicitly states
its configuration is unknown. This is corroborating investigative history,
not hardware authority. Do not replace B0/B1/B2 with ignored writes or B3 with
zero/instruction count just to run firmware. Hardware measurements would help
discriminate count direction, enable/reset, frequency, wrap and halt behavior.

## Seventh increment: linked private-copy bootstrap probe (2026-10-11)

The APU now links `xbox_dsp_interpreter`. The default playback path is unchanged.
`RECOMP_APU_DSP_BOOT_PROBE=1` runs a bounded 10,000-instruction private copy of
each successfully loaded bootstrap, reports the first fault or budget exhaustion,
and destroys the diagnostic instance. No accepting peripheral handler, guest
DMA, output, IRQ or command-word access is connected. The return value reports
obtaining a diagnostic, never DSP program success. This is not a real GP/EP
execution replacement and neither forced ACK nor passthrough has been removed.

Release game build succeeds. 150,021 memory/DMA/probe checks pass in Debug and
Release, including a synthetic bootstrap that faults at its peripheral write
with original PRAM and IRQ intact. 547 standalone interpreter checks remain.
The diagnostic core is private and destroyed before leaving the bootstrap call;
all calls are serialized by the existing APU lock. Full register/reset/memory
coherence, DMA scheduling, counter behavior and real output remain unfinished.

Bounded opt-in linked-probe regression completed startup queue at 38.633 seconds,
UI 4040 ms (earlier bootstrap baseline 38.701 seconds, UI 4020 ms). The sampler
stopped its owned process at 46.659 seconds, eight seconds after completion.
GP/EP faults match the offline captures exactly. This supports preserved startup
progress, not exact timing, human listening confirmation or measured AV sync.

## Sixth increment: staged single-descriptor transport (2026-10-11)

`apu_dsp_dma_transfer.h` executes the payload-copy portion of the narrow linear
padded-24-bit descriptor forms against explicit backing. It validates all DSP
destinations first, stages little-endian words, and uses the preflighted SG
transport. Incoming padding is discarded; outgoing padding is zero. Program
writes invalidate the corresponding decode cache entries. Malformed outgoing
DSP values fail rather than silently truncating them.

150,016 memory/DMA checks pass in Debug and Release. Coverage includes GP and
EP, X/Y/P, reordered pages and page crossing, failing later mappings without
partial writes, padding, cache invalidation and unchanged DMA/IRQ state.
Interpreter tests remain 547. This transport is still test-only: no descriptor
chain scheduler, peripheral register implementation, live interpreter binding,
completion/EOL publication, interrupt delivery or output-path switch is claimed.
Caller synchronization and stable backing are explicit contracts, not verified
concurrent guest ownership. No live playback test was needed for an unlinked
test helper; existing audio/video remains unchanged.

Licensing direction received 2026-10-11: the user selected GPL for original
project code. Root code is GPL-2.0-or-later; existing third-party MIT grants and
GPL notices remain intact. See `LICENSING.md`. This resolves the license-choice
gate, not the technical integration or release-compliance gates. The candidate
still remains isolated until its execution/peripheral replacements are verified.

## Fifth increment: narrow descriptor validation (2026-10-11)

`apu_dsp_dma_descriptor.h` validates seven padded-24-bit descriptor words,
accepting only original-title observed controls `5BE0`/`5BE2`. It decodes
direction, DSP span and linked pointer/EOL; checks nonterminal next-descriptor
backing; rejects unsupported controls, high-byte words and malformed spans;
and leaves the output unchanged on failure. Scratch fields are preserved, not
resolved or transferred. This remains test-only, with no live guest writes,
DMA status changes, interrupts or completion acknowledgements.

149,922 memory/bootstrap/address/descriptor checks pass in Debug and Release.
The control allowlist is intentionally incomplete, not a claim that every other
hardware control is illegal. Full descriptor fetching, ownership, staging,
sample conversion, transfer commit and completion ordering remain required.

Additional original EP decode: P:`2D0` waits for D6 bit 4 to clear; P:`2D2`
writes C5=`80`; P:`2D5` writes D6=`1`; P:`2D7` waits for D6 bit 4 to set.
P:`2DA` tests C5 bit 10 and branches to a permanent loop at P:`2FE`; P:`2DC`
waits on C5 bit 7, then clears it with C5=`80`. P:`2E1..2E5` submits the
program-memory descriptor through D4 after adding `2800` to R4. Therefore
running-state observation, EOL observation and the apparent error path must be
handled separately. The precise hardware error-bit meaning remains unverified.
These are candidate decoded observations, not a substitute for validating raw
encodings or for real transfer-side effects. Fixed-read-count completion is
not acceptable.

## Fourth increment: DMA address translation (2026-10-11)

Targeted original EP decode at P:`24A..275` adds `1800` for Y transfers and
`2800` for P transfers. Helpers at P:`276` and `288` construct program-memory
descriptors using control words `5BE0` and `5BE2`, a count from N0, DSP address
from R0 and scratch offset from R1 shifted left two. The latter is consistent
with converting padded-word offsets to bytes. Decode remains subject to raw
instruction validation; these observations do not establish every control bit.

`apu_dsp_dma_address.h` now translates unified word addresses to X/Y/P backing
with explicit GP/EP capacity limits. It rejects unsupported holes, zero-length
requests, overflow and transfers crossing backing boundaries. A seven-word
descriptor ending exactly at the P backing limit is accepted; crossing it is
rejected. No descriptor is executed and no status/IRQ is advanced by this helper.
The helper is currently test-only, not connected to live playback.

149,856 memory/bootstrap/address checks pass in Debug and Release, including
every address below `4000` for both processors. Interpreter coverage remains
547 checks. No live playback changes or workaround removals in this increment.

The pinned xemu DMA status read changes running to stopped after a fixed number
of reads. This is explicitly unsuitable as replacement evidence and was not
copied. Real completion must follow validated transfer and ownership state.

2026-10-09. In progress, **not a completed DSP implementation**. The working
published checkpoint is parent `39757977` / runtime `fdf58522`. Preserve its
output, IRQ, explicit voice-table backing, high-resolution pacing and renderer.
Changes described below are local and uncommitted.

## Third increment: isolated execution candidate (2026-10-10)

An xemu-derived interpreter candidate is built only by a standalone test
project, not linked into the game. Its GPL-2.0-or-later notices and license are
retained; it must not be represented as MIT code. See the DSP directory README
for pinned provenance, local modifications and integration caveats.

547 synthetic checks pass in Debug and Release: basic control flow, arithmetic,
cache replacement through program writes, invalid memory and fail-closed
unsupported operations. This is limited coverage, not verified full DSP
execution. Unknown peripherals and STOP/WAIT/RESET stop with explicit faults.
The new peripheral callback boundary requires explicit acceptance, rejects
callback reentry and non-24-bit read values, and preserves caller output on
failed reads. Tests exercise acceptance, rejection, detachment and reset reuse.
No live peripheral handler has been attached.

A single five-second read-only capture obtained original GP/EP bootstrap
images from the observed scratch tables. Captures remain ignored/private and
the owned game process was stopped without relaunch. Offline execution found:

- GP: one completed instruction, then PC `0x155`, opcode `0x08F485`, attempts
  peripheral write `0xFFFFC5 = 0x000FFF`.
- EP: four completed instructions, then PC `0xD`, opcode `0x07F432`, attempts
  peripheral write `0xFFFFB2 = 0xFFFFFF`.

Both faults are expected missing functionality, not successful startup. Next
identify and implement these initialization registers with original firmware
and hardware evidence, followed by DMA/interrupt integration. Do not accept
register writes merely to advance these probes. No forced ACK or passthrough
has been removed. The live game executable and proven playback path were not
changed by this isolated increment. No new listening or AV-sync claim is made.

### Register evidence and ambiguity

Pinned xemu `dsp.c` models X:`0xFFFFC5` as write-one-to-clear interrupt status,
including DMA EOL. It does not implement `0xFFFFB2` writes; that absence is not
evidence they are harmless. No permissive fallback was copied.

The [NXP DSP56300 family manual](https://www.nxp.com/docs/en/reference-manual/DSP56300FM.pdf)
describes interrupt priority and mask semantics, but does not establish MCPX's
custom peripheral map. [NXP APR39](https://www.nxp.com/docs/en/application-note/APR39.pdf)
lists `0xFFFFB2` as an EFCOP K-constant register, whereas
[DSP56305UM](https://www.nxp.com/docs/en/reference-manual/DSP56305UM.pdf)
uses X:`0xFFFFB2` for an ESSI receive-slot mask. Consequently an address match
alone cannot identify MCPX behavior. Original EP surrounding accesses and their
dataflow must discriminate the possibilities before selecting a replacement.

Non-executing decode of the captured original EP bootstrap finds initialization
writes X:`B2=FFFFFF`, `B0=1`, `B1=1` at P:`D`, `F`, `11`. Later it clears status
bit 1 at X:`C5`, writes X:`C4=1`, waits on X:`C5` bit 1, reads X:`B3` and stores
that value in P:`5`. This makes a counter/control block a hypothesis to test,
not established hardware semantics. In particular, a generic EFCOP register map
must not be adopted solely from the matching address.

The isolated probe now supports a `disassemble` argument without executing
instructions. Tests verify preserved architectural PC/count/cycles on decode
and restored PC on failed decode. Some inherited decoder mnemonics/register
names are incomplete, and linear decoding includes data/unreachable words;
its output requires raw-word/manual validation. It does not bypass the two
unsupported initialization writes or advance live startup.

Further original GP decode finds the same X:`B2=FFFFFF`, `B0=1`, `B1=1`
sequence at P:`23`, `25`, `27`. GP reads X:`B3` into saved words X:`7F` and
X:`7D`, then later reads X:`B3` again and compares against the saved values.
This independently strengthens the counter hypothesis; its direction, clock,
wrap, enable/reset and interrupt behavior are still unknown.

The family manual's MOVEP description (13-134) explicitly assigns qq to
`FFFF80..FFFFBF`. Synthetic immediate-to-X:qq execution now tests all 64
addresses, transferred values, single callback delivery and two-word PC
advancement. A detached handler faults with zero completed instructions and
unchanged PC. These tests validate the instruction/address boundary, not the
meaning of MCPX's B-register block. No original firmware is run with the
synthetic accepting device.

## Second increment: audited bootstrap transport

Read-only native MMIO audit identifies GP scratch table `0x004DC000`, EP
scratch table `0x004F4000`, GP frame table `0x004C4000` and EP frame table
`0x004C8000` in this build. Independent external reads find populated entries
in the contiguous bank and zero entries at the same low-RAM offsets. Both
scratch tables resolve to nonzero program payloads in the contiguous bank.
Frame payload samples are silent at the early milestone; this is table-backing
evidence, not a claim that every DMA domain has been audited.

The original DSOUND code at `0x00222D64` / `0x00222D75` submits GPSADDR /
EPSADDR. The existing original-code frame setup and observed reset-release
writes provide the CPU-side path; no other game's behavior is used as authority.
Observed allocation addresses are diagnostic evidence only, not hardcoded
runtime DSP pointers.

ThirdAge now explicitly binds a separate DSP descriptor/payload bank. The
bootstrap transport follows the configured scratch table, loads 0x800 padded
24-bit little-endian words on the release edge, and invalidates program caches.
The 0x800-word boot transfer is the pinned MCPX reference model; hardware parity
still requires comparison. Full reset, instruction execution, DSP peripheral
interrupts and descriptor DMA remain unimplemented and are diagnosed as such.
`bootstrap_loaded` means memory was loaded, NOT that DSP commands executed.

65,623 synthetic checks pass in Debug and Release, including reordered pages,
padding removal, independent processors, repeated release writes, unchanged
PRAM/cache on an invalid later page, and disabled backing without fallback.
Existing APU regressions remain 5,455 passing in each configuration. The game
Release build succeeds without the transient new const-qualifier warning.
Forced ACK and passthrough remain untouched. Private audit logs/program words
are excluded from Git.

Live verification logs both GP and EP bootstrap images loaded. Startup queue
completes at 38.701 seconds / UI 4020 ms; the owned process stops at 46.725
seconds. At 2,150 submissions: six empty observations, zero full rejections,
45,842 ms span and maximum gap 22,052 microseconds. Nonzero guest samples reach
XAudio2 with no software-mixer voices. There is no new human listening or
paired audio/video synchronization confirmation. All owned test processes stop.

## Inventory before replacement

| Boundary | Existing behavior | Required replacement / removal gate |
| --- | --- | --- |
| Command consumption | `src/main.c` defaults `RECOMP_APU_DSP_ACK` to `0x804D0810`; `apu_dsp.c` clears nonzero commands each frame, regardless of their result | Original uploaded program consumes the command through real DMA; observe its actual completion write before removing the ACK |
| GP/EP execution | Allocated state only; neither processor executes instructions; cycle counters stay zero | Reset/bootstrap, decoded instructions, flags, accumulators, AGU, loops, stacks, interrupts and peripherals, with instruction tests and explicit unsupported-operation failure |
| Output routing | Default guessed even/odd sum of all 32 mixbins; optional first-two-bin fallback | Run the original GP/EP routing/effects and output FIFO; compare its samples before removing passthrough |
| GP/EP host MMIO | Previously ignored reads/writes, including memory and reset | Memory apertures are implemented in the first increment; reset/bootstrap and other registers still explicitly unimplemented |
| DSP DMA | State declarations without a running descriptor engine | Scratch and frame SG transport, FIFO wrap, descriptor formats/direction, start/freeze/EOL/error semantics and peripheral status |
| Physical memory | Generic APU physical helpers mask into low RAM; voice tables alone have an explicit bank | Prove descriptor AND payload provenance separately; do not globally redirect all physical reads to the voice bank |
| DSP interrupt state | No DSP program/peripheral interrupt execution | Distinguish DSP frame/DMA status from APU host IRQ; preserve guest vector-5 ISR delivery and acknowledgement |
| Codec | AC97 ready bit is exposed through a backed register; full codec/DMA behavior is not modeled | Audit separately; do not confuse codec presence with DSP command completion |
| Other audio approximation | VP nearest-neighbor resampling and software mixer bypass remain | Separate fidelity work; do not change these while isolating DSP bring-up |

The legacy command acknowledgements and downmix remain explicitly identified
workarounds. No command gate, state transition or callback has been forced by
the first aperture increment. No arbitrary guest delay was added. That initial
increment had no instruction engine; later diagnostic-only execution is recorded
above and is not connected to the preserved live output.

## Evidence specific to ThirdAge

Read-only disassembly of the original mapped DSOUND image confirms:

- `0x0021E8A4` selects command-block offset `0x810`; `0x0021E8AC` publishes
  command 3; the loop at `0x0021E8AE` waits for the word to become zero.
- `0x00223122` configures the GP frame-table path. `0x0022312C` writes
  `GPFADDR`; `0x00223141..0x0022314A` calculates `(bytes >> 12) - 1` for
  `GPFMAXSGE`, evidence for an inclusive final index rather than entry count.
- `0x0022319F` / `0x002231A1` populate successive eight-byte frame entries.
- `0x0022320E` writes GP reset state; `0x00223254` releases it with value 3.
  `0x002233F8` releases the EP with value 3. The native diagnostic now sees
  those reset/register accesses instead of silently ignoring them.

These CPU-side facts do not identify every DSP DMA domain or prove that a
particular guessed DSP firmware routine is correct. Original programs,
decompilation, executable bytes and private logs remain excluded from Git.

## Hardware/reference sources and limits

- [NXP DSP56300 Family Manual, revision 5](https://www.nxp.com/docs/en/reference-manual/DSP56300FM.pdf):
  instruction architecture, 24-bit X/Y/program words, exception/interrupt and
  arithmetic semantics. Use as an instruction-model reference, not proof that
  every MCPX peripheral equals a discrete Motorola part.
- [MCPX reference device wiring](https://github.com/xemu-project/xemu/blob/f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12/hw/xbox/mcpx/apu/dsp/gp_ep.c):
  host apertures, GP mixbuffer alias, SG geometry and reset/bootstrap wiring.
  This is an emulator implementation, **not hardware authority**; cross-check
  its behavior against ThirdAge's original code and matched reference runs.
- The pinned interpreter has GPL notices distinct from the surrounding LGPL
  device code and the runtime's root MIT license. Importing a core requires
  preserving its actual license/notices; do not relabel it MIT or blindly
  inherit unsupported-opcode behavior.

## First tested increment (historical baseline)

`apu_dsp_memory.h` maps separate GP/EP X/Y/P host windows. GP X:c00 and the
host mixbuffer aperture share storage. Program writes invalidate the matching
decoded-instruction cache entry. Invalid sizes, alignment, non-24-bit words and
unknown registers are rejected and counted; the first eight failures are
logged. Register/reset emulation is **not** substituted with a fake success.
High-byte host-write behavior is not claimed hardware-accurate beyond rejecting
unsupported input; actual firmware/CPU transfers still need coverage.

`apu_dsp_sg.h` is an independently tested **unconnected transport foundation**,
not a running DSP DMA replacement. An explicit resolver must validate each
descriptor and payload range. It supports reordered pages, crossing page
boundaries and an inclusive maximum SGE index. It preflights the transfer before
copying so an invalid later range does not partially modify the destination.
There is no masked-address fallback, register advancement, EOL generation or
command completion. Binding lifetime is a caller contract; concurrent guest
mutation/descriptor ownership still needs integration analysis.

Build/run the synthetic, asset-free regression suite:

```powershell
cmake -S vendor/xboxrecomp/tests/dsp_memory -B build/tests/dsp_memory -A x64
cmake --build build/tests/dsp_memory --config Release --target dsp_memory_test
.\build\tests\dsp_memory\Release\dsp_memory_test.exe
```

53,318 checks pass in both Debug and Release. The existing APU suite remains
5,455 passing in each configuration, and the Release game build succeeds.

## Baseline and removal gates

External read-only queue sampling, no generated-code probes:

- Preserved build: startup queue complete at 38.628 seconds, UI 4020 ms;
  stopped eight seconds later.
- Aperture increment: queue complete at 39.216 seconds, UI 4020 ms;
  owned process stopped at 47.246 seconds. This is comparable startup progress,
  not proof of exact timing or pixel/audio parity.
- Sparse-audio-counter verification: queue complete at 38.343 seconds, UI
  4020 ms; stopped at 46.364 seconds. At 2,150 submissions: five empty-queue
  observations, zero full rejections, 45,842 ms submission span and maximum
  gap 22,137 microseconds. Nonzero guest/output samples are accepted by XAudio2
  with zero software-mixer voices. This proves preserved device delivery,
  not a new human listening confirmation or audio/video synchronization.
- Existing Release renderer binaries rerun: vertex 1,246, combiner 1,106,
  framebuffer ownership 308 checks pass. Renderer sources are unchanged.

All three owned processes were stopped. No diagnostic game process remained
at final inspection. No generated game-code probes were added or removed.

The sampler's sleeps are observer polling, not changes to guest timing. All
runs own one process and stop it; none relaunch after window closure.

Next: integrate a tested instruction core, full reset and peripheral/DMA engine
with the now-loaded original program. Compare
real program-caused command writes and GP/EP FIFO samples against the preserved
fallback before switching output. Unknown instructions must stop/report the
affected processor, not become NOPs or cause forced completion. Require bounded
startup, listening confirmation and matched audio/video milestones before
declaring the replacement verified or removing each associated workaround.

Remaining: instruction execution, architectural reset and boot execution,
descriptor DMA, FIFO and interrupt semantics, backing integration beyond the
bootstrap path, effects, bit-exact sample
comparison and audio/video synchronization. This increment alone resolves none
of those end-to-end requirements.
