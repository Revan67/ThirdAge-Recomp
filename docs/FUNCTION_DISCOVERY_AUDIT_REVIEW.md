# Review of external function-discovery audit — October 22, 2026

Report-only review requested by the user. The supplied
[audit](FUNCTION_DISCOVERY_AUDIT.md) is comparative analysis, not authority.
Its original text is preserved. No runtime, detector, generator, generated code,
build, game inputs or canonical governance changed during this review. No game
was launched; the earlier input failure/high-pitched tone remains unresolved.

## Assessment

The audit exposes actionable translation/discovery problems, but its headline
and proposed blanket containment repair exceed its evidence. Accept its concrete
examples as investigation leads; do not accept every overlapping extent as a
proven phantom or infer complete indirect-call discovery from symbol closure.

## Independently checked

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Read-only regex measurements of the
current local generated files reproduce 14,092 dispatch entries, 130 unresolved
stub definitions, 457 stub invocation sites, 177 conditional sites and 639
overlapping consecutive extent pairs. No stub is in the dispatch table. These
are structural measurements, not runtime reachability or hardware evidence.

The pairwise overlap sum using min(end1,end2)-start2 is 218,492 bytes, versus
218,498 in the audit. Neither is a union-of-overlap measurement, and summing
consecutive pairs is not a count of every overlapping pair. This small numeric
discrepancy does not remove the concrete branch/stub problem.

**VERIFIED GUEST EXPECTATION / original executable analysis + implementation
comparison:** Original 22ADA branches backward to 228A0. The full generated
22850 body retains that as an internal goto. The separately emitted 22ABF
fragment calls sub_000228A0 and immediately returns in C. Its stub merely adds
four to guest ESP and does not execute the target block. If this fragment route
is reached with that branch taken, it does not implement the original branch.
Reachability in the failing controller/tone run is not established.

**VERIFIED GUEST EXPECTATION / original bytes:** At 241988 the XBE contains
ASCII strings for the memory-unit device path, including `\Device\MU_0` and
`\Device\MU_%x`. The generated 241988 body interprets those string bytes as
instructions; its apparent branches to 2419F6/241A06 are not evidence that the
guest expects executable kernel thunks there. The problem starts at data decoded
as code, not necessarily a missing thunk or a short real function.

Original 10E8F0 uses a byte-index map at 10E9B0 and 10E8F7 jumps through the
table at 10E99C. The purported 10E99A body decodes bytes beginning at/before that
table and manufactures the direct jump to E96AE9B6. This is stronger evidence
of code/data confusion than the audit's speculative computed-target explanation.
It does not establish that the spurious body is ever entered in live execution.

The stale src/recomp/summary.json reports 131 stubs while the current stub file
has 130. analyze_unresolved.py still embeds a section table containing XMV and
different addresses/sizes; it is unsuitable as a ThirdAge section oracle.
No cleanup or tool repair was performed under this review-only request.

Input XBE SHA256 reproduced:
a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d.
Preserved playback executable remains SHA256
1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09;
gameplay executable remains
82DF3EA1EA5D593A0577ED08B27DD2801303B17FE090811671EA20BE05850928.

## Claims requiring correction or qualification

1. **Static closure is not semantic coverage.** A defined no-op satisfies link
   closure. Unobserved indirect targets may still be undiscovered, and a complete
   table for registered entries says nothing about unregistered legitimate
   targets. Earlier missing runtime callbacks in this project demonstrate the
   practical distinction. Under-discovery and over-discovery can coexist.
2. **Overlap/containment alone is not proof.** Shared tails, aliases, multiple
   legitimate entry points, cold blocks, discontiguous code and coarse extent
   envelopes can overlap. Absence of a standard prologue is also not proof of a
   non-function; frameless code is valid. The memmove folded seed already warns
   against treating all entries identically. Preserve entry provenance and CFG
   ownership before deciding whether to fold, retain an alias or reject data.
3. **The audit contradicts itself about stub registration.** Section 2 calls
   stubs registered, but section 3b and the actual table show zero registered
   stubs. Direct generated calls can hit them silently; indirect calls to the
   same VA can instead miss dispatch. Report those paths separately.
