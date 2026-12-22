# Original-code audio ownership audit

2026-10-11. Original-code findings are static unless labeled otherwise;
diagnostic transport tests are synthetic. Live playback and workarounds unchanged.

## Opt-in format-aware effects transport (2026-10-12, latest)

Follow-up binding hardening: `dsp_exec_matches_processor` exposes read-only
VM identity. Scratch service and FIFO output reject mismatched caller GP/EP
configuration before any descriptor/payload access. Previously matching was
a caller precondition, not enforced. Synthetic tests cover both mismatch
directions, preserve DSP sentinel words and VM execution state, and report
diagnostic failure without service/EOL/next advancement. Effects checks now
total 1,765 in Debug/Release; all five CTest targets and 277,153 memory/DMA
checks pass both. This is not an observed title fault or a startup fix; no
original DSP playback, hardware timing or fresh listening result is claimed.
The source hashes in the preceding increment below are historical.

**IMPLEMENTED / VERIFIED (synthetic diagnostic tests, NOT silicon):**
`McpxDspDmaProbe.effects_msb` explicitly selects narrow 4BD0/4BD2 acceptance.
Default decoder callers and zero-initialized probes retain the old strict
profile. The extended decoder records sample format; diagnostic service uses
the tested padded24 conversion for both format 2 and existing format 6.
The payload-only transport and live runtime have no new format-2 binding.
Unknown bit-9 controls 59E0/59E2/59D2 remain rejected even with opt-in enabled.

1,731 effects transport checks pass Debug/Release: GP/EP, both directions,
format 2/6, profile on/off, independently owned SG pages, page crossing,
multiple ring wraps, three/four-word counts, offset writeback and EOL after
copy. A later denied page leaves payload/DSP words/descriptor offset/next
unchanged; diagnostic failure bit is set, not EOL. Frame bit survives EOL W1C.
Existing broader memory/DMA tests pass 277,153 checks per build. All five
registered interpreter CTest targets pass both configurations.

**OBSERVED (bounded original bootstrap regression):** Both builds retain GP
100,000 instructions / 574,858 modeled cycles at P:121 waiting on original
59E0, serviced=0, exit 3; EP faults CA=0/P:2F3 at 62 / 340, exit 2.
Private `effects-transport-regression-20261012-*` logs record the comparison.
No original effects transfer/sample output or hardware timing is demonstrated.
No game window launched in this increment. Existing Release game executable
is unchanged; no listening/A/V revalidation or workaround removal.

SHA256 source identities:

- apu_dsp_dma_descriptor.h: `9BEFDEB19BC9E97F9D456923F36C888F4111A8E6A3533A491E01B42E54CC0EA8`
- apu_dsp_dma_probe.h: `977064B812E904DBABF6F0AC80D9B44E4DA4DCD77CA8C0053B0AFBCB2794147E`
- effects_transport_test.c: `63108675723CE65DC1D27603632058FBF68C86542CF3200EDAB17AF5C7F7E062`

**UNRESOLVED:** original GP bit 9, EP CA, real DMA/event scheduling, live
allocation leases/coherence, full effects state and FIFO consumption. Next
use of this profile requires captured descriptor/backing validation, not
manually bypassing original initialization to claim effects playback.

## Effects sample-format foundation (2026-10-11, latest)

**VERIFIED (original static dataflow):** The captured effects initialization
P:522/528 supplies controls 4BD2/4BD0 to P:580, which writes control/count/
scratch offset at descriptor +1/+2/+4. P:60A computes another descriptor's
offset from source+4 minus X1, aligns it with FFFFF0, and adds source+6+1
while negative. This establishes a 16-byte offset alignment/wrapping dependency,
not a full DMA format or timing specification. Other fields depend on effects
data; no concrete descriptor from executed effects is captured.

