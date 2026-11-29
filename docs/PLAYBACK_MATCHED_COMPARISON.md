# Matched playback comparison — October 12–13, 2026

## Result

**Reproduced launch/logging-induced failure on this host.** The unchanged new
executable plays normally using native stdout/stderr file handles. PowerShell
`Start-Process -WindowStyle Normal` with managed output redirection reproducibly
delays startup and starves audio. Native → managed → native → managed reverses
the result without modifying playback code. The exact pipe/CRT/synchronization
mechanism is not established by host stack traces. No DSP/rendering source
regression is demonstrated by these comparisons.

## Executable/build identities

- Preserved old SHA256:
  `1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09`.
- Current gameplay SHA256:
  `1CE9F89984BBA83955806D67900081A132E4386BD8C39AEF0A03AA3BDBA32D62`.
- Source checkpoint root `3975797`, runtime `fdf5852`, plus existing dirty work.
  These revisions are not full reproducible input manifests for the binaries.
- Both x64 MSVC Release, `/O2 /Ob2`, dynamic CRT. Old actual link uses
  `/INCREMENTAL /MAP`; new uses `/INCREMENTAL:NO`, no `/MAP`. Current generated
  source inventories/library order match. Older build-tree libraries were
  subsequently rebuilt, so they are not authoritative old-binary inputs.
  See [source/build audit](PLAYBACK_REGRESSION_AUDIT.md).
- Neither executable was rebuilt or changed in this phase.

## Matched conditions

Same working directory, no arguments, normal visible window, same executable
per isolation arm, fresh empty disposable save/cache storage at the exact default
Windows path, identical cleared inherited `RECOMP_*`/`THIRDAGE_*` environment,
and the stated watchdog/USB/audio-trace flags. Each case has a 90-second bound,
or ends eight seconds after queue completion. No retries or automatic recovery.

User approved temporary same-parent renaming of original shared storage. The
finite runner archives each disposable state separately and restores the original
folder intact. A first move preflight failed before any launch; subsequent
rename/absence verification succeeded. The earlier archive was retained without
deleting or assuming its contents disposable. No original saves were test inputs.

Native logging uses Python subprocess with direct file handles. Managed logging
uses PowerShell Start-Process redirection; the observer, trace settings, executable
and initial storage remain the same. Extra shell startup overhead is recorded
(0.234–0.281 seconds in managed cases), much smaller than observed delays.

Uncontrolled: precise sequential host load, default audio-device identity and
physical controller activity. No audio/display settings were changed. The old
binary lacks wired USB initialization: USB-on matches the requested environment,
not actual controller support. Old/new playback equivalence does not establish
USB correctness or gameplay input.

## Normal logging matrix — native file handles

| Build | USB requested | Queue complete, seconds | UI milliseconds |
| --- | --- | ---: | ---: |
| Old | off | 38.516 | 4040 |
| New | off | 38.375 | 4040 |
| Old | on | 38.375 | 4060 |
| New | on | 38.375 | 4060 |

User reports normal playback during the new USB-off case. Queue completion alone
is not a listening check for every case. This matrix changes no playback source.

## Low-volume audio telemetry and launch-method isolation

All rows below request USB off and existing `RECOMP_AUDIO_TRACE=1`. This trace
reports every 50 submissions and periodic voice state, not every instruction.

| Case | Queue complete, seconds | First sampled audio, seconds | Attempt 400 span, ms | Empty observations at 400 | Maximum gap at 400, us |
| --- | ---: | ---: | ---: | ---: | ---: |
| Old/native A | 39.985 | 0.204 | 8511 | 5 | 22008 |
| New/native A | 38.375 | 0.203 | 8511 | 4 | 22686 |
| New/managed A | Not by 90 | 37.906 | 15689 | 43 | 845632 |
| New/native B | 38.484 | 0.219 | 8511 | 3 | 22386 |
| New/managed B | Not by 90 | 37.890 | 14597 | 49 | 826956 |

