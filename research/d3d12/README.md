# D3D12 live rendering and draw replay

Active development uses a separate muted gameplay build with software fallback.
Live tests depend on locally generated code and diagnostic overlays. The replay
instructions below cover captured draws only. See the final section for the
latest battle measurements.

## Projective draw replay

Run from the Third Age root on Windows with Python 3 and Visual Studio 2022
Enterprise (x64 C++ tools and Windows SDK). The build script selects the
local VS installation and extracts the existing projective HLSL into ignored
build output. Supply a trusted local capture directory with FGPU0001 packets
and the corresponding native.err. Keep the packets and logs private.

    python research/d3d12/build.py
    python research/d3d12/compare.py dump/analysis/forest-detail-apgoe38x

The renderer in projective.hpp accepts post-clip triangles, linear BC1,
BGRA8 and packed Xbox Z24S8. It shares the pinned projective draw ABI and
shader. The supported profile uses one point-sampled mip, smooth double
modulation, greater alpha testing, greater-equal depth with writes and no
blending. Stencil is preserved on the CPU. Only submit draws satisfying
this profile. The replay adapter validates the supported packet fields.
The game-specific packet and logging conventions stay outside the GPU code.

## Observed implementation result, December 21, 2026

Two offline comparisons on Radeon RX 9070 XT, XboxRecomp d6c032e1,
horse batch 43422a05deb21cc6, 12 views. The CPU replay specializes the
raster_triangle math for this profile using the pinned sampling, diffuse
and combiner helpers. The archive contains complete D3D11 results and
selected software outliers. The CPU replay reproduced the archived
overlap, exclusive coverage, tolerance counts, absolute error sums and
saved outlier values against those surfaces before comparison with D3D12.
This validates the scoped reference only to that extent.

Across 6,707 shared pixels, 6,705 were within two 8-bit levels on every
channel and two 24-bit depth units. Packet 102 passed at all 1,123 shared
pixels. Only the CPU covered (262,263), (269,304), (383,300) in packets
23, 25, 45 respectively. Both color and depth exceeded tolerance at
(332,270) and (387,302) in packets 36 and 49. All five locations were
previously observed in the D3D11 edge analysis in docs/NEW_GAME_TRANSITION.md.
The comparison flags new outlier locations. Known differences remain visible.

The initial single-draw comparison used per-draw uploads and readbacks. Full-frame
composition, GPU speedup, other adapters and hardware equivalence are open.
Rumble Roses XX GPU_PROBE_STATUS.md and
DOAX2 PHASE_4_FINDINGS.md informed the separation of offscreen validation,
device failure diagnostics and presentation. Their Xbox 360 behavior is
comparative evidence only.

## Resident batch benchmark

    python research/d3d12/compare.py dump/analysis/forest-detail-apgoe38x --batch

The 12 saved packets are camera samples of one horse batch. The test
submits these in filename order as 12 consecutive draws from the first
packet's starting surfaces. This synthetic workload uses one shared BC1
texture and fixed draw state. It does not reconstruct a retail frame.
An independent control splits each original triangle list at 64-triangle
boundaries, preserving draw order and its own initial surfaces. All 12
split outputs matched the unsplit replay byte for byte.

The resident path reuses the target, depth, texture, vertex and staging
allocations. It uploads initial data, records one list, then reads back
color and depth once after the last draw. The control reuses allocations
but synchronizes and transfers both surfaces after each draw. All trials
require identical GPU results between the two paths. CPU timing covers
the scoped rasterizer. GPU wall timing includes recording, transfers,
depth packing, synchronization and unpacking. Initial CPU copies, device
and resource creation and input concatenation are outside those timers.
Queue timestamps bracket the draw commands only.

Observed on RX 9070 XT, two runs of 25 measured batches after three warmups.
Median milliseconds per batch in each run:

| Measurement | First | Second |
| --- | ---: | ---: |
| CPU replay | 1.7192 | 1.6174 |
| GPU draws | 0.05508 | 0.05396 |
| Resident wall | 0.9927 | 0.8832 |
| Per-draw round trips | 9.9168 | 9.3606 |

Both runs shared all 5,428 changed pixels with the CPU replay. 5,424 passed
the two-level RGBA threshold and 5,425 passed the two-unit depth threshold.
Inspect (239,281), (383,300), (387,302) and (392,284) before expanding
coverage. The batch reports these differences separately from the strict
GPU byte comparison. No live gameplay or presentation speedup was measured.

## Live forest diagnostic

Run build.py first to generate the shared shader include. build_live.py needs
the local shared-entry-party-trace Release objects and matching MSBuild link
log. It creates an instrumented source copy in ignored output and links
forest.exe next to the isolated gameplay executable. The original runtime
source and preserved executables are outside the build outputs.

    python research/d3d12/build_live.py
    python research/d3d12/run_live.py software
    python research/d3d12/run_live.py d3d12
    python research/d3d12/run_live.py paired
    python research/d3d12/compare_live.py SOFTWARE_DIRECTORY GPU_DIRECTORY
    python research/d3d12/compare_live.py PAIRED_DIRECTORY

Each launch is independent, muted, uses private saves and the native input
adapter with scripted A, and stops after 48 matching forest flips or 210 s.
The measured hybrid path substitutes D3D12 for the verified horse index
batch only. It uploads current color and depth and returns both to guest
memory before later CPU work. The live BC1 sampler requires linear filtering.
Other batches remain software. The initial point-only trial rejected this
profile. The diagnostic fails explicitly on submission errors.

Observed implementation results, RX 9070 XT. All comparisons matched 48
post-clip horse vertex fingerprints. Times span 47 completed FLIP_STALL
intervals, including capture overhead. They measure guest frames submitted
to the framebuffer, not physical monitor refresh. Local paths under
dump/analysis with prefix live-forest-:

| Run | Seconds | Frames/s |
| --- | ---: | ---: |
| software-zf8kzkt0 | 15.076 | 3.118 |
| software-ptpbup3f | 15.385 | 3.055 |
| d3d12-yhs6pgqk | 18.044 | 2.605 |
| software-zqy3rcp1 | 16.348 | 2.875 |
| d3d12-7g5vb6bo | 16.187 | 2.904 |

The last two used the final binary with paired mode off. Its median GPU
timestamp interval for the selected draw was 10.04 microseconds. No
reliable FPS gain was established. The first two software runs differed
by a median 180,695 RGB pixels at flip. Independent runs cannot isolate
the GPU's visible contribution.

In paired-y4r5hes9, the original CPU path ran normally. A second copy of
the pre-draw surfaces received the GPU result. Subsequent triangles on
that target were also rasterized into private software-control and hybrid
copies with the same inputs. At flip all 48 software controls exactly
matched the actual 576 x 448 viewport. Across 12,386,304 pixel samples,
6,632 RGB values differed, 25 by more than two levels in any channel,
maximum 39. This comparison covers the active viewport and shared later
inputs only. It excludes changes to other targets or feedback into later
guest reads, and its extra CPU work is excluded from timing runs.

## Live grouped forest diagnostic

The first matching horse marks the forest. From the next flip, before
each horse, the adapter also accepts square 256 and 512 single-level
BC1 materials with the existing 576 x 448 projective state checks.
It snapshots material bytes, preserves submission order and binds up to
eight SRVs per group. Nonempty triangle lists share a vertex buffer,
color and depth until the group ends. Incompatible raster state, target
changes, clears, capacity limits and flips close the group. Each group
still uploads and reads back both planes once. This is specific to the
measured scene and does not provide general guest memory coherence.

The paired control mirrors depth clears and follows the software
rasterizer's early return for unsupported eight-byte surfaces. It does
not add support for those surfaces. The paired run b__k76t6 had zero
control mismatches in all 48 completed active viewports. RGB changed at
22,489 of 12,386,304 pixels (0.182%), 54 beyond two levels, maximum 36.
The first frame only covers the horse. Later draws reuse the live
software inputs, so this does not measure inter-frame feedback.

Muted diagnostic SHA-256
`E047C3CE96232743943384BC96BCFEEFBA5EC432ED019EE14D0A644E89298294`.
D3D12 run 7488n2p7 submitted 551 nonempty batches in 142 groups
across 48 flips, median 11 batches per flip and maximum 12 in a group.
The timing baseline performs the same collection and material checks.

