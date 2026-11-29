# Live VP → shadow GP transport — 2026-10-12

## Decision

**GO — next integration edge identified, limited to GP-requested DMA.**
Original GP code requests transfers of live-derived samples; diagnostic DMA reads
them and writes input-dependent rings. **Direct instruction-operand reads = 0.**
The preferred instruction-read chain and full phase success criteria are therefore
not complete. No claim of DSP arithmetic/effects, hardware fidelity or playback.
49E2 remains NO-GO. No GP→EP integration attempted.

P = original executable operations/expectations; I = implementation/test result;
M = experimental assumption; U = unresolved. None is hardware-tested here.
All source paths below are relative to `D:\Dev\ThirdAge`; vendor test paths are
relative to `vendor/xboxrecomp`. Private evidence remains in `dump/analysis`.

## Live capture — I

`src/apu/apu_vp_capture.h`, called first in `apu_dsp.c::mcpx_apu_dsp_frame`,
captures after VP accumulation and before compatibility ACK/mixdown. Disabled
unless RECOMP_VP_FRAME_CAPTURE is set. Copies one naturally nonzero 32-sample
subframe per process under the existing APU lock; a worker writes the private
snapshot outside the lock. RECOMP_VP_CAPTURE_SKIP selects later nonzero frames,
not guest delays. No tone injected; failure does not gate playback. Instrumentation
overhead is not claimed zero. No fresh listening/A/V validation.

| Private capture | Frame/subframe | Nonzero bins | Bin-0 peak |
| --- | --- | --- | --- |
| vp-live-frame-a-20261012.bin | 241/1 | 0,1,4,5 | 6.29236865e-6 |
| vp-live-frame-b-20261012.bin | 1701/5 | 0,1,3,4,5 | 0.00193762279 |

SHA256 A: F3A52E422A5B86856ADE7B033EF0FFE46D1F9BBB4D6828BA2497F9E041CE47AD.
SHA256 B: 36FE36F507756F7F058A16A36DC48FB5F4CE12CD4EB9D7E9C8C5EB06D47A4FCB.
Each 4272-byte capture contains twelve little-endian u32 header fields (magic
31504656, version1, sequence, subframe, nonzero mask, 32 bins, 32 samples,
three voice-list heads, EP divider, reserved), 1024 bin-major float32 samples,
32 float32 peaks. List heads are metadata, not recovered per-voice attribution.
Bounded sampler runs vp-live-a-20261012 / vp-live-b-20261012 requested 55 seconds;
both owned processes stopped. Nonzero monitor/backend submission continued.

## Conversion/publication — M, I and P

M: finite float × 2^23, nearest integer ties away from zero, saturated to
[-8388608,8388607], low24 bits (signed Q1.23). Nonfinite values fail. Publish
1024 words into private X:1400 + bin*32 + sample, alias X:C00..FFF, at the first
boot halt before the existing single-frame event. Boot clears earlier publication.
I: tests/dsp_interpreter/vp_shadow_conversion.h, vp_shadow.h, program_probe.c.
Pinned xemu f9b14039e5bb56ae2d8f028e31e7cc19f13f7e12,
hw/xbox/mcpx/apu/dsp/gp_ep.c, uses this bin-major publication layout, but lrint
conversion; exact ties differ. Emulator source is not hardware proof.
P: original GP table sources 1400/1440/1420/1480/14A0/1460 are consistent with
six 32-word bins. This establishes guest requests, not hardware conversion.

User explicitly reconfirmed unchanged reuse of approved counter, single-frame,
DMA-timeline and exact GP 59D2 profiles. M: seven descriptor cycles plus one per
payload word remains hypothetical, not Xbox timing. No 49E2/EP CA acceptance.

## Controlled replay and output — I

Original PRAM: dsp-original-program-capture-gp.bin (8192 bytes). Both use identical
frozen dsp-ring-owned-20261012-scratch-03.bin (16KiB) and
dsp-ring-owned-20261012-rings-03.bin (12KiB initially zero). These earlier snapshots
are NOT coherent live backing synchronized to either frame. Live GP/EP unchanged.

Reproduction: build/tests/dsp_interpreter/Release/dsp_program_probe.exe, arguments
(one command line, relative to D:\Dev\ThirdAge):

```text
dump/analysis/dsp-original-program-capture-gp.bin gp vp-shadow-experiment-v1 dump/analysis/dsp-ring-owned-20261012-scratch-03.bin dump/analysis/dsp-ring-owned-20261012-rings-03.bin dump/analysis/vp-live-frame-a-20261012.bin
```

Substitute frame b for second replay. Optional RECOMP_VP_SHADOW_RING_OUTPUT saves
12KiB backing; output files vp-shadow-{a,b}-rings-20261012.bin remain ignored.
Bounded to 100000 instructions; expected exit5 at unsupported DMA, not completion.

P: GP constructs descriptors P:9E..CB, submits P:44..46 through P:126/P:118,
starts P:11C. I: during wait at P:121 the DMA service reads published words.
At X:1400, A float 2.3658024e-6 → converted 000014 → observed 000014;
B float 0.00193762279 → 003F7E → observed 003F7E.

| Measurement | A | B |
| --- | --- | --- |
| DMA reads / direct instruction reads | 192 / 0 | 192 / 0 |
| Nonzero DMA reads | 128 | 160 |
| Nonzero rings | 0,2,3,4 | 0,2,3,4,5 |
| 12KiB ring FNV1a32 | 2B4C299C | 9BD211AA |

Each ring's first32 padded24 words matches converted source; writeback offset80.
Observer dsp_exec_set_mix_observer excludes inspection reads; synthetic positive
control dsp_mix_observer_test detects a genuine instruction operand read.
Output is modeled transport copying, NOT proven effects processing.
Debug/Release logs vp-shadow-{a,b}-{Debug,Release}-20261012.log agree on hashes
and boundary: 6463 instructions, 13542 modeled cycles, P:12B, seven serviced
descriptors including header. Next node001E: 00401E 0049E2 000280 001560 00B000
000000 00B000; rejected, not serviced. All11 tests pass Debug/Release; Release
rerun after optional output-file addition.

## Preservation and remaining gaps

I: preserved build/Release/third_age_recomp.exe restored byte-identically, SHA256
1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09.
Private capture build third_age_recomp-vp-capture-20261012.exe SHA256
29D282EB93087C56684D9DAB8F87EA698A08759D5883F8B3ECB05A776569870B precedes
the final observer source changes. Existing ACK/bypass/IRQ/pacing/rendering kept.
No commits/pushes. Captures, generated code and logs stay excluded.

U: frozen X:4 is already zero; authentic command publication/effects activation
and direct instruction reads are not demonstrated. Next smallest investigation:
trace naturally published command/effects data and coherent backing into shadow
execution, without injecting commands, forcing completion or extending 49E2.
Still unresolved: authentic X:4 clear/reverse59E2 CPU writeback, persistent live
GP, GP→EP physical handoff, EP pastCA, FIFO production/consumption, DSP-derived
host output, listening, A/V sync, hardware timing and full-game workloads.
