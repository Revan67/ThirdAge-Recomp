# Offline MCPX counter experiment v1

2026-10-12 follow-up: opt-in vp-shadow-experiment-v1 reuses existing approved
profiles unchanged after explicit user confirmation. No new controls accepted.
I: two live-derived inputs change GP-requested DMA output, not proven instruction
operand processing. M: timing/conversion remain assumptions. See
[live input trace](DSP_LIVE_INPUT_TRACE.md) for evidence and limitations.

2026-10-11. User-authorized approximation, not a recovered hardware specification.
Strict diagnostics and preserved live playback remain separate and unchanged.

## Authorized GP 59D2 experiment (2026-10-12, latest)

Separate `gp-59d2-experiment-v1` mode requires GP capture, 16KiB low scratch and
12KiB rings. It assumes exact 59D2 behaves like 5BD2; hardware meaning unknown.
All existing experiment/timing assumptions remain explicit. No implicit enable
in prior modes. Both builds complete six actual circular copies with 80-hex
offset writeback; samples are zero, not verified audio. Next rejects 49E2 at
6,463 instructions / 13,542 modeled cycles, PC P:12B. B000 onward is unmapped
as well. Nine suites pass; no live integration, listening or A/V claim. Full
identities and observations: DSP_EXECUTION_PLAN.md increment 31.

## Authorized DMA timeline (2026-10-12)

Optional sixth CLI argument supplies an exact 12KiB captured ring file alongside
the 16KiB low scratch file. Only extents 0000..3FFF and 8000..AFFF are mapped;
uncaptured gaps remain rejected. Private copies isolate writes from input files.
This synthetic remapping is NOT live ownership/coherence. 73,739 fixture checks
pass both builds; original replay still rejects 59D2 at the prior boundary.

Separately select `dma-timeline-experiment-v1` with the same GP and 16KiB scratch
arguments. Assumes seven descriptor cycles plus one modeled cycle per payload
word, instruction-boundary atomic commit; start instruction excluded, freeze/halt
pause, STOP cancels. NOT hardware timing. No read-triggered progress or parameter
tuning. Seven-word scratch descriptors only; unknowns still fail.
Both builds pass first DMA RUNNING/EOL waits, then reject original circular
59D2 at 6,397 instructions / 13,168 cycles, next PC P:12B. One copy completed;
no original CPU ACK/audio. Execution-plan increment 30 records exact boundaries.

## Captured GP replay (2026-10-12)

Select `dsp_program_probe <GP bootstrap> gp bit9-backed-experiment-v1 <16KiB scratch>`.
Includes counter, halt, single-frame experiments and private captured backing.
Explicit post-instruction service models zero DMA cycles, NOT hardware timing.
Both builds copy the six header words correctly, then exhaust the 100,000
instruction bound at P:11E waiting for RUNNING, which immediate service already
cleared. No CPU ACK or DSP playback proven. See execution-plan increment 29.
Earlier statements below that no CLI mode exists are historical first-stage notes.

## Authorized GP bit-9 transport approximation (2026-10-12, first stage)

User explicitly approved a separate offline approximation for exact GP
59E0/59E2 only: assume bit 9 adds no behavior beyond the known format-6 linear
transfer fields. This is an ASSUMPTION, not recovered MCPX semantics.
`McpxDspDmaProbe.experimental_bit9` selects it explicitly; existing decoder
profiles and zero-initialized probes do not enable it. Original control words
are retained. EP, 59D2, other unknown controls and CA remain unsupported.

Implemented first stage is diagnostic transport only, not a new bootstrap CLI
mode or live binding. Caller must supply real SG backing and explicitly service
DMA. Copies/preflight/conversion occur through the existing transport; EOL is
published only after successful copy. Status reads do not progress transfers;
no fault fallback, forced command clear or synthesized CPU ACK was introduced.

3,743 synthetic checks pass Debug/Release: both processor identities,
approximation on/off, both directions, valid/missing backing, six-word shared
block byte comparisons, unchanged payload/DSP on failure, no EOL/service before
copy, no polling completion or repeat service. All six CTest targets and
277,153 broader memory/DMA checks pass both builds. These tests do NOT execute
original GP firmware or establish CPU-visible original command completion.