All 48 horse geometry keys matched. Over 47 flip intervals software
9yj4rnse took 16.551 s (2.840 FPS, 352.15 ms/flip), D3D12 7488n2p7
15.477 s (3.037 FPS, 329.30 ms/flip). Median summed GPU draw time
28.56 microseconds excludes transfers, fences and CPU work. Independent
RGB differences ranged from 0 to 250,204 pixels (median 191,489).
Use the paired result for local attribution. A single pair falls within
historical variability. The goal is 30 FPS (33.33 ms per completed flip).
Profile remaining mipmapped software draws by covered pixels and time
before selecting the next group.

## Four-level forest BC1 diagnostic

Live profile adds 128-square BC1, four guest levels (128/64/32/16),
wrap, linear trilinear filtering and the existing opaque state checks.
Upload uses per-subresource footprints. The shader estimates perspective
gradients from weighted UV and reciprocal W, adds signed bias, and clamps
to guest mip limits. Logged first expanded frame used 0..3 and zero bias.
Nonzero bias and narrowed clamps remain unverified. Offline replay still
checks its original single-level profile.

Muted forest.exe SHA-256 9B6D63F55994D3BC06D95B0393B6EFB098D84F273CBF2F304B852B806511F632.
All 48 horse keys matched at flips 1225..1272. Software 7q8rs5cf took
18.973 s (2.477 FPS), D3D12 zlwbz6e_ took 15.321 s (3.068 FPS).
Both collected 18,399 nonempty batches in 550 groups, largest 162,
including 17,848 mipmapped batches with 103,485 triangles. Median summed
GPU draw timestamps 86.86 us exclude synchronization and transfers.
Software also pays diagnostic collection costs. The previous hybrid
measured 3.037 FPS, so incremental speedup remains unproven.

Independent RGB difference median 200,563.5 pixels is confounded by
run variation. In paired f6pl2jr9 all 48 controls matched. Of 12,386,304
active pixels, 1,140,319 differed in RGB, 171 by more than two levels,
maximum 41. This is approximate visual agreement only. Profile CPU work,
synchronous transfers and remaining raster time before further expansion.

## Opening forest profile

Run python -B research/d3d12/build_live.py --profile, then the usual
muted run_live.py d3d12 and summarize_profile.py with the run directory.
Omit --profile on rebuild to remove the instrumentation. Use the same
generated gameplay source and link inputs. No production renderer edits.

Across 47 completed flip intervals the first profile jh29pn12 averaged
380.98 ms with 267.52 ms in blend-enabled CPU pixel loops. The detailed
profile 9icaqj9y matched all 48 geometry keys from zlwbz6e_ and averaged
335.44 ms (2.98 FPS versus 3.07 previously). No subtraction for profiling
overhead or run variation. The QPC sum was 15765.61 ms vs 15766 ms by
the flip clock. Times below are exclusive render-thread elapsed ms/frame,
including any descheduling. GPU timestamps overlap the CPU timeline.

- Vertex program including input fetch 4.64, other batch and geometry
  7.50, triangle setup 0.92. Collection 33.83 plus material snapshots 0.44.
- Software pixel loops 229.36 including 224.00 with blending enabled.
  Includes depth, sampling and shading, not isolated blend arithmetic.
- D3D12 service 12.18 including 4.84 fence wait, 1.21 guest copies,
  3.14 packing and upload recording, 1.25 unpack, 1.74 recording/submission.
  GPU upload/draw/download intervals averaged 1.46/0.10/1.15 ms.
- Outside timed regions 42.24 (unassigned), capture/report 4.15,
  presentation and clear 0.19. Mean 11.68 submissions per interval.

Seven double-modulated 64x64 DXT3 batches per frame shared a texture
address and averaged 139.76 ms, 2,792,100 put_pixel writes. They used
source alpha / inverse source alpha, ADD, depth test on, depth writes
and alpha test off. This is repeated coverage, not unique pixels.
Four 256x256 BC1 batches with the same blend factors, depth writes and
alpha test on averaged 56.00 ms. Format mapping follows d3d8_swizzle.h.
Prioritize paired validation of the DXT3 group with original order,
then blended BC1. Neither the effect identity nor correct overdraw
is established. Removing both costs for free would still leave about
140 ms/frame. Profile collection and the unassigned interval separately.

## Live forest alpha blending

Build with build_live.py and run run_live.py once per mode (paired,
software, d3d12). Diagnostic SHA-256
07C52F8E83CFCA070B8F929F495E6AC577BC55CAFABE23BB7D937F5D344EDE08.
Both profiles require the observed source-alpha/inverse-source-alpha
ADD equation on all four channels, wrap, smooth double modulation and
greater-equal depth. Separate PSOs preserve depth-write behavior.
64-square single-level DXT3 uses BC2_UNORM and point sampling as in
the software decoder, no alpha test and no depth writes. The 256-square
BC1 path retains alpha > 0 and writes depth. It supports the observed
four-level chain and the previous single-level texture layout. Changing
blend mode ends the resident group. Unsupported states stay on CPU.

Paired 7m3xwotk had 48/48 exact software controls. Comparing its hybrid
copy to those controls, 5,679,329 of 12,386,304 pixels differed in RGB,
56,175 by more than two levels, maximum 38. Much higher small-delta
count than the opaque path. Attribution to blend rounding alone is
unproven. The paired run covered 282 DXT3 and 188 blended BC1 batches.
The separate live run covered 338 and 188 respectively. Matched horse
geometry does not establish identical particle or texture inputs.
The paired copies share subsequent guest texture reads and cannot
validate independent render-to-texture feedback.

D3D12 p2vk_ft0 completed 47 flip intervals in 6.157 s (131 ms/flip,
7.634 FPS), 18,925 batches in 691 submissions. Median summed draw
timestamps were 188.1 us. Earlier mip-only zlwbz6e_ matched all 48
geometry keys in 15.321 s (3.068 FPS).
Same-binary software v20yww6c matched all 48 keys in 19.905 s
(423.51 ms/flip, 2.361 FPS). It collected 325 eligible DXT3 and
188 blended BC1 batches. Independent RGB differences ranged from
0 to 201,058 pixels, median 197,830.5. Use paired for the local
comparison. These are single muted diagnostic runs with frame dumps.
Reprofile remaining CPU work and quantify accumulated blend errors
before promoting this path.

## Post-blending CPU profile

Two muted --profile runs matched all 48 geometry keys of p2vk_ft0
(131.0 ms per flip unprofiled). Exclusive render-thread wall means over
47 intervals, including instrumentation and scheduling, in ms per flip.

| Stage | kr232pp9 | 17j1u_ww |
| --- | ---: | ---: |
| Collection option reads | 34.29 | 32.85 |
| Other renderer option reads | 16.83 | 16.17 |
| Other collection including snapshots and gathering | 1.18 | 1.18 |
| CPU pixel loops | 34.00 | 33.17 |
| D3D12 service including waits | 17.29 | 14.57 |
| Geometry, vertex program and triangle setup | 13.45 | 12.67 |
| Command dispatch excluding timed children | 7.51 | 7.92 |
| Presentation, clears and diagnostic capture | 1.66 | 3.28 |
| Outside measured methods | 16.41 | 14.52 |
| Total | 142.61 | 136.33 |

In 17j1u_ww the per-key timer sum matched the option totals. Mean
calls and ms per flip were RECOMP_NV2A_BC1_FILTER 6038 / 11.65,
RECOMP_PB_DRAW_TRACE 3311 / 8.08, RECOMP_PB_EXEC_VERBOSE 3312 / 8.05,
TA_PAIR 3220 / 7.67, TA_FOREST_DIR 3312 / 6.80 and TA_D3D12 3220 / 6.74.
These costs are specific to the diagnostic environment. Cache stable
launch options in the separate build first and measure the actual gain.
No caching or rendering change was made in this profile.

Remaining blend-enabled pixel loops took 27.98 ms. In kr232pp9 the
three largest groups were linear X8R8G8B8 passes totaling 20.46 ms.
Check render-to-texture dependencies before moving them. Both runs
averaged 14.68 submissions and 5.59 ms waiting on fences. GPU timestamps
for upload/draw/download in 17j1u_ww were 1.64/0.19/1.39 ms, overlapping
the CPU timeline. Removing all timed option reads at zero cost would
still leave about 87 ms in this profile. No 30 FPS claim.

## Startup option snapshot

The isolated forest build snapshots TA_FOREST_DIR, TA_PAIR, TA_D3D12,
RECOMP_NV2A_BC1_FILTER, RECOMP_PB_DRAW_TRACE and RECOMP_PB_EXEC_VERBOSE
before main. Values are owned for process lifetime. Presence checks and
exact string comparisons remain distinct. Restart to change these options.
Use run_live.py d3d12 --uncached for the former per-call behavior. The
pinned source is unchanged. The adapter instruments the generated copy only.

