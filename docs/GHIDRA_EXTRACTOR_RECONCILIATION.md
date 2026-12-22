# GhidraExtractor reconciliation — 2026-11-03

Scope: review of the seeded CPU-x86 export, not another Ghidra run or a runtime
test. Source report retained in [extractor analysis](GHIDRA_EXTRACTOR_ANALYSIS.md).
Original XBE identity and private artifact locators are recorded there.
No function seeds, generated code, runtime, assets or historical manifests changed.

## Reconciled results

**IMPLEMENTATION / TEST RESULT:** Independently checked XBE, flat-image and
exporter-script SHA256 plus all five key artifact hashes in run-result.json;
all agree. The pinned seed hash matches current dump/analysis/disasm/functions.json.
Set comparison reproduces14,092 seed starts,14,126 Ghidra starts,38 additions,
4 omissions and34 additions contained in seed extents. Functions.jsonl reproduces
14,030 SUCCESS/96 FAILED; Failures.json gives95 THUNK exclusions and one genuine
decompiler failure at20637A. No repeat-export determinism or finalizer validation
was performed. Export counts are not independent function-boundary validation.

| Finding | Reconciliation / disposition |
| --- | --- |
| 34 contained additions | Consistent with prior overlap concerns; does not establish blanket containment repair. Keep as leads, not new functions. |
| Outside additions8003A,BC8E0,12C100,139C40 | Exported bodies look structurally plausible, but no direct callers in CallSites or incoming exact-address references in FunctionReferences. No runtime reachability established. Review original control flow, pointer/data references and section context before seeding. |
| MissingDE750,159930,16A230 | Original instruction checks below support direct-call entry points. Retain current seeds; exporter absence is incomplete coverage, not proof of invalid code. |
| Missing1F1D30 | Seeded as tail_jump_alias with no recorded callers. Exported bodies do not cover it. Remains unresolved; neither delete nor certify without original flow evidence. |
| Decompiler failure20637A | Tool recovery issue, not missing runtime implementation. Only prioritize if a playable-route dependency points here. |
| Successful export241988 | Flat image contains memory-unit device-path strings, matching the earlier original-XBE finding. Exporter nonetheless emits pseudocode. Success means a tool produced output, not valid executable semantics. |

### Original direct-call cross-check

**VERIFIED GUEST EXPECTATION / original executable analysis:** Read-only
Capstone5.0.9 decoding of seed-parent extents in the hash-checked mapped image
finds168925 CALL DE750,174CF0 CALL159930, and eleven CALL16A230 sites within
201400's seed extent:201575,20159F,2015CA,2015F5,20161F,20164A,201675,
20169F,2016CA,2016F1,201718. These establish encoded direct-call targets in
those decoded routines, not runtime execution frequency or correct full extents.
The Ghidra CallSites/FunctionReferences datasets contain no corresponding target
records for these missing starts. Do not use absence from those exports as proof
of unreachable code or a complete call graph. This retains a concrete conflict
for later targeted function/body recovery rather than changing discovery policy.

## Address and evidence boundaries

Functions.jsonl records entry11000 with rva0x11000 at image base10000; actual
base-relative offset would be1000. CallSites and FunctionReferences show the
same absolute-address spelling in their RVA fields. Use explicit address fields
as guest VAs and calculate relative offsets from the recorded image base;
do not feed mislabeled RVA values directly into PE/file-offset tooling. No
exporter schema fix or historical artifact rewrite performed.

Metadata's claimClass=OBSERVED/confidence=SUPPORTED are exporter annotations,
not canonical claim classifications or adjudication. This review classifies
export behavior as IMPLEMENTATION / TEST RESULT and original instruction
operations separately. Flat-loader permission loss and seed bias remain.

## Audio/native-playability reconciliation

Exported21E747 and21E8E3 corroborate the previously instruction-checked load and
update paths in [audio-service decision](AUDIO_SERVICE_DECISION.md): metadata
preparation precedes command3; command2 waits on its predecessor, publishes its
update and returns without a post-publication wait. These are not independent
live validation or proof that a native effects implementation is complete.