SHA256 identities: descriptor header
`30CDBDFCEBD0B0AA29B8DB16802509C6FB3C016AD2FCAB548ABD123BE231F11E`;
probe header `F6AA6F78DAEA4D250B616D84642442B1B313AC0F9FC9BC7F60DF150E2B5C9FC1`;
bit9_experiment_test.c
`7362B710F5B04AFA4787CB281E328A36CEC41D74E9F2B471FC82CD84F2EC0602`.
Existing game executable unchanged; no startup/listening/A/V claim.

Next: provide a separately selected captured-bootstrap replay harness with
explicit immutable scratch backing and logged service boundaries. Do not use
the effects analysis composite as execution input, invent uncaptured bytes,
or relax 59D2/CA to obtain further progress. No new original replay result yet.

## Single-frame experiment v1 (2026-10-11, latest)

User approved extending the offline experiment to one explicit frame stimulus.
Select `single-frame-experiment-v1` in `dsp_program_probe`; it includes the
counter/halt profiles and supplies exactly one event at the first completed
halt. The event asserts C5 bit 1 and releases the offline halt, logged as two
actions. It advances no counter ticks, changes no PC/registers, services no
DMA, and supplies no CPU command completion. There is no cadence, retry wake,
host-clock delay, fault fallback or acceptance of CA/unknown DMA controls.
This is a hypothetical external stimulus, NOT hardware-verified scheduling.

Debug and Release observations agree:

- GP consumes the event, acknowledges C5 bit 1, reads B3 once, and starts DMA.
  At the 100,000-instruction bound it waits at P:121 for DMA EOL; 574,858
  modeled cycles, counter 08933A, status 0, running=1, next=6, serviced=0.
  Exit 3 explicitly reports budget exhaustion, not command completion.
  Pending descriptor words (inspection only) are
  `004006 0059E0 000006 000000 000800 000000 000000`.
  Thus the original unknown bit-9 control 59E0 is now a dynamically reached
  DMA request, not merely a static possibility. It remains unsupported and
  was NOT serviced; absent backing is a separate unmet requirement.
- EP faults on CA=0 at P:2F3 after 62 completed instructions / 340 cycles.
  C5=2 reflects the explicit experimental event, not DMA completion. Exit 2.
- Strict, counter-only, and halt-only baselines are unchanged in both builds.
  Those modes receive zero frame events. Tests pass both configurations,
  including 9,869 asset-free counter/halt/frame checks. Tests verify single-use
  delivery, mode gating, no event ticks/service, frame W1C preserving synthetic
  DMA bits, no second-halt auto-wake, and continued CA rejection.

Reproduce with the existing private GP/EP captures and built probe:
`dsp_program_probe.exe <capture> gp|ep single-frame-experiment-v1`.
Private logs: `dump/analysis/single-frame-v1-20261011-*` and
`single-frame-descriptor-v1-20261011-*`. Each run has a 100,000-instruction
limit and a 15-second outer process bound; all owned probes exited.

SHA256 identities:

- offline_probe.h: `774C8D5058F38920D501DD67D41D03A4B960B9C8A4731F5C62F93EDE5C0D2016`
- program_probe.c: `6EC094432319A9076DF8550BA79900B27B9AF2C015024DE34823419C34652217`
- counter_experiment_test.c: `CF0F000B30B64BC96983352BD24F39A20A681418A3D4EADC11E35FB97DCC2059`

Core/live sources were not changed. Preserved Release game SHA256 remains
`1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09`.
No live startup/listening/A/V test or real DSP sample-production claim.
Next requirements: establish GP bit-9 meaning and coherent scratch backing;
independently recover CA semantics for EP. Do not relax either to advance.

## Experimental assumptions, not hardware facts

### Authorized offline halt extension (2026-10-11)

Separate `counter-halt-experiment-v1` accepts only X:FFFFC4=1 as a sticky
halt request. The current instruction completes; subsequent steps execute
nothing and add no counter ticks. There is no resume source, frame readiness,
IRQ, status change, implicit DMA service or command acknowledgement. Other C4
values and reads remain unsupported. This instruction-boundary model is an
experimental assumption, not verified MCPX pipeline behavior. Existing strict
and counter-only modes are unchanged. Exit 4 means parked, NOT completion.

Both Debug and Release original-capture replays park identically:

| Processor | Next PC | Completed instructions | Modeled cycles | Counter |
| --- | --- | --- | --- | --- |
| GP | 00002B | 6,335 | 12,892 | 00000C |
| EP | 0002F3 | 62 | 340 | 000134 |