Muted forest.exe SHA-256 3EAE2D27A452C858855EFE1C8529DFC30D4540F387955E2B6DB97675BB090A55.
First 48 consecutive captured forest flips per run (47 intervals):

| Setting / run | ms | ms per flip | FPS | nonempty batches |
| --- | ---: | ---: | ---: | ---: |
| off iqtgwmue | 6322 | 134.51 | 7.43 | 18877 |
| on bwrlbp8_ | 3720 | 79.15 | 12.63 | 19561 |
| on reqt2muz | 3834 | 81.57 | 12.26 | 19536 |

Only one and two geometry hashes respectively overlapped the uncached
run. These are independent scene timings. No matched-frame speed or
pixel equivalence claim. The uncached control matched all 48 geometry
keys from the previous blended binary p2vk_ft0.

Cached paired fuzkm9p3 excluded from timing. All 48 software controls
matched. Hybrid vs software had 5,907,109 changed RGB pixels per
12,386,304 viewport samples, 101,116 beyond two levels, maximum 37.
The previous paired run had 56,175 beyond two. Scene and draw variation
prevent attribution to the option snapshot. Visual parity remains open.

## X8R8G8B8 screen passes

Diagnostic only. In the sampled forest frame (ai7v9455), five additive
draws read the active frame into a 256-square intermediate, followed by
in-place work. The main target then samples this intermediate additively
and a separate 640x480 source with inverse source alpha as destination
factor. The last two passes now use color-only D3D12 pipelines. No depth
transfers for them. Preserve software for overlapping spans and flush
before surface changes. Inputs use the software path's flat diffuse,
point sampling, clamped texel coordinates and forced opaque X channel.

Initial all-pass paired qhwo1_oo had 1,224,819 RGB pixels beyond two
levels in at least one channel. In 99n77hxv on the top row, the additive
pass left destination samples unchanged where the source contained
nonzero color and the preceding texture row was black. Recompute screen
barycentrics from original triangle positions and choose an integer
coordinate when multiplying it by the area exactly reconstructs the
numerator. This avoids flooring just below exact boundaries.

With this correction wkmgjbc2 (two final passes) had 114,828 pixels
beyond two of 12,386,304, max 35. Adding the five intermediate draws
in u7qwcz1u raised that to 350,151, max 37. Both had 48 exact software
controls. Keep the latter variant restricted to run_live.py paired
--test-downsample. In-place draws still execute in software. Paired
comparisons share historical guest texture inputs, so cannot verify
cross-frame feedback or isolate causes across different runs.

Final timing binary SHA-256
26D3B53BDA5E7F110A4477549D3A460A1B05C01884C6F018D55A37055A4849D3.

With --screen-off xfxm1bok 47 intervals took 3846 ms (12.22 FPS).
Default d3d12 val0unqu took 3181 ms (14.78 FPS) with exactly one
additive and one alpha screen pass per captured flip. Only the first
three geometry hashes matched. This is a scene-level comparison.

## Post-screen residency and synchronization profile

Two bounded muted --profile captures. First 48 forest flips, 47 intervals.
Use summarize_profile.py with the capture directory. The parser stops at
the 48th flip to exclude partial shutdown records. Each per-frame fence
count matched the number of nonempty submissions. The second capture
adds per-batch DXT5 timing. These include logging and timing overhead.
Only 2 and 1 geometry keys matched val0unqu respectively. The 67.68 ms
unprofiled run cannot be divided exactly using these observations.

| Mean per interval | _uhiiazm | ldcelg3t |
| --- | ---: | ---: |
| Wall ms | 81.70 | 93.57 |
| Software pixel loops ms | 22.20 | 21.46 |
| Five additive downsample passes within loops ms | 7.80 | 7.73 |
| D3D12 service ms | 17.27 | 16.49 |
| Fence waits within service ms | 6.12 | 6.42 |
| Submissions | 16.74 | 16.72 |
| Target payload MiB both directions | 67.78 | 67.68 |
| Geometry, vertex and setup ms | 13.96 | 13.55 |
| Outside instrumented methods ms (median) | 13.57 | 15.65 |
| GPU timestamp upload/draw/download ms | 1.73/0.21/1.41 | 1.98/0.28/1.43 |

GPU timestamps overlap CPU wall time. Target payload counts logical
color/depth bytes only, excluding textures, padding and host staging.
Unassigned intervals were variable (second p95 76.52 ms), with no
established cause. No behavior changes to the live renderer in this pass.

Of 786 submissions in ldcelg3t, 645 followed another using the same
color/depth pair in the same interval. 255 had no tracked pixel loops,
writes or clear in between. This does not rule out guest reads or writes.
410 flushes occurred at unsupported format 0x0F (DXT5 per d3d8_swizzle.h),
all returning to the same pair. 281 gaps had tracked writes. The first
run had 411 such flushes. In the second, 292 of 1048 DXT5 batches wrote
color or depth. The pixel loops took 3.52 ms/frame. The observed profile
is 128x64, four levels, one double-modulated texture, blend off, alpha
greater than zero, depth greater/equal with writes. Verify sampling and
use compatible material switches on resident targets before expecting
savings. Do not skip guest-visible writes. Separately address the
downsample accuracy discrepancy before promoting GPU downsampling.

## DXT5 and mixed BC1/BC3 residency

The separate live diagnostic accepts 128x64, four-level DXT5 in the
observed unblended double-modulate profile. It preserves the existing
wrap, alpha > 0 and greater-equal depth/write gates. D3D12 uses
BC3_UNORM with the original four block levels (10,880 bytes). Match
the pinned software point sampler at level zero for DXT5. Only BC1
takes the filtered path. No claim about retail filtering is implied.

Slot selection now compares the complete material state, bias, format
and bytes. Within compatible groups change SRV and sampling constants
in original draw order without an intervening target copy or wait.
The pool retains distinct uploads per simultaneous material. Unsupported
draws, render target changes, capacity and guest visibility boundaries
still end the group. Residency is confined to a submission.

Muted separate forest.exe SHA-256
E451E302A2041DD31992543DB99C891BB40254A773B8DE9CB5D84C5EB6AB5DA8.
Build with build_live.py and compare run_live.py d3d12 --dxt5-off
against run_live.py d3d12. Run paired separately for software controls.

| First 48 flips, 47 timed intervals | off y741vqon | on 7mbv_dda |
| --- | ---: | ---: |
| Elapsed ms | 3553 | 2922 |
| ms/flip | 75.60 | 62.17 |
| FPS | 13.23 | 16.08 |
| Submissions in timed intervals | 790 | 470 |
| Target payload MiB per interval | 68.05 | 38.74 |
| Largest group, nonempty batches | 162 | 287 |

Two color-only screen submissions per interval, others color and depth.
Payload estimate is 608 x 464 x (8 bytes per screen submission plus
16 bytes per other submission) in both directions combined. Excludes
textures, padding and staging. Enabled run submitted 283 DXT5 batches
with 518 BC1/BC3 transitions in 94 mixed submissions. Only four geometry
keys matched. These are independent scene timings. Independent RGB
differences on those four ranged from 0 to 178,942 pixels.

Paired 520_wpi6: all 48 active software controls matched. Hybrid versus
software changed 5,909,090 of 12,386,304 RGB pixels. 62,083 (0.50%)
exceeded two channel levels, maximum 33. This includes existing hybrid
differences and shared historical guest inputs. It does not isolate
DXT5 error or prove pixel equivalence. The GPU downsample experiment
remains disabled.

## Exact screen reductions in the separate gameplay build

Supersedes the earlier experimental rasterized downsample path. Run
run_live.py d3d12 --downsample-off for CPU reductions, d3d12 for GPU
reductions, or paired for both controls. All use the muted diagnostic.
SHA-256 7D53A2CAF89B4896B7AB30EA7F53CB4FEBE2711C9EF64F2337F561259FE56CDB.

The CPU nonprojective loop accepts all edges on both triangles. It
packs double-modulated RGBA to bytes before additive blending and rounds
each contribution with (source * sourceAlpha + 127) / 255. Ordinary
triangle coverage and fixed-function blending do not guarantee those
same operations. No attribution of the entire prior error to one cause.
screen_reduce.hpp executes the original ordered triangles per output
pixel in one D3D12 compute dispatch for the five observed 640x480 to
256x256 passes. Input is mapped upload memory, output uses a fenced
256-square readback before in-place CPU consumers. No intermediate
readback between passes during timed runs. Scope is the checked
non-overlapping screen profile, not general guest feedback.

