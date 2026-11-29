# The Third Age full GhidraExtractor pass

Date: 2026-11-03  
Evidence status: OBSERVED  
Claim classification: IMPLEMENTATION / TEST RESULT

## Result

The local GhidraExtractor exporter completed a thorough, seeded static-analysis
pass over the North American Original Xbox executable. A project-local flat
image preserved the measured XBE addresses at base `0x00010000`; the XBE was
never executed and no artifact was uploaded.

| Measurement | Count |
| --- | ---: |
| Project-sidecar seed entries | 14,092 |
| Ghidra functions observed | 14,126 |
| Successful pseudocode exports | 14,030 |
| Explicit failures | 96 |
| Ghidra entries absent from the seed set | 38 |
| Seed entries absent from the final Ghidra set | 4 |

The failures comprise 95 thunks and one decompiler failure at `0x0020637A`
(`Cannot properly adjust input varnodes`). Of the 38 additions, 34 lie inside
one or more existing sidecar extents. This agrees with the existing warning
that the current function map contains overlapping and contained extents; it
does not identify those Ghidra-created entries as independent functions.

The four additions outside every seed extent are `0x0008003A`, `0x000BC8E0`,
`0x0012C100`, and `0x00139C40`. The four sidecar entries absent from the final
Ghidra set are `0x000DE750`, `0x00159930`, `0x0016A230`, and `0x001F1D30`.
These differences are review inputs, not automatic corrections.

## Provenance and limitations

The input XBE SHA-256 is
`a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d`.
The generated flat-image SHA-256 is
`95cf9270e11dba5c537e444878f7352b32075973640a5f24ffea58e15ca99d53`.
The exporter script SHA-256 is
`9bfda1db88ea5163642fb813e96b53ce466fffe88051cbc26beb75a76e520ff9`.
The run used Ghidra 12.1.3, Java 26, `x86:LE:32:default`, compiler specification
`windows`, thorough mode, and a 60-second per-function timeout.

The flat raw loader does not reproduce separate XBE memory-block permissions.
Seeded functions retain project-sidecar authority; reconstructed pseudocode is
not original source. Exact hashes and artifact identities are in the ignored
project-local `dump/analysis/ghidra-extractor-full-2026-11-03/run-result.json`.

## Next bounded task

Reconciled November3: see [review and dispositions](GHIDRA_EXTRACTOR_RECONCILIATION.md)
before applying these leads. Original direct calls support three missing seeds;
Ghidra omission does not justify deletion. Export success includes known data
decoded as code, and the exported RVA/call-coverage limitations require care.

Use Ghidra's body ranges and control-flow evidence to test the current
containment-repair hypothesis, beginning with the four outside-extent additions
and the four missing seeds. Do not add all 38 observations to the function map.

## GhidraExtractor 0.3.0 comparison rerun

The substantially updated exporter was rerun on 2026-11-03 in a fresh Ghidra
project against the same flat-image and function-seed hashes. The exporter
script SHA-256 was
`a5ed3c7f0293dd474302793476bf4ec9aa84933ac1965ecb2a72392eaf4ad016`.
Before the game run, the extractor solution built with zero warnings and zero
errors and its owned test runner passed all 11 tests.

The rerun reproduced all headline measurements: 14,126 observed functions,
14,030 successful pseudocode exports, 95 thunk failures, and the same single
decompiler failure at `0x0020637A`. A keyed comparison found no added or
removed function entry and no change in any function name, status, body hash,
normalized-instruction hash, mnemonic hash, control-flow hash, or pseudocode
hash. This is strong implementation evidence that the 0.3 additions did not
perturb the prior function corpus; it is not a second same-version determinism
trial.

Schema 3 adds materially useful review evidence:

- 14,126 per-function ABI-evidence records, explicitly labelled as evidence
  rather than proven signatures. Ghidra still reports 14,087 calling
  conventions as `unknown`, so these records should inform later inference,
  not replace it.
- code validation classifies 13,501 entries as supported, 594 as unverified,
  and 31 as possible data or invalid code. These classifications make the
  known code/data-boundary problem directly queryable.
- 12 direct-call candidate observations identify two undefined targets. Eleven
  calls point at missing sidecar seed `0x0016A230`; the target lies in the flat
  mapped range but has no defined instruction. This strengthens the case for a
  focused boundary/code review without proving that the seed is a function.
- program and memory-map records explicitly state that raw loading provides no
  native loader semantics, reliable RVA basis, or reliable section
  permissions. This correctly prevents flat-image convenience from being
  promoted to XBE layout truth.

The rerun also exposed one serialization defect for downstream consumers: all
34,991 `CallSites.jsonl` records encode unavailable `callSiteRva` as the JSON
string `"null"`, whereas other unavailable RVA fields use JSON `null`. Consumers
must normalize this until the exporter is corrected. No project function map
was changed from these observations, no input was executed, and no artifact
was uploaded. Exact 0.3 provenance and artifact hashes are retained in the
ignored project-local
`dump/analysis/ghidra-extractor-v030-2026-11-03/run-result.json`.