Neither reads B3, services DMA or produces samples. Strict and counter-only
fault baselines are unchanged. Both registered CTest targets pass in both
configurations; the counter/halt fixture now passes 9,420 checks, including
100 repeated parked steps per processor and rejected C4 reads/other values.
Private evidence: `dump/analysis/halt-v1-20261011-*.{out,err}.log`.
No live launch or listening/timing revalidation was performed.

Changed source SHA256 identities (historical counter-only identities below
remain historical):

- offline_probe.h: `4A49ACDD3F375353D1F6D3A5664CEADC872AFB7AD151CFB7674F4431B829F03B`
- program_probe.c: `8096BEFB187868DFEC77469501BD511744B2B7E7BCF8745762E2FF43F5E92887`
- counter_experiment_test.c: `46F32113F9B4F8C9D3AB96F2BA64C1D29B81A6F870B486A0A6B73D7CA237DA4F`

Next unresolved foundation is the source and semantics of frame/wake events;
no wake is inferred merely to move beyond these PCs. Counter timing remains
unvalidated because neither original replay reaches its first counter read.

The explicitly selected `counter-experiment-v1` profile assumes:

- B2 writes set an inclusive 24-bit count limit and reload count zero.
- B0 accepts 0/1 as an enable gate, without reloading the count.
- B1 accepts 0/1 as an arm gate; each write of one reloads count zero.
- B3 is read-only and returns the current count without advancing it.
- When both gates are active, one tick is added per completed modeled DSP
  cycle, modulo limit+1. Updates occur after successful instruction completion;
  an instruction's peripheral access sees the preceding completed boundary.
- No instruction execution means no ticks. Faulting instructions add no ticks.
  No host clock, calibrated frequency, artificial delay, wrap IRQ, frame event
  or DMA completion is supplied. C4 halt semantics are NOT implemented here.

Only B3 reads and the listed writes are accepted; gates before B2 configuration,
other gate values, non-24-bit values and other accesses remain unsupported.
The profile is fixed, not adjusted from branch outcomes or startup success.
Its assumptions must not be copied into the shared knowledgebase as MCPX facts.

`apu_dsp_counter_experiment.h` has no live-runtime caller. The offline test
composition in `tests/dsp_interpreter/offline_probe.h` adds it only when the
explicit command-line mode is selected. `dma-probe` remains strict; invocation
without a peripheral mode still supplies no handlers. There is no fallback
after a fault and no automatic DMA service or supplied physical backing.

## Baseline and source identity

Root HEAD: `39757977fda4d4707286a2bb4219c7264c628702`.
Runtime HEAD: `fdf585225f2b000068fff7c2bedfccd9c4665ada`.
Both working trees were already dirty and remain uncommitted; HEAD alone does
not identify their contents. Relevant SHA-256 values at this experiment:

| Runtime-relative source | SHA-256 |
| --- | --- |
| src/apu/dsp/dsp_exec.c | 9939D7828DE0A218085C7A032653DECA3C983AACA1111B3774104F4DB0DFBAE0 |
| src/apu/dsp/interp/dsp_cpu.c | 89277B4CC8305B722120239E73CB18123B71C608BEEFB7F95342BABEFE9928E7 |
| src/apu/dsp/interp/dsp_emu.c.inc | CFCE02F3C1494E10475234D5373B961FEEC2BEF866DAC47E1D0149D1DB758D73 |
| src/apu/apu_dsp_counter_experiment.h | D342033B60705E656741F8FBC37B81E7780F89C34DCA50A8B185C090975250C3 |
| tests/dsp_interpreter/offline_probe.h | 7775858177CBDAFA99C6CFA4FA50B0BB75AD21EBB83BA5A7ED0BB40061187DAA |
| tests/dsp_interpreter/program_probe.c | F1C6476A017D743B1380BB8784384E6E62656EF11D3DE9EB7EC9A7C8466BB559 |
| tests/dsp_interpreter/counter_experiment_test.c | C34A02F83BD2A5D2374EDD6FD59B0E974BDBB3A21CFBEF11A193A9CB8679DDDD |

Private 8,192-byte input identities (no firmware distributed):

- GP: `29EA7B11500A68E7A8183D7F6F0D70D447590705CAD798B920261BF9BE1FC5AB`.
- EP: `29B469BBD83BF775410309EB5FC20EB1CE2DFBFF82641DCD5D76E722E8AF2B2D`.