Use the new pseudocode/body/callsite material to navigate resource consumers,
parameters and the opening playable route, checking original instructions at
important boundaries. Do not promote a full function-map cleanup ahead of the
New Game/audio contract solely because a comprehensive export now exists.
No new evidence resolves effect identities/arithmetic, tone causality, precise
stall PC, live DSP completion, battles, progression or saves.

Next bounded use: inspect audio-resource callers and parameter destinations
against original instructions; record any exporter omission at a required edge.
The four-addition/four-omission reconciliation is a separate discovery backlog,
not authorization to regenerate or merge a repaired function map.

## Upstream v0.19.0 as comparative code-generation evidence

With the retail XBE and the same seed list, pinned XboxRecomp
d6c032e generated 14,092 dispatch entries, 130 unresolved stubs, and
127 reported unsupported instruction sites. Upstream e71693b
generated 14,016 dispatch entries, four unresolved stubs, and 12
reported unsupported instruction sites. Upstream added 370 entries
and omitted 446 relative to the pinned output. These are static
generator results. They do not measure gameplay coverage.

Thirteen pinned unresolved stubs appear in the upstream dispatch.
Twelve are classified by upstream as tail-jump aliases inside
pinned function extents. The other entry, 0x000851B6, is also inside
a pinned extent but is classified upstream as a tail-jump target.
The original XBE independently shows direct jumps from 0x000858CC
and 0x00085902 to 0x000851B6. This entry executes one x87 pop,
loads zero onto the x87 stack, and returns. Entry 0x000851B4
executes an additional pop before that suffix. Redirecting the
one-pop path to 0x000851B4 would alter the guest x87 stack.

The upstream code is retained under ignored dump/analysis as a
reference. The active runtime remains pinned. The remaining aliases
need original control-flow and caller-state checks before use.

A single project seed for 0x000851B6 produced 14,093 dispatch
entries and 129 unresolved stubs with the pinned generator. The
dispatch diff adds only this entry. The generated 0x000851B4
path still pops once before entering the common suffix, which
pops once, pushes zero, then returns. No gameplay test was run.

### Twelve remaining upstream aliases

The retail XBE bytes were decoded independently at each incoming
branch and destination. Every candidate is an instruction boundary
with at least one direct incoming branch. All twelve sit inside
existing pinned function extents.

| Target | Verified example source | Entry context |
| --- | --- | --- |
| 0x0003A2CC | 0x0003A3A0 | Reads live ESI and EBP, branches back to 0x0003A2B1 |
| 0x0007FF9B | 0x0008000D | Reads live ESI and EDI in a loop |
| 0x000810A8 | 0x00081098, 0x000810DB | Sets an SEH frame slot, calls the epilogue, returns with 16-byte cleanup |
| 0x00081B41 | 0x00082662 | Loads EDI from the active frame before the next alias |
| 0x00081B44 | 0x00081BB9 | Reads through live EDI |
| 0x00081FDC | 0x00082228 | Reads and modifies active EBP-relative locals |
| 0x00081FF7 | 0x000822E6 | Tests and updates active EBP-relative locals |
| 0x000853CD | 0x000853B7 | Tests live EAX and the existing stack |
| 0x00085C3E | 0x00085CA5 | Compares live ESI to an EBP-relative argument |
| 0x000886A4 | 0x000886BA | Calls the SEH epilogue and returns with eight-byte cleanup, with a backward edge from the same owner |
| 0x0008870D | 0x00088723 | Calls the SEH epilogue and returns with eight-byte cleanup, with a backward edge from the same owner |
| 0x001608D0 | 0x00160990 | Reenters a body that uses the existing stack and assigns EBP |

A joint seed trial removed the twelve unresolved stubs by name but
introduced fourteen others, including branches into the original
owners at 0x0003A2B1, 0x0008001D, 0x00082668 and 0x0008540A.
It also split the body at 0x00081B1B into multiple seeded
functions. The joint seed trial is rejected. A real branch target
inside an existing body is insufficient evidence for a standalone
seed that preserves the original control flow.