In paired-iveygkvk, 240 matched-source comparisons (15,728,640 ARGB
pixels) had zero differences. The independent CPU copy using the hybrid
source also matched all 48 five-pass GPU outputs exactly (3,145,728
pixels). Changing only the source between the two software paths changed
1,201,172 intermediate pixels. Earlier pipeline differences therefore
propagate through these passes. All 48 completed software controls matched.
Hybrid versus software at flip changed 6,805,046 RGB pixels, 298,182
beyond two levels of 12,386,304 (2.41%), max 35. The local operation
matches for this sample. Complete frames are still approximate and
the comparison shares historical guest inputs.

Independent first 48 forest flips per run, 47 intervals. CPU reduction
b1pz8xtu took 2738 ms (58.26 ms/flip, 17.17 FPS). GPU 2q2ilv3k took
2391 ms (50.87 ms/flip, 19.66 FPS), five reductions on each of 48
flips. One geometry hash matched, insufficient for a matched timing
claim. Observed 473 vs 521 submissions including the initial flip.
The profiler generation was checked, no new profiled timing claimed.

### Forest profile after compute reductions

Build with `python -B research/d3d12/build_live.py --profile --lean`
and launch with `python research/d3d12/run_live.py d3d12 --profile`.
This selects forest_profile.exe in the isolated gameplay build. Omit
--lean at build time for verbose per-material logging. Run
`python research/d3d12/summarize_profile.py <run-directory>` afterward.

Muted runs each completed 48 flips. Verbose tua8r2kh took 3251 ms over
47 intervals. Lean bp11kuzr took 2672 ms (56.85 ms, 17.59 FPS) with
2671.5 ms accounted by render-thread QPC. Only two geometry hashes
matched the 50.87 ms unprofiled reference. These independent windows
include scheduling and instrumentation costs, especially per-triangle
timer calls. Do not subtract their means to estimate a speedup.

Lean exclusive mean ms per interval, rounded

- Batch and geometry 14.07 including vertex work 4.46, clip 1.87,
  setup 0.99 and remaining batch work 6.74. Mean 61,784 clip inputs,
  76.02% rejected, 15,466 output triangles. Vertex cache hit 70.30%.
- Software pixel loops 10.53 including blend 8.92.
- D3D12 service 10.16 including guest copies 1.00, pack/unpack 3.72,
  record/submit 1.41 and fence wait 4.03. GPU upload/draw/download
  timestamps 0.94/0.23/0.75 overlap the host intervals.
- Collection 2.62, dispatch 3.88, capture 1.59, clear/present/options
  0.22 and 13.76 outside timed method dispatch (unattributed).

Both runs recorded 517 submissions and 39.24 MiB logical target traffic
per interval. Four boundaries per interval reused the color/depth pair
without recorded pixel loops, writes or clears (two group changes and
two blend changes). Audit guest reads, aliases and resource dependencies
before combining these. Potential reduction of 17.22 MiB and four waits
per interval is an upper bound. For geometry, test cached clip-plane
outcodes for trivial rejection against identical clipped output before
changing the renderer. No rendering behavior change in this profile.

### Resident forest stalls and software blend profile

The resident candidate uses forest_clip.h for unchanged-plane trivial
accept/reject, per-material opaque/blended pipeline selection and a
software triangle flush for unsupported blend batches. Build with
build_live.py and select run_live.py d3d12 --resident. The original
forest.exe remains the default launcher control. The --verify build
checked clip output bytes in paired x9sd5u8p. All 48 software controls
and 240 reductions matched. Hybrid frames still differed from software
at 172,238 pixels beyond two RGB levels, maximum delta 35. Independent
48-flip control 3dp89bal and candidate hefnfint / b36lmiw8 measured
18.56 and 15.41 / 18.44 FPS. No established throughput improvement.

Run build_live.py --profile --stalls with or without --buffered, then
run_live.py d3d12 --profile and summarize_profile.py <run-directory>.
The buffered variant retains about 52 MiB until after timing flip 48.
Both muted profiles recorded eight submissions per full frame and
26.33 MiB of logical target traffic, down from eleven and 39.24 MiB.

Direct ozlt9av0 measured 2896 ms over 47 intervals. Frame 8 took
189.24 ms including 132.85 in prior-flip logging/capture and 2.39
in fence wait. Buffered 8b62swod measured 2657 ms, median 55.58 ms,
capture median 0.56 ms. Seven landmark matches do not establish
identical scene inputs. Separate windows with profiling overhead.
This isolates a capture stall but cannot assign earlier unprofiled
outliers. Frame 2 still took 105.75 / 102.32 ms with D3D12 recording
and setup 38.54 / 29.39 ms versus median 0.60 / 0.54. The timer
includes lazy resource creation. Specific driver costs are unknown.

Buffered software blend loops averaged 8.77 ms. Batches of at least
0.05 ms accounted for 8.74. Formats C and B each rejected about
257,304 fragments on depth per interval, averaging about one depth
pass each, costing 2.29 and 2.24 ms. Preserve passing pixels and depth.
DXT3 cost 2.12 ms with 1,417 alpha discards and 237 writes. Format
1E cost 2.09 ms. Next test exact depth rejection before shading or
resident GPU execution for C/B, comparing both depth and color.
Median geometry 13.56 ms and outside-method time 15.07 ms remain
larger aggregates. Outside includes scheduling and other work. These
figures do not imply that eliminating blending alone achieves 30 FPS.

### Opt-in D3D12 early depth for the two forest overlays

Use build_live.py --depth then run_live.py paired --depth for controls,
or run_live.py d3d12 --depth for timing. Use compare_live.py on the
paired directory alone or on two timing directories. The sibling
forest_depth.exe leaves forest_resident.exe available as a control.

The two six-index passes use different texture and combiner states.
depth_mask.h gates the candidate by format word, clip, depth state
and bounded geometry. depth_mask.hpp dispatches conservative coverage
and GEQUAL rejection with a two-unit guard. Each dispatch uploads the
current packed plane and reads a bit mask back. CPU code still evaluates
surviving fragments including exact edges, depth, shading and blending.
This adds a fenced dispatch per accelerated triangle, separate from
the existing group count and gpu_us field. GPU rejects do not increment
the software zeta_rejected counter. Timing uses completed flip intervals.

Muted paired qu5bz1kn completed 48 flips. Both shadow branches used
early depth. On the software-input branch all 220 per-triangle comparisons
of 608x464 packed depth/stencil and color matched the unmodified software
result. All 48 software controls and 240 matched-source reductions passed.
Hybrid vs software still differed beyond two RGB levels on 138658 of
12386304 pixels (1.12%, max 39). This validates the measured workload,
not general depth equivalence or format B texture support.

Muted resident vflgkj4u vs depth r_d24lqv, 48 flips each over 47 intervals.
2293 vs 2041 ms, 20.50 vs 23.03 FPS, median 48 vs 42 ms. Depth timing
included 96 C and 96 B dispatches. No shared geometry hashes in these
windows. Compared to earlier b36lmiw8 three hashes matched, two exact RGB
frames and one with 179240 changed pixels. A landmark is not full scene
identity. No matched timing or complete-frame parity claim.

### Opt-in DXT3 depth writes and flat screen blending

Build with python -B research/d3d12/build_live.py --blends. Run
research/d3d12/run_live.py paired --blends for validation or d3d12
--blends for timing. Use --depth alone for the prior executable.
The separate forest_blends.exe retains the conservative early-Z path.

In trace z1nh6ez4 the 128-square BC2 draw used depth writes and alpha
greater than zero. The diagnostic uses point sampling at level zero to
match the CPU path, with the blend-write pipeline. Screen draws had a
bound texture but zero sample mask and flat packed color. Compute replays
their ordered inclusive edges and integer alpha arithmetic, up to eight
batches per same-target group. Other states retain existing paths.

