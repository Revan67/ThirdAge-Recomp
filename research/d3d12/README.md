# D3D12 live rendering and draw replay

## Current scope

Use the [unified build instructions](../../BUILD.md#isolated-d3d12-combat-candidate)
for live gameplay. The [Wraith checkpoint](../../docs/GPU_EFFECTS_COMPARISON.md#wraith-camera-cut-and-direct-vertex-collection)
uses a per-draw vertex cache, short strips and material reuse. The muted
replay averaged 33.30 FPS from Attack to Idrial’s arrival and 22.08 FPS
during the Wraith cut. The standalone build requires no captures.

An earlier isolated renderer reached the Eregion shield chest. During the leaf
transition the guest disables color writes on two large triangles per
flip. Enabling `RECOMP_NV2A_COLOR_MASK=1` removed the second blackout
but slowed setup. Preserve depth behavior and compare masked draws before
promoting this option. Sustained 30 FPS remains open. See the
[matched runs](../../docs/NEW_GAME_TRANSITION.md#muted-new-game-through-idrial-comparison).

The unified build retains software fallback. The offline replay
instructions below cover captured draws only. Measurements below are specific to each configuration.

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
It targets forest_clock.exe by default. The optional --trace-gaps build and launcher use forest_gap.exe. The native diagnostic runs muted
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

### Wider Wraith batches and command gaps (muted diagnostic)

A local flush trace found 29 metadata-capacity splits and 29 back-end
semaphore releases among 63 groups in one heavy frame. The battle build
now stores up to 2,048 draws for unpaired depth-writing groups outside
blend mode 2. Vertex, material, alias and synchronization guards remain.
Use --narrow-batches to restore the 512 entry limit.

Use --chain3 --clock-run --vp <local programs.bin> with --battle for
validation or --battle-speed for timing. Add --trace-gaps to build_live.py
and run_clock.py to instrument the poll loop in a separate executable.
analyze_clock.py reports intervals above 20 ms between consume calls,
the longest interval between poll samples and the count of empty polls.
The trace includes polling overhead and cannot identify a guest caller.

The first two validation attempts used the wrong row pitch and then a
post-software input for the split reference. Discard both. With matching
pre-draw input, 21 sampled groups (15,541 draws, largest 1,195) matched
512-draw replay exactly in the active 576 by 448 color and depth/stencil
rectangle. This compares the same GPU draw list and material snapshots.
Against software, all 27 sampled reductions matched. All 27 composites
retained 63 pixels beyond two levels each, peak error 45. Other material
checks still show color and depth differences. Full-frame parity is open.

Local comparison of prior speed run t_xwz3oy and traced speed run matu8oro.
Align the second high-submission burst and the following four seconds by
phase. These are separate runs with different frame counts and probe costs.

Window | Prior flips | Wider flips | Prior / wider FPS | Submissions per flip | Fence ms per flip
---|---|---|---|---|---
Wraith burst | 2151–2171 | 2208–2232 | 9.52 / 12.28 | 60.38 / 33.24 | 27.79 / 18.20
Following four seconds | 2172–2241 | 2233–2313 | 17.34 / 20.07 | 31.66 / 21.83 | 14.14 / 11.52
Attack ready | shots 77–93 | shots 74–90 | 33.07 / 36.26 | 10.65 / 9.04 | 5.10 / 4.47

All 106 wider Wraith intervals missed 33.33 ms. Attack ready missed 7/1166
(previously 73/1066). Its worst interval was 51.58 ms including a 22.30 ms
gap with 153,607 empty polls and at most 0.076 ms between polls. Elsewhere
flip 4214 followed a 23.90 ms gap without an intervening empty poll. These
are distinct patterns. Prior 407 ms and 1.6 s stalls did not recur and
remain unexplained. Trace producer submission timing and CPU geometry next.
The guest accumulator ran at 1.000 s/s over the wider Wraith window and
1.001 s/s at Attack ready. Individual bone timing remains unchecked.
Wraith Slash reached zero HP and the Idrial movie opened. The previous
enemy action differed, so do not compare attack effects frame-for-frame.

### Geometry cost and command gaps (muted diagnostic)

Build with --chain3 --clock-run --vp <local programs.bin> --battle-speed
--trace-gaps --geometry and run run_clock.py --geometry. This selects
forest_geometry.exe with isolated saves. analyze_clock.py accepts fA-B to
measure intervals ending at flips A+1 through B. Use only fully written
rows. Geometry stage times partition poll-thread wall time. Software
rasterization is nested in the triangle loops and fence time is nested
in flush. Other includes non-draw methods, presentation and time outside
command consumption. These are wall intervals, not CPU cycle counts.

Second Wraith burst, aligned by the second consecutive high-submission
sequence. The original speed capture averaged 12.28 FPS. Additional
instrumentation and run variability prevent interpreting these rates
as a change in normal performance.

Capture | Flip boundaries | FPS | Setup ms | Collect ms | Program ms | Fixed/other triangles ms | Flush ms | Other ms
---|---|---:|---:|---:|---:|---:|---:|---:
Stage timing ts8iot38 | f1633-1655 | 10.12 | 3.84 | 8.43 | 6.45 | 42.18 | 28.47 | 9.46
Index counts 33kkhljw | f1581-1602 | 8.99 | 4.28 | 9.60 | 7.23 | 48.92 | 30.22 | 10.93

No gap above 20 ms between command-consumption calls in either burst.
Fence waits averaged 17.71 and 18.14 ms. The guest accumulator advanced
0.943 and 0.892 seconds per wall second respectively. Do not infer
normal animation speed from these instrumented windows.

The counting run averaged 205,892 fixed projective triangles per flip.
56.13% of their index references repeated within the same batch. Of
230,282 total clip calls (both paths), 86,271 produced fewer than three
vertices. Repetition is an opportunity, not a measured cache speedup.
Test a batch-local fixed transform cache against identical uncached output,
checking attribute stability and target aliases before reuse.

In the stage run, flip 3509 took 131.34 ms with 103.51 ms in other,
including only 1.58 ms between consume calls. Presentation and non-draw
command work still need separate timing. No specific caller or cause
for the earlier long stalls has been established.

### Per-draw fixed transform cache (opt-in diagnostic)

Use the same --chain3 --clock-run --vp <local programs.bin> --battle-speed
--trace-gaps flags. Add --check-fixed for validation or --fixed-cache for
timing. Each builds forest_fixed.exe so run run_clock.py --fixed-cache
after each build. The original forest_gap.exe is the uncached control.
Keep --geometry separate. No changes to the pinned runtime or playback.

The direct-mapped 256-slot cache checks a full index and draw epoch.
Only collected fixed projective triangles with the configured combiner
and supported surfaces qualify. Guest attribute spans overlapping color
or depth are excluded. No cached output survives a draw boundary.
A failed preparation uses the original path. The check build renders once
via the original code and compares the cache result immediately before
clipping. In pci5qda2 at least 97 million triangles matched bitwise for
position, UV and diffuse, with 178,658,125 hits in 291 million lookups.
This verifies inputs to clipping, not all final framebuffer pixels.

Muted timing, second Wraith burst and the next four seconds. Ranges in
the table are arguments to analyze_clock.py, excluding the first flip.

Run | Burst | FPS | Following window | FPS | Combined FPS
---|---|---:|---|---:|---:
Cache 0re6tr9x | f1813-1834 | 10.17 | f1834-1902 | 16.83 | 14.58
Control j9939ceo | f1639-1659 | 9.00 | f1659-1720 | 15.23 | 13.01

The combined guest accumulator rates were 0.995 and 0.964 s/s. All
intervals missed 33.33 ms. The cached burst averaged 33.14 submissions
and 17.97 ms of fence waits versus 33.10 and 18.19 ms in the control.
The inactive-cache startup interval (shots 9–16) also differed, 14.74
versus 12.40 FPS, and the earlier control reached 12.28 FPS in the burst.
This pair does not isolate the cache benefit. Before promotion measure
alternating cache on/off windows on identical recorded draws and check
completed color and depth. The speed comparison stopped after the Wraith
sequence and makes no claim about later gameplay or audible output.

### NV2A HLSL translation prototype

The translator in nv2a_hlsl.py takes decoded register-combiner state words
or lists of four-word vertex instructions. It has no title addresses,
asset paths or draw IDs. Unsupported opcodes, relative addressing, invalid
sources and unsupported combiner programs raise Unsupported. The current
target is the pinned CPU model. No original hardware equivalence is claimed.

From the project root, first prepare the local replay dependencies as above.
Use build_live.py with --chain3 --clock-run --vp <local programs.bin>
--trace-gaps --battle-speed. Add exactly one option from the list below.
Each variant replaces only forest_shaders.exe. Run each using
python -B research/d3d12/run_clock.py --shaders before building the next.

* --shader-capture records up to 4096 sampled inputs under the ignored
  capture directory. The existing interpreter still renders. Run
  python -B research/d3d12/check_shaders.py <local vertex-inputs.bin>
  for the offline check. Generated HLSL and binary samples stay private.
* --translated-rc emits the single-stage AB product for the exact
  double-modulate state already accepted by the projective depth path.
  Screen passes keep their existing expression. Use --battle instead
  of --battle-speed for sampled software comparisons.
* --shader-control keeps the previous shaders. Match --narrow-batches
  in both timing variants until the wide split failure is understood.

Private capture y1982tmj contained 1513 complete samples and a 1964-byte
truncated final record, excluded from comparison. The 29- and 22-instruction
programs compiled as vs_5_0. A cs_5_0 harness executed the same stage
functions for readback against nv2a_vp_run on the captured attributes and
constants. Out of 465 and 641 vertices, respectively, 415 and 576 were
bit-identical across all outputs. All finite comparisons passed
abs(error) <= 1e-5 * (1 + abs(reference)). Maximum raw position errors
were (0.000244141, 0.000488281, 0.5, 0) and (0.0000610352, 0.0000610352,
0.125, 0). A 61-instruction program (407 samples) needs EXP, ARL and
relative constants. Live vertex processing remains on the CPU. The VS
adapter exposes raw guest outputs and does not implement viewport conversion.

The GPU combiner agreed with the CPU model on generated normalized inputs
within 1e-6 and exactly with the previous expression over all 65536 pairs
of 8-bit channel values. The first live validation yz40a56e stopped with
a wide-versus-split color/depth mismatch after two matched groups. This
check uses the same shader for both submissions. Cause unresolved.
With 512-draw groups in lxdp2nf4 shots 34–51, 17 reductions matched
software exactly. Each final composite had 63 pixels over two levels
(peak 42). Other materials still have color and depth errors. No promotion.

Matched muted timing with --narrow-batches --battle-speed --trace-gaps.
Both runs retained the CPU vertex path. The second high-submission burst
and following four seconds were aligned by phase.

Shader | Burst flips | FPS | Next flips | FPS | Combined FPS | Combined p95 ms
---|---|---:|---|---:|---:|---:
Control dp6b3ozg | 2196–2216 | 9.86 | 2217–2287 | 17.60 | 14.93 | 103.33
Translated l09js96u | 2169–2189 | 10.09 | 2190–2261 | 17.95 | 15.27 | 100.10

Every interval exceeded 33.33 ms. One run per configuration does not
demonstrate a speedup. Guest accumulator rates were 0.993 and 0.999 s/s.
Next compare identical captured draws with GPU viewport conversion,
clipping and depth at triangle edges before routing live vertex work.

### Live indexed vertex program experiment

Opt-in only. Build with the existing captured --vp file and --chain3
--clock-run --trace-gaps --battle-speed --narrow-batches --live-vp.
Add --check-vp for the sampled comparison. For the timing control replace
--live-vp with --shader-control. Use run_clock.py --shaders each time.
The existing pixel shader is held constant. Private token tables and HLSL
are generated locally. Never distribute the generated includes or inputs.

The 22-instruction program was selected by its output masks and four-input
layout. Full token equality and per-instruction validity are checked at draw
time. The 29-instruction position-only program had zero collected draws out
of 2,669 in the eligibility probe at flip 1872. The 61-instruction relative
constant program remains unsupported. Both keep the existing CPU route.
Only eligible projective, depth-writing textured groups take the new path.

For those draws, the host expands guest primitive indices in order, gathers
distinct attributes and snapshots constants. The graphics pipeline uses
an indexed vertex shader and a geometry shader for homogeneous eye and
viewport clipping, the second 1/16-pixel snap and perspective reconstruction.
D3D12 clips depth against 0..W and uses the existing reversed D24 test.
The current viewport adapter is limited to the 576x448 region at (32,16).
The normal first-vertex eligibility probe remains. Timing mode reserves
one placeholder triangle per translated draw in the collector, replaced
by DrawIndexedInstanced before rasterization. Collector triangle counters
therefore cannot measure true triangle throughput.

Comparison mode keeps the original vertices as a reference and replays
sampled groups on identical input planes. It excludes fully CPU-culled
groups and does not certify timing-mode batching or entire frames.
Differences are accumulated pixel comparisons, not unique screen pixels.

Clip path | Groups | Color changes | Over 2 levels | Depth changes | Max depth delta | Stencil changes
---|---:|---:|---:|---:|---:|---:
Native clip distances nme599lj | 26 | 65088 | 3679 | 285397 | 1519691 | 0
Explicit clipper f6cdjet8 | 27 | 29601 | 1531 | 165277 | 2324714 | 0

The two samples differ in draw membership. No sampled group was exact.
Average errors declined but the worst depth error grew. Two intervening
warmup runs ended before rendering with FXC X4580. Explicit initialization
and looped fan emission compiled successfully.

Muted timing compared with earlier narrow CPU vertex controls. These are
separate runs, with no claim of an isolated causal speedup.

Window | Control | Live 7497r9pg | Control FPS | Live FPS
---|---|---|---:|---:
Second Wraith burst | dp6b3ozg f2195-2216 | f2249-2271 | 9.86 | 10.63
Next four seconds | dp6b3ozg f2216-2287 | f2271-2345 | 17.60 | 18.48
Attack ready | t_xwz3oy shots 77-93 | shots 74-90 | 33.07 | 36.38

All 96 live Wraith intervals exceeded 33.33 ms. Combined rate 15.81 FPS
against 14.93. Guest accumulator 1.000 s/s. Attack ready missed 4/1166,
guest accumulator 1.001 s/s. The older menu control included a 407 ms
stall. Terrain and HUD text were visible. The dark ring backing persists.
Stopped at Attack ready. No post-battle or listening claim. Keep experimental
until same-input depth disagreements and fully clipped draws are resolved.

### Pre-raster triangle comparison (muted stgv08lq)

The check-vp build streams GS SV_Position for the first eligible draw
per submission, capped at 96 draws. Divide by W and undo the viewport
and D24 normalization before comparing ordered triples to the CPU list.
This measures the live GS output before fixed-function rasterization.
No performance inference from this instrumentation.

32 draws had equal counts. Of their 23,372 output triangles, 17,476
matched all screen coordinates within 0.001 px. Peak absolute Z difference
there was 0.0631401 D24 units (flip 1232, slot 0, triangle 22, first
vertex 189260.656 versus 189260.593). 5,896 ordered triples exceeded the
XY tolerance, maximum axis difference 0.062519 px. Equal output counts
alone do not establish original primitive identity. The 64 unequal draws
were excluded from per-triangle metrics. CPU submission filters zero area
and empty pixel bounds before collection, while stream output precedes
hardware rejection. Unequal counts alone cannot establish clipping errors.

The XY disagreement is already visible before rasterization. Its scale
is consistent with one snap step. Distinguish first snap from post-clip
reciprocal multiplication by recording both stages with primitive IDs.
The earlier large pixel depth differences remain unattributed.

### Source-ID snap comparison and graphics reciprocal correction

Muted check-vp runs 380x3t27 and ytctbf5a each sampled 96 draws.
The GS passes original vertex IDs and both pre/post snap pairs to stream
output. New intersections have ID zero and are excluded. Counts include
reused vertex occurrences. CPU comparison uses the original VP output
and reconstructed XY at the observed normal W values.

Run | Axis samples | Raw differences | First snap | Before second | Second snap | W differences
---|---:|---:|---:|---:|---:|---:
380x3t27 | 445110 | 21344 | 0 | 43911 | 27033 | 0
ytctbf5a | 436560 | 0 | 0 | 0 | 0 | 0

Example X at source ID 4 had first snap 93.1875 on both paths.
CPU 93.1874924 versus GPU 93.1875 then truncated to 93.125 versus
93.1875. Graphics-only roundedRcp corrects a one-ULP candidate by
checking its integer product residual, including the VP reciprocal,
post-clip division and W reconstruction. CPU snapping remains unchanged.
test_rounded_rcp.py checks every significand at three exponents with
exact and adjacent candidates. The GPU result is specific to this host.

11 paired groups per run, different scene samples. Before correction
1673 changed color pixels and peak depth delta 35980. After correction
no changed color or stencil pixels and 68 depth deltas of one D24 step.
40 equal-count draws yielded 26676 matched triangles and zero shifts.
No full-frame, generated-intersection, performance or hardware parity claim.

### Corrected VP tutorial timing (yqrehym6)

Muted forest_shaders.exe, chain3 clock-run battle-speed narrow-batches
live-vp with captured VP, no check-vp or paired rendering. Frame clock,
periodic shots and normal logs retained. Extended post-movie budget to
160 seconds for this run. Diagnostic input selected Attack and confirmed
a target, reached 0 HP, Idrial, Adventure Mode and quest prompts, declined
optional replay and moved Berethor into foliage. Timer stopped the process.

Scene | Shots | FPS | p95 ms | Late / total | Prior 7497r9pg shots and FPS
---|---|---:|---:|---:|---
Forest | 32–36 | 31.93 | 36.44 | 87/255 | 28–32 42.59
Wraith | 46–52 | 13.71 | 125.66 | 165/165 | 42–48 18.47
Attack ready | 82–89 | 27.71 | 41.41 | 268/388 | 74–81 36.48
Attack through defeat | 92–98 | 27.99 | 43.94 | 204/336 | —
Revival effects | 108–121 | 12.46 | 106.91 | 316/324 | —
Forest dialogue | 121–138 | 24.03 | 50.84 | 563/819 | —
Exploration and idle | 177–181 | 13.98 | 79.79 | 111/111 | —

Separate visually aligned samples cannot attribute the slowdown to the
correction. No pixel comparison in speed mode. Both runs show missing
terrain during the transition into battle and dark selection-ring backing.
Terrain returned in combat. No audio or sustained exploration claim.

### Paired reciprocal profile

Build with --chain3 --clock-run --battle-speed --narrow-batches --live-vp
--profile-rcp --vp <local programs.bin>. Use run_clock.py --profile-rcp
and analyze_rcp.py <run> 31-36 46-52 163-172 for the shot ranges below.
Separate forest_rcp.exe. Every seventeenth eligible group replays four
times on fresh copies of starting color and depth. Alternate ABBA and
BAAB, with identical input buffers and material state. The prior variant
uses ordinary float division in place of roundedRcp. GPU timestamps
measure the draw region including rasterization, excluding uploads,
readback and host waits. Only the regular corrected draw publishes.
Extra submissions invalidate end-to-end speed comparisons.

Muted c92e06u5 reached movement after Idrial. Shot 31-172 sampled 493
groups, 4557 translated draws. Median paired corrected minus prior was
4.08 us per group (4.06 and 4.14 by order). Forest 31-36 4.12 us (35),
Wraith 46-52 5.50 us (17), exploration plus idle 163-172 3.92 us (20).
With 164 and 235 frame intervals respectively, scaling the sampled mean
by 17 gives roughly 0.010 and 0.004 ms per frame in the latter scenes.
These are estimates subject to periodic sampling bias and GPU noise.

Use yqrehym6 without replay for whole-frame costs. Wraith 46-52 had
145 frames averaging 28.42 submits, 66.14 ms, 20.60 ms combined staging,
fence and unpack. The other 20 averaged 60.05 submits, 122.32 ms and
44.25 ms combined. Exploration 177-179 averaged 30.94 submits, 73.13 ms,
23.67 ms combined and 0.53 ms software raster. The transfer log ends
before the last frame-clock record. Do not assign the residual to a
specific host function. Collector counts grew by 637874 across Wraith
flips 1680-1740 and 507300 across exploration flips 7200-7260.
Next measure fixed-function geometry and flush causes together on the
live VP path before testing wider batches. Preserve guest sync boundaries.

### Joint fixed geometry and submission timing

Muted mxlspet3 used --chain3 --clock-run --battle-speed --narrow-batches
--live-vp --joint-profile --vp <programs.bin> and run_clock.py --joint-profile.
Separate forest_joint.exe, corrected shader, diagnostic input, no paired
draws. Use analyze_joint.py <directory> 1609-1769 7016-7065 7209-7251
and analyze_clock.py with f-prefixed ranges. Start excluded, end included.
All listed frames have complete flush rows. Frame rate includes probe cost.

Window | Frames | Fixed projective tris | Fixed/other ms | Flush ms | Fence ms | Submits | Full at 512 | Semaphore
---|---:|---:|---:|---:|---:|---:|---:|---:
Wraith below 50 submissions | 140 | 120587 | 24.73 | 23.24 | 14.15 | 28.89 | 7.44 | 16.87
Wraith f1665-1685 | 20 | 205970 | 51.33 | 53.73 | 30.59 | 60.50 | 27.50 | 28.10
Forward f7016-7065 | 49 | 138383 | 29.52 | 26.13 | 15.49 | 30.94 | 11.57 | 16.80
After turn f7209-7251 | 42 | 100944 | 20.06 | 11.89 | 7.17 | 13.57 | 1.00 | 10.38

Times and counts are per frame. Fence is inside flush. Fixed/other includes
nonprogrammable triangle loops and software work, not just transforms.
The skipped CPU loop contributes zero triangles for live indexed draws.
In this generated build kernel:2543 is back-end semaphore release.
capacity:510 indicates a full collector at a compound branch. Other
conditions may coincide, so the count is not guaranteed removable.
The counter measures queue serial changes, not just flush invocations.

The heavy Wraith run, movement and turned view respectively repeated
56.13%, 62.91% and 65.93% of fixed index references within draws.
All missed 30 FPS. Compare indexed fixed-function transforms and a wider
live collector separately on identical draws. Preserve resource alias,
guest release and target visibility boundaries. No playback changes.

### Indexed fixed-function D3D12 experiment

Add --fixed-gpu to the narrow live-vp battle-speed build and run_clock.py
--fixed-gpu. Add --compare-fixed-gpu only at build time for paired CPU
geometry versus live geometry. Both use forest_fixed_gpu.exe, muted.
The normal shader binary and playback executable are separate.

The fixed VS uses indexed float4 position, texel UV and diffuse, the
row-major composite and viewport offset. It skips the programmable
first XY snap. The shared GS clips homogeneous positions before the
window snap. Only eligible collected draws with matching state and
non-overlapping attribute spans enter the experiment. CPU processing
remains for other draws. The comparison retains CPU lists, so fully
CPU-rejected draws do not receive the same coverage as timing mode.
Timing mode reserves three placeholder vertices per eligible draw.

Initial 9vkbblzl showed large edge differences. Correcting the
intersection quotient by significand residual in the shared GS reduced
observed peak D24 error to one in eaobjf2n. Across 151 sampled groups
containing 39340 fixed draws, 30 pixel comparisons changed color by
one level, with no stencil changes. Group membership differs between
runs. This compares the combined live paths to CPU-transformed inputs.
test_clip_ratio.py exercises 6 million near candidates in an arithmetic
model. It does not validate every GPU input or clipping case.

Timing 19jpuh_5 additionally requires greater-equal for fixed draws.
Shots 28-32 averaged 31.41 FPS versus 31.93 in yqrehym6 32-36.
Wraith 43-49 averaged 10.23 FPS versus 13.71 in yqrehym6 46-52.
All 122 Wraith intervals missed budget. Submissions rose from 32.26
to 50.92 per flip and fence time from 15.56 to 62.64 ms. Guest time
advanced 0.901 s/s. These are visually aligned windows, not identical
workloads. Stopped after Wraith. No battle or exploration qualification.

Keep opt-in. Count fully rejected CPU draws versus submitted indexed
draws, actual GS output, and capacity splits before widening batches.
A CPU-empty draw now consuming a slot in timing mode is a plausible
contributor. The measured fence cost includes GPU work and waiting.

### Indexed fixed draw compaction

Build with --chain3 --clock-run --battle-speed --live-vp --fixed-gpu
--compact-fixed --vp <local programs.bin>. Run run_clock.py --compact-fixed.
Separate forest_compact.exe. Add --compare-fixed-gpu to the build for
CPU-list checks, or --narrow-batches for the 512 timing control.

Classify each unique fixed vertex using the CPU homogeneous transform.
Reject common-plane outside triangles and fully inside repeated-index
triangles. Skip empty submissions. Fully inside draws use a direct VS
with the second snap and reversed depth. Mixed draws retain GS clipping.
The 2048-slot path retains material, vertex, alias and guest release limits.

sdjjleei stopped on a CPU nonempty rejection with unconditional repeated
indices. Preserve crossing repeated edges. Revised gd8w7i2x checked
empty candidates through Wraith. At 15.2M eligible draws 10,823,446
were empty. Across 181 paired samples 78 color pixels changed, seven
beyond two levels (peak 59), peak depth delta two, stencil unchanged.
This is a remaining accuracy gap. Timing-mode batching can differ.

Muted, visually aligned shot windows 28-32 and 43-48, separate runs.
Excluded shot 49 because the wider run already showed the next scene.

Build | Forest FPS | Wraith FPS | Wraith submits | Fence ms | p95 ms
---|---:|---:|---:|---:|---:
Initial fixed 19jpuh_5 | 31.41 | 10.10 | 51.63 | 63.39 | 161.06
Compact 512 0sv6fjwg | 55.07 | 22.08 | 33.39 | 17.92 | 75.04
Compact 2048 1sroevyx | 55.56 | 24.98 | 23.08 | 15.09 | 58.74

Within the wider Wraith window consecutive counter samples covered
4.6M eligible draws. 2,383,980 empty, 2,006,188 direct, 209,832 crossing.
Rejection and direct VS were measured together. 191/250 Wraith frames
missed 33.33 ms versus 0/444 in the opening forest. These runs ended
before battle. Keep experimental pending color checks and tutorial coverage.

### Compact tutorial and Wraith profile

Muted compact timing run 3vfvpjb5, 2048 slots, diagnostic pad. The separate
profile executable finished compiling during startup near shot 28, so use
the earlier 55.56 FPS forest result as a cross-check. Shot ranges below
are periodic screenshots, not identical animation frames. Baseline is
yqrehym6 with fixed geometry on CPU and translated programmable vertices,
except Wraith where the prior compact speed run is the control.

Scene | Shots | FPS | Late / intervals | Earlier FPS
---|---|---:|---:|---:
Opening forest | 28-32 | 55.68 | 1/446 | 31.93
Wraith | 43-48 | 25.31 | 193/253 | 24.98
Attack ready | 74-79 | 45.60 | 0/456 | 27.71
Attack to defeat | 84-90 | 51.06 | 3/613 | 27.99
Revival | 100-113 | 22.76 | 427/593 | 12.46
Dialogue | 113-129 | 43.25 | 67/1389 | 24.03
Adventure prompts | 130-142 | 24.54 | 589/589 | 12.32
Forward and idle | 160-164 | 28.04 | 213/224 | 13.98
After turn | 166-169 | 39.79 | 0/239 | —
Exploration including turn | 160-170 | 33.65 | 278/673 | —

Berethor attacked, Wraith Thrust (previously Slash) reached 0 HP, Idrial
revived him, then prompts, forward, turn and forward into the next view.
Terrain absent during transition, restored in combat. Dark ring backing
still visible. Visual milestone comparison only. No paired post-battle
pixel test, sound or save claim. Revival bin 0x9b averaged 28.28 ms of
43.94 ms per frame in software, a separate issue from the Wraith bottleneck.

Add --joint-profile to both compact commands for forest_compact_profile.exe.
Muted ub7wb8su shots 43-48, analyze_clock.py f2492-2741, analyze_joint.py
2492-2741 and analyze_indexed_cost.py 2492 2741 on the same private run.
249 complete intervals averaged 40.07 ms, 20.78 in flush including
14.08 fence wait. Method 0x1D70 accounted for 18.42 of 23.04 submissions
and 12.38 ms of fence waits. No capacity flushes. Software raster 1.39 ms.
Indexed group GPU time 7.01 ms overlaps waiting and includes other draws
in those groups. It must not be added to CPU time. 35 frames over 50 ms
averaged 113298 direct fixed triangles versus 24624 in the 53 on-budget
frames. Crossing-path inputs were 10187 versus 4719. These are input
counts, not counts of triangles actually intersecting clip planes.

Trace release destinations, consumers and surface visibility dependencies
before attempting asynchronous completion. The synchronous handler writes
guest memory after the flush. No early publication or barrier changes.

## Semaphore visibility and AY8 movie conversion

The muted --release-trace run yk5jooph recorded 43,217 releases with
pending batches, all handle 8 at physical offset 0. Reuse of the address
does not establish redundancy. See FRONTEND_STATE_TRACE.md for the
0x0022BC43 producer and 0x0022BE90 consumer that checks completion bits.
In --ay8 the submitter defers the fence check through DMA address lookup,
revalidates the mapping after readback and preserves each guest store.
No deferral across guest commands has been justified.

Use build_live.py with --chain3 --clock-run --battle-speed --compact-fixed
--live-vp --fixed-gpu --vp <private programs.bin> --ay8, then run_clock.py
--compact-fixed --ay8. Add --verify-ay8 at build time to compare GPU scratch
against software on each accepted triangle. Both modes use forest_ay8.exe.
The exact five-stage, three-plane 0x9B path includes startup movies as
well as revival. Other states retain software handling. Correcting texture
division at texel boundaries removed the initial differences. Muted run
9fitt523 matched 2,526 full color comparisons through revival. This tests
software parity on those inputs only.

Wraith shots 43-48 averaged 25.31 FPS in 3vfvpjb5 and 25.26 in jltwkkpi.
The latter spent 14.91 ms per flip waiting across 23.06 submissions,
with 184/253 flips over budget. No measurable Wraith improvement.

Revival shots 100-110 in the same runs went from 19.30 FPS (387/387
late, 39.49 ms software 0x9B) to 60.00 FPS (0/1200 late, p95 18.06 ms,
two GPU submissions per flip). This measures completed flips, not unique
movie frames. Battle menu 74-79 ran at 45.51 FPS and attack window
85-90 at 50.11 FPS in jltwkkpi. Sustained 30 across scenes remains open.

### Wraith coalescing experiment

Append --coalesce to both AY8 speed commands for forest_coalesce.exe.
Skip unchanged surface bindings as flush triggers. For unsupported draws
outside paired mode defer publication until forest_before_triangle, keeping
vertex alias checks, actual surface changes, idle and semaphore barriers.
This only allows combining when an intervening draw never rasterizes and
the next batch is compatible. No release was intentionally delayed.

Muted 958hja8p shots 43-48 versus jltwkkpi used 23.048 versus 23.055
submissions per flip, 14.913 versus 14.914 ms fence time, and 24.89 versus
25.26 FPS. 200/249 frames exceeded 33.33 ms, p95 59.82 ms. Opening 28-32
ran at 56.11 FPS with zero late frames out of 449. Six sampled Wraith views
showed the same camera sequence, with mean absolute byte differences of
5.66 to 8.82 per screenshot. Wall-time samples differ in animation phase
and do not establish pixel or depth equality. Leave disabled by default.

The prior ub7wb8su joint trace (2492-2741) spent 2.74 ms per frame in
all non-release flushes combined, including 1.70 ms of fence waits.
Subtracting the entire 2.74 from 40.07 still leaves 37.33 ms. Investigate
fixed geometry cost and release-bound GPU workload before loosening any
publication boundary.

### Reuse fixed transforms (isolated)

Add --reuse-transform to both compact AY8 commands without --coalesce.
The separate forest_reuse.exe consumes the CPU clip classifier's homogeneous
position directly in fixedVS. UV and diffuse reads wait until a retained
triangle references the vertex. The high bit in the local plane code denotes
pending attributes and is excluded from all five-plane tests. Original
index order, crossing handling and semaphore publication are unchanged.

Add --compare-fixed-gpu at build time for paired CPU-list checks. Muted
tu7mo8la sampled 192 groups with 63 changed color pixels, one beyond two
levels, peak three. Depth changed in 35,312 pixels by at most one unit.
Stencil matched. Shots 43-48 (flips 3790 through 3962) contributed 37
groups with three changed color pixels and 1,916 changed depth pixels.
These are sampled group comparisons, not full-frame equivalence.

Rebuild without comparison for timing. Muted jb6t404w opening 28-32 ran
56.64 FPS with 0/453 late. Wraith 43-48 averaged 25.83 FPS, 38.72 ms,
57.43 ms p95, 181/258 late, 22.89 submissions and 14.31 ms fence wait.
AY8 control jltwkkpi measured 25.26 FPS and 14.91 ms wait. One run per
configuration cannot distinguish a small speedup from run variation.
Keep opt-in. No sustained 30 FPS claim.

### Completed color reuse and asynchronous submission boundaries

Add --resident-check to both reuse-transform commands (forest_resident_check.exe).
Add --verify-resident at build time to replay sampled indexed groups with
forced uploads. Only reuse completed 608x464 color images after matching
each active row against guest memory at pitch 2560. Invalidate on each use.
No omitted readbacks, reordered stores or guest progress overrides.

Muted e8wl52os failed replay after 25 matches with both targets reused.
The first mismatch was not localized. Depth reuse was removed. Color-only
b6r33zn5 passed 108 sampled comparisons of full active color and packed
depth/stencil against forced uploads, including 21 in shots 43-48.
These comparisons test transfer equivalence, not original hardware accuracy.

Timing xxw582zg shots 28-32 ran 57.49 FPS (0/461 late). Shots 43-48
ran 26.28 FPS (177/262 late, 56.54 ms p95). Indexed group counters
13000-16000 skipped 1446 color uploads. Stage, fence, unpack averaged
2.46, 14.01, 1.66 ms versus 2.67, 14.31, 1.66 in jb6t404w. One run
per mode is insufficient to establish a repeatable speedup.

Context::submit already executes asynchronously up to the CPU readback
dependency. The next draw resets the shared allocator and overwrites
upload storage. A deeper queue would need per-flight ownership and an
ordered retirement path before guest observations (see FRONTEND_STATE_TRACE
0x0022BE90), including surface aliases and CPU writes. No such queue or
semaphore bypass is enabled. Retain experimental status.

### Asynchronous transfers and ordered release retirement

Append --async-release to both resident-check commands for forest_async.exe.
Build with --verify-async for sampled synchronous replay, then rebuild
without it for timing. Use the muted run_clock.py launcher.

For eligible depth-writing indexed release groups, two direct lists with
separate allocators share one ordered queue. Transfer staging can execute
while the CPU records the graphics list. The final fence covers both lists.
The allocator pair, upload buffers, descriptors and readbacks belong to one
outstanding guest release until retirement. This is not multiple guest
frames in flight. Submission counters count final fences, not both lists.
Deferred groups return zero for immediate GPU timestamps, so use completed
flip intervals and CPU fence time for this experiment.

Only whitelisted state setters can pass the pending ticket. Drain before
overlapping command reads, other methods (including actual clears and
PGRAPH progress), or returning consumed GET. Check the fence, unpack both
targets, validate DMA mapping again, then publish the original release.
Replay compares active color and packed depth/stencil against a synchronous
forced-upload draw before the guest store. No audio changes.

Initial vjtyaq_6 matched 237 sampled groups including 53 in Wraith.
529w8r34 measured 28.34 FPS but 169/283 late. The first 16,000 stops were
SET_COLOR_CLEAR_VALUE, which only sets state. Allowing that setter and
clear rectangles yielded 234/234 matching samples in oz__v72b, including
56 in shots 43-48. These test synchronous renderer equivalence only.

Timing mp_5cys5 opening 28-32 averaged 57.18 FPS (0/458 late), Wraith
43-48 averaged 29.10 FPS (131/291 late, 34.36 ms mean and 50.62 ms p95).
Fence time averaged 9.73 ms versus 14.01 in xxw582zg. Of the first 19,000
queued releases across scenes, 18,193 retired at scan end, none for command
alias and none had an already complete fence when checked. Investigate
scan-end/GET ownership before considering cross-poll execution. Results
do not establish sustained 30 FPS. Keep the diagnostic opt-in.

### Private GET across a poll boundary

Append --cross-poll to both async-release commands. The isolated
forest_cross.exe links a diagnostic copy of xbox_memory_layout.c.
The ack thread holds GET when the scanner reaches the sampled PUT with
a pending ticket. The next poll checks the fence and a new PUT snapshot
once, before idle acknowledgement, progress mirrors or framebuffer access.
If more work exists it resumes at the private cursor. The existing alias
and method guards still drain before any dependency. The original cursor
publishes by compare-exchange only after readback and semaphore write.
Finish the follow-up scan before publishing its cursor. Never retain more
than one outstanding guest release. A changed GET owner fails the run.

Initial muted verification o89tguz0 matched 219 sampled groups. Repeated
polling found no already-ready fences through the first 14,000 carries.
Removed the retry loop. Single-check --verify-async run r8es7tv5 matched
225 sampled synchronous active color and packed depth/stencil results,
including 42 over Wraith shots 43-48. In the first 16,000 carries, 4,673
follow-up scans decoded 1,142 independent state setters before retirement.
Matching samples do not prove every guest observer or shutdown path.

Muted timing runs with replay off, using the same shot windows.

Mode | Opening 28-32 FPS | Wraith 43-48 FPS | Late | p95 ms | Fence ms
---|---:|---:|---:|---:|---:
Cross-poll bava7n6c | 56.20 | 26.48 | 178/265 | 56.06 | 13.01
Fresh async control fs2vgcee | 57.17 | 26.74 | 181/267 | 55.21 | 12.98

Of 17,000 carries, 4,562 saw new PUT, 12,438 waited without new work
and 1,218 independent state setters ran ahead. No already-ready fences.
The control also fell below its earlier 29.10 FPS. No demonstrated
improvement or sustained 30. Keep cross-poll experimental and retain
the prior async control for subsequent comparisons.

### Wraith geometry and coverage replay

Add --stage-cost to both async-release commands without cross-poll.
Run analyze_stage.py <run> 43 48. One in 13 indexed groups renders
four times on private planes in alternating order with GPU timestamps.
Full, one-pixel scissor, one-pixel without GS draws, then one-pixel
without any indexed draws. The guest draw still runs normally.
In d4bj7jwy, 317 groups over 241 flips estimated 6.867 ms/flip.
Coverage accounted for 0.172 ms, GS draws 4.521 ms, direct indexed
draws 1.019 ms and residual 1.156 ms. These are marginal costs, including
draw and vertex overhead, not isolated shader instruction timings.
Scissoring can change early rejection. Do not sum these estimates with
CPU waits or use the replay run as a throughput measurement.

Use --pack-fixed instead of --stage-cost to combine adjacent fixed draws
on the same ordered release, slot and pipeline. Rebase only the upload
indices and split before the reserved 16-bit index. Reuse-transform
positions already include the guest matrix and viewport. Unpacked replay
uses the same aligned input layout. Build with --verify-async for comparison.
cnr66v8k matched 214 sampled groups, 47 in Wraith. Timing wllhaw22 gave
55.51 FPS opening and 27.48 FPS Wraith, 175/275 late, 52.90 ms p95.
Between flip counter samples 4259 and 4432 the fixed draw count went
from 1,856,519 to 182,582, including 104,369 merged mixed draws.

Add --fast-clip alongside --pack-fixed for forest_clip.exe. When the
current polygon is a triangle, skip each wholly inside plane or reject
a wholly outside triangle before constructing scratch output. Recheck
after prior intersections. --verify-async uses the old GS and uncombined
indices for the synchronous control. Muted pckxtdw5 matched all 248
sampled groups (52 Wraith) for active color and packed depth/stencil.

Muted ufc1wwu2 without replay averaged 58.12 FPS opening (0/466 late)
and 30.21 FPS Wraith (49/302 late, p95 47.15 ms, fence 9.32 ms).
Shots 44-45 fell to 24.33 FPS and 45-46 to 28.45. Profile that transition
next. Single-run average only. Sustained 30 remains unverified and the
candidate stays opt-in. No change to semaphore or guest timing rules.

### Wraith camera transition

Add --transition-profile to the fast-clip build and launcher. Use
analyze_clock.py <run> 44-45 45-46. In muted s34m8l40 the first interval
averaged 25,030 batches, 7.10 ms fixed processing and 4.73 ms collection.
24,921 texture comparisons per frame found 398.91 MB of identical data.
Timing one in 31 comparisons estimated 3.93 ms within collection, including
timer overhead. Deferred fence time can fall outside the flush bucket.
Do not add overlapping measurements.

Replace --transition-profile with --batch-local for forest_local.exe.
SIMD evaluates the four matrix rows in parallel with scalar accumulation
order. Reuse an equal source address and size only within one material
group after matching the existing state keys. Recheck reused snapshots
before upload and stop on mutation. A transient write reverted before
upload could escape this timing-mode check. Keep experimental.
--verify-async also compares each reuse with guest bytes and each accepted
SIMD position with scalar output. Muted rind98sp passed these checks and
221 sampled active plane replays including 57 Wraith groups. Replays
share collected input and do not establish original hardware accuracy.

Muted o1zif81u without replay versus prior fast-clip ufc1wwu2, one run each.

Window | Prior FPS | Candidate FPS | Candidate late | Candidate p95 ms
---|---:|---:|---:|---:
28-32 | 58.12 | 58.26 | 0/467 | 19.11
43-48 | 30.21 | 33.12 | 50/331 | 41.75
44-45 | 24.33 | 27.28 | 35/53 | 43.48
45-46 | 28.45 | 31.29 | 14/62 | 42.16

No sustained 30 claim. Shot 44-45 still averaged 29.04 submissions,
10.50 ms fence and 2.13 ms software, including 1.22 ms in 0xEB/0xEC.
Subwindows exclude intervals across shot boundaries. No semaphore changes.


### Camera blend candidate

Add `--camera-blend` to the batch-local build and muted clock launcher.
Use `--verify-blend` at build time only for isolated comparisons. This
candidate changes the research executable only. The 0xEB and 0xEC labels
are software timing bins. Admission checks the actual texture, combiner,
alpha and depth state. The former uses a 128-square indexed image and
256-entry palette. The CPU expands Morton indices to BGRA and caches
the expansion against both byte arrays. The latter uses four BC1 mip
levels and doubles the modulated alpha. GPU rasterization uses the
existing transformed vertices for these passes.

The original software sampler lacked this P8 case. Verification uses a
new scalar lookup with the original swizzle helper, independent of the
GPU upload expansion. Point sampling remains a model assumption.
Muted m_r3tt8m, shots 43–48, matched all 100 P8 and 99 BC1 groups
in color, depth and stencil. Up to shot 48, BC1 differed on 39 color
pixels and one depth pixel by at most one unit. Earlier ghrjk5ka
included later BC1 samples with seven pixels beyond two units
(peak 63). These checks do not establish full-frame or xemu parity.

For asynchronous releases the candidate records uploads and rendering
together on one direct list, retaining transitions, ordered readbacks,
the final fence and guest retirement. Queue-count logs sample completed
flip numbers, submitted serials and queued releases every eight flips.
The old split policy issued one extra direct queue call per release.

Muted speed samples without software replay, one run per variant.

Shot window | Prior batch-local | Camera split 13lmyqjy | Camera combined gqytkspk | Combined late | Combined p95 ms
---|---:|---:|---:|---:|---:
43–48 | 33.12 | 33.22 | 32.39 | 51/324 | 41.78
44–45 | 27.28 | 27.50 | 26.84 | 36/53 | 44.81
45–46 | 31.29 | 31.98 | 31.23 | 12/61 | 40.30

FPS did not improve reliably. Over flips 4304–4352 the combined build
issued 1420 calls for 1005 asynchronous releases plus other work.
The split policy would issue 2425 calls for that same work. The worst
flip took 48.78 ms including 18.96 ms fence time. Fewer submissions
did not remove guest dependencies. Keep this experimental. To reproduce
the earlier split policy add `--split-uploads` when building the camera
candidate. In split mode add the queued-release delta to the serial
delta when counting direct queue calls. No sustained 30 FPS claim.

### Asynchronous release cost and early target experiment

Build the camera candidate with `--release-cost` for direct queue
timestamps. Run the ordinary muted camera launcher. Use
`python research/d3d12/analyze_release.py CAPTURE 43-48 44-45`.
For combined lists in 9d8hn7z7, GPU upload / draw / readback and CPU
fence time in ms per flip for asynchronous releases only were

Window | Releases | Upload | Draw | Readback | CPU wait
---|---:|---:|---:|---:|---:
43-48 | 4748 | 1.451 | 3.499 | 1.438 | 8.233
44-45 | 1124 | 1.948 | 2.742 | 2.093 | 9.420

CPU and GPU intervals overlap. Query resolution and host scheduling
can affect waits. These figures exclude synchronous groups. For split
lists the first interval can include a queue gap before drawing.

Build with `--early-targets` instead to dispatch the direct-list target
copies before CPU texture staging and geometry packing. Deferred groups
omit unused timing queries outside cost mode. One extra queue call per
eligible group, same queue and allocator lifetime through the final fence.
No guest release, GET, alias guard or retirement rules changed.

Muted lm2yzope with `--verify-async --verify-blend` matched 49 sampled
paired planes against synchronous replay and 89 P8 plus 88 BC1 groups
against software in 43-48. Earlier BC1 samples differed on 41 color
pixels and one depth pixel by one unit. This is sampled agreement only.

Muted tjus18sz versus combined gqytkspk, one speed run each.

Window | Combined FPS | Early FPS | Combined wait ms | Early wait ms | Early p95 ms | Early late
---|---:|---:|---:|---:|---:|---:
43-48 | 32.39 | 34.24 | 10.338 | 8.981 | 39.01 | 53/343
44-45 | 26.84 | 28.08 | 11.783 | 10.226 | 42.81 | 40/55

Wait includes synchronous groups. Scheduling and query removal changed
together. This does not isolate their individual effects or demonstrate
sustained 30 FPS. The camera turn still averaged 35.62 ms per flip.

### Fixed-scissor target transfers

Build with `--early-targets --target-regions` in the camera configuration.
Use the same muted camera launcher. Only queued 608x464 draws with
scissor [32,608) x [16,464) qualify. Color upload when needed and
readback each copy 1,032,192 instead of 1,128,448 bytes. Matching checks
cover every active pixel in that rectangle. A later full consumer forces
a full refresh after any partial publication. Depth transfers remain full.
CPU publication updates only the scissor for both planes and preserves
guest stencil. Same fence, retirement and semaphore publication order.

Rejected experiment wq6hrge_ failed asynchronous replay. w539sol1
localized an alpha mismatch at flip 3779 (140,76), EE vs FF, with both
surfaces reused and packed depth identical. Depth reuse removed. This
does not prove a cause. Readback-only ls0mbda1 then matched 50 Wraith
releases and differed by one color unit on one pixel in software samples.

For the final candidate add `--verify-async --verify-blend` to compare
with independent full-upload replay surfaces and sampled software draws.
Muted t43r3sd6 shots 43–48 matched 48 paired full active planes (22
color hits, 26 misses) and 87 P8 plus 87 BC1 software groups. Earlier
BC1 samples differed by one unit on 28 color pixels and one depth pixel.
No claim of full game visual equivalence.

Muted speed sample igojot2e vs tjus18sz, one run each without replay.

Shots | Previous FPS | Regions FPS | Regions p95 ms | Late | Previous wait ms | Regions wait ms
---|---:|---:|---:|---:|---:|---:
43-48 | 34.24 | 34.50 | 39.82 | 52/345 | 8.98 | 8.80
44-45 | 28.08 | 29.04 | 41.61 | 37/57 | 10.23 | 9.63
45-46 | 33.37 | 31.87 | 40.90 | 14/63 | 9.76 | 10.26

No sustained 30 FPS. Turn unpack dropped from 2.01 to 1.78 ms, but
the following shot slowed down. Observed differences include workload
variation. Keep opt-in pending repeated measurements.

### Fixed strip collection and command expansion

Add `--strip-work` at build time to the target-regions configuration.
Use the same muted camera launcher. DRAW_ARRAYS clamps to remaining
capacity once and fills sequential 16-bit indices eight at a time.
Fixed strips transform unique indices in first-use order, evaluate
the four screen planes together and test the eye plane separately.
A common outside bit rejects the whole strip before triangle expansion.
The remaining strips use the existing winding, degeneracy and clipping
rules. The per-draw vertex barrier also checks the larger 480-row
alias span so collection can avoid a second scan only when both target
addresses still match. No proof survives the next raster batch entry.

Verification adds `--verify-async --verify-blend`. The checks compare
array expansion, fixed strip positions and masks against scalar operations
and repeat the alias test. vrt158te (before sharing the alias test)
matched 42 Wraith releases and 181 software blend groups. o3c6hq5k
with both changes matched 50 sampled active plane pairs in shots 43-48.
87 P8 samples matched software. Across 87 BC1 groups three color pixels
differed by one unit. Depth and stencil matched. Replays share collected
geometry and are not an independent test of the entire command stream.

Initial speed run 2xycapkc averaged 34.15 FPS in 43–48, 28.30 in
44–45 and 32.98 in 45–46. The final strip build also applies viewport
offsets in SIMD and drops the six-float4 prefix from subsequent fixed
draws. The reuse-transform shader reads homogeneous positions at base+5.
The collector points that address at the new record and retains startup
padding to avoid underflow. Programmable constants are unchanged.
Muted 8ohys5ou matched 44 active plane pairs in 43–48. All 86 P8
groups matched software. The 86 BC1 groups differed on two color
pixels by one unit, with depth and stencil exact in this interval.

Muted d275n5rd vs target-regions igojot2e without replay, one run each.

Shots | Previous FPS | Strip FPS | Strip p95 ms | Previous late | Strip late
---|---:|---:|---:|---:|---:
43-48 | 34.50 | 35.64 | 37.54 | 52/345 | 55/356
44-45 | 29.04 | 29.14 | 40.70 | 37/57 | 42/57
45-46 | 31.87 | 34.60 | 37.64 | 14/63 | 12/68

The turn averaged 34.32 ms including 9.86 ms of fence waits. The
difference in turn FPS is too small to establish a repeatable speedup.
More frames missed budget in that interval. Keep experimental.

### Direct queue group profile and short fixed runs

Add `--release-cost --draw-cost` to the strip-work build only for profiling.
Use the same muted launcher. Run `python research/d3d12/analyze_draw_cost.py CAPTURE 44 45`.
Each projective draw group has a flip and local ordinal. Flags encode
queued (8), depth present (4), depth write (2) and blend argument (1).
Shape encodes first texture width times 10000 plus height. Calls count
recorded draws after packing. Triangle counts distinguish programmable,
fixed via geometry shader, fixed direct and other inputs. Timestamp
intervals bracket draws, excluding initial transfers and final readbacks.
Upload intervals may include an early-submission gap. Group ordinals
and first textures are workload descriptions, not stable object IDs.

In g6mhv1t7 the five largest draw intervals in shots 44–45 began with
256-square textures and bound 9–16 materials. The peak at flip 4398
ordinal 17 was 458.64 us over 158 calls. Two-material groups starting
with 128-square textures accounted for 0.628 ms per flip in aggregate.

Add `--group-runs` to strip-work to let short direct fixed runs use
the full clipping path next to a clipped run in the same material.
The threshold is experimental, 48 triangles per adjacent clipped run.
Original order, index bounds, upload limits, semaphore and fence rules
remain in force. No programmable or nonindexed draw can bridge a run.
Muted gcs15ata with both verification switches matched 47 sampled
active plane pairs in 43–48. All 81 P8 software groups matched. The
81 BC1 groups differed on one color pixel by one unit. After shot 48
two BC1 pixels exceeded two units (peak 63), and depth differences
reached one unit. No full-game accuracy claim.

Matched timestamp modes, g6mhv1t7 vs sq6snz75, no verification,
shots 44–45 (50 vs 53 flips). Only asynchronous groups below.
These are time-window comparisons, not identical draw streams.

First texture and materials | Calls/group before and after | Draw ms/flip before and after | p95 us/group before and after
---|---:|---:|---:
128 square, two | 27.14 / 16.04 | 0.628 / 0.342 | 211.52 / 76.28
256 square, at least nine | 75.54 / 30.96 | 0.453 / 0.164 | 426.36 / 128.32

Across asynchronous groups, calls/flip fell from 954.02 to 527.17
and draw ms/flip from 2.641 to 1.300. These exclude copies, waiting
and synchronous draws. The largest remaining individual interval
was synchronous, 702 calls taking 348.84 us at flip 4410 ordinal 24.

Add `--sync-runs` alongside `--group-runs` for synchronous indexed
depth-writing groups of 256–2048 batches at 608x464 without constant
blend factor or software verification of that draw. The threshold
limits this experiment to large groups. It changes only index packing,
not whether the caller waits. In jkao707u, verification switches
`--verify-async --verify-blend` checked every eligible synchronous group
against an ungrouped reference and sampled asynchronous groups. All
140 synchronous and 43 asynchronous plane pairs matched in shots
43–48. The 86 P8 and 87 BC1 software comparisons also matched in that
window. Earlier BC1 results included one-unit differences.

Speed runs without replay or draw profiling. One muted run per build.
Baseline d275n5rd, asynchronous only _rmvqivs, both sek77m47.

Shots | Baseline FPS | Async FPS | Both FPS | Both p95 ms | Both late
---|---:|---:|---:|---:|---:
43-48 | 35.64 | 37.24 | 38.35 | 35.54 | 58/384
44-45 | 29.14 | 29.51 | 30.26 | 37.56 | 46/59
45-46 | 34.60 | 36.58 | 38.28 | 36.06 | 11/76

Turn wait fell from 9.86 to 8.63 ms and p95 from 40.70 to 37.56 ms.
The mean crossed 30 FPS, but 46 intervals exceeded 33.33 ms vs 42/57
originally. Six guest deltas of 50.1 ms remained vs ten originally.
Keep both switches experimental. No sustained 30 or repeatability claim.

### Wraith late-frame profile

Use build-only `--pace-cost` on the sync-runs build to sample vertex
layouts and collect geometry.csv. Timing probes add overhead. In the
unprofiled sek77m47 turn, the first 13 intervals averaged 24.65 ms,
followed by 46 consecutive misses averaging 35.42 ms. Profile yo4jj839
split shots 44–45 at 28 final submissions per interval. Light vs heavy
averages were 14,707 vs 31,465 batches, 3.12 vs 5.67 ms fixed processing,
and 6.17 vs 9.68 ms fence wait. Categories overlap. All 96 sampled
layouts between flips 4400 and 4550 were sequential float3/float2
strips with separate packed color.

Use build-only `--linear-strip` on sync-runs. For 3–32 consecutive
non-inline indices and that exact layout, read positions once and decode
attributes only for vertices used by surviving triangles. No state
persists across draws. Other layouts stay on the prior collector.
Muted vlw8xwp0 with `--verify-async --verify-blend` checked positions,
planes, indices and attributes against scalar helpers. Between flips
4209 and 4350 the path handled 3,000,000 of 3,006,529 strips.
Shots 43–48 matched 145 synchronous and 48 asynchronous plane pairs,
80 P8 groups and all but one single-unit color difference across 81
BC1 groups. Depth and stencil matched in the window. GPU replay shares
the collector, so these are sampled comparisons, not full-game proof.

Add build-only `--texture-index` to linear-strip to cache the original
64-entry append-only statistics lookup by offset and color format.
Negative entries are valid only once the table fills. No texture bytes
or guest state are cached by this index. In 9gp7sndo the verification
build checked cached results against the original linear search and
matched all 133 synchronous, 47 asynchronous, 82 P8 and 81 BC1 samples
in shots 43–48. Earlier BC1 samples differed by up to one unit.

Muted speed runs without verification or stage probes. Use analyze_clock.py
with 43-48, 44-45 and 45-46. Pacing columns below cover the turn only.

Build and run | Wraith FPS | Turn FPS | Following FPS | Late | Longest streak | p95 ms | Peak ms
---|---:|---:|---:|---:|---:|---:|---:
Prior sek77m47 | 38.35 | 30.26 | 38.28 | 46/59 | 46 | 37.56 | 39.43
Linear o5hojukd | 34.96 | 29.67 | 33.65 | 36/59 | 36 | 44.13 | 67.09
Combined cmg06qli | 38.50 | 31.58 | 37.62 | 41/63 | 19 | 36.26 | 36.98
Combined 8n1ae_d6 | 40.40 | 33.49 | 39.19 | 20/66 | 3 | 34.23 | 34.49

Both combined runs missed the 33.33 ms budget. Turn fence time varied
from 9.13 to 8.18 ms. Shot intervals include different numbers of
heavy frames. The results do not isolate the individual speedups or
establish sustained 30 FPS. Keep opt-in.

### Transfer pacing candidates

Add build-only `--transfer-cache` after texture-index to keep D3D12
surface upload buffers mapped and avoid copying unchanged sampled
textures. A CPU mirror per texture contains the complete unpadded mip
chain. Pool format, dimensions, levels and size must match. Only
byte-identical sampled resources remain in shader-resource state.
No render target or depth plane uses this texture cache. Large packSync
groups issue target uploads before staging textures, on the same direct
queue. They still wait before return. Both allocators remain owned
through the final fence. No semaphore, poll, or guest timing changes.

Add `--reuse-slot` to search unused compatible slots for a matching
texture before replacing one. Retain the pool size policy. Upload on
miss from the same snapshot used for comparison. For packed draws,
write each index range once, either copied or rebased. No command
reordering. Both options are experimental.

Muted verification with the two usual replay switches in shots 43–48
matched 151 synchronous, 43 asynchronous and 163 software samples
in dkr98s4h. With slot search, fg4vamnz matched 155 synchronous, 44
asynchronous and 169 software samples. Earlier BC1 samples had up to
one unit differences. Replay shares the collector. These are sampled
checks rather than whole-game accuracy evidence.

Speed runs with no replay. Turn = shots 44–45. Heavy = intervals
with at least 28 final submissions, excluding separate upload lists.
Use analyze_clock.py CAPTURE 44-45 43-48. Times are milliseconds.

Run | Turn FPS | Late | Longest | Heavy stage | Heavy wait | Heavy wait p95 | Heavy frame
---|---:|---:|---:|---:|---:|---:|---:
Prior cmg06qli | 31.58 | 41/63 | 19 | 4.09 | 10.26 | 11.83 | 34.65
Prior 8n1ae_d6 | 33.49 | 20/66 | 3 | 3.91 | 9.37 | 9.67 | 33.26
Cache pj_hu4vw | 32.79 | 21/65 | 4 | 3.47 | 9.38 | 10.49 | 33.17
Slot search 69t3lq2y | 31.93 | 40/63 | 20 | 3.41 | 10.37 | 11.64 | 34.91
Cache ky_ujrda | 31.09 | 41/61 | 33 | 3.64 | 10.50 | 12.09 | 34.89

Cache miss order was tightened after pj_hu4vw and dkr98s4h. Both
later builds take a CPU snapshot before staging from that snapshot.
Thus the two cache timings are not identical binaries. In the complete
4096-request counter interval inside the turn, hits were 2714, 3304,
and 2756 respectively in the three new speed runs. These are logical
texture requests, not bus measurements. Staging was lower in all
three. Fence and total frame variability persisted. Do not promote
either path or claim sustained 30 FPS.

### Queue scheduling and fence notification

Build the transfer-cache candidate with `--release-cost --schedule-cost`
and run the ordinary muted launcher. Use `analyze_schedule.py CAPTURE 44 45`.
GPU markers bracket targets, materials, draws and readbacks. Pair direct
queue timestamps with host QPC via GetClockCalibration every 32 flips
after flip 2700. Start measures submission to the first timestamp.
Tail measures final timestamp to return from the host completion check.
It includes resolving timestamps, queue signaling, notification and CPU
scheduling. Neither is a pure driver or OS latency measurement. Clock
calibration uncertainty and marker overhead apply. Wait overlaps GPU
work. The profiler covers projective submissions only.

Muted 4ljjbtf1 recorded 1,697 projective waits in the turn. All
observed the fence incomplete at retirement entry. A diagnostic
`--early-notify` variant registered before final submission and consumed
one auto-reset event per exact ticket with the original timeout and
completion check. exmowxfx recorded 1,670 such waits. No negative
start/tail intervals in either turn. Heavy here means at least 28
measured projective groups, which may omit other queue work.

Variant | Heavy flips | Start ms | Tail ms | Draw ms | Host wait ms
---|---:|---:|---:|---:|---:
Original notification | 43 | 2.305 | 1.645 | 1.940 | 9.476
Early notification | 41 | 2.379 | 1.600 | 2.688 | 10.352

Early registration did not materially improve the tail. The biggest
individual waits were dominated by readback (1.17 ms) or target copy
(1.35 ms). Differences in GPU work preclude attributing the total
change to notification order. Retain the original notification path.

For the separate speed experiment add `--schedule-depth` to
transfer-cache, without early-notify. Eligible 608x464 depth groups
can issue target uploads before the draw list even when synchronous.
Exclude constant blend factors, chained tails and forced depth replay.
Same direct queue, allocator lifetimes, final fence and guest semaphore
publication rules. In speed mode projective draws omit GPU timestamp
queries and return no timing sample (zero). Use release-cost to request
timings explicitly. This does not change the CPU frame clock.

In 670r8tul, `--verify-async --verify-blend` used a single-list forced
reference for the paired checks and sampled additional synchronous
groups. Shots 43–48 matched 182 synchronous and 45 asynchronous
active plane pairs, 79 P8 and 79 BC1 software comparisons. Later
BC1 samples included six pixels beyond two units (peak 63) and depth
differences up to one unit. This remains a separate accuracy issue.

Muted speed repeats without replay or scheduling queries. Wraith spans
shots 43–48 and the turn spans 44–45. Late means over 1000/30 ms.
Wait is the mean summed fence time on turn flips with >=28 submissions.

Run | Variant | Wraith FPS | Turn FPS | Late turn | Turn p95 ms | Worst ms | Wait ms
---|---|---:|---:|---:|---:|---:|---:
pj_hu4vw | prior cache | 40.396 | 32.791 | 21/65 | 34.14 | 35.731 | 9.383
ky_ujrda | prior cache | 38.568 | 31.091 | 41/61 | 36.74 | 37.567 | 10.498
c3tmyvq0 | schedule-depth | 38.467 | 30.623 | 40/60 | 35.83 | 37.619 | 9.317
lgmhwwd5 | schedule-depth | 37.872 | 31.605 | 39/62 | 37.66 | 39.781 | 9.994

The first prior run had different texture snapshot ordering. Treat
these as historical comparisons. Neither repeat sustained 30 FPS.
Keep the split opt-in. Prioritize reducing repeated target transfers
at proven ownership boundaries. Once pacing is stable compare Berethor
pose progression against xemu at matched guest times to isolate jitter.

### Synchronous color regions

Add `--sync-regions` to transfer-cache without schedule-depth. Restrict
live 608x464 synchronous depth-backed groups at guest pitch 2560 to
the existing exact [32,608) x [16,464) scissor, excluding tails and
forced replay. Reuse requires byte equality throughout this rectangle.
Full consumers refresh after partial publication. Save 96,256 bytes per
color readback and the same per required color upload relative to full
copies. Depth transfers remain full and CPU publication preserves margins.
Queue, fences, guest releases and playback are unchanged.

Discard 7_gm6_ft because the reference could share the optimization.
In cmrpo4c1 the independent full replay matched 130 synchronous and
36 asynchronous checks during shots 43–48. All 191 sampled software
checks matched. This does not resolve later BC1 differences.

Muted speed runs, shots 43–48. Heavy means >=28 submissions. Shots
44–45 missed the expensive phase entirely in both new runs.

Run | Wraith FPS | Late | Heavy mean ms | Heavy late | Heavy fence ms
---|---:|---:|---:|---:|---:
pj_hu4vw prior | 40.396 | historical | 33.062 | 25/62 | 9.281
ky_ujrda prior | 38.568 | historical | 34.731 | 53/59 | 10.413
oq_t4wui | 34.975 | 55/369 | 40.445 | 52/52 | 8.744
jh4hleye | 37.324 | 59/373 | 35.199 | 55/58 | 9.342

In jh4hleye a 512-group sample between region counters 2304 and 2816
had 287 resident hits. Smaller copy rectangles reduce logical bytes,
without evidence of a repeatable speedup. Keep opt-in. Flip 4533 in
oq_t4wui spent 523.761 of 551.663 ms outside measured rendering.
The repeat peaked at 43.692 ms. Trace outside time separately.

### Wraith scan gaps and strip loads

Implementation observations on Windows, 2026-12-22. Use analyze_clock.py
with shots 43-48 and inspect images for drift. Outside counts accumulated
time from forest_scan(0) to forest_scan(1), including idle polls. It
cannot establish whether a producer was waiting, working or descheduled.
The analyzer now reports long outside totals alongside guest clock and
frame latch offsets. In oq_t4wui the 551.663 ms interval ending at flip
4533 contained 523.761 ms outside, 33 guest vblanks, a 0.1 s step and
one latch 0.07 ms from the beginning. That run lacks per-poll tracing.
The exact cause remains open.

Using sync-regions with --trace-gaps --pace-cost, u6e5znwg had no
individual Wraith poll gap over 20 ms. All 57 heavy intervals missed
budget, averaging 36.236 ms, 31,406 batches and 33.33 submissions.
Heavy geometry categories in ms averaged 15.456 other, 2.650 setup,
1.591 collection, 3.637 programmable, 4.401 fixed and 8.500 flush.
Fence waits averaged 8.314 ms and overlap those categories. Do not sum.
After the window, one 113 ms gap had 792,573 empty polls.

Test --strip-loads --quiet-clock on transfer-cache without sync-regions.
Read xyz together within the validated 20-byte vertex and store only
referenced positions. Retain scalar checks under --verify-async.
Reduce draw-counter prints and buffer up to 16 frame records on the
same native file handle. Account for incomplete tails when terminating.
No changes to GET, guest memory publication or semaphore retirement.

Discard w18mws1_ after severe host stalls. In 7ptony18 shots 44–50
matched 127 synchronous checks, 50 asynchronous checks and 220 software
samples. Frame recording at startup took 350.174 ms at flip 272 but
the next interval had only 0.041 ms outside. This is distinct from the
original scan gap. No slow-clock reports in the Wraith window.

Muted shots 43–48 with replay disabled and matching camera samples.

Run | Poll trace | FPS | p95 ms | Heavy late | Heavy mean ms | Worst ms
---|---|---:|---:|---:|---:|---:
pve4bjyz | on | 36.852 | 36.25 | 53/57 | 35.917 | 59.538
ujgl2gxu | off | 38.914 | 34.76 | 37/57 | 36.483 | 123.224

Flip 4462 in the first run included 26.231 ms with 186,907 empty
polls and a maximum 0.019 ms between polls. Flip 4495 in the second
had 94.589 ms summed fence wait and 1.874 ms outside. Neither repeated
the 524 ms gap. No sustained 30 FPS or isolated causal speedup.
Keep opt-in. Correlate producer submission times and thread scheduling
with empty polls, separately from the long fence waits.

### Address-based target residency

Opt-in Windows diagnostic. Add `--address-targets` to the strip-loads
and quiet-clock speed configuration, without sync-regions or trace-gaps.
Use `--verify-async --verify-blend` separately for replay. Compare by
camera images and submissions, since replay changes the screenshot index.

The indexed 608x464 path resolves guest color and depth offsets at pitch
2560. Four slots per plane persist across material changes and flips.
Skip paired/software buffers and overlapping input pairs. On a changed
address invalidate overlapping snapshots and evict the least recently used
slot if necessary. A candidate must have completed unpack and match all
requested color bytes. This also covers writers outside the tracker.
Partial publication cannot satisfy a full view. Keep every required
readback, fence, GET and semaphore boundary. No reuse while a flight
is pending. No claim of tracking every guest read or write.

Address counters are flip, groups, color/depth hits, prior-flip candidates
per plane, prior-flip hits per plane, and alias invalidations. A hit avoids
a color upload. Existing material pooling already avoided some uploads.
Counts alone do not establish incremental bandwidth savings.

Rejected m5yixhno reused both planes and failed asynchronous color replay
at flip 2862, pixel (377,133), with equal final packed depth. Cause unknown.
Keep D24 uploads mandatory. In ioeuv3z7 shots 42–48, color-only residency
matched 120 synchronous and 216 asynchronous full-reference checks and
156 sampled software checks. Cross-flip candidates trigger independent
reference draws in verification mode. A separate unchanged-row experiment
p39w7n34 matched 106, 210 and 148 checks respectively but found no
unchanged edge bands in the sampled counters. Removed that experiment.

Compile test_address_targets.cpp standalone as C++17 with assertions.
MSVC passed alternating buffers, prior-flip eligibility, same-flip
bookkeeping, pending rejection, invalid ranges, alias invalidation and
eviction using mock surfaces. This exercises bookkeeping only.

Muted replays off, Wraith shots 43–48, with >=28 submissions for heavy
intervals. Cache counts are differences between first and last complete
256-group samples within each window.

Run | FPS | Late | Heavy mean ms | Heavy late | Color hits/groups | Prior-flip color hits/candidates
---|---:|---:|---:|---:|---:|---:
yl03mqyf | 35.826 | 57/359 | 37.340 | 55/55 | 5017/6144 | 0/344
46ybejbh | 37.561 | 46/377 | 35.743 | 46/57 | 5240/6400 | 0/361

Persistent allocations survived flips, but the first observed guest
contents did not qualify for cross-flip upload suppression. Same-frame
reuse only in these samples. Neither repeat sustained 30 FPS. Keep
opt-in. Identify writers between last publication and first reuse
before extending ownership through other passes or changing readbacks.

### Cross-frame screen writes and verified clears

Windows diagnostic observations. Add `--target-watch` to address-targets
for sampled write attribution. Track six active pixels per published
address. Stage 1/2 brackets the guest clear, 3/4 brackets screen publication,
5 samples at reacquisition. The log gives flip, plane, first change stage,
mask, first operation and value, two final samples, active uniformity,
last change stage and operation. Uniformity checks all 576 x 448 pixels.
These probes cannot exclude unsampled writes or establish hardware behavior.

In riu_i32f shots 43–48 the first observed color change occurred at
screen publication on 374 frames (373 mode 5, one mode 4). All active
rectangles were zero on reacquisition. The initial probe tracked only the
first change. With last-change tracking in cd2blbok shots 43–48, all 154
color observations first changed during mode 5 screen publication and
last changed during the guest color clear to zero. All 154 depth observations
first and last changed at the guest clear to packed 0x0000007F. Thus prior
frame contents are unsuitable as direct input at that point.

Add `--proved-clear` to address-targets for the opt-in candidate. On
previously published prior-flip targets compare every required guest word
before replacing an upload with an exact zero RTV or depth-only DSV clear.
Check the whole 608 x 464 plane unless the queued draw and publication
are both confined to the fixed scissor. Require packed z=0x7F and preserve
guest stencil on unpack. Nonmatches follow ordinary initialization. No
change to guest clears, GET, release ordering, fence retirement or CPU
publication. D24 snapshot reuse remains disabled.

With target-watch, verify-async and verify-blend, cd2blbok shots 42–48
matched 105 synchronous and 222 asynchronous full-upload comparisons
and 160 software samples. No claim of title-wide equivalence.

Muted speed runs without replay or writer tracing, shots 43–48 with
visually matched camera sequence. Heavy means >=28 submissions.

Run | GPU clear | FPS | Late | Heavy late | p95 ms | Intervals with summed fence >50 ms
---|---|---:|---:|---:|---:|---:
ztcvwxqt | on | 29.360 | 69/293 | 50/53 | 114.22 | 16
u8fh7rg6 | on | 29.674 | 60/297 | 45/45 | 115.92 | 16
2u1owdmf | off | 32.488 | 50/325 | 48/48 | 42.59 | 0

Expanding to shots 29–50 shows 32, 16 and 16 intervals respectively
above 50 ms in summed fence waits. The control also exhibits clustered
pairs earlier in the forest. Cause unresolved. GPU clears have no
demonstrated pacing benefit here. Keep off by default. The last built
diagnostic executable is the control. No run sustained 30 FPS.

### Paired GPU queue stalls

Windows diagnostic. Start with address-targets, GPU clear disabled.
Build with --schedule-cost --release-cost and set TA_SLOW_SCHEDULE=1
to log QPC wait intervals and calibrated projective timings for waits
>=2 ms from flip 2700. Use --engine-watch on the muted clock launcher,
then python -B research/d3d12/analyze_engines.py CAPTURE. Logs with
process metadata stay in the ignored run directory. Counter deltas
span whole sampling intervals (75 ms sleep plus collection time).
They identify concurrent activity on the same adapter and engine.
They cannot resolve preemption order or prove cause for earlier runs.

In _vf7ot6e, 16 projective waits exceeded 20 ms. Median host wait
was 30.402 ms, submission to first GPU marker 30.270 ms, measured
draw 0.037 ms and final GPU marker to host return 0.074 ms. All 16
overlapped one other PID consuming >=10 ms in overlapping same-engine
samples. All 13 flip intervals with >50 ms summed waits overlapped
that PID too. Its name was unavailable after exit. The waits came in
eight pairs 66–78 ms apart within pairs. Pair starts were 354–556 ms
apart and drifted against 501 ms launcher checks. Suspect competing
3D work delaying queue start. No evidence of a fixed game timer or
a long CPU wake-up after completion. No external process changes.

Control 1fg4ec56 varied the post-skip launcher check to 317 ms with
--poll-control. No >20 ms projective waits and no >50 ms flip fence
totals. Outside workload also differed, so this is not causal proof.
Keep the normal 500 ms cadence. Speed builds lack per-group clocks.
Use only flip totals and sampler overlap on those builds.

Opt-in --compact-submit keeps depth copies and draws on one direct
list when a queued single batch has one material and reuses color.
The same serial, final fence, readbacks, retirement and guest publication
are required. No priority changes. With --verify-async --verify-blend
zlrpe0fx shots 42–48 matched 124 synchronous and 224 asynchronous
comparisons and 160 software samples. These are window totals, not
counts of optimized draws. Eligibility was infrequent.

Muted compact-submit runs with normal launcher polling, engine counters,
no replay or per-group timing. Wraith shots 43–48 verified by images.
Heavy means at least 28 submissions.

Run | FPS | Late | Heavy late | Heavy mean ms | p95 ms | Worst ms
---|---:|---:|---:|---:|---:|---:
d2eznpna | 38.837 | 31/389 | 31/61 | 33.548 | 34.04 | 36.830
btf756lg | 37.930 | 54/379 | 43/60 | 34.291 | 35.59 | 47.671

Neither run had a summed fence interval over 50 ms. The same external
burst was not demonstrated. Do not attribute its absence to batching.
No sustained 30 FPS or demonstrated speedup. Keep compact-submit opt-in.

### Indexed draw setup and vertex bounds

Experimental Windows build. Add --lean-draws to compact-submit. Recheck
combiner validity on every accepted RC upload, still checking texture
availability per batch. Unpack BGRA8 strip colors with SSE2 and keep
the float divide. Omit the placeholder VB upload and redundant pipeline
bindings only for entirely indexed groups without a tail. Mixed groups
keep the ordinary vertex buffer. The full reference retains the VB copy
and prior PSO sequence. No changes to draw order or semaphore retirement.

Discard nhcoslqr because its reference shared the optimization. In
n9fh28s7 shots 42–48, 118 synchronous, 216 asynchronous and 148 software
samples matched. Cumulative through flip 3602, avoided 330,888,360 bytes
of placeholder copies and 85,256 repeated PSO selections across 8,192
eligible groups. This counts work avoided, not measured time saved.

Add --vertex-bounds to retain a disjoint vertex address proof only for
the same color and depth bases. Both persistent attribute setters
invalidate it. Inline and immediate arrays use temporary layouts and
do not participate. For each stream starting below a target, require
offset + lastIndex * stride + 16 <= target base. No vertex values are
cached. Exceeding the bound reruns the complete overlap check. BEGIN_END,
DRAW_ARRAYS and ARRAY_ELEMENT16 on subchannel zero use the original
switch after before_method when initialized and tracing is inactive.

In dt1orexk with --verify-async --verify-blend, the full overlap check
ran for over eight million prospective hits without disagreement.
Shots 42–48 matched 123 synchronous and 218 asynchronous replays.
Of 148 software samples one BC1 sample at flip 3563 differed by one
color level on one pixel. Depth and stencil matched. No attribution
to the cache established. Sampled results only.

Muted speed results with --engine-watch and normal polling. Shots 43–48
matched the Wraith camera sequence. Heavy means >=28 submissions.
Residual is heavy mean interval minus summed fence waits and time
between push-buffer scans. This proxy includes host scheduling, driver
and other work. It is not a direct CPU execution time measurement.

Run | Variant | FPS | Late | Heavy late | Heavy ms | Fence ms | Residual ms | Worst ms
---|---|---:|---:|---:|---:|---:|---:|---:
d2eznpna | previous compact | 38.837 | 31/389 | 31/61 | 33.548 | 8.817 | 22.699 | 36.830
btf756lg | previous compact | 37.930 | 54/379 | 43/60 | 34.291 | 9.183 | 22.898 | 47.671
hqx2fodv | lean only | 38.640 | 39/387 | 39/60 | 34.184 | 8.556 | 23.567 | 38.715
klq3izsc | lean + bounds | 39.677 | 28/396 | 28/61 | 33.647 | 10.371 | 21.291 | 40.028
85ded6d0 | lean + bounds | 39.523 | 36/396 | 36/60 | 33.862 | 10.444 | 21.425 | 40.348

Both combined runs had p95 34.16 ms and a maximum of nine consecutive
late frames. Lower residual and higher wait coincided. Timing does not
isolate each change. Keep opt-in. No sustained 30 FPS.

### Early depth submission experiment

Add --depth-first to the lean + bounds build above. For queued split groups
with distinct tracked targets and compatible published color, submit depth
before comparing color on the CPU. A color miss uploads on the graphics
list before use. Same direct queue, final fence, ticket and semaphore order.
This creates an overlap opportunity. Actual concurrent execution was not timed.

Muted xw0wp8hw shots [42,48) logged 130 sync and 224 async matches.
All 162 battle samples matched color, depth and stencil. Speed runs below
used --engine-watch and shots 43–48 with the Wraith camera turn visible.
Heavy means at least 28 submissions. Times in ms.

Run | Depth first | FPS | Late | p95 | Worst | Heavy late | Heavy mean | Heavy fence | Heavy stage | Heavy unpack
---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:
u9858ork | yes | 37.775 | 47/378 | 38.03 | 67.215 | 47/54 | 37.682 | 11.943 | 4.311 | 2.890
0buh5tfw | yes | 40.035 | 15/401 | 33.06 | 39.903 | 14/63 | 32.462 | 9.519 | 3.521 | 2.155
5d14xp6t | no | 38.292 | 40/384 | 34.63 | 41.786 | 40/60 | 34.235 | 9.357 | 3.960 | 2.813

No repeatable fence reduction or sustained 30 FPS. Flip 4452 in u9858ork
spent 38.665 ms waiting. Even the faster trial had higher heavy fence time
than the fresh control, with lower staging and unpack costs. Keep opt-in.

### Wide depth staging and readback

Add --wide-depth to the lean + bounds build without --depth-first.
The AVX2 kernel handles 608-wide Z24 rows with 2560-byte guest pitch,
including the clipped 576-wide unpack. It drops stencil on upload and
retains the guest low byte on readback. Other shapes and hosts without
AVX2 use the existing conversion. No change to barriers, publication,
semaphore release, or queue order.

An isolated randomized scalar comparison passed 16 combinations of
direction, offset, pitch and alignment, including padding and guards.
Muted 97q0v0l5 shots [42,48) logged 128 sync and 240 async matches.
All 164 battle samples matched software color, depth and stencil there.
Earlier flip 3073 kind 11 differed on two pixels by one color level
with exact depth and stencil. Attribution unknown.

Muted --engine-watch shots 43–48, heavy >=28 submissions. Times in ms.

Run | Conversion | FPS | Late | p95 | Worst | Heavy mean | Heavy stage | Heavy unpack | Heavy fence
---|---|---:|---:|---:|---:|---:|---:|---:|---:
bckw79qq | wide | 43.168 | 0/432 | 30.52 | 32.955 | 30.222 | 3.291 | 1.835 | 8.653
b1pbw9o6 | wide | 42.821 | 1/429 | 31.36 | 33.489 | 30.908 | 3.312 | 1.861 | 9.190
1apvdn0h | original | 42.831 | 0/428 | 30.96 | 32.257 | 30.695 | 3.254 | 2.376 | 8.600

Heavy unpack decreased 22–23%, staging did not improve. No consistent
end-to-end gain over the fresh control. Wide flip 4588 took 33.489 ms
including 10.843 ms fence time. Keep opt-in. These short flip windows
do not establish sustained presentation across the tutorial.

### Extended muted tutorial gate — 13i21bzz

Lean + bounds control (no --depth-first or --wide-depth), --engine-watch,
isolated saves, diagnostic pad, opening movie skipped. Shots 28–169
span forest to exploration including prompt waits. Completed flip intervals,
not display scanout. Rows are samples with independent shot boundaries.

Scene | Shots | FPS | Late / intervals | p95 ms | Peak ms
---|---|---:|---:|---:|---:
Forest | 28–43 | 46.74 | 15/1409 | 28.75 | 82.69
Wraith turn | 43–48 | 38.13 | 10/383 | 32.73 | 73.65
Attack ready | 74–81 | 54.00 | 1/757 | 20.24 | 56.75
Attack through defeat | 82–89 | 57.48 | 4/805 | 20.12 | 104.96
Revival effects | 99–111 | 58.32 | 4/1406 | 19.04 | 133.46
Berethor before Adventure Mode | 125–127 | 22.50 | 89/89 | 46.55 | 53.72
Tutorial prompts | 128–157 | 39.51 | 34/2307 | 28.84 | 85.53
Forward, turn, forward and idle | 158–169 | 47.64 | 2/1052 | 23.51 | 111.68
Full interval | 28–169 | 49.94 | 203/14166 | 28.04 | 146.86

Gate failed, longest streak 102 late. During 125–127 mean 44.449 ms,
40.663 submissions, stage/fence/unpack 4.104/11.319/2.914 ms, software
5.76 ms including bin 0xEE 4.70 ms. Profile that bin and its submission
boundaries next. Even saving all 4.70 ms alone would miss the budget.
Separately flip 13699 had 126.11 ms between scans. Terrain absent in
battle transition captures 54 and 57, present by 60. No performance
promotion or animation investigation. No audio qualification.

### Pre-Adventure DXT3 and direct queue experiment

Use the lean + bounds diagnostic above, without wide depth or depth-first.
--trace-ee in the speed build samples software bin EE every eighth flip.
Muted zdoz3v4v identified 128-square BC2 07710E29, filters 02063F2F,
02063F3E and 02063F4B, wrap, double modulation, GEQUAL, no depth writes
or alpha test, SRC_ALPHA with ONE or INV_SRC_ALPHA. The bin also includes
unrelated UI states. Shot 74 showed a temporary green strip behind the
attack description before these changes.

--forest-ee collects the identified draws as kind 12. Material tags 768
and 1024 select the existing read-only additive and alpha pipelines.
Adjacent compatible draws share a group in order. Depth writers stay
separate. Wait, alias, release, final signal and retirement rules stand.
Verification s_m_cre1 with --trace-ee --verify-async --verify-blend
shots [126,130) sampled 50 kind 12 groups, 9430 triangles, zero depth
or stencil differences, nine differing color pixels, one beyond two
levels (peak 40). This was before removing an unused depth-writing join
attempt (zero joins recorded). No exact color or final folded replay claim.

Muted flip samples aligned by captures of Berethor before Adventure Mode.
Window lengths and animation phases vary. Groups count final submissions.

Run | Shots | Variant | FPS | Late | Groups/flip | Fence ms | Software ms
---|---|---|---:|---:|---:|---:|---:
13i21bzz | 125–127 | previous | 22.50 | 89/89 | 40.66 | 11.32 | 5.76
vac7le4i | 127–128 | forest-ee | 24.35 | 48/48 | 47.90 | 12.15 | 1.06
35fzvd9_ | 128–129 | plus ee-submit | 23.00 | 45/45 | 48.18 | 13.84 | 1.08

--ee-submit records eligible target uploads inline on the same direct
list during effect frames and the following frame. Between counter samples
13904 and 13976, 3456 final calls and 85 copy calls, 1825 further copy
calls avoided relative to the split policy for those same groups.
Fewer calls did not reduce group count or reliably improve performance.

Both speed runs reached combat, defeat, revival, prompts and verified
forest movement with diagnostic pad pulses. Shots 28–164 averaged
50.53 FPS (294/13784 late) and 50.59 (149/13801 late) respectively.
Folded p95 27.84 ms, worst 132.27 ms, longest late streak 104.
Keep both options experimental. Investigate which barriers separate
the extra read-only groups before changing scheduling. No checkpoint.

### Pre-Adventure material boundaries and audible tutorial

Add --ee-materials to --forest-ee without --ee-submit. Optional --ee-groups
records sampled flush sites. In muted 9kw6ij_s flip 13808, 48 groups
included 33 semaphore flushes and seven collector splits (four to 64-square
BC2, three back). The new path only tags the previously accepted 06610E29
alpha material inside an existing kind 12 read-only group. The material
tag restores standard blending after additive draws. Same order, release,
alias, capacity and target guards.

Broad verification 6uq12fvr included unrelated 64-square draws with large
color differences. Narrowed 8byxs9ds shots 135–139 sampled 26 groups
(10442 triangles), 54 pixel differences, two above two levels, peak three,
no depth/stencil differences. Sampled flips 7848–7880 showed no kind
splits and 32–34 semaphore flushes. Verification adds other boundaries.

Close-up | Shots | Groups/flip | FPS | Late
---|---|---:|---:|---:
Previous vac7le4i | 127–128 | 47.896 | 24.35 | 48/48
Muted 6kvynat0 | 127–128 | 41.608 | 25.71 | 51/51
Audible 6ucn4w7g | 126–127 | 41.265 | 25.01 | 49/49

Both completed the tutorial and movement. Audible run_clock.py --unmuted
shots 28–164 averaged 50.36 FPS, 160/13734 late, p95 28.06 ms, peak
130.03 ms. Camera-aligned intervals are not identical animation samples.
No sustained 30 FPS checkpoint. See docs/NATIVE_AUDIO_CANDIDATE.md.

#### Optional BC2 point sampling

Use `--bc2-point` in the isolated battle-speed clock build for cached
software BC2 sampling and vectorized diffuse modulation. Add
`--check-bc2-point` to compare one in 256 packed source pixels before
blending. The muted Terror run passed over six million sampled comparisons.
The standalone test_bc2_point.c exercised 200,000 cases. Neither establishes
complete framebuffer parity. The default path and semaphore ordering stay unchanged.
