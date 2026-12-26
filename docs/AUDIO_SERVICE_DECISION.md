# Audio-service decision packet — 2026-11-03

For current behavior see the [guarded command service](../BUILD.md#what-the-script-uses)
and [DSP scope](DSP_EXECUTION_PLAN.md#gameplay-build-scope-december-26-2026).
The decision packet below records the earlier proposal.

## Historical recommendation

Subsequent user authorization: proceed with tracing, boundary choice and an
isolated candidate. [Candidate progress](NATIVE_AUDIO_CANDIDATE.md) records the
implemented private resource-state slice and its tests. This supersedes the
earlier no-implementation scope only for that authorized work; live completion,
effects, gate removal and playback promotion remain unvalidated/unperformed.

November3 [GhidraExtractor reconciliation](GHIDRA_EXTRACTOR_RECONCILIATION.md)
corroborates load/update pseudocode but adds no live validation or effects
semantics. Its incomplete call graph and mislabeled RVA fields must not become
the authority for selecting a native boundary or declaring caller coverage.
Scope: North American EA095/title4541005F/version8 native Windows recomp.
Objective: unblock correct game-visible audio/resource behavior and New Game,
not reproduce MCPX internals. See [playability roadmap](PLAYABILITY_ROADMAP.md).

## Required contract and evidence

Original XBE SHA256
`A45CA85284A12B86877EBE37E9E86741F166207BFC5A4355DF990FA341A2485D`.
Original operations are VERIFIED GUEST EXPECTATION, not device timing proof.
Recorded runtime/replay behavior is IMPLEMENTATION / TEST RESULT; model-assisted
execution remains experimental. No new game test or worker run in this packet.

| Operation | Established behavior | Required native observable result / limits |
| --- | --- | --- |
| Initial program/resource load, command3 | CPU21E747 prepares data then21E8AC publishes3 at shared+810;21E8AE waits. GP bit0 loads program, bit1 loads resources; reverse header DMA publishes completion | Own/validate inputs, initialize applicable processing state, apply resources, then publish completion to the current request owner. Retaining opaque bytes without implementing their required processing is insufficient. |
| Resource update, command2 | Original21E8E3..21E947 waits for previous command0, publishes range fields then2, clears pending-range bookkeeping and returns | Serialize updates against prior requests; preserve asynchronous return and resource visibility before completion. Cannot blindly replace this with blocking success. |
| Reset/reallocation | Original guest resets GP/EP and republishes scratch mappings; New Game request moves from804D0810 to81708810 | End stale work/leases before owner reuse, establish a fresh resource generation and route later requests to that owner. No fixed-address discovery or old completion into new memory. |
| Output/effects | Preserved VP-to-host path produces movie/menu audio; GP processing remains absent; tone accompanies transition in the separate input build | Preserve working output and implement effects/updates actually needed by the game; quantify omissions instead of declaring bypass equivalent. Tone causality still unresolved. |
| Failure/ordering | Guest polls completion and exposes original API return paths; observed GP code clears header only after requested transfers | Validate before mutation; do not publish completion on unsupported/invalid work. Recover exact host-to-guest error policy before introducing failure returns; do not leave an unexplained infinite wait as the error design. |

### Newly cross-checked command2 publication

Read-only Capstone5.0.9 disassembly of the pinned XBE confirms21E911/915 polls
header+10 until zero. At21E918..923 the code computes destination displacement
`(source_byte_offset >> 2) - header[1] - 0x206`, using32-bit arithmetic;
21E929 writes header[0],21E92B writes source byte offset to header[2],
21E92E writes `byte_count >> 2` to header[3], and21E931 publishes2 toheader[4].
21E938/93C reset object+1C to0 andobject+18 to8000;21E945 returns8 with no
post-publication wait. This is source-proven behavior; live dynamic command2
values, call frequency, racing writers and every caller remain unmeasured.
GP bit1 handler is previously recorded atP84..9B in
[ownership audit](AUDIO_OWNERSHIP_AUDIT.md#gp-command-3-acknowledgement-recovered-2026-10-11).

## What is known versus missing

- [New Game captures](NEW_GAME_TRANSITION.md) show identical header/program/
  resource bytes to the historical startup request, with relocated backing.
  This supports reusing the semantic investigation, not whole-state equivalence.
- [Original GP replay](DSP_COMMAND_SIDECAR.md) consumes those captured inputs and
  clears private backing before the later4BD0 boundary. It does not validate
  live completion, audio effects arithmetic or a native equivalent.
- Current maps validate captured low scratch spans. Full resource lifetimes,
  appended pool ownership, mutation ordering, effect identities/parameter layout,
  sample routing and required feedback/results remain incomplete.
- The command2 publication is no longer wholly unknown. Its dynamic workload,
  effect parameter meaning and native error/result contract remain open. Do not
  infer that a familiar host reverb preset is an equivalent implementation.

## Choice and bounded feasibility gate

**Recommendation:** prioritize a native high-level audio-resource/effects service
candidate, retaining original game/DirectSound callers where their contract is
understood and the proven VP/output backend. Assess interception at the resource
load/update API boundary versus command submission; prefer the boundary that
preserves error reporting and ownership with the least substituted guest behavior.
Do not begin by redirecting the command clear. Original interpreter integration
remains a fallback option if required original effects cannot be expressed and
validated economically through the native boundary.

Native service advantages: no incidental DMA/counter/FIFO implementation merely
to expose host effects; explicit owned data and Windows synchronization. Costs:
must recover actual effect state/parameter and update semantics, preserve mixing
and output behavior, and validate results. Original DSP route preserves authored
program logic but still needs execution/backing/reset/event integration and has
unresolved output requirements. Neither route currently meets promotion criteria.

**Next bounded assessment:** trace one captured program/resource's CPU callers,
resource entries and parameter update destinations; inventory required effect
operations and any CPU-readable outputs. Stop with a supported contract plus a
finite native implementation/test slice, or report an opaque/unmapped requirement
and reconsider interpreter use. No open-ended peripheral/control expansion.
No arbitrary deadline or successful poll substitutes for this feasibility gate.

## Proposed alternative gates — NOT yet approved

Before replacing the preserved mechanism, obtain explicit review of the prior
original-DSP removal direction and these native-lane gates:

1. Exact supported load/update/reset contracts, bounds/ownership/error handling,
   asynchronous ordering and unsupported-case behavior; isolated tests including
   relocation, stale requests and teardown. No always-success service.
2. Actual native resource/effect work produces required state/results before
   completion; no parameter drops or silent effects omission. Original-DSP
   instruction execution is not required for a native-lane claim.
3. Separate opt-in candidate; preserved baseline unchanged; no silent mode
   switching after fault. No global thread/IRQ overhaul without a route dependency.
4. Safe muted PCM checks first; separately approved listening/A-V checks and
   startup/New Game/battle/progression/save-load route coverage before promotion.
   Report accepted deviations and untested later workloads; never claim full play
   from menu arrival, synthetic tests or matching request bytes.

Current DSP-lane gates/NO-GOs remain in force. This packet does not authorize
ACK/passthrough removal, native runtime edits, workers, captures or GPU tests.
Original hardware fidelity is not a project acceptance condition. The historical
3–7-day candidate estimate remains provisional: effects feasibility is not yet
established, so this packet does not substantiate that schedule.

## December 3 implementation seam audit

The pinned live runtime has no persistent DspExec state to receive a
validated load. apu_dsp.c allocates a private VM only for the optional
bootstrap diagnostic, copies PRAM, steps it with no peripheral callbacks,
and destroys it. The live frame function uses compatibility ACK and
mixdown. The isolated native staging model likewise has no production
caller. The publishing-thread shadow proves captured data reaches private
staging, so neither data discovery nor selecting an output backend is
the first missing operation.

Do not use gp_bootstrap_loads as a request/allocation generation. The
bootstrap transport increments it only while below two, and the VP
diagnostics use the saturated count as a trace filter. Later resets
cannot be distinguished by that field. A persistent original-code or
native service needs an explicit lifetime identity and owned installed
state, with command-2 updates tied to that same state. The candidate
decision still requires joined offline command-to-effects evidence and
a concurrency test before connecting live writeback.