A focused pinned-generator trial added only 0x000810A8 to dispatch,
removed only its unresolved stub and changed only 0x00081085 among
existing lifted bodies. The conditional branch after the decrement
still tests the sign flag, then hands the active SEH frame to the
same exit used by the other caller. The exit sets [EBP-4] to -1,
calls 0x0007FF4F and performs the original RET 16 cleanup. This
seed is accepted at the static codegen level. The other eleven
remain unseeded pending a shared-body recovery that preserves
their incoming state and the owners' internal branches. Gameplay
validation is pending.

### Shared-body entry prototype

The pinned generator already emits all eleven remaining target
labels inside eight owner bodies. An ignored, post-generation
experiment routes each unresolved symbol to its existing label
through an explicit entry selector on the owner. The normal
entry follows the same prologue and original first label. The
alternate path inherits the published SEH frame when the owner
uses local EBP. ESP, other guest GPRs, and the x87 stack remain
in the existing runtime register backing. The wrapper itself
does not push a guest return address or consume guest stack.

The comparison used the pinned codegen output including the two
previously accepted seeds. All eight instruction-block sections
were byte-identical as generated C, all pre-existing dispatch
entries were preserved, and the sorted dispatch grew from 14,094
to 14,105. The exact eleven stub definitions were replaced,
reducing the unresolved count from 128 to 117 with no new stub.
Clang syntax checks passed for the four affected generated C
files, dispatch, and stub translation units.

Reproduce locally with .venv/Scripts/python.exe and the ignored
script dump/analysis/prototype_shared_entries.py, passing
dump/analysis/codegen-seh-exits/gen as input and a fresh ignored
directory as output. The generated summary belongs to the input
generation. Counts above were checked against the emitted tables.

This verifies the shared-body layout and compilation syntax.
The generated bodies still initialize their C-local flag
snapshots on entry. Runtime equivalence requires checking the
incoming EBP and flags, stack cleanup, and repeated transfers
from existing separately emitted interior entries. No game or
runtime test was run and the prototype is not in the normal build.

### Isolated caller-state checks

Clang compiled all six modified translation units to native
objects, including the dispatch and unresolved-stub files.
A direct XBE-byte control-flow scan of the eleven candidate
entries followed direct branches up to calls, indirect transfers,
and returns. In the explored prefixes it found no incoming
arithmetic flag read before redefinition. Four entries in the
0x00081B1B owner can reach REP STOSD at 0x00082190 with incoming
DF still live. The prototype leaves the pinned runtime's g_df
untouched. This scan does not prove flag equivalence across calls
or indirect transfers.

A native harness extracted the two alternate SEH suffixes,
their wrapper paths, and the pinned 0x0007FF4F epilogue from
the isolated generated output. It exercised nine synthetic frame
addresses for each entry with both DF values, for 36 cases.
ESP reached the expected frame plus 16 after the original RET 8.
The frame link, saved EDI/ESI/EBX, EAX and DF checks passed.
However, g_seh_ebp held the restored caller EBP while g_ebp
still held the callee frame. The stronger check that both
backings agree failed. This establishes a split in the harness,
with downstream caller impact still unverified.

Test sources and native objects are local under
dump/analysis/codegen-shared-entry-prototype. The nine other
entries have native compilation and bounded static coverage,
with runtime EBP, flags and stack cleanup still unverified.
No shared entries were promoted to the normal build.

### Downstream SEH trace and native/XBE differential execution

The direct return continuations at 0x00087C44, 0x00087C5F and
0x00088730 consume EAX or return using ESP. They do not read
g_ebp. The 0x00088725 route also passes through 0x00087C69,
whose continuation tests EAX and returns without an EBP read.
In the inspected 0x00085EEF and 0x00086190 caller bodies, frame
accesses use their existing local EBP. Those bodies republish
that local into g_ebp before subsequent direct calls, including
the paths through 0x00085F51 and 0x00086215. This bounds the
observed stale shared backing across the identified direct
caller chains. Indirect callers and paths beyond those bodies
were not validated.

