# DSP register tracing references

2026-10-11. Static analysis and explicitly scoped offline experiments;
working playback and live runtime behavior unchanged.

## Original DMA test-script audit (2026-10-12)

### Follow-up: original GP circular output construction (2026-10-12)

**VERIFIED / original executable analysis (guest requests, NOT hardware effects):**
Ghidra `dump/analysis/dsp-ghidra-gp-bit9.txt` P:9E..CB and independent Release
probe disassembly at P:9E agree on six descriptor constructions. They use
control 59D2, count 20 hex, initial offset zero, scratch bases 8000, 8800,
9000, 9800, A000, A800 and limit 7FF. Original P:CC..D1 table words are
1400, 1440, 1420, 1480, 14A0, 1460. Nodes begin X:25, advance seven words;
the final node X:48 has its next field replaced by 4000. Original P:44..46
requests this list after the effects call at P:37. This does not prove samples,
timing, bit-9 semantics or offset-writeback effects on real hardware.

**VERIFIED / arithmetic and implementation boundary:** 59D2 XOR 5BD2 = 0200;
59D2 has bit 9 CLEAR, 5BD2 has it SET. Earlier shorthand 'unknown bit-9 path'
refers to the difference, not a set bit in 59D2. The same correction applies
to 59E0/5BE0 and 59E2/5BE2. The existing approximation treats those clear-bit
linear controls like accepted set-bit counterparts; it does not recover the bit.

**IMPLEMENTATION / TEST RESULT:** Current offline scratch capture/resolver spans
0000..3FFF only. It cannot back the six requested rings at 8000..AFFF. Relaxing
59D2 acceptance alone would therefore not supply valid transport. No uncaptured
bytes or ring ownership were invented. Current captured X mixbuffer words also
do not establish coherent live VP-to-GP frame publication.

**UNRESOLVED:** 59D2 unknown-bit semantics, backing ownership/coherence of these
six rings, real frame publication and live integration. Next read-only capture
should record allocation-owned ring mappings and payload extents; acceptance of
59D2 still requires evidence or separate explicit approximation approval.
Public DSP reference continues to label bit 9 unknown; pinned xemu ignores it
with a FIXME, neither establishing its hardware effect:
https://xboxdevwiki.net/DSP
https://github.com/xemu-project/xemu/blob/f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12/hw/xbox/mcpx/apu/dsp/dsp_dma.c