Toolchain: CMake 3.31.12, MSVC 19.44.35228.0, MSBuild 17.14.51,
Windows SDK 10.0.26100.0, x64 Debug and Release. Core implementation files
above did not change during this counter increment.

## Reproduce

From the root, configure/build the standalone diagnostic targets:

```powershell
cmake -S vendor/xboxrecomp/tests/dsp_interpreter -B build/tests/dsp_interpreter -A x64
cmake --build build/tests/dsp_interpreter --config Release --target dsp_interpreter_test dsp_counter_experiment_test dsp_program_probe
./build/tests/dsp_interpreter/Release/dsp_counter_experiment_test.exe
./build/tests/dsp_interpreter/Release/dsp_interpreter_test.exe
./build/tests/dsp_interpreter/Release/dsp_program_probe.exe dump/analysis/dsp-original-program-capture-gp.bin gp dma-probe
./build/tests/dsp_interpreter/Release/dsp_program_probe.exe dump/analysis/dsp-original-program-capture-gp.bin gp counter-experiment-v1
```

Repeat with `ep` and its EP input; repeat with Debug. Probe budget is 100,000
instructions. Exit 2 means an explicit fault, not completion; exit 3 means
budget exhaustion, not completion. Private replays also had a 15-second host
safety bound. No game window is launched. Tracing includes the first 256
peripheral accesses, every rejected access and aggregate counts; it is bounded,
not an exhaustive future execution trace.

## Verified tests and observed original replay

**VERIFIED (synthetic model consistency):** 9,176 new checks pass in both
configurations: gating/reload, inclusive/small/full-width wraps, large tick
deltas, non-advancing polls, unsupported-access immutability, matching GP/EP
instruction execution, no ticks on faults and no DMA/frame-event fabrication.
Existing 45,217 core and 66,441 planner checks still pass. Both registered
CTest tests pass in Debug and Release using the available Visual Studio runner;
the configured CMake toolchain bundle itself lacks `ctest.exe`.

**OBSERVED:** Debug and Release give identical boundaries:

| Mode | Processor | Completed instructions | Modeled cycles | Fault PC / operation |
| --- | --- | ---: | ---: | --- |
| Strict DMA probe | GP | 6,331 | 12,868 | P:23, B2=FFFFFF |
| Strict DMA probe | EP | 4 | 20 | P:D, B2=FFFFFF |
| Counter v1 | GP | 6,334 | 12,886 | P:29, C4=1 |
| Counter v1 | EP | 61 | 334 | P:2F1, C4=1 |

Each experimental replay accepts three counter setup writes, performs **zero
B3 reads**, services **zero DMA descriptors** and has zero DMA status. GP
modeled count is 6 at fault; EP count is 12E. EP OMR=100002 and SP=SC=2.
This establishes execution past setup and resident SEN use, NOT counter
timing validity, command completion, effective DMA or audible DSP output.

Private logs: `dump/analysis/counter-v1-20261011-{Debug,Release}-{gp,ep}-`
`{dma-probe,counter-experiment-v1}.{out,err}.log`. All eight probes returned
fault exit 2 and exited within their bounds; no process remained.

**VERIFIED (preservation):** Release game rebuild succeeds and its executable
SHA-256 is identical before/after this increment:
`1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09`.
No live game code, playback switch, forced ACK, rendering, output or pacing
behavior changed. No fresh game launch/listening/A/V measurement is claimed.

## Next boundary: initial C4 operation, not just the steady frame loop

**VERIFIED (original instructions):** GP's first post-setup operation at P:29
writes C4=1. EP reaches C4=1 in initialization helper P:2EF: it first writes
C5=FFF, then C4=1 at P:2F1. The existing independent read-only Ghidra listing
shows subsequent CA=0 at P:2F3, D5/D4=4000, D7=0, then return. Thus EP's
first dynamically reached C4 site is earlier than its main-loop C4 at P:2E.
Private source: `dump/analysis/dsp-ghidra-ep-dma.txt`, P:2EF..2FD.

Pinned xemu treats C4 bit 0 as a halt request, separately resumed by its frame
scheduler. That is comparison evidence, not hardware authority. C4/CA/reset
and actual halt/wake/frame coordination must be resolved before execution can
continue legitimately. This increment does not extend counter authorization
into silent C4 acceptance, injected C5 readiness or ignored CA writes.
Original GP DMA bit 9 and other previously recorded gaps remain closed gates.