4. **Its epilogue account is inaccurate.** In the worked taken branch,
   `sub_000228A0(); return;` returns immediately from the C fragment; it does
   not fall through loc_00022AF5 and execute that generated epilogue. The stub's
   four-byte adjustment is still problematic because this tail/conditional site
   did not push a new guest return address. Stack effects must be measured per
   call/jump route rather than described as one generic failure.
5. **Nondeterminism is unproven.** The 14,082 count excludes eight retained
   `_gen` bodies and generated xbe_entry_point. Counting all generated bodies
   gives 14,091. The 14,093 discovered entries are a different pipeline stage;
   generated/manual/entry handling must be reconciled before comparing counts.
   Repeated identical-input detector runs with matching tool/source hashes are
   needed to demonstrate nondeterminism. The audit itself elsewhere counts the
   dispatch as 14,092, not the 14,082 claimed in U6.
6. **Build provenance is misstated.** The preserved build/Release executable is
   the earlier playback reference, not a build of the current native-input tree.
   Current generation belongs to the separate gameplay candidate. Source paths
   and nearby summaries do not establish which inputs produced an executable.
7. **Sidecar limitations remain.** closure.py's sweep seeds four-byte-aligned
   offsets and still contains the false assertion that MSVC emits every x86
   instruction/function at four-byte boundaries. The report retracts alignment
   as a defect criterion, but that does not independently validate this sweep.
   The useful generated-C counts do not require treating the sweep as authority.

## Recommended next steps, not implemented

First establish bounded, opt-in runtime evidence for hits on the suspect
fragments/stubs and correlate it with controller polling and the reported tone.
Observe the existing execution path; do not replace it solely to measure it.
Keep the proven playback executable and original source/byte identities pinned.

Then fix one demonstrated route with focused tests: real CFG block ownership
and original frame/return semantics for 22850/22ABF, plus explicit string/table
exclusion cases for 241988 and 10E99A. Retain genuine alternate entries. Require
an adversarial shared-tail/alias case before generalizing any containment rule.
Compare generation and runtime milestones, not just reduced function/stub counts.
No causal link to the current input/tone regression is yet demonstrated.

## Follow-up: measured pass lineage and isolated counterfactual

October 22, 2026. User authorized following the audit leads without assuming
their correctness. No live game was launched because the reported tone remains
unresolved. Runtime hit evidence is therefore still unperformed, not a negative
result. Production detector/generator/runtime and generated files were unchanged.

The project-local sidecar research/audit_discovery_lineage.py wraps the existing
discovery-pass methods to record selected candidate/alias changes. It restores
the wrapped methods afterward, hashes input and detector source, requires a new
output directory below ignored dump/analysis, and was run with an external
90-second bound. This observes analysis implementation, not original execution.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Baseline runs
discovery-lineage-20261022-a and -b produce byte-identical functions.json,
labels.json and xrefs.json, as well as identical selected lineage/data-word
measurements. functions.json SHA256 is
cb94e41a6e3475193c2b5bd6cfff2f1755066f5c8201f0eb966df99d34a8544f.
It also exactly matches usb-callback-20261017/disasm/functions.json. All three
contain 14,093 entries. This bounded comparison does not reproduce the audit's
nondeterminism claim; it is not a proof of determinism in every environment.

Measured origin of selected entries:

| Entries | Pass that actually adds them | Supporting input |
| --- | --- | --- |
| 22ABF | data-pointer scan, as alias | word 22ABF at 337A04 in $$XTIMAGE |
| 20020 / 20022 / 20024 / 20025 | data-pointer scan, as aliases | matching words at 25BF40 / 25BF48 / 25BF50 / 25BF54 in .data |
| 10E99A | gap-prologue pass | previously described switch-table decode |
| 241988 | CC-boundary pass | previously described memory-unit path strings |

The detector exports all aliases with detection_method tail_jump_alias,
regardless of which pass created them. That final label alone is not per-pass
provenance. This also contradicts the audit's suggestion that CC-boundary entries
are essentially clean: the identified string entry comes from that pass.