Muted paired skx3hlra completed 48 flips. All 112 flat batches matched
ARGB exactly from matching input, and grouped output matched an independent
software replay on the hybrid input. 47 DXT3 comparisons from software
inputs had 2385 differing ARGB pixels, one beyond two levels (peak 32,
frame 31). 193 packed depth values differed (max D24 delta 83), stencil
unchanged. The earlier ungrouped jioz_f4g captured the same DXT3 totals.
Keep this experimental. Inspect DXT3 coverage and interpolation before
promotion. All 220 early-depth checks, 240 reductions and 48 software
controls passed. Hybrid vs software at flip differed beyond two RGB
levels on 237705/12386304 pixels (1.92%), max 37. These differences
include earlier passes and cannot be attributed solely to this change.

Independent muted 48-flip windows (47 intervals, native capture enabled)
- Ungrouped ypf3j3gv, 560 groups, 2070 ms, 22.71 FPS, median 41 ms.
- Grouped dmazhu0m, 475 groups, 2172 ms, 21.64 FPS, median 42 ms.
- Depth control 6hiypqpd, 380 groups, 2184 ms, 21.52 FPS, median 45 ms.

Both blend windows included 47 DXT3 and 133 flat draws. Group counts
exclude early-depth dispatches. No matching geometry hashes between
the grouped and fresh depth windows. No established FPS gain. Next
measure the extra target copies and waits with deferred image capture.

### Grouped blend transfer and synchronization profile

Run python -B research/d3d12/build_live.py --blends --profile --lean --buffered
then python research/d3d12/run_live.py d3d12 --profile. Add --audit to
the build for a separate byte comparison. Use summarize_profile.py on
each run directory. Use unpaired D3D12 only for these instrumentation
options. The audit deliberately adds copies. Both runs used a sibling
profiler, muted, with image files written after the timed window.

Timing vkh0opp6 and audit ohi8c77p each completed 48 flips. Over flips
2 through 48 each recorded 470 render groups plus 188 mask dispatches.
All 658 fence counts and seven CPU service stages reconciled per flip.
Logical main/intermediate target and mask bytes total 37.46 MiB/interval
including pitched mask input. Excludes texture/vertex data and duplicate
CPU staging. This is not a physical bus counter. Timing run averaged
52.66 ms QPC with instrumentation. Do not compare to unprofiled FPS.

Mean service 11.38 ms including 4.335 fence wait, 2.789 pack, 1.228
unpack, 0.999 guest copies, 1.488 record/setup and 0.542 submit.
Packing includes material and vertex work. Mask stages include CPU
service but no GPU timestamps. Render timestamps overlap host waits.

1. First two group-change flushes precede the depth-writing BC2 draw.
   Both consecutive boundaries had identical 608x464 color and packed
   depth planes in 47/47 intervals each. Keep the attachments across
   all three, preserving material and PSO changes. Candidate savings
   2 waits (0.968 ms observed) and 8.61 MiB per interval.
2. Additive to alpha to flat had unchanged destination color at both
   boundaries 47/47. Retain the same GPU color surface through compute
   using explicit transitions and a compatible resource/view. Candidate
   2 waits (0.530 ms observed) and 4.30 MiB. Keep final publication.
3. BC2read uses zero depth write mask. Elide depth-only readback and
   unpack for this state (1.08 MiB). Still supply depth for testing.
   The four early depth dispatches cost 0.696 ms of waits combined.
   Mask C inputs changed within the pair 8/47 and from C to B 29/47.
   Mask B to B and B to BC2read matched over the compared extent 47/47.
   Do not share masks across different triangle parameters.
4. Preserve CPU boundaries after BC2write and before the landmark.
   Both planes changed in each interval. Reduction output also changed
   before additive sampling 47/47. The reduction source matched prior
   color only over the observed 608x464 region of a larger texture.

Byte equality cannot exclude intervening reads. Before merging check
guest reads, aliases, descriptor lifetime and capacity, and compare
paired color/depth again. Current allocator, uploads and descriptors
are reused after each fence. Queue ordered work in one list or provide
distinct in-flight storage. No waits removed. Timing is an opportunity
estimate, not a predicted speedup.

### Incremental resident draws and read-only depth

Use python -B research/d3d12/build_live.py with one stage flag, then
python research/d3d12/run_live.py paired or d3d12 with the same flag.
All stages remain separate diagnostics. --barriers applies guest idle,
semaphore and vertex alias guards without enabling the three changes.
--chain1 adds the compatible depth-writing BC2 draw to the preceding
forest list with an independent material slot. --chain2 adds ordered
additive, alpha and flat rendering on one list. Graphics output goes
through a device-local pitched buffer into compute, with the final
output read back once. --chain3 also omits copying depth out of a
read-only PSO and skips unpack and publication of unchanged depth.
Depth input and state transitions remain. Per-stage resources stay
alive through the final fence. Texture inputs are snapshotted and
target, alias, clear, software draw and completion boundaries retained.
These checks do not establish absence of arbitrary asynchronous CPU reads.

Rejected broader experiment: fekucmwj passed but bc8xzi9l stopped at
frame 33. In a783vfpa frame 15, one color pixel differed at the
eight-material split, packed depth unchanged. Retain that split. The
cause of the pixel difference remains unknown. nca9trz3 passed after
narrowing, then we added the vertex overlap guard.

Final paired 9z7wp308: 48 flips, 32 forest and 96 screen handoffs saved.
Combined vs split GPU replay matched byte-for-byte for the compared
color/depth planes, including 104 forced vs omitted depth readbacks.
220 early-depth checks passed. Flat screen 113/113 exact, all 240
reductions and 48 software controls passed. Same-input BC2 vs software
still had 2385 differing ARGB pixels (one beyond two, peak 32), 193 depth
differences (max 83), zero stencil differences. Across completed hybrid
frames 179620/12386304 RGB pixels exceeded two levels (1.45%, peak 37).
No full-renderer parity claim.

Independent muted captures, 48 flips, 47 intervals, normal capture
- Original blends 215ziimz: 475 groups, 2171 ms, median 43 ms, 21.65 FPS.
- Barriers s54_geni: 595 groups, 2117 ms, median 43 ms, 22.20 FPS.
- Final jjsdctav: 454 groups, 2196 ms, median 45 ms, 21.40 FPS.

Each had another 192 mask dispatches. Final run merged 34 forest and
96 screen boundaries, skipped 85 depth returns, and flushed 171 times
at guest sync, zero vertex overlaps. Only two common landmark hashes
with barriers (frame 3 and 4 differed at 187710 and 196273 RGB pixels),
none with original. These are independent scenes, not matched timing.
Fewer submissions did not demonstrate a speedup. Profile remaining
sync points and host work before promoting. Keep original playback.

### Guest synchronization and command inventory profile

Build with python -B research/d3d12/build_live.py --chain3 --host
(add --detail to time every note, or --inventory-replay to record command
IDs and counter snapshots). Use run_live.py d3d12 --host, then
summarize_host.py <directory>. Three muted 48-flip runs, 47 complete
intervals each. Only the host diagnostic relinks instrumented copies of
the poller and scanner. Original guest execution and gates remain.

Historical jjsdctav logged 171 nonempty synchronization flushes across
48 samples without cause attribution. Repetitions over frames 2–48
- ucxnlumq detailed: 1269 idle, 501 releases, 169 release flushes.
- ot4jfk_5 sparse: 1269 idle, 501 releases, 186 release flushes.
- a45j0z2k inventory capture: 497 releases and 177 release flushes.
No idle flushes. Every release reached publication. Per-frame cause
counts reconcile with independent barrier counters. The capture had
a concurrent diagnostic between group tokens on frame 13. Parsing ends
at that frame's barrier and validates the sum. Do not remove releases.

Detailed exclusive wall means in ms: inventory 15.03, scanner remainder
3.79, polling 0.36, mirrors 0.12, yielding 0.85, guest release flushes
3.07 plus 1.80 fence wait, all fences 5.14. Thread CPU time 48.20 ms
per 52.76 ms interval. This measures the command consumer, not an
exclusive main game thread breakdown. Time probes and scheduling affect
these values. Sparse run sampled 38319/4922269 lookups and estimated
15.34 ms, subject to probe overhead. The scanner performs about 40.5
million linear table comparisons per interval. The table feeds the
method survey, even when execution alone invokes the scanner.

Offline inventory_bench.py <capture-directory> replays original note()
versus a 64 KiB subchannel/method index, retaining original insertion,
order and out-of-range behavior. In a45j0z2k, 4878667 methods, 442
distinct before and after, six byte-identical final tables. Three-trial
median ms per interval 8.8008 original and 0.0644 indexed. No new entry
or overflow coverage in this sample. Isolated replay excludes guest
work and rendering. Do not subtract these numbers from live FPS.
Next candidate: test indexed bookkeeping with cold-start, overflow and
method-range coverage, keeping command dispatch and semaphore writes.

