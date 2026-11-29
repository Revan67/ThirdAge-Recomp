# Natural DSP command/effects capture and research sidecar — 2026-10-12

## DSP decision: GO — authentic edge established in shadow execution

Naturally published command3 and resource parameters now influence original GP
execution. Levels1–5 are demonstrated within the explicit experimental replay:
capture, original command consumption, effects/resource consumption, direct
effects-derived parameter reads, original local X:4 clear. Reverse59E2 clears
the SAME private backing used for the input header. **Live CPU-visible completion
is NOT demonstrated**; this is not level6 on the live machine. Forced ACK and
bypass remain untouched. No new control/timing model,49E2 or EP integration.

P = original executable operations/expectations; I = implementation/test result;
M = model assumption; U = unresolved. No hardware/listening/A-V/full-game proof.
Paths below are relative to D:\Dev\ThirdAge unless absolute.

## Original publication and capture — P / I

P: original CPU code21E8AC publishes3 at shared+810 only after payload preparation,
then polls21E8AE/B1;21EA1E copies payload at818 before publication. Original GP
P:5C/5E requests descriptorX6, P:60 readsX4; P:66 testsbit0, P:84 testsbit1.
Basis: docs/AUDIO_OWNERSHIP_AUDIT.md original XBE analysis, SHA256
A45CA85284A12B86877EBE37E9E86741F166207BFC5A4355DF990FA341A2485D;
private dsp-ghidra-gp-command.txt. These establish guest ordering/requests, not
undocumented hardware timing or execution fidelity.

I: research/dsp/command_capture.h observes inside a PRIVATE apu_dsp.c copy,
immediately before compatibility ACK. Source overlay:
dump/analysis/dsp-research/apu_dsp_command_overlay.c. Normal apu_dsp.c unchanged
by this phase. CMake's explicit THIRDAGE_APU_RESEARCH_SOURCE defaults empty;
research builds use separate build-dsp-research, not production build.

Research executable SHA256 CEAF206EA25084D8CA7E844D9EE5F8CEBFF89DC70B56390A992E7BF1D5AA3478.
Capture run flags: RECOMP_DSP_COMMAND_BUNDLE points to the private bundle,
RECOMP_WATCHDOG_SECS=25; no skip for successful A. Owned process bounded at30s
and stopped. No forced pending command, disabled ACK, injected success or tone.

Bundle dump/analysis/dsp-research/natural-command-a.bin,37080bytes, SHA256
C635AA73DE1B51111A55AD4C194918F35B32F929E38BB816CE81E3327BE570EC.
Frame divider840/subframe0. CPU VA804D0810, corresponding physical004D0810;
GP SG table004DC000, maxSGE105(decimal). Scratch810 and CPU slot both contain3,
and resolved host POINTERS ARE IDENTICAL. The before/after low/rings/table and
command double-read compares equal. Capture uses the audited DSP resolver, not
masked-address RAM fallback. The lock serializes APU observation, not every CPU
writer: stable reads and original publication protocol support this observation;
they do NOT establish global atomicity, leases or coherent full-machine state.

Format:32 little-endian u32 header words,8192 PRAM bytes,16384 low scratch bytes,
12288 ring bytes,88 SG table bytes. Header records magic31424344/version1,
frame/subframe, CPU slot/value, table/maxSGE, scratch command, pointer equality,
double-read stability, resolved physical command and extent lengths; rest reserved.
Both captured extents and PRAM come from the same pre-ACK observation. Live DSP
core is stubbed; these are not fabricated executed register snapshots.
Two later bounded attempts skipping the first pending observation (25/50s
watchdogs;30/55s caps) did not produce a distinct command bundle. No comparison
between two different natural commands is claimed; those logs are retained.

## Shadow replay and genuine instruction consumption — I, M

Private normalized manifest:
dump/analysis/dsp-research/captures/natural-command-a-final/manifest.json.
Final harness SHA2566382E7219CA1AA273DCFD29DFA610EAFE5FACD0BB6AC1AD1C04C614C1BBEB0F3.
Earlier v1/v2 manifests/results are preserved with their historical harness
identities; current worker correctly refuses mismatched old manifests. Final
diagnostics include all64 registers and the six-word command block at stop.
Original PRAM/low/rings are normalized byte-for-byte from this bundle. Historical
VP frameA is explicitly cross-session, not a coherent control/audio frame; no VP
sample read occurs before this stop. Synthetic SG remapping preserves captured
logical extents in a private VM; live state is not written.

M: only previously approved counter/halt/single-frame/GP59D2/linear-bit9/timeline
assumptions, unchanged. Seven descriptor cycles + one per payload word remains
hypothetical. Q1.23 conversion remains experimental. No automatic enabling of
the separate effects_msb profile merely because effects code requests4BD0.

I: seven direct X0..5 operand reads:

| Original PC | Address/value | Evidence consequence |
| --- | --- | --- |
| 60,66,84 | X4=3 | Natural command read and both bit-dependent paths taken |
| 7D | X1=4E0 | Original program-load length |
| 8A | X0=0 | Resource destination displacement |
| 8D | X2=1B98 | Resource scratch source |
| 8F | X3=678 | Resource word count |

Original requested DMA completes in shadow:

| Node/control | Words/source → destination | Observed result |
| --- | --- | --- |
| 6/59E0 | 6,scratch800 → X0 | X4 becomes3 |
| 12/59E0 | 4E0,scratch818 → encoded2971(P171) | Original effects program loaded |
| C/59E0 | 678,scratch1B98 → X80 | Captured resource state loaded |
| 18/59E2 | 6,X0 → scratch800 | Private backing810 becomes0 |

P:96..98 original clear executes; nextPC99 at instruction12963 hasX4=0, prior3.
Reverse59E2 operates on the same private backing used by header read, not live
CPU polling memory. low-after.bin SHA256
602B747FB380ED4BB2130DACD1026A0BFB39627D06AB7C6C9A75ECBB2047C71C.
The live CPU still receives the separate compatibility ACK; no removal justified.

After entryP171,866 X-RAM operand reads are observed, with first32 detailed.
Nonzero parameter correlations (format6 padded24 source bytes):

| Original PC | X operand/value | Captured scratch offset/value |
| --- | --- | --- |
| 180 | X8E=8 | 1BD0=8 |
| 183 | X85=6D8 | 1BAC=6D8 |
| 185 | X86=2D8 | 1BB0=2D8 |
| 186 | X8F=3FFED0 | 1BD4=3FFED0 |

X84 changes from initial0 to1 during execution; subsequent initial-value mismatch
is retained, not hidden. This demonstrates real captured parameter consumption
and state mutation, NOT correct audio effects arithmetic. Mix instruction reads
and mix DMA reads are0 in this replay. Ring hash52965DC5 is not attributed to
effects output: no six-ring list executed before the new boundary. No controlled
causal ring-output comparison between different natural commands was obtained.

## Stop and next dependency — I / U

Stops at15818 instructions,35724 modeled cycles, P64E, exit5, node1CD:
`0001D4 004BD0 000010 0002F8 005B20 00C000 005DBF`.
The unchanged selected profile rejects4BD0. Scratch5B20 is also outside captured
low0000..3FFF and rings8000..AFFF. Neither profile nor backing was automatically
expanded.49E2 remains unresolved/NO-GO; EP CA untouched. The extra instructions
are not the success metric; natural operand consumption is.

Recommended next phase: effects-state/backing investigation at the ORIGINAL
requested5B20 extent, with ownership capture and separate authorization before
changing profile selection. Do not implement another control now. Persistent GP,
live authentic ACK, GP→EP, EP/FIFO/output, timing and listening remain unresolved.

## Research Worker readiness: YES for bounded offline work

Location research/dsp/worker.py; setup/manual entry and queue instructions in
[worker README](../research/dsp/README.md). Python supervisor invokes only the
fixed hashed native probe. Windows kill-on-close job contains a gated child and
descendants; no probe starts before containment. Foreground only, deadline1..60s,
one finite queue snapshot, no detached daemon, retry/recovery or persistence.
Closing/killing it ends execution. Pending JSON state may survive indefinitely.

Inputs: hash/size-pinned VP/PRAM/low/rings and normalized natural-command bundles;
other/EP schemas fail closed. Outputs trace.log, rings.bin, low-after.bin,
result.json, report.md under ignored dump/analysis/dsp-research. P/I/M/U and
assumptions are explicit; unsupported stops never imply program completion.
Source revision/dirty state and hashes are recorded without claiming current
source exactly matches captured binaries. Worker prepares reports; Bible updates
are manually reviewed. No parallel/competing knowledgebase.

Validation performed: eight Python tests including kill-supervisor/child cleanup
and gated child exiting without authorization;
all11 native CTest targets Debug/Release; repeated identical natural-command
replay trace/ring/backing hashes; historical VP A/B hashes2B4C299C/9BD211AA and
unchanged49E2 stop; persisted queue with two items processed, fresh invocation
found zero pending. Source/config inspection shows no service/task/startup/Run
keys/login/watchdog/updater/relaunch mechanism. No physical reboot required or
performed; not an audit of unrelated system startup entries.

Production build/Release executable remains SHA256
1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09, untouched
by research builds. Original bypass/ACK/IRQ/pacing/rendering and dirty edits kept.
No commit/push. Research and owned game processes stopped. Worker can operate
alongside controller/gameplay development; it does not launch/interfere with the
bypass build. Limits: Windows/Python3.11+, finite fixed profile, no watch mode,
manual manifest regeneration on harness change, no live DSP playback validation.