**VERIFIED (primary author source, NOT independent hardware reproduction):**
The DSP wiki's hardware-script link leads to
[JayFoxRox/xbox-tools PR 60](https://github.com/JayFoxRox/xbox-tools/pull/60),
head `c7be10bd75f81eb327117c66a8c2dd6031b671ff`,
`python-scripts/dsp_dma.py`. Author labels the PR work-in-progress/not intended
for merge and reports testing with XBDM in the XDK dashboard. Script defines
`FLAGS_UNK9` and uses it in a descriptor fixture, but does not define its
hardware effect. A comment decodes control 59D2 with unk9=0. No matched
bit-toggle result corpus or CA definition was obtained from the inspected
script/PR discussion. Script was read, NOT run; its resets, allocations,
console writes and sleeps were not imported into this project.

**VERIFIED (manufacturer manual, negative applicability):**
[DSP56301UM table 6-9](https://www.nxp.com/docs/en/reference-manual/DSP56301UM.pdf)
maps FFFFCA to DSP PCI status, but maps FFFFC5 to HI32 DSP control. That
different peripheral layout is not a definition of ThirdAge's MCPX CA or its
C5 frame/DMA status. No HI32 register semantics were transplanted.

**UNRESOLVED:** Neither source supplies MCPX bit-9 or CA semantics. A new
bit-9 approximation requires separate explicit authorization; counter/halt/
single-frame permissions do not extend to it. No such approximation was
implemented in this audit. Real payload transport/EOL alone would still not
prove the differing control bit correct.

## Post-halt event dependency audit (2026-10-11)

Follow-up CA audit: the pinned xemu `dsp.c::write_peripheral` switch has no
FFFFCA case and no rejecting default. Therefore its handling of this write is
an unmodeled/no-op implementation, NOT evidence that CA=0 is harmless on MCPX.
ThirdAge's Release disassembler, starting exactly at P:2EF, independently
confirms the Ghidra sequence C5=FFF, C4=1, CA=0, D5/D4=4000, D7=0, RTS.
No CA handler was added. Public searches obtained no MCPX CA specification.

Method limitation: linear decoding of capture chunks at arbitrary 128-word
boundaries missed the known EP P:2F3 CA access; embedded data and instruction
alignment can desynchronize decoding. Such scans cannot establish absence of
peripheral references or complete reachability. Use entry-point-aware decoding
and independent listings for claims about register use.

Historical proposal (now implemented under subsequent user approval; see
`DSP_COUNTER_EXPERIMENT.md`, single-frame experiment): explicitly supply one offline
frame stimulus, separately logging halt release and C5 bit-1 assertion, without
automatic cadence, status-read-triggered progress or forced CPU completion.
Unknown CA and DMA bit 9 would still fault. This expands the authorized
counter/halt-only profile; its approval and results are recorded separately.

**VERIFIED (original instructions, not hardware timing):** GP resumes at
P:2B with JSR P:160. P:160 repeatedly tests C5 bit 1; P:162 writes 2 to
C5, then P:164 returns. The independent Ghidra GP command listing establishes
the call; the Release offline disassembler independently decodes P:160..164.
Thus clearing the experimental halt flag alone would not satisfy the original
GP path. Its next B3 read is after this wait/ack helper, at P:2D.

**VERIFIED (original EP listing):** The steady loop writes C5=2 at P:27,
requests C4=1 at P:2E, waits on C5 bit 1 at P:32 and writes C5=2 at P:38.
However the *first* reached halt is initialization P:2F1. Its immediate
post-halt instruction P:2F3 writes CA=0, before D5/D4=4000 and D7=0.
CA semantics remain unknown and unsupported; reaching this instruction is not
permission to accept it. Artifacts: private `dsp-ghidra-gp-command.txt`,
`dsp-ghidra-ep-counter.txt`, `dsp-ghidra-ep-dma.txt` under `dump/analysis`.

**VERIFIED (current source):** `apu_core.c::se_frame` calls VP then DSP then
monitor and increments `ep_frame_div`. `apu_dsp.c::mcpx_apu_dsp_mmio` records
reset requests and loads bootstrap PRAM on release; its comments explicitly
state execution/reset semantics are unimplemented. The existing scheduler's
cadence is preserved-playback behavior, not validation of DSP frame events.

**OPEN:** An evidence-backed event source must connect reset release, coherent
VP mixbuffer publication, C5 frame indication and halt release. These must be
separate from DMA EOL (bit 7), DMA failure (bit 10), and CPU command completion.
No frame-event implementation or cadence is inferred from these static
dependencies. Existing xemu frame behavior below remains comparison evidence,
not authority. Public-source re-fetch failed this pass; no new hardware source
was obtained. Offline parked modes and live playback remain unchanged.

## Authorized offline counter experiment (2026-10-11)

An opt-in hypothetical counter profile is now implemented only in the offline
probe, under explicit user authorization. It does not establish the unknown
register map. Strict replay still faults at B2; the experimental replay reaches
GP P:29 and EP P:2F1, both unsupported C4=1 writes, before any B3 read or DMA
service. EP's first reached C4 is in initialization helper P:2EF, not its
steady frame loop. Full assumptions, synthetic tests, source identities and
results: [DSP_COUNTER_EXPERIMENT.md](DSP_COUNTER_EXPERIMENT.md).

## Expanded MCPX source audit (2026-10-11)

**VERIFIED (manufacturer announcement):** Parthus identified two MediaStream
DSPs in NVIDIA's MCP and named Xbox as its first deployment. This supports
MediaStream provenance; it does NOT specify peripheral addresses or prove
stock Motorola timer compatibility.
[Parthus announcement, preserved by Ceva](https://www.ceva-ip.com/press/parthus-mediastream-dsp-selected-by-nvidia/).

**VERIFIED (derivative manuals, negative result):** DSP56362/364/367 map B3
to ESAI status, not a timer count. DSP56367's timer-0 register block is 8F..8C.
Thus the appealing TCSR/TLR/TCPR/TCR = B0/B1/B2/B3 assignment is not justified
by those manuals. The ST DSP2420-based TDA7590 also uses another peripheral
layout; its map is not a substitute for MCPX documentation.
[DSP56367 manual, printed 13-4](https://www.nxp.com/docs/en/user-guide/DSP56367UM.pdf).

**VERIFIED (hardware-corpus scope):** Upstream toolkit hardware comparison
excludes peripheral accesses, and its cycle field is informational rather
than a validated timing comparison. Core goldens do not establish the B block.
[Differential-test documentation](https://raw.githubusercontent.com/mborgerson/dsp56300/main/tools/difftest/README.md).

**VERIFIED (source-package audit):** NVIDIA nForce Linux 1.0-0292 supplies
kernel interface source, while SoundStorm implementation is in `mcpmain.o`.
Inspected supplied headers do not define these DSP registers or DMA bit 9.
Archive SHA-256, matched against NVIDIA's sidecar:
`218C67FBBAB6DB044269AE99BEF658DF8EB9C64AE9E303D157874FCA63AED2BA`.
The package is proprietary, not GPL; no binary disassembly, installation,
execution or source copying into this repository was performed.
[Official package](https://download.nvidia.com/XFree86/nforce/1.0-0292/NFORCE-Linux-x86-1.0-0292-pkg1.run).

**OPEN:** Register roles, count direction/rate, enable/reload, wrap boundary,
halt/wait behavior and IRQ effects remain unidentified. Original ThirdAge's
three writes and subsequent reads establish use, not those semantics. A zero
counter would hide the EP deadline branch, so it is not a valid replacement.
No always-zero handler was introduced. Public TASKING MediaStream manual links were
found, but no accessible register manual was recovered.

Discriminating next evidence: a console-backed trace of ThirdAge's exact setup,
fixed-length NOP workloads, independent changes to B0/B1/B2, small-limit wraps,
and running versus halted/frame-wait states, separately for GP/EP. No original
hardware is available locally and no outside contributor has been contacted.

## Local reference tools

- `mborgerson/dsp56300`, commit `05c09f74e3c31131645edd919a00689d2ec77c62`,
  cloned into ignored `.tools/dsp56300-reference`. MIT toolkit with assembler,
  disassembler and JIT emulator. Source reference available; not built because
  Cargo is not installed. Not a replacement runtime or verified MCPX register map.
- `roblg/ghidra-dsp56300`, commit `fec2cab8def2b3ec0585479b76542b835e3fbaf7`,
  cloned into ignored `.tools/ghidra-dsp56300-reference`. Apache-2.0 analysis
  extension, not linked into the game.
- Extension release `v0.0.7`, asset
  `ghidra_12.1.3_PUBLIC_20261008_DSP56300.zip`, SHA-256
  `b9935a63f74eba7bb0bff6cecfe4d631993636089f4ea065cba243928b292fb4`.
  Installed only under private project-local Ghidra settings. The global
  installation and normal user settings were not changed.

The extension's synthetic basic smoke run matches all ten expected output lines.
Original captured padded-four-byte words were validated as 24-bit, then converted
to three-byte little-endian words for the Ghidra processor. Captures, converted
inputs, projects, scripts and generated listings/decompilation remain under
ignored `dump/analysis/`. Nothing containing firmware was staged or published.

## Independently decoded original behavior

Original EP P:14/16 sets stack-extension EP=BE0 and SZ=20, then P:17 enables
OMR bit 20 (SEN). Stack extension is required by the original initialization,
not inferred from another title. This does not yet prove when the title first
spills/fills the hardware stack. Both the inherited interpreter and the newer
toolkit lack complete stack-extension behavior; switching cores is insufficient.
The manufacturer-authored [DSP56300 Family Manual, Rev.3 archive](https://bitsavers.trailing-edge.com/components/motorola/56000/56300/2000_DSP56300_24-Bit_Digital_Signal_Processor_Family_Manual_Rev_3.0.pdf)
sections 4.3.2, 5.4.2/5.4.3 and A.2.5 are the current implementation reference.
An ignored local copy is available; no vendor manual was added to Git.

Ghidra confirms EP initialization at P:D/F/11 writes X:B2=FFFFFF, B0=1, B1=1.
At P:32 it waits on X:C5 bit 1; at P:34/36 it reads X:B3 and stores that sample
in P:5. These are register accesses, not proof of their complete semantics.

GP P:29..5B reads B3 into X:7F and X:7D, subtracts saved readings from later
readings and stores elapsed values in X:7C and X:7E. At P:5A the conditional
branch targets P:29; P:5B also unconditionally branches to P:29. Therefore the
final threshold comparison does not create a pacing/startup gate in that
region. This does not establish that every other counter consumer is harmless.
Counter configuration, frequency, direction, wrap and halt behavior remain open.

Peripheral backing was marked volatile for focused decompilation. A first script
used numeric byte offsets as DSP word addresses; that run was invalid and was
corrected by multiplying numeric offsets by three. Corrected listings, not the
invalid run, support the observations above. The decompiler's generated C is
not an execution oracle: unusual accumulator expressions, simplified flag-based
conditions and bounded-region function recovery require instruction-level
validation. The extension models some arithmetic/AGU operations as user ops.

## External investigation notes

- The pinned `mborgerson/dsp56300` checkout contains
  `tools/difftest/goldens/b0/PROVENANCE.md`, `corpus.lod`, `corpus.meta`,
  `results_hw.txt` and `MANIFEST.sha256`. Its author documents GP captures on
  2026-08-23 with fresh boots and an endpoint handshake. Instruction/cycle
  counts are not captured; undefined empty-stack SSH/SSL reads are excluded.
  Later banks document additional captures. This is recorded hardware evidence
  with explicit provenance, not independent reproduction by this project.
- The associated `xbtest` runner is mentioned without a public repository URL.
  A check of `mborgerson/xbtest` returned repository-not-found. Do not imply that
  its capture procedure or current source has been independently reviewed.
- The [NXP DSP56362 manual](https://www.nxp.com/docs/en/user-guide/DSP56362UM.pdf),
  Appendix D page D-4 (PDF page 290), maps B3 to ESAI status and B0-B2 to reserved
  addresses. Its timer registers are elsewhere (e.g. TCSR0 at FFFF8F).
  Thus that derivative's peripheral map cannot justify an MCPX B0-B3 timer
  implementation. A shared instruction-set family is not a shared peripheral map.

- [xqemu timer issue 240](https://github.com/xqemu/xqemu/issues/240): developer
  suspects B3 is a timer but explicitly lacks configuration details. Corroborates
  the question, not a correct hardware implementation.
- [xqemu frame/cycle issue 151](https://github.com/xqemu/xqemu/issues/151):
  highlights frame synchronization and waiting on C5 bit 1. Historical cycle
  estimates are not hardware authority and must not become arbitrary budgets.
- Pinned xemu source returns zero for B3 and ignores B2 writes; those are not
  acceptable evidence for silently succeeding in our replacement.
- No verified public recomp implementation of this exact register was found in
  the search. This is a limited search result, not proof that none exists.

## Bootstrap-wide decoder survey (2026-10-11)

A read-only survey of both private 2,048-word bootstrap captures used the
existing Release `dsp_program_probe` disassembler in 128-word windows. The
decoded direct B0-B3 accesses found were:

| Processor | Writes | Reads |
| --- | --- | --- |
| GP | P:23 B2=FFFFFF; P:25 B0=1; P:27 B1=1 | P:2D,33,3A,4D read B3 |
| EP | P:D B2=FFFFFF; P:F B0=1; P:11 B1=1 | P:34 reads B3 |

This is a linear decoder survey, NOT complete control-flow or indirect-access
coverage. Windows can start within extension words; bootstrap data also decode
as instructions. Some unsupported encodings produced diagnostics. Later
DMA-loaded code and register-indirect peripheral accesses remain outside this
result. No firmware was executed or counter callback attached in this survey.

The entry-region listing independently rechecks that EP P:32 waits for C5 bit
1 before its B3 sample at P:34, then stores that sample in P:5 at P:36 and clears
C5 bit 1 at P:38. Thus the explicit frame-event gate and counter sample are
different accesses; supplying a counter alone cannot implement frame signaling.
This does not establish the hardware event source or when C5 is asserted.
GP compares later B3 samples with saved readings and skips elapsed-value writes
when the later reading is smaller (P:3F ->44, P:52 ->29). These unsigned guards
do not determine counter direction, frequency or wrap semantics.

Mercenaries' independent captured-program assessment reports the same initial
B-register writes and the same candidate fault PCs/counts, but uses this
project's interpreter candidate. This corroborates another title's access
pattern, not interpreter correctness or MCPX register semantics. The complete
bootstrap SHA-256 values differ between the two projects. No workaround was
removed and no fresh game/audio/timing test was performed for this survey.

## EP elapsed-time failure path independently confirmed (2026-10-11)

Following the EP entry-region instruction boundaries beyond P:7F reveals an
additional direct B3 read at P:B6. The windowed survey above MISSED this access:
its P:80 window began on an extension word and stopped decoding. Its table is
therefore incomplete and must not be used as an exhaustive peripheral inventory.
This is a concrete reason to replace fixed-window scans with entry-aware CFG
recovery, not evidence that the missing access was dynamically unreachable.

The existing probe and an independent Ghidra instruction listing agree:
P:B6 reads X:FFFFB3; P:B8 loads the earlier sample from P:5; P:BA subtracts it;
P:BB stores the result's A1 portion in P:4. P:BD/BF compares against ACDA0;
P:C0 branches back to P:29 on LT. Otherwise P:C1/C3 writes BBBBBB into P:6
and P:C5 loops permanently to itself. Thus unlike the inspected GP comparison,
this EP timing comparison has a distinct non-progressing path. Counter units,
wrap, exact arithmetic/flag fidelity and the real execution path remain
unverified; no wall-clock timeout duration is inferred from ACDA0.

Private evidence: `dump/analysis/dsp-ghidra-ep-timing-audit.txt`, generated by
`DspEpTimingAudit.java` against the existing EP project with `-readOnly
-noanalysis`. Ghidra discarded project changes. An initial attempt selected
normal user settings and failed to load the DSP language; it produced no valid
listing. The successful attempt explicitly selected private APPDATA settings.
No guest counter, frame status, ACK, output or pacing behavior was changed.

## Pinned emulator frame/halt comparison model (2026-10-11)

Read-only inspection of xemu commit
`f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12` establishes IMPLEMENTATION facts,
not hardware equivalence. Source paths under `hw/xbox/mcpx/apu/dsp/`:

- `gp_ep.c::mcpx_apu_dsp_frame` writes VP mixbins into GP X mixbuffer first.
  With the corresponding reset bits released, it signals GP start-frame,
  clears halt, resets its cycle counter, then runs GP. EP is signaled/run only
  when `ep_frame_div % 8 == 0`, after the GP work.
- `dsp.c::dsp_start_frame_impl` ORs bit 1 into DSP-local `interrupts`.
  C4 writes with bit 0 request halt. C5 reads combine local interrupts with
  separately held DMA EOL; C5 writes clear selected interrupt bits and clear
  DMA EOL only when bit 7 is acknowledged.
- `dsp_c.c` represents halt via the backend's `is_idle` field. Frame signaling
  and clearing halt are separate operations in the caller.
- `gp_ep.c` explicitly marks EP-reset divider synchronization as uncertain.
  Its run chunk size and realtime loop are emulator scheduling choices, not
  measured MCPX execution budgets. Neither those budgets nor divide-by-eight
  timing are promoted to a verified hardware rule by this inspection.

This reference model is consistent with original ThirdAge's C4 request and C5
wait/ack accesses, but does not prove event latency, exact cadence, DMA ordering
or B-register semantics. In particular, GP-before-EP call order does not prove
all asynchronous DMA transfers have finished before EP observes a frame.
ThirdAge's current passthrough has none of these execution/event bindings.
No reference behavior was copied into the live runtime.

Public sources:
https://github.com/xemu-project/xemu/blob/f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12/hw/xbox/mcpx/apu/dsp/gp_ep.c
https://github.com/xemu-project/xemu/blob/f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12/hw/xbox/mcpx/apu/dsp/dsp.c
https://github.com/xemu-project/xemu/blob/f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12/hw/xbox/mcpx/apu/dsp/dsp_c.c

Next: extend entry-point-aware GP/EP xrefs to every B0-B3 access, follow consumers
outside the inspected loop, and cross-check questionable instructions against
the toolkit and NXP manual. Do not force counter values or bypass initialization.

### GP image comparison for a joined replay

Compared the retained 8 KiB standalone GP dump and the pre-ACK shadow
bundle PRAM by padded word, then compared both to the shadow bundle's
scratch at the corresponding byte offsets. P:000..1FF matches across
both images and the first 0x800 scratch bytes. Every shadow PRAM word
at P:200..7FF is zero. The standalone dump has 1,367 nonzero words
there, of which 1,337 match contemporaneous low scratch at the same
offset after masking padding (1,486 total matches including zeros).
At P:200..203 the standalone words are 32/4E0/1C60/84, the shape of
a command-2 update header; the shadow's live scratch at offset 800
contains the different pending command-3 header.

The shadow capture copies the runtime's PRAM storage, whose bootstrap
transport reads padded words from scratch offset zero at reset release.
That explains why scratch-like words in the standalone image are not
evidence of separately executed firmware. These comparisons do not
identify the standalone dump's exact capture moment or establish the
relocated New Game reset image. A command-to-effects replay can pin the
resident range independently of the command payload, while any claim
covering the entire relocated initial PRAM still needs a paired dump.