### Indexed command inventory in the separate gameplay build

Build with `python research/d3d12/build_live.py --chain3 --indexed`.
Run `python research/d3d12/run_live.py d3d12 --indexed` for muted timing
or substitute `paired` for `d3d12` for software controls. The linear
comparison uses `d3d12 --chain3`. Only forest_indexed.exe uses the new
scanner. Its single-owner, append-only inventory uses one-based slots.
Misses and unaligned or out-of-range keys still use the original note().
If the inventory ever resets, reset the index with it. Dispatch and
synchronization are unchanged. Each sampled flip validates cached slots.

The cold fixture matched the full linear table including repeated keys,
invalid ranges, capacity exhaustion and subsequent hits. The overflow
warning is expected. Replay a45j0z2k matched all six final tables with
4,878,667 commands. Median linear/indexed costs were 9.204/0.103 ms per
interval. Live a6jpyzdf recorded 4,852,309 commands across intervals
2–48 and 442 distinct keys at every sampled flip.

Muted independent windows of 48 completed forest flips (47 intervals)

| Capture | Scanner | Total ms | FPS | Median / p95 / max ms |
|---|---|---:|---:|---:|
| 082c8by1 | linear | 2063 | 22.78 | 43 / 49 / 84 |
| a6jpyzdf | indexed | 1416 | 33.19 | 29 / 36 / 78 |
| sxk4kb2v | indexed | 1473 | 31.91 | 28 / 38 / 116 |

Only two draw anchors matched the first indexed run and none matched
the repeat. At frames 3 and 5 the mean per-pixel maximum RGB difference
was 1.42 and 1.48 levels. Fade timing may differ. These independent
windows do not establish pixel equivalence or sustained gameplay speed.

Paired dwomi407 matched 48 software controls, 220 early depth checks and
240 downsampling passes. Flat passes were exact. DXT3 had one ARGB pixel
beyond two levels, 193 depth changes (peak 83) and no stencil changes.
Across 48 completed hybrid frames 206,224 of 13,541,376 RGB pixels
differed from software by more than two levels (1.52%, peak 33).
These are hybrid vs software differences, not isolated scanner deltas.

### Indexed frame pacing investigation

Use build_live.py --chain3 --pace, run_live.py d3d12 --pace, then
pacing.py <capture-directory>. The separate forest_pace.exe uses the
indexed scanner and QPC intervals between consecutive sampled flips
on the same consumer thread. Timing includes diagnostic overhead.
Images are saved for 1–48 and 180. Frame 49 still pays for capture 48.
Capture includes reporting. Outside includes time awaiting submissions.
Fence measures host wait time, not GPU utilization. Batch includes CPU
processing and submission. These measurements do not time monitor scanout.

Original sxk4kb2v 116 ms was flip 1237 to 1238, from 10 grouped draws
to the first full forest workload. No repeated triangle messages.
A guest lock wait was logged without duration. The original capture
cannot assign all 116 ms. In 180-flip profiles _qnsxvz_ and 6x4qrxnl
the same interval took 79.13 and 77.95 ms. First-use batch/pipeline
setup took 19.88/19.76 ms, texture allocation 17.42/14.49 ms, outside
10.02/12.51 ms, fence waits 6.42/4.81 ms. The second profile separated
triangle messages from batch time. In the first profile they are included.

In 6x4qrxnl frame 14 spent 74.66 of 107.82 ms printing 1430 triangle
messages. Frame 62 spent 16.80 of 41.51 ms printing 349. The software
triangle counter can remain divisible by 500 across many GPU batches.
Report each milestone once. Separately pre-create measured cold resources
during loading and verify the transition cost before adopting that change.

Frames 50–180, without the prior frame image write, averaged 35.03
and 31.19 FPS, p95 31.86 and 37.56 ms, 1 and 50 of 131 over 33.33 ms.
In the second run excluding triangle logging above 1 ms, 49 late vs
81 timely intervals averaged 7.90 vs 5.50 ms waiting on fences, 18.67
vs 17.15 ms in batches and 4.20 vs 3.16 ms in release processing.
Investigate resource reuse and CPU dependencies at each fence before
combining submissions. Budget at least 4.3 ms savings at the slower
p95 and additional tail headroom. Repeat across cold and warm windows.
Constant 30 FPS remains unverified. No pacing cap or guest wait changes.

### Opt-in steady forest benchmark

Run from the project root with the separate gameplay objects. The following
commands are individual operator steps. Do not queue launches. All live
runs use the muted launcher with isolated saves and a 210 second bound.

1. Build with `python -B research/d3d12/build_live.py --chain3 --steady --survey`.
2. Use `python research/d3d12/run_live.py d3d12 --steady` once to collect
   the local programs.bin. Survey timings include instrumentation.
3. Rebuild with `python -B research/d3d12/build_live.py --chain3 --steady --vp <path-to-programs.bin>`.
   Without --vp the interpreter stays active. Only use a local trusted
   capture. Generated C and captured programs remain in ignored dump/analysis.
4. Use `python research/d3d12/run_live.py paired --steady` and check
   compare_live.py and steady_check.py on the resulting directory. The
   latter also checks split groups in submission order. It still requires
   all five reductions per frame, exact groups and 48 software controls.
5. Use the step 2 launch command for each timing window. Run steady_stats.py
   on the reported directories. The 180 completed guest flips must be
   consecutive. The 179 QPC intervals include the first full forest frame.
   Capture writes only the final frame after timing. Rates measure throughput
   at the guest flip, not display scanout. No FPS cap or artificial pacing.

The diagnostic executable forest_steady.exe inherits indexed command
bookkeeping. It reports triangle milestones once and reduces draw logging.
It creates the measured forest resources on the first startup flip and
retains allocation on demand. A reusable fence event keeps required waits
before CPU reads. Bounded polling avoided zero waits in gd6utul0 and was
removed. Readbacks in timing mode use the live 2560-byte guest pitch and
convert depth in place while preserving stencil. Paired checks use packed
shadow planes, so they do not independently validate the guest pitch path.

Depth rejection reuses a conservative GPU mask within a single GEQUAL
batch for the same surface and an equal or lower vertex depth ceiling.
Depth can only increase on passing writes. The original bounded geometry
gate remains, with a 32-unit conservative margin and final CPU coverage
and depth tests. This is a workload-specific optimization. Mask uses are
counted by the old C/B fields. Subtract logged reuses to count actual
mask dispatches for the same window.

The survey b8h5hfdu saw three vertex programs over 2,160,902 calls.
steady_vp.py specializes the pinned interpreter by expanding each instruction
with its literal words. Batch entry checks the valid bits, end marker,
length and all code words. Inputs and constants stay live. Other programs
still interpret. Paired execution reinterprets every specialized result,
checking status and all output bytes on success. In 3mv5r38y all 562,908
calls reported by flip 47 matched. All 48 software controls, 220 paired
depth checks, 240 reductions and 48 grouped comparisons passed. There
were 212 mask reuses. Hybrid vs software still differed beyond two RGB
levels at 254,712 pixels out of 13,541,376 (peak 38). This does not
demonstrate pixel parity. A prior j9vjogoj comparison had a 2+3 split
at frame 6, failing the strict single-group assumption but matching all
240 reductions and all 49 group outputs.

Final candidate adds SSE four-lane MAC operations to the specialized
programs, preserving scalar dot addition order and zero-product handling.
The old single-group comparison flagged 1vkj2lsu frame 6 (2+3 passes).
steady_check.py confirmed all 240 passes and all 49 group outputs.
48 software controls, 220 early depth checks and 562,908 reported
specialized calls passed. 212 mask reuses. 188,885 RGB pixels beyond
two levels across 48 hybrid frames. DXT3 has residual differences
(2385 ARGB pixels changed, 1 beyond two, 193 depth differences, zero
stencil differences). The paired reference still exercises the original
interpreter for each specialized result. This is a sampled check only.

The launcher stops writing presentation BMPs at the New Game transition
in this build. Actual GDI blits remain enabled. Timed runs suppress
periodic GPU summaries and per-flip diagnostics. The in-memory cost
trace counts time between push runs as outside, including polling and
scheduling. Fence time includes host completion checks and waits. It
does not measure device busy time. Setup at first flip took 197–199 ms.