The isolated comparison runs original XBE instructions with
Unicorn 2.1.4 and the pinned generated owner bodies in a native
DLL. It uses identical synthetic memory and input GPRs, a
sentinel in native g_ebp to distinguish it from the published
frame, and four combinations of incoming arithmetic flags and
DF. Each of the nine entries matched the original through both
first-branch outcomes, for 72 comparisons. The comparison
checks branch destination, all eight GPRs including local EBP
and ESP, DF and the guest-memory window at the stop point.
Native arithmetic flag values are not directly compared.

Six entries also matched all the way through a selected
original return, for 24 additional comparisons:
0x0003A2CC, 0x0007FF9B, 0x00081B41, 0x00081B44, 0x000853CD
and 0x001608D0. Return tests compare the post-cleanup stack and
restored register state. The two format-parser cases execute the
actual lifted SEH epilogue. The other three entries
(0x00081FDC, 0x00081FF7 and 0x00085C3E) are verified only
through the measured branches. Their selected routes call
further helpers before returning, and the harness traps calls
outside its implemented scope. Full-path DF use and repeated
transfers are also open. All output remains in the ignored
prototype directory. No normal-build promotion or game run.

### Complete return vectors for the final three entries

The isolated native DLL now includes the pinned generated bodies
for 0x00081B05, 0x00086605, 0x00085CC9 and 0x00083600. All
selected return paths also execute 0x0007FF4F. Other helper
paths still trap instead of supplying synthetic success.

For 0x00081FDC and 0x00081FF7, a one-byte buffered stream
exercises the real read and pushback helpers before the SEH
return. For 0x00085C3E, two TLS fixtures exercise the zero and
positive counter branches. Both use an already initialized TLS
record, and the positive path calls the TLS lookup twice and
decrements the counter. Native counters and Unicorn instruction
hooks independently confirm these helper invocations.

Each of these four complete return vectors matched across all
128 input combinations of CF, PF, AF, ZF, SF, OF and DF, for
512 comparisons. The checks compare original and lifted EBP,
post-return ESP, the other GPRs, outgoing DF, the guest stack
and fixture-memory window, and the exact helper invocation
counts. The XBE reaches the planted return address and the
native probe reaches the corresponding lifted return. The
probe does not synthesize or compare a packed output EFLAGS
word. Arithmetic flag effects are checked through the executed
paths while varying all seven incoming bits.

Reproduction uses sweep_alias_helpers.py and the isolated
alias_runtime_probe.dll under dump/analysis/codegen-shared-entry-prototype.
These are bounded differential vectors, with refill/allocation,
other paths through the owner, and live gameplay outside their
coverage. The normal build and pinned runtime were untouched.

### Muted shared-entry gameplay regression

Built a separate Release diagnostic in
dump/analysis/shared-entry-gameplay from the current generated
gameplay sources, the established Eregion diagnostic overlays,
and the pinned XboxRecomp d6c032e. All eleven alternate entries
were linked into eight shared owner bodies. The sandboxed build
uses a local asset junction and the replay writes to isolated
saves. The first launch stopped at asset lookup before that
junction was in place.

The corrected run reached New Game, the forest cinematic, the
first battle, the scripted defeat, the Idrial cinematic, the
returning statement-popup calls, Quest Journal updated, and the
optional Epic Scene prompt. Two popup returns kept their expected
ESP and the Eregion table words. The visible battle command
selected Attack and the target was Ringwraith Shadow Captain.
The HUD named Idrial and showed her model in the opening battle,
also visible in the older route diagnostic before the shared
entries. The retail actor-selection discrepancy remains open.

The run reached its time limit at the optional Epic Scene
prompt. Forward input was delivered before that prompt cleared,
so post-prompt movement was not verified. This route checks
tutorial progression and does not establish that every new
dispatch entry was exercised. The owned process exited. Both
baseline executable hashes and the pinned Git revision matched.

