# ThirdAge DSP Research Worker

Experimental offline instrument, not a DSP replacement or autonomous agent.
Runs only when explicitly invoked; foreground, one bounded pass, then exits.
No installation, service, task, login hook, registry entry, updater, watchdog,
recovery or relaunch. Queue files persist; execution authority does not.

From PowerShell, process the captured natural-command regression:

```powershell
python research/dsp/worker.py --one dump/analysis/dsp-research/captures/natural-command-a-final/manifest.json
```

Run from the canonical project root (see ../../AGENTS.md). Python3.11+ on Windows required; use your chosen interpreter if `python` is not
on PATH. A manifest pins the harness SHA256; rebuilds
require a newly prepared manifest, not disabling identity validation.

Manual queue launch:

```powershell
python research/dsp/worker.py --queue
```

Queue: project-relative `dump/analysis/dsp-research/queue/pending`.
Put uniquely named prepared manifest JSON files there. Completed/failed items
are retained in sibling directories; existing results are not overwritten.
One invocation takes a snapshot of pending files, processes that finite list and
exits. Items interrupted before completion remain pending; only another manual
launch can process them. No watch mode or automatic retry is implemented.

## Scope and safety

- Fixed approved GP harness/profile: vp-shadow-experiment-v1. No arbitrary
  executable/flags from manifests, new control models or timing tuning.
- Hash/size validation for PRAM, low scratch, rings and VP captures. Natural
  command bundles validate against normalized PRAM/low/rings byte-for-byte.
- Outputs restricted to private dump/analysis/dsp-research: trace.log,
  rings.bin, low-after.bin, result.json and report.md. Raw data stays ignored.
- Harness instruction budget100000; supervisor deadline1..60seconds, default30.
  Windows job-object kill-on-close contains the gated child and probe. The child
  cannot launch the probe until containment succeeds; EOF before GO exits.
  Closing/killing the supervisor kills contained descendants, not another game.
- It does not launch the game, build, edit runtime source, modify playback,
  install anything, update the Bible automatically, commit, push or merge.
- Unsupported operations are recorded stops, never DSP completion. A worker
  exit0 means evidence collection completed, NOT the DSP program succeeded.
- This is audited application behavior, not an OS security sandbox against
  someone editing the Python code or invoking its internals deliberately.

## Inputs and provenance

`prepare.py --id NAME --vp PRIVATE_VP_FILE [--bundle PRIVATE_COMMAND_BUNDLE]`
normalizes captures and writes an immutable new manifest directory. No-bundle
mode deliberately uses the earlier frozen backing, explicitly cross-session.
Command bundles contain GP PRAM, low0000..3FFF, rings8000..AFFF and11 SG entries
from one pre-ACK observation; historical VP input remains explicitly separate.
No assumption of a coherent audio/control frame or globally atomic snapshot.

JSON records hashes, revision/dirty state, source hashes, assumptions, observations
and limits. P/I/M/U classifications distinguish executable evidence, implementation
results, experimental models and unknowns. Reports do not promote successful replay
into hardware facts. Equivalent prior manifest/harness runs are compared by trace,
ring and backing hashes. Effects parameter correlations retain mutated-value
mismatches rather than pretending every subsequent read equals initial capture.

Supported replay inputs now: VP frames plus original GP PRAM/frozen scratch/rings;
natural pre-ACK command bundles with resource/program bytes inside those extents.
Other artifacts may be retained/indexed, but arbitrary EP traces or new schemas
are NOT replayed automatically. Unknown formats fail closed. No database or large
framework; JSON manifests and preserved result directories form the corpus.

## Capture isolation

The live capture header command_capture.h is used ONLY by a private copied
apu_dsp.c overlay. Separate build-dsp-research selects it through
THIRDAGE_APU_RESEARCH_SOURCE; the normal option is empty and the production build
directory explicitly rejects the overlay. Existing apu_dsp.c is not instrumented
for command capture. No production executable replacement is required.
Capture code is disabled without RECOMP_DSP_COMMAND_BUNDLE, observes at most one
pending command, writes outside the APU lock and does not alter ACK or samples.
RECOMP_DSP_COMMAND_SKIP skips pending-command observations, not frames/delays.
The worker itself never starts capture sessions.

See project-relative `docs/DSP_COMMAND_SIDECAR.md` for exact observed results,
capture build identity, source evidence and remaining gates. Shared findings are
manually reviewed/indexed in the existing Recomp Bible, not a competing database.

## Validation

`python research/dsp/test_worker.py` runs contract/lifetime tests.
Eight pass on Windows, including supervisor termination killing its child. Eleven
native tests pass Debug/Release. Natural command replay repeated deterministically;
historical A/B vectors retain expected output and49E2 rejection. Queue processed
two saved manifests then a new invocation found zero pending. No physical reboot
test; absence of persistence is established by source/config inspection, not a
claim to have audited every unrelated startup entry on this machine.