| Final muted run | FPS | First full ms | Median ms | p95 ms | Worst ms | Late / 179 |
|---|---:|---:|---:|---:|---:|---:|
| ga976mr6 | 43.67 | 39.07 | 21.96 | 28.17 | 39.07 | 1 |
| r8e3rzwy | 47.57 | 31.88 | 20.69 | 26.05 | 31.88 | 0 |

Each avoided 360 mask submissions by flip 180. Every remaining submit
still waited for completion before CPU access. All 356 intervals after
the first full frame across these runs met the 30 FPS budget. The one
opening miss included 20.43 ms outside push execution and 3.53 ms fence
time, vs 14.06 and 3.44 ms on the clean repeat. Exact cause of that
variation is unresolved. Earlier candidates had occasional longer stalls,
including 109.89 ms in eo0x3g2w. Do not infer guaranteed display pacing,
whole-tutorial performance or unmuted playback from these short windows.
Pause at the 30 FPS forest checkpoint. No 60 FPS work or promotion.

### Muted D3D12 USB tutorial through Adventure Mode

Use build_live.py --chain3 --tutorial --vp <local-programs.bin> then
run_tutorial.py for a single visible USB run. Use the battle marker at
the HUD and stop marker after movement. Separate forest_tutorial.exe.
The original 2puiyzhz run stopped on invalid depth during the horse ride.
In tutorial mode, validate all three vertices before appending. Publish
the completed prefix, then rasterize the unrepresentable triangle and
remaining batch in software. No clamping or skipping. Retry wn9xv57b
recorded out-of-range depths beginning at flip 4855 with zero prefix.
The original strict forest benchmark remains available.

The horse landmark stopped advancing at sample 736. Use tutorial_stats.py
on the run directory and ranges below. QPC measures completed framebuffer
latches including software work and repeated images, not monitor scanout
or unique movie frames. Screenshots sampled every two seconds define
approximate windows. Input and image logging add overhead.

| Shots | Visible segment | FPS | p95 ms | Over 33.33 ms |
|---|---|---:|---:|---:|
| 103-130 | Ride and confrontation | 15.94 | 203.74 | 522/862 |
| 142-170 | Battle HUD through 0 HP | 10.72 | 122.05 | 601/601 |
| 173-185 | Wraith and Idrial close-up | 6.30 | 248.54 | 150/150 |
| 186-198 | Revival effects | 18.09 | 65.24 | 434/434 |
| 200-219 | In-engine recovery | 9.04 | 206.13 | 344/344 |
| 225-237 | Adventure prompts | 6.43 | 167.71 | 154/154 |
| 241-248 | Exploration near chest | 7.69 | 168.51 | 107/107 |

User reported jitter. Frames 135-139 show a sky-like floor under Berethor
(59.79 presentations/s). Forest terrain returned for battle. HUD text
filled late. A dark quad rotated behind the white selection ring.
Attack registered, Wraith Thrust took Berethor to zero, Idrial revived him,
and movement after Adventure prompts reached the chest. Stopped by marker.
No chest interaction or save verification. The registered guest counters
advance per flip. Trace elapsed time and animation updates against xemu
before changing pacing. The 29.969997 lighting coefficient in
docs/NEW_GAME_TRANSITION.md does not establish a retail cap.

### Game clock and battle software cost (muted diagnostic)

Build with build_live.py --chain3 --clock-run --vp <matched programs.bin> and run run_clock.py. This uses diagnostic A input and a separate forest_clock.exe. In the private capture directory, pad-a values "3 A" and "4 A" select Attack and confirm the target after automatic startup. analyze_clock.py <directory> <start-end> [...] reads native shot numbers or xemu elapsed seconds. Raw inputs remain ignored.

Original XBE 0011F640 takes the published vblank difference (0030AF68 minus 002FD284), scales by 0.01668335 seconds and caps normal elapsed time at 0.1 s (002FD288). Reset step 0.0333667 does not prove a 30 FPS lock. Compare 002FD290 at 1200 units/s against QPC. Windowed xemu 0.8.136 sampled via separate QMP memory reads, so sums can miss updates. No hardware claim.

Native shots | FPS | elapsed seconds / real second | software ms / interval ms
---|---:|---:|---:
28–30 riding | 37.83 | 1.001 | 3.68 / 26.44
50–54 confrontation | 4.91 | 0.491 | 90.65 / 203.77
62–65 incomplete terrain | 60.04 | 1.002 | 8.76 / 16.66
68–80 partial HUD | 15.46 | 1.001 | 48.94 / 64.70
86–116 Attack ready | 11.56 | 1.001 | 69.49 / 86.54
127–130 attack transition | 10.31 | 0.817 | 76.21 / 97.03

Attack ready xemu seconds 140–180 measured 59.87 published ticks/s and 0.995 sampled game seconds/s. Native 546 of 694 deltas were 83.4 ms and 141 were 100 ms. Xemu most commonly sampled 50.1 ms. Different camera and ring backing observed. First horse to Attack ready approximately 49 s xemu versus 110 s native (4 and 2 s image sampling respectively). Native accumulator advanced about 95 s. Investigate animation advancement and HUD sequencing separately. No individual skeletal tracks measured. Only native executed Attack and reached the Idrial movie open.

Software bin key uses low five stage-zero format bits plus blend 32, depth pointer 64 and combine 128. Attack ready EE/EC/CF/CC averaged 18.76/18.62/16.19/12.54 ms per flip. EE rose from 0.59 ms during partial HUD. Attack transition CC and EE cost 34.89 and 31.08 ms. These are categories, not identified objects. Timing includes early depth work and instrumentation, excludes earlier geometry setup. Trace full material state and D3D12 eligibility failures for EE and CC before extending admission.

### Opt-in D3D12 battle comparison

Use the clock build command above with --battle in addition to --clock-run.
It targets forest_clock.exe exclusively. The native diagnostic runs muted
with private saves. Keep the same vertex-program capture for A/B testing.

* Kind 1 admits single-level BC1 128x64, 128x128 and 256x128 plus the
  observed four-level 256x256 filter profile. Compatible opaque batches
  can retain color and depth. Existing double-modulate, alpha, clip, pitch,
  address and reversed-depth checks still apply.
* Kind 2 admits matching depth-writing BC2 (DXT3) with source alpha and
  inverse source alpha. The existing point sampler uses level zero.
* Kind 3 uses a separate source-alpha / one blend pipeline with read-only
  depth for the matching 32x32 BC2 state. The diagnostic does not substitute
  additive blending for the other HUD materials.

Every 97th flip isolates candidate groups, keeps CPU output and submits the
same geometry to D3D12 against a private copy of the starting targets.
analyze_clock.py reports per-group pixel counts summed over the sampled
viewport, max absolute channel and D24 errors, and stencil differences.
These checks cost time and are neither full-frame equality tests nor a
comparison of identical camera views in xemu. Other flips use GPU results.
The first version split even compatible opaque batches, left additive BC2
on software and measured 10.60 FPS (shots 83–89), below the 11.56 baseline.

Windowed muted xemu 0.8.136 ran with snapshot storage and trace event
nv2a_pgraph_flip_increment_write. Trace byte offsets recorded alongside
the QMP clock samples gave 17.05 flip writes/s in the Attack-ready window
(seconds 138–157). The guest accumulated approximately 0.995 s/s with
50.1 and 66.7 ms the two most frequent sampled steps. Flip writes measure
guest submission cadence, not monitor refresh. Xemu showed a side view
with two enemies and a transparent ring. No hardware measurements.

Revised diagnostic shots 83–99, Attack ready (400 intervals), averaged
12.50 FPS, 78.12 ms median and 87.96 ms p95 at presentation. Guest time
advanced 0.983 s/s and 248/400 steps were 83.4 ms. Mean software raster
time fell from 69.49 to 41.95 ms, but submissions rose from 5.38 to 25.53
per flip. Remaining blended BC1 and opaque DXT5 cost 20.56 and 16.86 ms.
The first forest shot to Attack ready still took roughly 110 seconds
(27–82 at two-second sampling), versus approximately 57 s in this xemu
trace (four-second sampling). Native still showed a close camera and
black selection-ring backing. User found the battle visually acceptable
overall. Clock steps are not direct skeletal animation measurements.

Sampled Attack-ready groups (counts accumulated across comparisons)

Kind | Groups | Color pixels beyond 2 | Peak channel delta | D24 mismatches | Max D24 delta
---|---:|---:|---:|---:|---:
1 | 74 | 24 | 33 | 3110 | 61545
2 | 8 | 64 | 37 | 36 | 1
3 | 4 | 19757 | 11 | 0 | 0