### SDK 5849 inventory comparison

The existing 726-entry SDK 5849 match inventory identifies the
same XBE SHA-256. Comparing the 370 upstream-added dispatch
addresses against it yields five matches at proposed SDK entry
addresses and eleven addresses inside proposed SDK spans.
Three entry matches have checked extents. MU_RemoveDevice at
0023AD51 and USBHUB_AddDevice at 0023FE0A have no indexed incoming
references in the inventory. XID_RemoveDevice at 0023E4A8 has
two indexed data references. The XID gamepad and IR processing
candidates at 0023E062 and 0023E0B4 still have unresolved
control flow. All five remain pending in the inventory.

Of the thirteen recovered former stubs, eight lie inside SDK
candidate bodies and zero match SDK entry addresses directly.
Seven of the eleven shared entries fall within candidates
named __input, __FrameUnwindToState, IsBadReadPtr, or
IsBadWritePtr. The previously seeded 000810A8 falls inside
__ArrayUnwind. These are owner-entry matches in the inventory.
The original XBE branch and caller-state evidence still supplies
the basis for the interior labels. This was a cross-check of
existing SDK byte-match results, with no new library scan or
label promotion.

### Independent SDK 5849 boundary verification

The local xapilib.lib hash matches the prior SDK 5849 inventory.
Each named i386 COFF code section was compared directly to the
corresponding original XBE bytes. All bytes outside COFF
relocation fields matched. Direct control-flow traversal covered
each full SDK span, with returns and external tails accounted for.

| XBE entry | SDK function | Size | Verified ending |
| --- | --- | --- | --- |
| 0023AD51 | MU_RemoveDevice | 53 bytes | RET 4 at 0023AD83 |
| 0023E062 | XID_ProcessGamepadData | 82 bytes | RET at 0023E0B3 or tail jump at 0023E0AD |
| 0023E0B4 | XID_ProcessIRRemoteData | 36 bytes | Tail jump at 0023E0D3 |
| 0023E4A8 | XID_RemoveDevice | 59 bytes | RET 4 at 0023E4E0 |
| 0023FE0A | USBHUB_AddDevice | 226 bytes | RET 4 at 0023FEE9 |

Both XID jumps have COFF REL32 relocations naming
XAutoPowerDownResetTimer. Both XBE destinations are 0003909C,
where the 27-byte SDK helper independently matches outside
relocations and returns at 000390B6. This resolves the
external-edge ambiguity recorded in the prior inventory.

The five seeds add exactly five pinned dispatch entries,
from 14,094 to 14,099, with 128 unresolved stubs in both
outputs. Existing lifted bodies compare equal. Clang syntax
checks passed for the two changed generated chunks and dispatch.
The findings establish boundaries and codegen coverage. Device
lifecycle behavior was outside this test. The generated output
is local under dump/analysis/codegen-sdk5849-five.

The five verified bodies also linked into the separate scoped-reset
gameplay diagnostic under dump/analysis/shared-entry-party-trace.
They occupy a dedicated generated source with five sorted additions
to dispatch. The previous tutorial-tested diagnostic is retained
as pre-sdk-third_age_recomp.exe in that directory. This verifies
linkage. USB device and controller behavior remain untested in
the updated executable.

The SDK-enabled diagnostic passed a muted smoke run through
replayed New Game input and opening movie entry. The scoped
reset succeeded, the New Game vblank delta was +1, and all
five pre-movie deactivation calls returned with Berethor in
slot zero. The run ended at movie entry. The host input
adapter is the default and this replay does not establish
execution of any of the five added USB/XID routines.

The two XID report handlers passed 440 isolated comparisons
against original XBE instruction execution in Unicorn. The
gamepad handler matched in 230 cases and selected the timer tail
in 160. The IR handler matched in 210 cases and selected the timer
tail in all 210. The fixtures varied report length, byte patterns
including the analog threshold, and incoming DF. The comparison
checked guest memory, eight GPRs including ESP, and normal return
versus arrival at the verified timer tail. The probe stops at
timer entry. USB transport and device lifecycle remain outside
this test. Local probe sources are under
dump/analysis/codegen-shared-entry-prototype.

