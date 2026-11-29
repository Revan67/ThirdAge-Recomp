# Playback regression audit — 2026-10-12

## Scope and baseline identities

Read-only source/build audit following controller bring-up. No playback code,
generated code, preserved executable or existing saves changed in this audit.
No run launched, commit or push made. Private captures/logs remain excluded.

- Published source checkpoint: root `3975797`, runtime `fdf5852`.
- Preserved executable SHA256:
  `1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09`.
  It is **not** asserted to be a pristine build of those commits. The later
  integration assessment measured this exact binary reaching queue 15/15 at
  38.421 s and UI 4020 ms. Earlier human listening was on the working path;
  the assessment itself did not supply a fresh listening check.
- New gameplay executable SHA256:
  `1CE9F89984BBA83955806D67900081A132E4386BD8C39AEF0A03AA3BDBA32D62`.
  Normal source overlay setting is empty. Experimental DSP execution is not
  selected. User reports delayed video/repeated audio both with and without USB.

## Complete tracked executable-source delta from published checkpoint

| Area | Changes | Live relevance |
| --- | --- | --- |
| Root `src/main.c` | Explicit DSP backing binding | Active initialization; predates controller phase |
| Root `src/main.c` | USB headers, MMIO dispatch and opt-in input/OHCI initialization | Initialization opt-in; address ownership check also remains in VEH |
| Root `src/main.c` | Optional test-save directory | Active in recent tests; changes both saves and cache/partition-image backing |
| APU CMake | Link interpreter; separately selected research-source option | Interpreter linked, not scheduled for live playback; research overlay absent |
| `apu.h` / `apu_state.h` | DSP backing API/fields, unsupported-access count, bootstrap-loaded flag | Changes object layout; all consumers require a consistent rebuild |
| `apu_core.c` | DSP bank setter and GP/EP host MMIO dispatch | Active register reads/writes now reach host apertures and take APU lock |
| `apu_dsp.c` | Host aperture access and bounded unsupported diagnostics | Active when title accesses GP/EP MMIO |
| `apu_dsp.c` | Bootstrap scratch copy into private DSP PRAM on reset request | Active; loading is not DSP execution or command completion |
| `apu_dsp.c` | Optional private bootstrap interpreter probe | Requires `RECOMP_APU_DSP_BOOT_PROBE=1`; not enabled in controller tests |
| `apu_dsp.c` | Optional VP-frame capture hook before compatibility mixdown | Invoked per frame; capture allocation/copy/file worker require explicit path; not enabled in controller tests |

Other tracked root changes are documentation/licensing and ignored build paths.
Tracked renderer, framebuffer, voice processor, XAudio2 backend, interrupt bridge,
USB and input sources have no working-tree diff against the runtime checkpoint.
This is a source comparison, not proof that every preserved binary object was
built from precisely those sources.

## New untracked implementation inventory

DSP headers cover host memory, physical maps, SG transport, DMA descriptors,
address planning, transfers/probes, padded24 conversion, FIFO and counter
experiments. The interpreter/adapter and native test directories are also new.
The production include chain uses host aperture, SG/bootstrap, private probe and
VP-capture helpers. Counter/halt/frame/DMA-timeline/effects experiments are not
bound to the live scheduler. Research Python tooling and command-capture header
are offline/private-overlay tooling, not an automatically launched sidecar.

The forced command ACK, GP/EP passthrough, even/odd all-bin mixdown, voice-table
backing, vector-5 delivery and high-resolution pacing remain in source. No diff
changes their algorithms in this audit. That does not itself verify playback.

## Exact recent-baseline source comparison

The integration assessment recorded `apu_core.c` and `apu_vp.c` hashes which
still match current files:

- core: `CBC9135205AAA260D63BFD263234C9733E7185A254C0E77F62FBC0697E821523`
- VP: `1FD43FB11C68E7B07288FB7EAE5731A9A2E73ED24562978A162A2D26A7936643`

`apu_dsp.c` changed from assessment hash
`A22F980EB7EBC580C5A1F0335D820780CA86B9A9A06866BF5230A0701A104D1E`
to `B367DF697E0F9A7A0760C2123453109E501EB93BF75F1F242E040AB2E56C7641`.
The current diff adds the opt-in VP capture helper/call in addition to the older
host-aperture/bootstrap work. A source hash snapshot is not an exact old binary
manifest; the assessment explicitly qualified this limitation.

## Build and launch differences

- Actual last link commands differ: preserved build used `/INCREMENTAL /MAP`;
  new gameplay build used `/INCREMENTAL:NO` without `/MAP`. Both use x64 MSVC
  Release `/O2 /Ob2`, Windows subsystem and large-address-aware settings.
  Preserved size 24,070,656 bytes; fresh size 20,712,448. PE text/data layouts
  differ. Size alone is not evidence of missing renderer code or a faulty link.
- Generated project source inventories match. An old `matched_trace_probe.obj`
  remains in the preserved build directory and its compiler log, but neither
  last link command includes it. Its source is absent. This stale artifact is
  not evidence of an active probe. No generated-code cleanup was performed.
- Library hashes differ across build directories; paths/timestamps are among
  object/archive differences. This is not proof of semantic differences.
  Existing build-tree libraries have also been rebuilt since the preserved
  executable was linked, so they cannot be treated as its exact input manifest.
- Earlier measured baselines used Python native file-handle stdout/stderr
  redirection and external read-only queue/UI sampling. Recent tests used
  PowerShell `Start-Process` redirected output and did not sample those states.
  Equal run duration is not an equivalent startup milestone comparison.
- First launches incorrectly used hidden-window startup. The corrected normal
  launch was visible and reproduced audiovisual problems. Hidden startup explains
  the invalid visibility test, not the later white screen or looped audio.
- Dedicated isolated cache/partition images differ from previous default storage.
  Host game activity was reported during testing. Neither cache effects nor CPU
  contention have been measured as causes.

## Separate controller defects established by source inspection

The repeated-status guard does not track acknowledgement generations: newly
raised start-of-frame status can look identical each tick even after successful
guest clearing. Its "without being cleared" assertion is unsupported.
The OHCI worker's ISR call also does not use the kernel's per-vector critical
section shared by `KeSynchronizeExecution`. Host connection changes and frame
counter consistency need review. These are independent input correctness gaps,
not established causes of playback regression; USB-off reproduced the symptoms.

## Conclusion and next controlled checks

**Proven:** preserved executable hash unchanged; new executable fails the human
playback check; USB is not necessary to reproduce delayed video/repeated audio.
Live source deltas extend beyond controller wiring, but experimental DSP
execution is not running. No single culprit is established by this audit.

**Next:** compare preserved/new executables with the same launch/redirection
method, host conditions, audio-queue telemetry and queue/UI milestone sampling.
Do not use the old binary against personal saves for an isolation experiment:
it lacks the new save override. Arrange equivalent disposable storage before
testing cache effects. Then isolate current DSP-frame hook, host MMIO/bootstrap
and link-mode differences one at a time in separate builds, preserving sources
and baseline. Do not remove ACK/passthrough, tune delays or force guest gates.

See [controller observations](CONTROLLER_BRINGUP.md),
[baseline provenance](DSP_INTEGRATION_ASSESSMENT.md) and
[working listening evidence](FRONTEND_STATE_TRACE.md).