All inspected submission samples contain 1024 stereo frames and report success;
all listed queue samples have zero full rejections and approximately one queued
buffer. Native empty observations stabilize after startup. Managed samples grow
to 148/161 empty observations; repeat B reaches a 961,532 us maximum gap later.
These are starvation observations, not independently timed device completions.
399 native submission intervals in 8511 ms average about 21.331 ms, consistent
with 1024/48000 seconds. First nonzero guest/output audio samples appear at
1.312–1.313 seconds natively versus 52.234/48.906 seconds in managed runs.

User observations: new native A normal; managed A white then delayed normal boot,
distorted/choppy cutting audio **without repetition on that run**; native B clean;
managed B white and delayed/choppy audio again. Earlier repeated audio is a
separate historical report, not a required symptom of every managed run.

## Earliest divergence / path comparison

The managed runs diverge during early startup, before movie playback or nonzero
audio. Initial externally read queue state remains zero; the initialization
sentinel index 1000/UI zero is only observed at 34.562/34.265 seconds. Native new
reaches queue index 7 by about 0.4 seconds and movie interval/index 10 by about
3.2–3.3 seconds. Managed index 7 occurs at 51.219/47.953 seconds; index 10 at
56.734/55.781 seconds. This independently confirms delayed guest progression,
not merely delayed log delivery.

Both exact binaries report the same APU initialization order, high-resolution
wait, 48-kHz stereo 16-bit XAudio2 backend and three 1024-frame buffers. Installed
ISR routines/contexts, voice table/SGE/SSL `00498000/004A8000/004AC000`, and sampled
command/header words match at comparable milestones. Native active voices reach
six in both (native repeat also samples eight later); managed initially samples
four, then six. Nonzero voice output reaches monitor/backend in both paths but
much later and with submission starvation in managed runs. Peak values are not
asserted sample-identical across asynchronous observations/different movie times.

GP/EP bootstrap loading is present in **both** old and new binaries, with
execution/reset explicitly unimplemented. Native bootstrap messages occur around
0.2 seconds; managed around 37 seconds. Thus "new DSP infrastructure" is not
evidence that bootstrap behavior itself was newly introduced relative to this
preserved binary. No full live DSP-state/PRAM equality or firmware capture was
attempted. Experimental DSP execution remained disabled throughout.

Log timestamps are observer receipt times (100-ms polling), not internal event
timestamps. Exact first-write/submission latency, every APU/monitor callback,
video frame parity and device consumption/completion times are not available
from these diagnostics. Frozen UI time during normal movie playback is expected
from original title behavior and is not itself a stall. No hardware-exact A/V
synchronization is claimed.

## Conclusion / next step

High confidence in the reproduced managed-redirection configuration as the
trigger for this observed regression. Lower confidence in the internal reason
(pipe/stdio backpressure is a hypothesis, not a captured host-stack result).
Native old/new startup and submission behavior are comparable; source/link
changes are not established culprits. Broad controller development was not
resumed during this phase.

Use native file-handle logging for future playback diagnostics. If the internal
mechanism needs further isolation, the smallest next experiment is the same
manual launcher with only stderr redirection changed, or read-only host-stack
sampling during the early delay. No queue tuning, forced gates or playback
reversions are justified by these findings. No further run is scheduled.

All owned processes stopped and original shared storage restored. Playback,
controller, renderer, IRQ, voice and pacing code were not modified; ACK and
passthrough remain. Neither binary changed. Nothing committed or pushed.

Manual tools: `research/playback_compare.py`, `research/run_playback_matrix.ps1`,
`research/summarize_playback_compare.py`. Private evidence:
`dump/analysis/matched-playback/{matched-*,trace-*}.{json,err.log,out.log}`.
Test-state archives are retained beside the restored default save folder; they
are outside Git. No captures, proprietary data or private logs were published.