The XID differential probe was extended through the original and
lifted inactivity timer helper. All 440 report vectors matched
through return, including 370 calls to the modeled KeSetTimer
boundary. Those calls matched the target, return address, all four
argument words and final stack cleanup. The boundary models the
stdcall return and does not run the host timer backend. The probe
and captured results remain under the ignored prototype directory.

A standalone native probe compiled the pinned KeSetTimer bridge
and shared timer-arm function directly from kernel_bridge.c.
With the XID helper's four argument words, a controlled host
clock, an initialized timer table and a real Windows event,
64 arm and rearm cases passed. The bridge set a six-hour
relative one-shot deadline, reused the same slot, reported
the previous armed state and reset the shadow event. The
worker thread was outside the harness. Expiration, DPC
delivery and live USB still require separate evidence.

The pinned timer worker and kernel_run_dpc passed 64 isolated
tests covering no early expiration, one-shot expiration, periodic
expiration and signaling without a DPC. A controlled 10 ms clock
drove the ordinary polling path. With a 25 ms deadline, delivery
first occurred at 30 ms. A 20 ms periodic timer subsequently fired
at 50 and 70 ms. The test callback checked its guest stack,
DPC/context/argument words and worker TIB. A real Windows event
and guest SignalState verified expiration signaling. This probe
uses synthetic worker allocation and dispatch and does not test
the live XID callback or Windows scheduler timing.

A muted 100-second RECOMP_USB run of the isolated gameplay build
initialized guest OHCI and completed the 20-byte XID descriptor
request on endpoint zero. The OHCI completion interrupt was
claimed. The interrupt endpoint descriptor then showed HeadP
equal to TailP in the captured records. No endpoint-one IN
report or entry into the five instrumented SDK routines was
observed. The trace therefore reaches USB enumeration, with
report submission and live XID callback delivery still open.
The owned process was stopped at its time limit. The local
capture is dump/analysis/live-xid-usb-f2aydcrz.

### Endpoint-one completion lost before guest delivery

The muted USB follow-ups supersede the earlier empty-queue
interpretation. The real XID descriptor was C1/06/4200 with 16
bytes. The later C1/01/0100 20-byte transfer was a control
request. The descriptor callback returned success, the title
observed the device change, and XInputOpen returned 80000289.
OHCI then consumed a 20-byte endpoint-one TD at 004F8EF0
with CBP 000002BB. Its payload destination resolved and the
report was copied.

The traced periodic completion first published 004F8EF0 to
HCCA DoneHead. Before the guest ISR, a control completion
published 004F8E30 over it while WDH was already set. The
control walk starts a new completion chain and its observed
successors were control TDs. The traced report completion
and lifted XID decoder never ran. Thus the first report is
queued and DMA completes, but the worker drops its done chain
when the periodic and control lists complete in the same
iteration. The local evidence is live-xid-done-4k068n73 under
dump/analysis. No runtime behavior was changed. The muted
diagnostics exited and both working playback hashes matched.

### Isolated OHCI completion-chain fix

**Verified implementation result.** The isolated gameplay worker uses one
done chain for periodic, bulk, and control completions per pass. It leaves the
published chain in place until the guest acknowledges WDH and continues
servicing the frame clock and pending interrupts.

A bounded muted USB run (local capture dump/analysis/live-xid-done-au8gxby0)
delivered successful 20-byte endpoint-one reports to the guest completion
routine and reached the lifted XID decoder at 0023E062 repeatedly. XboxRecomp
remains at d6c032e16a0f247ff19e1171ed959229370400f5. Both baseline executable
hashes matched their pre-test values. This test covers callback delivery in
the isolated build. It does not verify physical input, audible playback, or
original-controller timing.
