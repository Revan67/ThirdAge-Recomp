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