The parent 22850 is already complete; the data-word pass adds 22ABF afterward
without truncating it. The defect is a separately emitted alias whose backward
branches become stubs, not evidence that this alias shortened its parent.
The pointer-valued word is an observation; interpreting arbitrary data words as
runtime function pointers remains unproven. Both named image resources start
with XPR0 in this input. No claim about every possible XBE resource is made.

**EXPERIMENT / MODEL ASSUMPTION and IMPLEMENTATION / TEST RESULT:** An explicit
--experiment-exclude-xpr run temporarily hides only $$XTIMAGE/$$XSIMAGE sections
with XPR0 signatures from the data-pointer pass's input. Other passes still see
the original bytes. This is a counterfactual diagnostic, not a production fix or
a claim that every such section is universally incapable of code references.

Output discovery-lineage-20261022-xpr-experiment removes exactly six entries:
22ABF, 2A0FE, 2ABF5, AAA7F, AAAAA and 211081. It adds none. The count becomes
14,087; common functions have unchanged boundaries/instructions/other metadata,
with only called_by lists changing for 63 entries. In particular 22850 and 1FF10
remain byte-identical records. The four .data-derived aliases remain. String and
table false-code candidates also remain: one filter cannot solve all classes.

This result establishes how six entries arise and isolates a narrow candidate
input filter. It does not prove those entries unreachable, fix live input/audio,
justify broad containment merging, or verify platform behavior. The next gate is
focused synthetic tests preserving legitimate data-held callbacks/shared entries,
then matched, safely muted runtime hit evidence before promoting any candidate.
No new executable was built, no temporary generated probes, no commit/push.
Shared promotion evaluated: retain locally for now; exact title/resource scope
and absence of runtime validation do not justify a general Xbox rule.

## Focused tests and first muted runtime capture — October 23, 2026

research/test_discovery_lineage.py passes four synthetic tests using the actual
data-pointer pass: optional exclusion of matching image resources, preservation
of ordinary .data/.rdata callbacks/shared entries, insufficient name/signature
alone, and retention of explicit known entries. Parent extents remain unchanged.
The experimental filter is not enabled in production or gameplay.

Added optional generator --trace-unresolved, using the existing runtime entry
trace and RECOMP_TRACE_BUDGET. All 130 stubs were instrumented in a staged build;
removing only those trace statements reproduces the original source exactly.
The observer preserves existing stub ESP adjustments, not their correctness.
The disassembler/compiler suite passes 309 tests plus 103 subtests; native input
model and USB suites pass 1,833 and 7,432 checks. These do not verify navigation.

RECOMP_AUDIO_MUTE=1 now silences the XAudio2 mastering voice before source Start,
retaining guest mixing/submission/pacing. A failed mute operation terminates the
process instead of starting audible output. This is an explicit host-sink
diagnostic, not guest audio fidelity, global volume control or a silent fallback.
Successful application is observed; the failure branch was not fault-injected.

Bounded run audit-muted-1792761710123563400 lasted 60.063 seconds and logged mute
application, native input active and port 0 opened. It recorded zero unresolved
stub trace entries and zero unresolved indirect calls; no trace budget was
consumed. It reached Data/Movies/logo/logo.vid. Menu arrival and button-triggered
routes were not measured. This limited null result cannot establish absence of
later hits, or exclude aliases entered without taking a stub branch. No causal
connection to the input/tone failure is demonstrated. Owned process stopped.

Diagnostic SHA256:
AB6C30AB59B67820B54F26D0D8A50C850181E2431F4E9A5DEF614D3F26B2669E,
preserved privately at build-gameplay/Reference/audit-stubs-AB6C30AB.exe.
Generated stubs were restored exactly; the copied older timestamp initially
caused an incremental-build skip. Refreshing its timestamp forced recompilation.
The resulting probe-free candidate SHA256 was
0A9CF5FA8DFE435B78D1E7857CE337B3174C2D34F9850DDCD5B768FE50A891D9.
The known-good build/Release executable remains unchanged. No XPR filter, DSP,
ACK/passthrough, rendering or general synchronization change was promoted.

This documentation update was deferred by a tool approval-service usage-limit
failure in the prior turn, then recorded after verifying on-disk cleanup.
Next priority is muted, state-confirmed observation of native API polls and the
game's input consumer; audit leads remain separate until evidence connects them.