No sampled stencil differences here. Shots 104–107 (attack through camera
change) averaged 8.87 FPS and 0.625 guest seconds/s. Remaining EE work
cost 52.51 ms/flip versus 0.90 at idle. Shots 107–110 (Nazgul Scream)
reached 16.16 FPS and 0.949 guest seconds/s. Some BC1 edge differences
were severe (peak 255 in this latter window). Xemu stopped at Attack ready.
Native reached 0 HP. No matching xemu attack comparison. Keep opt-in pending
coverage, depth and blend reconciliation and per-material timing for the
remaining attack effects. The previous and revised attack windows are not
frame-aligned. No speedup inference from those windows alone.

### Battle consolidation and depth clipping (diagnostic)

Keep --chain3 --clock-run and the same captured --vp. Choose --battle for
software comparisons or --battle-speed for timing without comparison
copies, forced material splits on validation flips or the material log.
Both paths retain flip clocks, raster-loop counters and periodic screenshots.
Use the muted run_clock.py launcher with private saves. Neither is playback.

The SRV table now supports 24 distinct bindings with a slot reserved for
an appended overlay. Existing alias, vertex, target and guest synchronization
boundaries remain. Kind 4 tracks blended filtered BC1, kind 5 the additional
opaque BC3 profiles. The BC3 point path uses level zero. For finite vertices
with positive reciprocal W on the eligible unclamped battle path, let
D3D12 clip against the depth interval instead of abandoning the rest of a
draw after a vertex outside [0,16777215]. No guest timing changes.

Comparison run lnt48z3r versus prior ps_th967. Windows align visually by
scene and may include different animation phases. The earlier muted windowed
xemu reference remains 17.05 flip writes/s, 0.995 guest s/s at Attack ready.
No matched xemu attack animation or individual skeleton tracks.

* Attack ready 78–84 measured 29.88 FPS versus 12.50, 11.80 groups per
  flip versus 25.53 and 8.65 ms software versus 41.95. The worst presentation
  interval was 370 ms. Guest time advanced 0.935 s/s.
* Across 3 sampled flips, blended BC1 had 21 pixel comparisons beyond
  two channel levels in six groups, peak 62, peak D24 delta 189650.
  BC3 had 24 beyond two across 46 groups, peak 3, peak D24 delta 1.
  Additive BC2 showed 13474 beyond two, peak 25, no depth differences.
  No sampled stencil differences. Attack transition BC1 peak reached 255.
* Wraith shot 45–48 measured 12.75 FPS and 0.975 s/s. Attack 90–93
  measured 21.97 FPS and 0.795 s/s with 11.60 ms in EE. The enemy
  chose Wraith Slash. The diagnostic reached 0 HP and opened Idrial's movie.
  Green HUD strips were captured in 76 and 90. The missing terrain
  transition, close camera and dark ring backing remain open.

Timing-only run aymph_h9, muted. Attack ready 75–91 measured 29.14 FPS
over 935 intervals, median 34.57 ms, p95 36.87 ms, worst 55.58 ms,
713 intervals above 33.33 ms. 11.60 groups and 7.51 ms timed software per
flip. Clock 1.001 s/s, 814 steps of 33.4 ms. First horse to populated
HUD approximately 96 seconds (26–74), still longer than xemu. The green
strip did not recur in sampled screenshots. This does not rule out flicker.
Wraith 44–47 measured 9.80 FPS and 0.899 s/s with 19.86 ms in BE.
Attack 99–102 measured 20.63 FPS and 0.799 s/s, p95 160.74 ms and
378.60 ms worst. EE still cost 17.34 ms. Wraith Thrust 102–104 reached
29.92 FPS, 0.998 s/s and 0 HP. Enemy choices differed, so compare
equivalent phases only. These are guest clock and presentation observations,
not direct skeletal-track measurements. Keep experimental due to accuracy
gaps and missed frame budgets. Next isolate the high-coverage EE triangles
on the attack camera change and the BE pass during confrontation.

### Wraith composite, battle particles and pacing

The muted software cost probe (js7o3k6g) showed the five 640x480 to
256x256 additive reductions, small additive return and large alpha pass
with the main target active but the horse marker absent. The diagnostic
now accepts the matching linear texture profile independently of that
marker. Keep source/destination overlap, pitch, format, combiner, clip and
blend validation. Attack materials observed in the slow EE path used
ALWAYS, no depth write, and a single point-sampled BC2 level. Kinds 6
and 7 use separate additive and alpha pipelines. Each material carries
its own wrap/clamp state. Compatible depth-writing BC2 draws can append
to the ordered opaque batch. Depth upload/unpack uses four 32-bit lanes
and retains the guest stencil byte. No changes to guest timing or playback.

Use --battle for intermittent software comparisons. Every thirteenth
eligible screen flip compares against the original targets. The first
eight groups per attack blend mode are checked even if the short burst
would miss the periodic samples. On orrzlb87 all 25 reductions matched,
but the corresponding 25 final composites each had 63 pixel comparisons
over two channel levels (largest error 61). Across eight groups per kind,
6 recorded 2515 above tolerance (peak 27) and 7 recorded 1412 (peak 19).
All 16 had identical depth/stencil. These counts sum per-group comparisons,
not unique displayed pixels. The existing BC1 differences remain open.

Use --battle-speed for performance. The transfers.bin records join to
frameclock.bin by QPC timestamp. analyze_clock.py reports submissions,
host staging including descriptor setup, blocking fence time and host
unpack in ms per flip. These are CPU timings, not GPU execution duration.
Sampling, timing-only and xemu windows must remain distinct. The earlier
muted windowed xemu reference measured 17.05 flip writes/s and 0.995
guest seconds/s at Attack ready. It did not include a matched attack.

Timing capture 4bfpcrw2 before the extra BC1 particle work. With identical
launcher settings to aymph_h9, Attack ready rose from 29.14 to 36.20 FPS
(76–92, six late frames of 1161, 29.54 ms p95). Attack transition 99–102
averaged 34.28 FPS and 0.965 guest s/s. Flip 6413 took 287.39 ms, of
which staging, fence and unpack accounted for 6.29 ms. Three later flips
6473–6475 spent 27.43, 37.94 and 48.32 ms respectively on software
blended BC1. Confrontation 45–48 averaged 16.56 FPS, 1.001 s/s, 33.56
submissions, 4.90 ms staging, 16.87 ms fence and 3.50 ms unpack per flip.

The follow-up profile accepts clamped 256-square one-level filtered BC1
with source-alpha additive blending (kind 8). In fpfuk3w9 three sampled
groups recorded 1017 channel-tolerance exceedances counted per pixel,
peak 23, identical depth and stencil. An additional kind 9 is scoped to
128-square wrapped level-zero BC1, constant alpha plus one, alpha test
greater than zero. Its state appeared in js7o3k6g. No kind 9 comparison
occurred in fpfuk3w9, so it remains unverified. The final timing capture
uses transfers-v2.bin with an extra cumulative counter measuring gaps
between command consumption intervals. It does not identify a guest caller.

Final muted timing capture nyfbiq_l, with the additional BC1 profiles.
Shots are sampled every two seconds and camera phases can differ.
All FPS below use presentation intervals. Clock speed uses the guest
accumulator divided by 1200 and wall time, not individual bone tracks.

Scene | Shots | FPS | p95 ms | worst ms | intervals over 33.33 ms | clock s/s
---|---|---:|---:|---:|---:|---:
Wraith confrontation | 44–47 | 17.73 | 59.84 | 99.12 | 105/105 | 1.000
Attack ready | 74–90 | 34.25 | 31.89 | 87.32 | 20/1096 | 1.001
Attack transition | 95–98 | 39.74 | 33.99 | 59.35 | 14/237 | 1.002
Wraith Thrust | 98–101 | 33.78 | 34.95 | 39.56 | 34/203 | 0.999

Berethor reached zero HP and the Idrial movie opened. Shot 92 caught a
green target hint even with comparisons disabled. Camera and dark ring
backing still differ from xemu. The old 287 ms stall did not repeat.
The worst idle interval contained 61 ms outside command consumption.
The Wraith window averaged 31.93 submissions, 4.51 ms staging, 12.45 ms
fence, 3.80 ms unpack and 1.21 ms software raster cost. Worst flip 2162
issued 58 submissions. Trace flush causes and CPU geometry before changing
synchronization. The 30 FPS frame budget is still missed. Do not promote.