**VERIFIED (public RE description, NOT independent hardware validation):**
[Xboxdevwiki DSP](https://xboxdevwiki.net/DSP) distinguishes padded formats
2 (sample in high three container bytes) and 6 (low three). Each uses four
bytes per DSP word; input padding is ignored and output padding is zero.
The page explicitly warns DMA documentation is incomplete and little tested.
Pinned xemu instead groups formats 2/6 and masks low 24 bits, so its conversion
is not an independent confirmation of that documented distinction.

**VERIFIED (isolated implementation):** `apu_dsp_padded24.h` implements only
these two byte conversions. No descriptor acceptance, DMA service, IRQ, ACK,
guest completion or live binding is changed. Invalid formats, null arguments
and oversized DSP words reject before writing outputs. Debug/Release each
pass 786,472 checks: 65,536 sample patterns per format, byte positions, zero
and FF input padding, exact documented example, unsupported/no-mutation cases.
All four registered CTest targets pass both builds. No listening/A/V claim.

4BD0/4BD2 and 59xx remain rejected by the controller. Next step is explicit
format-aware transport/preflight testing before admitting the narrow 4BD
profile. GP bit 9 and EP CA remain separately unresolved.

## Offline mixed-owner backing foundation (2026-10-11)

### Captured effects entry-flow audit (2026-10-11, latest)

**OBSERVED (bounded preserved-playback run):** A read-only external sampler
resolved GP scratch SG table and each payload segment through unique original
allocation records. Nine samples, from 0.422 through 38.422 seconds, captured
the same 1,248 padded 24-bit program words from scratch 818. Shared header
before/after each read matched `[50,1248,7264,132,0,0]` (decimal). All nine
payload SHA256 values equal
`1C3B25324C4CDCA08DDD5DF855B25865F46CC91F54D5674CE685D6325551D48D`.
Non-atomic sampling and unchanged headers do not prove a coherent snapshot,
allocation lifetime, original DSP DMA execution or hardware acceptance.

Queue reached count/index 15/15 at 38.422 seconds, UI 4040 ms. The sampler
stopped its single owned process at 46.438 seconds after the post-milestone
interval; no relaunch. This is no new human listening or measured A/V result.
Existing runtime code/executable was unchanged. The initial Python launcher
alias failed before launching anything; the bundled runtime ran the sampler.

**VERIFIED (analysis-only composite, static):** The captured words were placed
at P:171..650 in a separate private analysis image according to the original
command-loader destination. This image was NEVER executed or used to bypass
DMA. Ghidra followed flow from P:171, exposing effects-local helpers:

- P:522 loads control 4BD2; P:528 loads 4BD0; both call P:580 with
  A1=10 hex (16) and A0=0, with different Y0 loop counts.
- P:580 constructs descriptor links, control at +1, count at +2 and initial
  scratch offset at +4; later initialization fills additional fields.
- Local DMA submission at P:642 writes D4 and waits through P:63D for C5 bit 7;
  P:63F acknowledges that bit. These are separate from bootstrap DMA helpers.
- The analyzed effects listing reported no references to bootstrap helpers
  P:DB/EB/133/144. This is not an exhaustive indirect-call or execution trace.

**VERIFIED GAP:** 4BD0/4BD2 are not accepted by the current diagnostic decoder.
They differ from the accepted 5BD0/5BD2 by bit 12, not bit 9. Their appearance
does not establish either bit's semantics. Do not treat them as aliases without
format/transport evidence. Effects execution may require additional payload,
state, descriptor profiles and opcode coverage beyond this program capture.

Private evidence: `dsp-effects-owned-20261011.json`, matching `*-effects-*.bin`,
`prepare_effects_analysis.py`, `DspEffectsAudit.java`,
`dsp-effects-entry-audit.txt/.log`, `dsp-effects-analysis-composite.bin` under
`dump/analysis`. The new Ghidra analysis project is separate from bootstrap
projects. No forced ACK, passthrough or unknown-register validation changed.

### Independent GP bit-9 constructor comparison (2026-10-11)

**VERIFIED (original static instructions):** Read-only Ghidra audit extends
the inspected GP region through P:170 and independently confirms:

| Entry | Control | Count source | DSP/scratch source |
| --- | --- | --- | --- |
| P:DB | 59E0 | R3 | R1 / R2 |
| P:EB | 59E2 | R3 | R1 / R2 |
| P:133 | 5BE2 | fixed 20 hex (32 words) | R1 / R2 |
| P:144 | 5BE0 | fixed 20 hex (32 words) | R1 / R2 |

All four construct end-of-list descriptor links from R0. Both bit values occur
in the SAME GP image, in both directions. Thus processor identity and transfer
direction alone cannot explain the distinction. Fixed-count correlation is
not evidence of burst length, priority, interrupt or data-conversion semantics.
The separately recovered GP circular output constructor uses 59D2 with a
32-word count, so count alone also does not distinguish all observed forms.

Existing analyzed call references show P:7/P:7E/P:90 calling P:DB and
P:E/P:19 calling P:EB; no references to P:133/P:144 were reported in that
listing. This is NOT proof they are unused: dynamic effects, indirect callers
and unanalyzed code are outside that reference inventory. No new reachable
bit-9-set GP transfer was demonstrated. Unknown controls stay rejected.

Private evidence: `DspGpBit9Audit.java`, `dsp-ghidra-gp-bit9.txt`, and
`dsp-ghidra-gp-bit9-fixed.log` under `dump/analysis`. Ghidra used `-readOnly
-noanalysis` and discarded project changes. Initial settings selection failed
to load the DSP language; that failed attempt supplied no valid evidence.
Correct private APPDATA root is `dump/analysis/ghidra-dsp-home/config`.
Entry-aligned Release disassembly at P:133 independently agrees with the
constructor listing. No live execution, audio claim, source runtime changes,
DMA acceptance, command completion or workaround removal in this audit.

**VERIFIED (synthetic tests only):** Added diagnostic-only `offline_backing.h`
and `dsp_backing_test`. Immutable physical ownership spans resolve the table
and each payload page independently. Ambiguous/overlapping physical records,
null/empty spans, 32-bit address overflow, missing ownership, writes to read-only
spans, masked-address aliases and cross-allocation single-span requests reject.
The latter is a diagnostic adapter limit, not a hardware rule. A caller must
lease all host spans, freeze ownership records and serialize writers throughout
SG preflight and copy; this helper does NOT establish those lifetime guarantees.

33 checks pass Debug/Release: a synthetic read-only SG table points to two
independently owned pages; a cross-page read/write resolves each correctly.
A denied second-page write leaves the first page unchanged through existing
SG preflight. All three registered CTest targets pass both configurations.
No live allocator, physical aliases, game capture or DMA controller is bound
to this map. It is NOT a coherent live snapshot or original GP execution.

SHA256: offline_backing.h
`046F4E78473D6F2902743636892C2EDB6E8E10BCFA1CC61C306201CDF8432D88`;
backing_test.c
`1ECDA8505940B941FC2B40E2500AD9B7D7C93243751A7829ED0400A1ACB669AB`.

**VERIFIED (pinned reference source, negative result):** xemu commit
f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12 `dsp_dma.c` comments out `unk9`
with “What does this do?” and performs no corresponding behavior. Ignoring it
there is NOT evidence that ThirdAge's 59E0 may be handled as 5BE0. Original
constructors and the newly reached descriptor establish use, not bit meaning.
Unknown 59E0/59E2/59D2 remain rejected. No original command clear, completion,
CPU ACK, real DSP samples or fresh listening/timing verification in this increment.

## Original EP stereo output and circular scratch transport (2026-10-11)

**VERIFIED (original EP instructions):** A targeted independent read-only
Ghidra listing covers P:214..303 and P:324..439. Private artifacts:
`dump/analysis/DspEpDmaAudit.java` and `dsp-ghidra-ep-dma.txt`. The existing
EP analysis project was opened with `-readOnly -noanalysis`; changes discarded.

- P:324..439 requests five 256-word scratch reads into X:000/100/200/300/400.
  Command helpers P:224/P:260 construct controls 5BE0/5BE2. P:276 converts
  the scratch word offset to bytes with a left shift of two.
- P:422 requests command 8 with R0=400, N0=100 and N1=0. P:1D3 accepts
  N1=0 and sets N2=1, N4=0. P:2B1 constructs interleaved FIFO control
  `603 | (R1<<5) | (N0<<14)`, count `(N0<<4)+N2`, and DSP address R0.
  The FIFO selector is zero in the inspected original table. This yields
  control 400603, count 1001 and address 400: 256 blocks, two channels,
  step 256, reading X:400 and X:500, for 1,024 output bytes in 16-bit format.
- P:29A constructs the noninterleaved 16-bit FIFO profile 4602|(R1<<5).
  P:2E1 submits the P-memory descriptor through its 2800 unified alias and
  waits for DMA EOL unless the caller requests the inspected asynchronous form.
- Other command forms can add N4<<14 to descriptor word 3. That flag remains
  unidentified and rejected; it is NOT silently decoded as Y-memory selection.

These are static construction/dataflow facts. They do not demonstrate that
the original interpreter has executed this output path, produced correct DSP
samples, or matched frame/interrupt timing. B2 still faults earlier in boot.

**VERIFIED (isolated tests):** `apu_dsp_fifo_transfer.h` now handles the narrow
16-bit output profile and is connected only to `McpxDspDmaProbe` explicit
service. Sample pairs are interleaved and truncated to little-endian 16-bit;
all DSP addresses and SG segments are validated before payload copying.
FIFO current/next/EOL are published only after successful transport. The
caller must supply a matching GP/EP VM and stable, serialized backing. No
live device registers, FIFO consumption, host audio, clocks or IRQs are bound.
Unknown controls and invalid/odd counts fail, not silently skip successfully.
[Primary DSP RE format/ring descriptions](https://xboxdevwiki.net/DSP) are
incomplete hardware evidence; these tests establish the diagnostic profile.

Circular scratch transport also supports 5BD0/5BD2 with byte wrapping,
inclusive limits and explicit descriptor offset writeback. Original GP 59D2
and command 59E0/59E2 still fail closed because bit 9 remains unknown. Thus
the earlier blanket "circular unsupported" note is superseded only for the
tested 5BD profile, not the actual GP command/output descriptors.

Final Debug/Release `dsp_memory_test` each pass 277,153 checks, including the
original EP descriptor fields with synthetic samples; last-five-word descriptor
placement; independent FIFO/scratch tables; whole-transfer rollback after a
later SG failure; and observational status polling. No genuine command ACK,
original-effects execution or audible interpreter playback is established.

## Evidence and scope

Local `dump/game_files/default.xbe` SHA-256:
`A45CA85284A12B86877EBE37E9E86741F166207BFC5A4355DF990FA341A2485D`.
Ghidra 12.1.3 used the existing mapped-image StartupReview project, with
`-readOnly -noanalysis`, targeted function recovery and 20-second per-function
decompilation limits. All five requested routines produced decompilations and
instruction listings. Project changes were discarded. Original instructions
were cross-checked against the existing private DSOUND assembly listing.
Private script/output: `dump/analysis/ThirdAgeAudioOwnership.java` and
`dump/analysis/thirdage-audio-ownership.txt`. Neither belongs in Git.

## Retained metadata before publication

**VERIFIED (original instructions):** Routine 21E747 saves its ECX object in
EDI, follows object+8 -> +10 -> dereference to the shared base, then computes
metadata source `shared+818+4*(shared[804]+shared[80C])` at 21E75A..769.
It computes allocation length `((metadata[0]-1)<<5)+28` (hexadecimal constants,
32-bit guest arithmetic). It releases previous object+20 through 21E550,
clears that field, allocates through 21E4E8 and stores the result at object+20
at 21E79F. Null returns 8007000E.

After intermediate preparation succeeds, 21E890..8AA copies that calculated
byte count from the metadata source into object+20 using MOVSD/MOVSB. Only
then 21E8AC writes command 3 to shared+810. The loop 21E8AE/B1 waits for zero;
21E8B3 returns success after the wait. This establishes local publication
ordering, not genuine DSP completion under the current forced-ACK fallback.

## Output pointer is completion-gated

**VERIFIED (original instructions):** Caller 21E9B4 copies input fields at
800/804/808/80C/814 into shared state. It calls 222DDA at 21EA1E with the
input region following the 818-byte prefix, then calls 21E747 at 21EA29.
It checks the result at 21EA2E/30. On nonnegative return only, 21EA39/3C
optionally publishes object+20 through the supplied output pointer; 21EA44
copies six shared dwords into object+24. ECX object flow and RET cleanup are
instruction evidence; inferred decompiler argument names are not authority.

## Separate payload preparation and backing

**VERIFIED (original instructions):** 21E747 calls 222E02 before metadata
publication. That helper builds eight-byte entries at 222E84..EA4, with an
indirect physical-address query and zero second dword, advancing the source
offset by 1000. At 222EB2 it writes FE8020D4. Symbolic API identity and full
ownership/coherence of these tables still require tracing the imported calls.

21E747 invokes 222F80 on an initial metadata-adjacent span and then per-entry
payload spans before its retained copy. 222F80's source/destination arguments
are distinct: its byte loop reads source-relative bytes and writes transformed
bytes to the destination at 223042. It calls 222F53/222EDA for helper state.
This is not a plain memcpy. No algorithm identity, cryptographic correctness,
complete bounds proof or hardware-consumption result is inferred here.

## Follow-up: payload copy and page-lock boundary

**VERIFIED (original instructions and read-only Ghidra):** 222DDA resolves
`*(object+10)` as its shared destination base, adds its first stack argument
as a byte offset, reads its second stack argument as source and its third as
byte length. MOVSD/MOVSB performs the copy synchronously; RET C removes those
three arguments. At 21EA1E these are offset 818, input+818, and input length
minus 818, respectively. Thus this inspected span is copied into shared
backing before 21E747 publishes command 3. No complete validation of length
underflow, allocation bounds or all other references is implied.

The Ghidra audit now includes eight entries, adding 222DDA, 222EDA and 21C633.
Both local XBE copies have the recorded identical SHA-256. 222EDA updates two
global helper-state dwords at 225360/225364 using shifts/XORs and optionally
copies state bytes to its output. This does not establish transform parity.
Wrapper 21C633 calls 21E9B4 then sets/clears object+80 bit 0 according to the
return sign; it does not free the input in that body. Its caller 21C751 also
does not free that input in the inspected body. Further outer lifetime recovery
remains necessary; absence here is not proof of no frees elsewhere.

**VERIFIED (runtime source):** Imported physical-address and page-lock calls
correspond to ordinals 173 and 175 in `kernel_thunks.c`. Original 222E02 locks
the new backing before constructing physical entries and unlocks old backing
before releasing it. `kernel_memory.c::xbox_MmLockUnlockBufferPages` currently
only logs a stub. This identifies an unimplemented lifetime operation, NOT a
proven cause of the B2 fault or unstable pages. Fixed host backing may already
provide some stability; actual allocation/free/reuse and alias coherence must
be checked before introducing locking behavior. No kernel/runtime code changed.

## Follow-up: distinct pool and contiguous physical domains

**VERIFIED (original instructions):** Scratch-growth helper 222E02 calls
21E422, which calls ExAllocatePoolWithTag through 241B14. It is NOT the
contiguous allocator wrapper 21E481. Release helper 21E469 tail-calls the
pool-free import after bookkeeping.

**VERIFIED (runtime source):** Translated pool dispatch in `kernel_bridge.c`
uses `xbox_HeapAlloc(size,16)` / `xbox_HeapFree`, not the native host allocation
helpers. `xbox_memory_layout.c` places this heap at XBOX_HEAP_BASE in low guest
RAM and reuses eligible free blocks. `xbox_MmGetPhysicalAddress` subtracts the
contiguous virtual base only for addresses in that arena; low pool addresses
pass through unchanged.

`src/main.c` binds DSP memory solely to `xbox_GetContiguousMemoryBase`.
`apu_dsp.c::dsp_resolve` bounds-checks the numeric physical address against
that bank and returns `dsp_memory+physical`, without a low-pool-domain lookup.
Therefore a pool physical address within that numeric range resolves to
contiguous-bank bytes, not the pool bytes from which the guest constructed it.
This is a source-demonstrated domain mismatch for the audited growth path,
not a measured live misread or explanation of the earlier B2 instruction fault.
Previously successful bootstrap loading proves only its tested mapping, not
all scratch-growth payloads. Simply enabling page locks will not fix this
address-domain selection.

Next replacement must explicitly resolve allocated low-RAM pool ranges versus
contiguous ranges, with ownership/lifetime and overlap policy established by
the runtime model. Do not mask addresses or choose whichever bank is nonzero.
No resolver change is made in this audit; preserving the working bootstrap
mapping requires independent synthetic and captured-table validation first.

## Follow-up: scratch table and payload have independent owners

**VERIFIED (original instruction flow, read-only Ghidra cross-check):**
223917 constructs sixteen allocation records at `225368 + index*10` (hex).
Each 223A47 call passes that record to 22369D, which obtains contiguous memory
through 21E481, stores virtual base at record+0 and physical base at record+4.
The loop advances ESI by 10 at 223A7E and stops at 100. Record size lives at +8.

222CD5 selects allocation-record offset C0 when object+8 equals 1, otherwise
E0. It places the selected record address at object+10 and the next record
address at object+0C. For the mode-1 path, the table record is therefore
225438 (225368+D0): the global used by 222E02 is that record's virtual-base
field, not a separate arbitrary table owner. 222D64 publishes the next record's
physical-base field to FE802040. Initial entries are written using 223660's
physical page walker; later 222E02 appends pool-derived physical pages into
this same table. This is a MIXED-owner table/payload path.

Consequently selecting a bank once from the table address and reusing it for
every payload page is insufficient. Descriptor-table backing and every page
payload require independently validated ownership. A successful contiguous
bootstrap says nothing about the appended pool pages. The existing SG transport
already accepts a resolver per accessed range, but the production resolver
does not yet supply the required domain selection.

The private audit now covers thirteen entries, including 222CD5, 223917,
22369D, 223660 and 2235E9. No original table was captured or traversed against
live allocation records in this increment; static ordering is not DMA completion
or a safe lifetime lease. No live code or default mapping changed.

## Bounded allocation-record observation (2026-10-11)

**OBSERVED:** External read-only sampler `dump/analysis/dsp_baseline.py`
with `--scratch-ownership` recorded the sixteen original allocation records
and table entries at startup-queue transitions. Private result:
`dump/analysis/dsp-scratch-ownership-20261011.json`. Reads are non-atomic and
are observations, not allocation leases or a fully coherent DMA snapshot.

Queue count/index reached 15/15 at 38.486 seconds, UI 4040 ms. Owned process
stopped at 46.52 seconds after the eight-second post-milestone interval; no
relaunch or remaining game process. This was the existing Release executable,
not a newly rebuilt full game; no fresh listening or measured A/V parity claim.

At that milestone GP table record 13 had physical base 5095424, size 4192
bytes (524 entries); EP record 15 had physical base 5193728, size 152 bytes.
Both table VAs equaled physical+80000000. GP's first four physical entries were
5046272,5050368,5054464,5058560. Its last eight reserved entries were ZERO;
all second descriptor dwords were zero. Therefore this observed menu startup
does NOT demonstrate appended pool-backed scratch pages or a live misread of
them. The earlier source-demonstrated growth-path mapping mismatch remains a
future integration requirement, not a proven active failure in this run.
No payload bytes were copied by this observation mode, and live mapping stayed
unchanged. Next: observe the growth call itself or a later required path before
claiming this mismatch is exercised by ThirdAge startup.

**OPEN:** Trace further outer caller/free sites; identify
all physical aliases and payload lifetime, and recover the original DSP write
that genuinely clears command 3. Retained metadata is NOT proof the complete
effects payload has been consumed or can be freed. No gates were bypassed,
no runtime code changed and no game launched in this audit.

## GP command-3 acknowledgement recovered (2026-10-11)

**VERIFIED (original instructions, independent read-only Ghidra listing):**
Private `DspGpCommandAudit.java` generated `dsp-ghidra-gp-command.txt` from
`dsp-ghidra-gp.bin`; the project changes were discarded. This supersedes the
open request above to locate the DSP clear, not the remaining lifetime questions.

- Initialization at P:2..E constructs descriptor X:6 to read six words from
  scratch offset 800 into X:0, and descriptor X:18 for the reverse transfer.
- P:5C..5E submits descriptor 6 and waits through P:126 before reading X:4.
  Scratch offset 810 therefore corresponds to the original CPU command word.
- For command 3, bit 0 selects P:68..82: clear working storage, construct
  descriptor X:12, then load X:1 words from scratch 818 to unified address
  2971 (P:171 under the existing unified-address mapping).
- Bit 1 selects P:86..94: construct descriptor X:C using destination
  X:0+80, scratch offset X:2, and count X:3; submit and wait again.
- P:96..98 clears X:4. P:99..9B submits descriptor 18 and waits, transporting
  the cleared command back to shared scratch. A local clear alone is NOT the
  CPU-visible acknowledgement. P:37 subsequently calls P:171.
- P:126 stops/freezes the DMA controller through P:10A, writes D4, starts it
  through P:118, then waits for C5 bit 7 at P:121 and clears that bit via W1C.
  These instruction dependencies do not establish real transfer latency.

**VERIFIED GAP:** Constructors P:DB and P:EB emit controls 59E0 and 59E2.
`apu_dsp_dma_descriptor.h` currently accepts only 5BE0/5BE2, so the diagnostic
DMA implementation cannot execute this original command path. The difference
is bit 9. The existing regression bit-mutation loop already rejects 59E2.
Accepting these controls without establishing the differing bit's behavior
would not be a verified replacement. The bootstrap also constructs 59D2
output descriptors, a separate unsupported circular-transfer requirement.

**UNVERIFIED:** bit-9 semantics, real DMA/interrupt scheduling, coherent shared
memory backing, and live command completion under the interpreter. The earlier
B2 peripheral fault still occurs before this handler in isolated execution.
This static trace neither removes that fault nor proves audible interpreter
playback. No live workaround was removed; working audio/video is unchanged.

### Unsupported-control safety regression

**VERIFIED (2026-10-11):** Isolated Debug and Release `dsp_memory_test`
both pass 158,726 checks. Added explicit transfer-level coverage for 59E0,
59E2 and 59D2 on both processor fixtures: each is rejected without modifying
payload bytes, DSP program words, DMA state or interrupt state. This is a
fail-closed regression, NOT implementation of those controls. No game launch,
listening test or A/V timing comparison was performed in this increment.

Targeted online searches did not produce a verified MCPX bit-9 definition.
Unrelated DSP DMA manuals are not evidence for this MCPX-specific control.
The original command trace establishes use and ordering, not the meaning of
every control bit. Next implementation work must distinguish transfer data
semantics from control-bit effects before relaxing decoder validation.

### Shared-command transport boundary regression

**VERIFIED (2026-10-11):** Debug and Release isolated memory/DMA suites pass
164,932 checks. A new synthetic six-word read/local-clear/writeback fixture
checks both GP and EP: 1,024 status polls after a local clear leave the shared
command block unchanged and publish no completion. Explicit DMA service then
copies the block back, clears only the selected command word, and publishes
EOL; W1C acknowledgement and an inactive service attempt do not repeat copying.
The fixture deliberately uses supported 5BE0/5BE2 controls, not original
59E0/59E2. It verifies diagnostic transport separation, NOT original command-3
execution, loaded-effects correctness, real latency, or hardware interrupts.
No production runtime behavior changed. The public DSP wiki fetch timed out;
no missing documentation was treated as evidence that bit 9 can be ignored.

## Command-3 synchronization follow-up

The retail XBE original thunk words at 241B54 and 241A60 are 800000A0
and 800000A1. They resolve to KfRaiseIrql and KfLowerIrql. The original
21C410 raises to level 2 when the observed guest level is below 2;
21C432 restores the saved level when the helper raised it. This pair
brackets the reset call 23B8F in the 21EBF2 path. The Windows bridge
updates a thread-local level in kernel_hal.c. It does not exclude the
separate bridge timer thread, whose vector delivery takes a vector lock
after the device poll releases its device lock. The guest IRQL branch
therefore cannot supply cross-thread exclusion for a live load lease.

A second static teardown entry, 223B74, calls 2237A5 directly and may
then free the containing object. The 2237A5 body destroys children,
walks the allocation records, conditionally frees each owned address
and clears its VA, PA and length. There is no GP reset in those two
recovered bodies. This is static evidence that invalidation coverage
must account for teardown independently of a GP reset signal. Live
reachability of that second entry during the New Game route and
protection inherited from its indirect caller remain open.

The contiguous allocator is a monotonic arena, but its mapped bytes
outlive the allocation records. Addressability cannot distinguish an
active command from a stale request. The contiguous command staging
path needs a synchronized record-and-table lifetime, whereas sustained
effects also needs the separately managed recyclable pool. No runtime
change or new test run accompanied this audit.

### Vector-5 deferred work boundary

The retail thunks at 241A88, 241AF4 and 241BA4 are ordinals
107, 119 and 153 (KeInitializeDpc, KeInsertQueueDpc and
KeSynchronizeExecution). Original 21F57A initializes object+4C8
with callback 21F38E; the vector-5 ISR queues that object on
status bit 0x40. Callback 21F38E enters 21F2F2, which uses
KeSynchronizeExecution to run 21EE2F with interrupt object 2252E8.
The synchronized routine exchanges pending bits at object+4B8
and accumulates them at object+4C0. The subsequent 21EDB6 service
and +4C0 clear execute after the synchronization call returns.

The bridge releases the queue lock before invoking the callback
and acquires the vector lock only around the synchronize routine.
The direct ISR append branch remains covered by the vector lock.
Taking that lock does not exclude the entire DPC. The inspected
callback tag/path establishes lock scope but does not establish
a DPC mutation of the four command-load entries or a live race.

### GP table capacity and published limit

Original GP setup passes the reserve argument 0x204 to 222CD5.
With the observed table allocation size 0x1060, the function
derives 524 entries, starts its fill at index zero, and writes
the limit as total minus reserve (8 at this initial setup).
222D88 starts subsequent writes at the previous total minus reserve,
decreases the reserve by the number of entries it installs, and
publishes the resulting total minus reserve. 222E02 uses the
same base index and adds the grown pool length shifted right by 12
to compute its limit publication. Applying this expression to the
captured relocated object (524 total, 512 reserve, pool size 0x5D000)
predicts register value 105 (0x69). This value was observed in the
separate startup pre-ACK bundle. The relocated publishing-thread trace
did not capture the register, so 105 remains derived for that run.
A table capacity of 524 and a fixture limit of 523 do not establish
that the guest mapped that many entries.

The key base-page writer is the initialization loop 222D30..222D58.
For the captured object, append and growth begin after those first
four pages. The DPC portion outside the vector lock calls 21EDB6,
which includes indirect notification callbacks. The inspected direct
instructions provide no evidence that this DPC overwrote the base
pages. Indirect callback coverage and concurrent reinitialization
remain separate from that scoped observation.

### Command slot publication and host synchronization

The lift stores command 3 and polls it via MEM32, which is a volatile
dword access through XBOX_PTR. The existing startup compatibility handler
uses a plain uint32_t pointer based on ram_ptr and clears a nonzero
word. The runtime's SG resolver instead starts from dsp_memory, set
to the contiguous bank separately. The old pre-ACK bundle has a
pointer-identity check for its sampled startup command. The relocated
service still needs a matching active owner and lifetime before choosing
either view as its publication address. Volatile polling keeps the guest
read explicit but supplies no allocation lease or command generation.

For subsequent implementation, test publication after runnable state
installation and verify the poll sees completion. A conditional store on
the word value alone cannot distinguish two requests that both use the
value 3 and the same reused address. Require a request identity under the
same serialization as teardown, and test rejection of stale generations
without changing the new slot. A synchronous publishing-thread prototype
can simplify the write-to-poll ordering, but must still validate shared
mapping lifetime against the separate timer/APU threads.

The publishing-thread New Game probe directly read GPSADDR=01714000
and GPSMAXSGE=105, matching record 13 and the limit derived above.
It re-read both registers after payload and descriptor comparison.
The matching snapshot staged 1,248 program and 1,656 resource words.
This replaces the prior inference for this run with measured values,
but individual reads are not a coherent lock-held transaction. The
muted process was stopped after the result. No guest writeback.

The opt-in lock-held snapshot repeated the relocated New Game test.
Under the APU device lock, it verified bootstrap state, GP table base
and limit, and the four load SGEs. The DSP resolver's scratch source
was the same host pointer as the CPU's contiguous view. Reading all
11,640 bytes via scatter/gather under that lock matched the publishing
thread's separate copy, and shadow staging succeeded. Both temporary
source overlays were restored after linking and the launcher stopped
the muted game after capture. The device lock does not serialize
guest direct record/table writes or pin those allocations. No
command completion was published.

The runtime now tracks a GP mapping epoch under the APU lock. GP reset
and bootstrap, GP table address/limit stores, device reset, and replacing
DSP backing advance it. EP-only reset/bootstrap and a repeated GP reset
release without a new edge do not advance it. The DSP memory regression
exercises these device operations and passes 277,162 Release checks.
The separate publication probe can report the epoch from its lock-held
snapshot; its gameplay build compiled and the temporary overlays were
restored. The epoch tracks device-side invalidation only. Guest record
teardown and direct descriptor rewrites still require separate lifetime
and request identity checks. No live test or completion accompanied
this change; the preserved playback hash matches its checkpoint.

A muted publishing-thread run validated the device epoch before and
after private staging. Both locked snapshots reported epoch 18 at slot
81708810 and returned the same 11,640 request bytes through the same
four SGEs. Allocation records also matched the original read. The
diagnostic would return STALE if the snapshots differed. This run
exercised the accepted path only. It stopped after logging the result.
The gap between the locked snapshots allows concurrent guest writers;
this evidence does not let a live caller keep the guest mapping valid
through installation or writeback.

The locked New Game diagnostic now brackets six recovered guest mapping
routines (22369D, 223917, 2237A5, 222CD5, 222D88 and 222E02) with
nonblocking atomic writer accounting. The low half of the sampled
stamp counts active writers; the high half advances on entry and exit.
Private staging is rejected if either bracket is busy or the stamp
changes. The muted run observed 5A completed boundaries, no active
writer at either sample, and an unchanged device epoch of 18. The
build then reported successful shadow staging and the launcher stopped
the game. This establishes a stable measured interval for the
instrumented routines. Untraced writers and the interval after the
last check are outside this observation. No guest writeback or new
locking policy was introduced.

The opt-in diagnostic now acquires the APU lock first, then tries one
atomic guest-writer reservation against the prepared stamp. It refuses
an active or changed stamp. The tracked guest writers cannot enter
during the reserved copy. The fixed-size final copy uses the validated
contiguous host address; it does not allocate, log or call guest code
while reserved. The isolated guard tests cover nested writers, stale
stamp rejection, exclusion and release. The muted New Game run also
passed the reserved recheck at epoch 18 and writer stamp 5A. Its
owned process stopped after the result, and temporary source overlays
were removed. Guest record comparison after release is still an
observation, and the guard does not cover guest writers outside the
six wrappers. No live image install or completion is connected.
