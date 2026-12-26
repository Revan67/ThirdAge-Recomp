# Eregion GPU effects experiment

## Current unified build

Use [the Combined profile](../BUILD.md#isolated-d3d12-combat-candidate)
for the [December 26 Wraith checkpoint](#wraith-camera-cut-and-direct-vertex-collection).
The wrapper selects one `THIRDAGE_RENDER_PROFILE`. The benchmark used
native input replay, muted audio and `RECOMP_NV2A_PROJECTIVE_EDGE_RULE=1`.
The build script links ordinary native XInput, without that
replay or its frame probes.

## Earlier isolated experiments

The earlier `THIRDAGE_GPU_EFFECTS` and `THIRDAGE_GPU_P8` switches below
describe camera experiments. Older mentions of `THIRDAGE_COMBAT_EFFECTS`
refer to the former CMake interface. Use the [collector options](../BUILD.md#combat-collector-options)
for current combat comparisons. The standard renderer retains its own tree.

- Matching texture format, extent and mip count select candidate GPU slots.
  Only a byte match of the complete chain skips upload. A slot used by
  another material in the submission cannot be overwritten.
- Adjacent triangle lists can share a draw only for the same material slot.
  Keep original ordering, render target checks, submission boundaries and
  semaphore retirement. The specialized BC1 shader still needs one set of
  plane constants per triangle.
- The BC1 camera pixel shader reconstructs depth in guest units, then rounds
  before D24 conversion. The shared division helper corrects a near binary32
  quotient using low product bits for the normal exponent range.
- The BC2 compute path accepts tagged single-level 64 or 128 pixel square
  particles with read-only GEQUAL depth. The CPU bins triangles in order.
  One GPU thread owns each pixel and decodes BC2, applies the combiner and
  rounds each blend in sequence. The initial implementation used a single upload carrying the two planes,
  materials, triangles and tile lists. Color returns after the fence.
  The pass remains synchronous and still needs CPU staging.

## Muted paired comparison

The isolated diagnostic sampled eligible groups every seventh flip from
forest entry through the Wraith attack and into Idrial's revival. Software and
GPU used the same inputs, compared over the 576 × 448 viewport. Counts are
group comparisons, not distinct frames. This measures agreement with the
software renderer, not retail hardware.

| Material | Groups | Triangles | Different color pixels | Different depth or stencil pixels |
| --- | ---: | ---: | ---: | ---: |
| P8 | 340 | 2,504 | 0 | 0 |
| BC1 camera | 342 | 2,504 | 106,831 | 0 |
| BC2 particles | 590 | 136,674 | 0 | 0 |

One BC1 pixel differed by more than two channel levels. The peak was four.
An earlier diagnostic observed 701 BC1 depth mismatches in 356 groups and
51,425,657 BC2 color mismatches in 626 groups. Run lengths and camera
sampling varied. These are independent comparisons to software.

## Timing with software verification disabled

One isolated candidate and one fresh baseline used muted playback, temporary
saves, controller replay and flip timing. The opening window is the first
120 forest flips. Later windows use visual landmarks sampled every eight
flips, so their boundaries are approximate. The runs are not frame locked.

| Scene | Baseline frames / FPS | Candidate frames / FPS | Baseline / candidate p95 ms |
| --- | ---: | ---: | ---: |
| Forest opening | 120 / 27.08 | 120 / 17.97 | 49.19 / 71.11 |
| Wraith approach | 208 / 7.25 | 192 / 9.96 | 279.04 / 148.85 |
| Leaf transition | 152 / 14.93 | 136 / 15.87 | 107.67 / 94.90 |
| Wraith attack | 104 / 5.42 | 144 / 14.31 | 250.09 / 86.56 |
| Idrial arrival | 144 / 4.73 | 144 / 13.37 | 549.24 / 146.32 |

At the last periodic counter, 75,740 of 86,016 sampled texture requests
reused resident content, avoiding 1,943,316,864 of 3,542,488,064 requested
bytes. This excludes compute staging and render targets. The join counter
recorded 5,779,365 eligible input lists grouped into 229,376 consecutive
material runs. This measures grouping before BC1 triangle expansion, not
queue submissions. Opening render groups per frame rose from 13.45 to 14.15.

The candidate missed the 33.33 ms budget on 273 of 288 attack and arrival
frames. Keep it experimental. Isolate the opening regression by timing the
compute uploads, small particle groups and readbacks separately before
changing the default. The earlier 40.55 FPS opening result was not
reproduced by the contemporaneous baseline.

## Follow-up on particle transfers

The opt-in BC2 compute pass now keeps a persistent input mirror in GPU
memory. Material slots have fixed offsets. A hit requires the same byte
length and content. Color and depth reuse is independent in 16-row bands.
Every reused band is checked against the current guest bytes over the
scissor. Growth invalidates the complete mirror. This caches inputs only.
A previous output is never assumed to describe the next guest input.

Tile bounds restrict dispatch and color readback. The shader writes a
packed rectangle, which the CPU publishes after the existing fence. A
triangle with three zero vertex alphas cannot contribute to either
admitted blend and is omitted. Empty groups skip dispatch. Both buffers
and the CPU mirrors are owned by the synchronous context. Asynchronous
integration would require separate in-flight resources and dependencies.

In a muted paired run through Idrial's arrival, 601 BC2 groups covering
151,276 input triangles and 309 P8 groups matched exactly. All 310 BC1
groups matched depth and stencil. There were 97,708 BC1 pixel comparisons
with a color difference, all bounded by one channel level. The earlier
peak of four remains historical evidence. This change did not modify the
BC1 shader.

| First 120 forest frames | Prior compute | Resident inputs |
| --- | ---: | ---: |
| Groups dispatched | 331 | 318 |
| Upload MB | 825.03 | 521.80 |
| Readback MB | 393.18 | 306.40 |
| Mean fog staging / submit and sync / publish ms | 1.09 / 5.36 / 0.19 | 0.97 / 4.55 / 0.20 |
| All measured GPU fence waits per frame (ms) | 23.94 | 20.18 |
| FPS | 20.64 | 21.56 |
| Frames over 33.33 ms | 120 | 118 |
| p95 frame time (ms) | 56.51 | 59.87 |

These were separate muted runs with per-dispatch timing enabled.
Counts and scene timing vary. The aggregate 32% reduction includes
differences in dispatch counts. Resident inputs avoided 315 of 318 BC2
texture uploads, 5,097 of 8,485 depth band uploads and only 34 of 8,485
color band uploads. The earlier standard build averaged 15.38 ms in
fence waits over the same opening window. Wait times overlap the particle
timing and cannot be added to it. The first frame took 159.46 ms and
excluding it leaves a 45.42 ms mean. The opening regression persists
beyond startup and is not explained by particle readback alone.

The new timing run reached the Wraith approach (13.03 FPS), leaf transition
(18.67), attack (15.56) and Idrial's arrival (14.42). In the combined
attack and arrival window 253 of 264 frames missed budget. The earlier
combined window averaged 13.82 FPS and this one 14.99, with different
numbers of frames and additional timing instrumentation. These single
runs do not establish a sustained FPS improvement. Keep the path opt-in.

## Synchronous chains and surface ownership

A private trace sampled 13 opening forest frames. Of 183 nonempty
flushes, 77 were back-end semaphore releases. Those boundaries, waits
for idle, target changes, clears, alias checks and software consumers
are unchanged. The renderer still waits for the queue fence before
publishing output. The diagnostic checks the collection is empty at
the release site. This check alone cannot prove all guest scheduling.

The combined experiment now admits the observed wrapped 128-square
additive BC2 ALWAYS material with filter 0x02063F2E and control
0x4003FFC0 into the same ordered particle submission as the adjacent
read-only GEQUAL materials. Each primitive supplies its own depth-test
and destination-factor bits. Both planes stay on device for the chain,
with no intermediate guest copy. Depth remains read-only.

Synchronous graphics passes with compatible 608 × 464 targets share a
color surface. Reuse requires a completed publication and an exact
comparison of every active row to the current guest buffer. Unmatched
rows trigger normal upload of the whole input. No deferred release or
cross-publication D24 graphics reuse was added. The earlier failed D24
replay is still relevant.

A separate opaque horse join was tested and removed. Three observed
pixels differed between split and joined submissions with identical
packed depth. Forced-upload and resident joined results agreed at
those pixels. This localizes the discrepancy to the join or its replay,
without establishing the underlying rasterization cause.

Muted checks through Idrial with the horse boundary restored produced
1,282 sampled non-particle graphics comparisons against forced upload,
all matching active color and packed depth/stencil. At least 28,673
release-site checks completed. Software checks matched 345 P8 groups
and 597 BC2 groups (135,189 triangles) exactly. Across 344 BC1 groups
116,621 compared pixels differed by one channel level at most. All
sampled depth and stencil values matched. These are group-level checks,
not a full-frame identity claim.

The isolated muted timing replay reached Idrial. Over the first 120
forest flips the pre-change pass trace averaged 14.57 groups, 14.54
measured fence waits and 27.48 ms waiting per frame at 19.55 FPS.
The revised timing run averaged 13.25 groups, 13.23 waits and 17.36 ms
waiting at 24.99 FPS. The 95th percentile was 45.35 ms and 116 frames
missed the budget. At the last periodic counter, 15,541 of 17,920
eligible color checks reused the surface. The last chain sample recorded
128 mixed groups. These counts exclude the independent verification run.

Later visual windows averaged 12.49 FPS approaching the Wraiths,
17.39 in the leaf transition, 14.86 during the attack and 13.03 at
Idrial's arrival. Attack and arrival together measured 13.91 FPS over
280 frames with 264 late, down from 14.99 in the earlier particle test.
The transient green command strip was visible again. The paired checks
do not establish whole-frame equivalence. This is one run per variant
with different diagnostic overhead, and the fresh pre-change trace
covered only the opening. Keep the experiment opt-in.

## Combat submission and fence timing

Two separate muted effects builds timestamped the start and end of each
graphics list and measured host submission and retirement using QPC.
Window boundaries use every eighth flip and the visible attack and revival
sequence. The cameras and submissions varied between replays. The runs
include query overhead and do not measure retail timing.

| Window | Trial | FPS | Late / flips | Lists / flip | GPU ms / flip | Host wait ms / flip |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| Forest | Original | 33.60 | 4 / 120 | 13.53 | 2.60 | 4.86 |
| Forest | Early notification and wide depth | 24.09 | 119 / 120 | 13.27 | 3.48 | 14.00 |
| Attack | Original | 14.28 | 118 / 136 | 11.03 | 2.94 | 13.98 |
| Attack | Early notification and wide depth | 16.73 | 136 / 136 | 13.01 | 4.24 | 22.79 |
| Wraith through revival | Original | 11.64 | 120 / 128 | 20.55 | 5.34 | 18.00 |
| Wraith through revival | Early notification and wide depth | 10.49 | 126 / 128 | 21.78 | 6.77 | 39.54 |

GPU elapsed time overlaps host waiting. Cross-clock estimates sometimes
put execution before submission, so queue delay and CPU wake-up latency
remain unresolved. In the original later window 1,960 of 2,630 lists
flushed for guest 0x1D70. Depth-writing draws accounted for 3.89 ms
of GPU work and 14.28 ms of host waits per flip. Renderer thread CPU
time averaged 69.09 ms. In the earlier attack window the 38 frames over
100 ms averaged 135.28 ms of renderer CPU and 15.88 ms of fence wait.
Submission counts alone miss both workload and variable retirement cost.

Keep TA_EARLY_NOTIFY and TA_WIDE_DEPTH experimental. This combined trial
cannot isolate either effect. The green HUD strip recurred. Preserve
the original flush and completion check at each guest release.

A separate muted check reached Idrial. All 1,181 sampled forced-input
comparisons matched color and depth exactly. Of 1,241 software comparison
groups, 302 palette and 633 ordered BC2 groups matched. Across 306 BC1
groups the peak channel error was one. All three classes matched depth
and stencil. The release guard passed the 28,673 checkpoint. This covers
sampled groups only.

Filtering out periodic check flips (7, 13, 17 and 97 based on the preceding
flip index), the Wraith camera sample of 79 flips averaged 28.02 ms inside
raster_batch excluding nested triangle, pixel and flush stages, 5.75 ms
in triangle processing, 4.41 ms in software pixels and 57.53 ms in flush
including fence waits. These instrumented timings guide further profiling
only. Split batch setup, vertex fetch and transformation next.

## Per-draw fixed vertex reuse

The standard generator can now include the existing fixed-function cache
with `-DTHIRDAGE_DRAW_VERTEX_CACHE=ON`. This isolated toggle defaulted
off. The current combat profiles all enable the cache. For comparison,
both timing builds used the experimental GPU effects configuration.
The cache expires at batch end. The original range checks exclude potential
render-target aliases for external attribute streams. The programmable
path, semaphore flushes and guest completion rules are unchanged.

A separate instrumented replay used exclusive QPC intervals. Attribute
reads are fetch_attr, transforms cover nv2a_clip_position and nv2a_vp_run,
and setup covers raster_batch outside the primitive loop and nested
measured stages. Milliseconds per flip include substantial timer overhead,
especially around very small attribute reads. Use these to select work,
not as predictions of savings.

| Window | Flips | Fetch | Transform | Setup | Clip | Software pixels |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Attack | 136 | 14.84 | 8.77 | 2.98 | 2.06 | 46.44 |
| Wraith camera | 128 | 23.86 | 9.52 | 7.11 | 2.98 | 3.36 |

A muted shadow run compared the full three-vertex records before clipping
and drew the original once. Through Idrial, 133 million checked triangles
had no reported mismatch. There were 226,119,858 hits and 172,880,142
misses at that checkpoint. This checks eligible geometry only. It does
not validate animation tracks or final blended pixels.

Timing builds omitted the per-vertex probes and retained the same list
queries. The fresh cache-off control followed the cached run. Camera
milestones were aligned using sampled images through the close-up before
Idrial appears. Frame counts differ. These are single-run observations.

| Scene | Off FPS | On FPS | Off late / total | On late / total | Renderer CPU ms off → on | Fence wait ms off → on |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Forest | 31.43 | 35.97 | 24/120 | 4/120 | 25.52 → 22.14 | 5.05 → 5.26 |
| Attack | 19.59 | 34.63 | 40/176 | 47/200 | 45.99 → 24.45 | 4.22 → 4.06 |
| Wraith | 13.74 | 20.42 | 122/136 | 179/200 | 63.42 → 42.66 | 7.59 → 6.73 |

The older control had substantially higher waits. Use the fresh control
for comparison. The attack p95 improved from 175.55 to 44.65 ms and
Wraith p95 from 98.99 to 75.95 ms. Neither sustained 30 FPS. Investigate
the intermittent software pixel spike separately from pose timing.

## Wraith software spikes and opening motion samples

Two muted cached replays with exclusive raster timers reached Idrial.
Align by images of Attack, the Wraith and the close-up preceding Idrial.
The second replay additionally sampled the first 128 occurrences of three
opening draws. Both runs included timers and sampled images. They are
observations of variability, not an A/B test of animation code.

| Window | First FPS | First late / flips | Second FPS | Second late / flips |
| --- | ---: | ---: | ---: | ---: |
| Attack | 34.55 | 45 / 200 | 19.26 | 42 / 184 |
| Wraith | 19.50 | 178 / 192 | 13.82 | 119 / 136 |

In the second replay, flips 3019–3078 span the green Wraith effect.
57 of 60 spent over 50 ms in software pixel work. Grouped by stage-zero
format and blend, depth-write and alpha-test flags, blended BC1 without
depth writes or alpha test averaged 49.72 ms and peaked at 122.30 ms.
Blended format 0x12 with and without alpha test added 13.04 and 7.21 ms
on average. No software interval exceeded 50 ms in the first corresponding
combat sample. Blended BC2 without depth writes or alpha test peaked at
32.16 and 31.19 ms near the revival, each with 1,887 raster entries.
This grouping does not identify a unique material, GPU rejection reason
or cause of the differing workloads. Collect state at the BC1 eligibility
decision before changing coverage. No semaphore or rendering rules changed.

### Animation evidence boundary

In the earlier paired battle traces the three subscriptions occurred at
+57/+58 guest vblanks (xemu/native) relative to encounter identification,
the camera switch at +235/+237 and setup at +277/+272. The XBE registers
CreateFxOnBone at 0x0020931B–2C with target 0x001F2890. Neither script
capture recorded that target. It is an effect entry, not a verified pose
evaluator.

A fresh windowed muted xemu snapshot and the second native replay sampled
16 evenly spaced index entries per draw before shading, for the three
horse and tack signatures documented in NEW_GAME_TRANSITION.md (3,444,
2,838 and 2,052 indices). The captured xemu programs share 22 instructions
and use constants 97–100 for the initial four position dot products.
Pairwise distances change in the input positions on both paths. Motion is
already present upstream of the vertex program.

Run research/d3d12/compare_pose_samples.py with the two private logs,
reference first. It expects prefiltered index hashes and matching occurrence
order. The probe logged 122 xemu and 128 native occurrences per draw, no
identical consecutive samples. Across all three draws the joint local fit
starts at sample zero and searches from two samples behind the prior
estimate through four ahead. Over the estimated first 54 xemu samples,
median coordinate RMS on odd points was 0.001601 for nearest native
poses and 0.000309 for linear segments fitted on even points. Unrestricted
matching can jump between similar gait cycles. Sample spacing differs,
and fit indices are not elapsed time. These are mesh-space diagnostics.
The game's skeletal keyframes, interpolation method and combat bone
updates remain unverified. No animation correction follows from this fit.

## Ordered combat effects candidate

This experiment enabled the earlier THIRDAGE_COMBAT_EFFECTS option to
include camera effects and the experimental combat profiles.
The private paired build used TA_VERIFY_BLEND and TA_COMBAT_EFFECTS.
Both muted runs used isolated saves and replayed controller input.
No changes to guest semaphore release conditions.

Observed BC1 additive wrap draws used 64, 128 or 256 square single-level
textures, including GEQUAL read-only depth. The existing additive gate
expected ALWAYS and 256 clamp. Other misses included 32-square BC1 clamp
and 128x64 DXT3 wrap with RGB doubled but alpha undoubled, and an
additional filter word on 32-square additive DXT3. Disabled texture
slots also retained DXT3 format words on untextured overlays.

The first hardware sampler trial had peak channel errors up to 196.
The opt-in ordered compute route decodes blocks, filters BC1 with four
taps, and blends in primitive order. The subsequent paired run through
Idrial compared groups 3/8/13/14/15 (102/23/2066/386/41 groups).
Zero differing color, depth or stencil pixels in those comparisons.
Color-only modes 2 and 4 also matched in 1456 and 510 groups. Mode 3
was not established. Existing group 11 differed by at most one channel
unit. These are group comparisons against native software, not complete
frame equivalence to xemu.

Separate timed run with per-material counters and no shadow rendering,
using approximate visual anchors sampled every eight flips. Attack
2916 to 3084 exclusive averaged 28.66 FPS (62/168 over 33.33 ms).
Wraith 3084 to 3252 averaged 17.30 (154/168 late). Combined 21.58 FPS.
Earlier cached runs ranged from 19.26 to 34.63 and 13.82 to 20.42
respectively with different effects and sample counts. No demonstrated
repeatable speedup. Ordered groups still incur synchronous transfers.
Software work includes 256-square mipmapped depth-writing BC1 and
disabled-texture overlays including an additive burst near revival.
Do not widen the depth-write or combiner gates based on format alone.

Opening horse probe sampled two stride-12 position streams. All 39
changes per stream coincided with guest 000D4740 before and after
the read. Original code called from 000D6A00 indexes 16-byte records
and copies three words to successive 12-byte destinations (loops near
000D4865 and 000D48D0). This supports a packing-stage interpretation.
Polling cannot establish the exact store or identify skeletal interpolation.
Trace the producers of the two source arrays upstream of packing next.

## Transfer and camera follow-up

Muted opt-in gameplay diagnostics with separate saves, controller replay
and unchanged synchronization boundaries. Ordered compute skips depth
staging only if every material used ignores depth. Each band tracks
valid tiles, compares current guest input and stages narrow dirty ranges.
The final revision packs output per 16-row band, skipping empty bands.
One synchronous readback remains per nonempty ordered dispatch. No guest
semaphore is signaled early. Four-index BC1 camera draws with matching
combiner and wrap state now qualify. Additional diffuse overlays include
transform mode 4 and the four-index GEQUAL alpha-reference-2 profile.

In the last paired run through Idrial the ordered texture profiles
3/8/13/14/15 matched software in 98/23/1807/343/41 groups.
All 2534 color-only comparisons matched, including two additive groups
with 1867 triangles and 593 alpha-tested groups. Camera group 11 was
checked on every eligible group, combining existing and new variants.
In 3281 groups there were 1540199 changed pixel comparisons, three
over two levels (peak 58), six depth mismatches and no stencil mismatches.
Flip 2528 had five triangles, peak color delta 58 and one depth delta
of 1951. This does not establish whether it was a new four-index draw.
Keep opt-in pending per-triangle coverage and depth comparison.

### Original skinning path

At 000D6C02..000D6C32 the XBE builds a record with pointers from
00311E10 and 00311E14 at offsets 10h and 14h. It calls 000C7260 before
000D4740. The former selects 000C6E70 or 000C6F00 based on the second
pointer. In 000C6F00 the direct matrix path selects a 64-byte record
when the second index is FF. Otherwise 00020300 combines up to four
matrix contributions with byte weights times 0.0078125 (float read
directly at XBE VA 00259258). The 000BD380 loops transform 12-byte
inputs into 16-byte outputs, including translation in the first loop
and omitting it in the second. Packing later gathers triples.

During the opening horse window, polling the native guest function
marker sampled 000C7260, 000C6E70, 000C6F00, 00020300, 000BD310 and
000BD380. These are sampled PCs, not call counts or attribution to
one actor. This establishes active skinning code, not keyframe timing
or interpolation parity. Follow the palette at record +4 then +290h
upstream to its producer for the timing investigation.

### Timing with software comparison disabled

Approximate visual boundaries from every eighth flip. Final attack
[3004,3180) 29.97 FPS, 68/176 late. Wraith [3180,3372) 20.05 FPS,
171/192 late. Combined 23.82 FPS, 239/368 over 33.33 ms. Idrial was
visible after this window. The intermediate narrow-upload revision
measured 26.94/19.62 FPS, combined 22.27 over 384 frames. Different
camera durations and effects preclude attributing changes to packing alone.

Ordered compute only, decimal MB per completed frame from measured
staged and copied bytes, then synchronous dispatches per frame:

| Revision | Upload | Readback | Dispatches |
| --- | ---: | ---: | ---: |
| Prior | 4.178 | 1.958 | 4.48 |
| Narrow staging | 3.521 | 2.187 | 4.60 |
| Packed plus additional overlays | 3.765 | 2.167 | 6.17 |

Readback per dispatch fell, total readback per frame exceeded the prior
baseline. More batching is needed. Residual software signatures include
constant-alpha BC1 and small 16x16, 16x32 and 32x16 DXT3 draws. Do not
treat this as all-GPU rendering or sustained 30 FPS.

## Mixed camera and small overlay dispatches

TA_COMBAT_EFFECTS remains opt-in. Camera compute uses guest edge
functions, perspective derivatives and trilinear BC1 sampling, rounded
24-bit GEQUAL depth and ordered color blending. It preserves the low
stencil byte. Palette draws use point sampling on the expanded image.
Compatible BC1 and P8 draws can share an ordered depth-writing group.
Only the matching read-only alpha profiles 13, 14 and 16 merge with
each other, with addressing, height, filter and alpha test per slot.
Existing alias checks, capacity, scissor, surface boundaries and guest
release ordering remain in force. Small DXT3 profiles include 16x16,
16x32, 32x16 and 32x32. The captured constant-alpha cases run with
constant-alpha emulation disabled. The software blend function returns
the source in that configuration. Profiles 17/18 reproduce that
configuration only. This does not validate Xbox constant-alpha behavior.

A separate BC1-only camera compute run reduced color differences to two
single-level pixel comparisons across 3251 camera groups, zero depth or
stencil differences, but alternating BC1/P8 caused extra flushes. The
timing run averaged 25.58/18.05 FPS (20.73 combined, 328 flips), 11.55
ordered compute dispatches per flip. First mixed trial exposed profile
18 returning before depth writes (156229 depth mismatches), corrected
by doing the GEQUAL update before the source replacement exit.

### Palette source

The 000D6A00 caller's 000D6A37..000D6A56 sequence copies B0h dwords
from [0030AF70] to the stack and places the local address at record +4.
000BD4D0 sets the global to its argument +1D0h. At 00199CED..00199D1A
the XBE copies [EBX+E0h] into [EBX+460h] and, on the non-null branch,
publishes EBX+1D0h. The 290h offset within the copy corresponds to 460h
on that owner. Other stores at 000C1911 and 000C1B11 use [0027EB90],
which did not yield a live palette observation in the first poll.
Do not assume these globals alias. Further writes or substitutions
between copy and use still require observation.

The corrected mixed trial sampled 1395 camera groups with 5 color
comparisons differing by one level, zero depth/stencil mismatches.
The 38 profile-18 groups covered 77086 triangles, with one single-level
color difference and zero depth/stencil differences. This is software
reference evidence, not hardware validation. A subsequent timing run
showed the red-clad model attacking during the first battle. Its
22.82/15.16 FPS (18.21 combined) is a separate workload. Actor binding
and the reason for the change remain unverified. In this run the
64-square clamp-addressed additive GEQUAL BC1 variant still reached
22.6 ms of software work per draw. This motivated extending the exact
single-level profiles to that case, 128x64 depth-writing BC1 and
32-square alpha-tested BC1.

The revised horse-window poll sampled [0030AF70]+290h during C6F00,
20300 and BD380 activity. At all 165 observed non-null pointer changes,
the value matched the word at the sampled base minus F0h (owner+E0h).
This is correspondence across sampled skinning activity, not evidence
that every sample belongs to the horse. It does not establish the
producer of the individual keyframe transforms or their cadence.

### Final mixed camera and clamp retest

Through Idrial, 7774 paired groups had seven one-level pixel differences
(two camera, four additive BC1, one depth-writing source replacement),
zero depth/stencil mismatches. Camera profiles 10 and 11 accounted for
1457 groups. The 64-square clamp and 128x64 BC1 variants were logged.
The 32-square alpha-tested BC1 addition was not isolated in the paired
trace. These comparisons do not establish complete frame equivalence.

The separate muted timing run showed Berethor attacking and reached
Idrial. Attack flips [3017,3217) averaged 33.19 FPS (57/200 late),
Wraith [3217,3401) 19.17 (166/184 late), combined 24.58 (223/384 late).
Ordered dispatches per flip fell from 11.55 with isolated camera to
8.85 with mixed camera. Upload/readback were 4.143/2.482 MB per flip.
This includes new workloads versus the old 6.17-dispatch baseline.
Camera durations differ. No sustained 30 FPS or repeatable speedup
claim. No timed blended BC1/BC2 SWFX rows during the measured attack
and Wraith interval. Software work remains, including a 128x64 BC2
constant-alpha variant and untextured depth writes during the reveal.
The palette check repeated with 162/162 matching pointer changes.

## Wraith synchronization and screen effects (isolated, muted)

The opt-in combat path now ignores redundant writes of unchanged surface
state. Changed targets, alias checks, clears, semaphore dependencies and
flips retain their ordering. Eligible diffuse overlays share an ordered
dispatch with kinds 13/14/16. New X8 and A8 overlays snapshot the source.
The 256-square feedback shader resolves preceding texels in command order
for the two observed reductions and intervening clear. Other layouts
remain on the fallback path.

The paired run through Idrial (fxpair12) matched software on all 1,881
full feedback surfaces, including ten partial batches. X8 and A8 matched
on 373 and 1,164 groups respectively. Five other groups had one pixel
each off by one level (four kind 11, one kind 18). No reported depth
or stencil differences. Group checks do not prove identical final frames.

Before feedback migration the separate overlay run measured 11.97 ordered
dispatches/flip and 25.14 FPS combined. Joining overlays measured 8.68
and 25.72 FPS (32.12 attack, 20.18 Wraith). Scene durations varied.

Opening horse probe (fxtime10) sampled 138 non-null palette address
changes. All matched the owner pointer at +E0. Two owners accounted
for 92 and 46 samples, with 45 address switches each. The first matrix
fingerprint did not change between successive same-address observations
per owner. Sampling on global pointer changes can miss in-place writes.
Actor identity, interpolation and keyframe writer remain unresolved.

Muted fxtime12 reached Idrial. Snap-aligned attack [2996,3172)
averaged 30.71 FPS (69/176 late), Wraith [3172,3428) 21.50
(240/256 late), combined 24.49 (309/432 late). Ordered dispatches
averaged 8.58 per flip excluding separate reduction dispatches.
Ordered upload/readback averaged 5.157/2.930 MB per flip.
Residual software material costs include 0x1E at 0.55 ms/flip and
0x70B at 0.22. These keys alone cannot identify safe GPU profiles.
No sustained 30 FPS or overall speedup established.

## Small dispatch direct-upload trial (withdrawn)

For up to 64 packed tiles without an image, the isolated trial bound
the upload resource directly and invalidated modified local mirror
ranges. Semaphore and retirement rules stayed intact. Paired run
fxpair13 reached Idrial. 1303 full feedback surfaces exact, seven
one-level pixel differences across kinds 11 and 15, no reported Z or
stencil mismatch. Green HUD strip around replay input also present
in earlier paired and timed captures. Cause unresolved.

Muted fxtime13 attack [2972,3164) 24.46 FPS (48/192 late), Wraith
[3164,3316) 15.15 (129/152 late), combined 19.23 (177/344 late).
984 of 3131 ordered dispatches used direct reads. Explicit staging
averaged 5.666 MB/flip excluding direct reads. Readback 3.127 MB.
No demonstrated benefit. Workload differed from fxtime12. Software
0x512/112/12 cost 3.47/2.26/0.16 ms per flip respectively. Logs show
format 00011229, two alternating 256-square targets, additive
SRC_ALPHA/ONE, ZERO/SRC_ALPHA and same-target reads. Trace their
ordered source/destination rectangles before extending GPU coverage.
0x60B also cost 1.30 ms per flip.

Repeated opening horse sampling recorded 70324 and 66559 first-matrix
fingerprints for two owners, each with 43 address switches and no
observed fingerprint change on consecutive same-address samples.
132/132 global pointer changes matched. Samples are polls, not distinct
poses. Other bones, interpolation and changes between polls unverified.

## Alternating ARGB targets (muted isolated fxpair14 / fxtime14)

The combat flag admits disjoint 256-square linear A8R8G8B8 targets
and sources with double modulation and SRC_ALPHA/ONE. Snapshot the
source after flushing the preceding target. Keep alpha from the texel.
Self-sampling, untextured fills and ZERO/SRC_ALPHA remain outside
this path. Existing semaphore flushes remain intact.

All 194 paired GPU results matched the software destination across
65536 pixels each. All 1504 older feedback checks also matched.
Other group checks had four one-level pixel differences and no reported
depth/stencil mismatches. This is not whole-frame equivalence.

Timed output reached Idrial with 284 alternating dispatches. Attack
[3004,3188) 24.03 FPS (80/184 late), Wraith [3188,3356) 16.51
(147/168 late), combined 19.74 (227/352 late). No sustained 30 FPS.
Software averaged 5.90 ms/flip vs 8.24 on fxtime13, which used a
different upload strategy and camera durations. No isolated speedup
claim. 0x512 absent from timed material rows. 0x112 cost 2.90 ms,
0x60B 1.68. Initial scale maps (32,16)..(608,464) to a 256-square
target with half-pixel offsets. Separate this operation from the final
composite when profiling 0x112.

Opening palette probe matched 147/147 pointer changes. Two owners each
switched addresses 48 times, without observed first-matrix fingerprint
changes at repeated addresses. This does not establish bone timing.

## Scale, composite and diffuse depth (muted isolated candidate)

0x112 covers two observed operations. The 640x480 ARGB source supplies
alpha for ZERO/SRC_ALPHA into a 256-square target. The later composite
adds the small texture with SRC_ALPHA/ONE. Keep source snapshots and
disjoint ranges. 0x60B retains a P8 format but has no active sampler.
Use interpolated diffuse, alpha > 0, GEQUAL and packed depth write with
preserved stencil for the observed unblended profile.

The first paired run showed the red-clad combatant and missed all three
operations. Selective verification reached Idrial with 101 exact scale
and 101 exact composite groups, 115 exact diffuse groups (136510
triangles) including depth and stencil. This validates those operations
against software only. Character selection remains inconsistent.

Timed GPU run fxtime15 showed Berethor attacking and reached Idrial.
134 scales, 134 composites and 152 diffuse submissions over the run.
Attack [2344,2512) 20.11 FPS (114/168 late), Wraith [2512,2656)
13.96 (129/144 late), combined 16.71 (243/312 late). Neither 0x112
nor 0x60B appeared in software material rows. Software averaged 2.13
ms/flip vs 5.90 in fxtime14. Combined FPS fell from 19.74. Camera
durations and run conditions differ. No performance win established.
Measure isolated per-pass uploads, fence waits and readbacks against
same-build software before promotion. No semaphore bypass.

Generated code at 0019C575 indexes [EBX+E0] in 64-byte units and
calls 00011650, a vector/matrix product. Opening polling found unchanged
fingerprints at 48 returns to prior buffers for slot zero in fxselect15
and 46 for slot one in fxtime15. Separate runs, two owners each.
No proof of interpolation timing or of other slots remaining static.

## Reusing the preceding reduction output (isolated combat option)

The fxtime15 command trace places WAIT_FOR_IDLE between the scale
and alternating passes (generated forest.c line 2594). Some groups
also end on semaphore release. Preserve these boundaries, guest
publication and every readback. Retain the most recent fenced 256-square
result and its readback as a pair. Bind it as a separate SRV only after
full byte equality with the captured guest source. Otherwise upload
the source. Swap output and retained buffers after completion.

test_reduction_source.cpp compared 12 synthetic surfaces with fresh
uploads. Four single-pixel mutations were rejected including the first
and last pixels. All 12 outputs matched. First muted fxcache16 run
reached Idrial without the alternating workload. Second run reached
Idrial with 258 matches and 9 fresh uploads across 267 alternating
submissions. This avoided 64.5 MiB of explicit source staging. It
required reading back the previous mirror for comparison. No claim
of net bandwidth savings. The first 20 outputs matched fresh uploads.

Both runs showed the red-clad attacker. Second run diagnostic timing
[2403,2523) 20.09 FPS, [2523,2683) 13.23 FPS, combined 15.50 with
259/280 late. Includes duplicate checks and reference draws. Different
combatant and workloads preclude a speedup claim. Re-establish the
actor binding and collect same-camera uninstrumented timings before
promoting this path.

## Berethor combat, alternating texture reuse on and off

The two bounded, muted runs used the same isolated executable built with
the corrected vblank handoff and without party probes. Controller replay
waited for Berethor's portrait before choosing Attack. Both runs showed
the same attack camera, Wraith Thrust, Berethor falling and Idrial arriving.
Both kept isolated saves and native file handles. The timed build had no
duplicate verification draws.

The switch affects only the preceding 256 × 256 reduction result. With
reuse off, both scale and alternating calls pass a null prior source.
With reuse on, they share the last fenced result and its readback. Normal
material caching, guest writes, fences and semaphore ordering stay intact.

Renderer FPS uses completed flips before window presentation. The combined
window starts on the first sampled attack camera and ends before the first
sampled close-up of fallen Berethor. Images were sampled every eight flips.
The split is the exact flip containing the first scale dispatch in each run,
so both Wraith intervals include the first-use spike. The active subsection
covers every consecutive flip with a scale dispatch.

| Window | Reuse off, flips / FPS | Reuse on, flips / FPS |
| --- | ---: | ---: |
| Berethor attack | 99 / 24.98 | 96 / 24.28 |
| Wraith through fall | 205 / 13.85 | 208 / 14.01 |
| Combined | 304 / 16.20 | 304 / 16.17 |
| Active subsection | 139 / 14.69 | 142 / 15.02 |
| Active after first flip | 138 / 15.62 | 141 / 15.94 |

Combined p95 was 112.75 ms off and 112.14 ms on. Respectively 290 and
294 of 304 flips exceeded 33.33 ms. The first active flip took 623.54 ms
off and 606.90 ms on. The enclosing flush stage accounted for 566.18
and 552.25 ms respectively. The timed scale and alternating calls on that
flip totaled only 1.13 and 2.31 ms. Those calls exclude static object
construction. The source of the remaining first-use cost is open.

Off staged all 279 alternating inputs. On reused 276 of 285 (96.8%),
avoiding 69 MiB of explicit source staging. The previous readback still
has to be checked and the destination copied. Mean dispatch GPU time went
from 25.43 to 16.52 microseconds. Mean elapsed time per alternating call
including staging, submission, wait and readback went from 301.83 to
294.12 microseconds. These calls cost about 0.61 and 0.59 ms per active
flip, respectively. One pair with slightly different workloads provides
no evidence of a material combat FPS gain. Keep the option experimental.

### Accuracy and limits

The two timed captures agree visually on the sampled combatant, target,
camera changes, green Wraith effect and Idrial's arrival. Animation phases
differ, so independent snapshots cannot establish pixel identity. Four
additional muted verification attempts through Idrial, including a later
Attack input, did not exercise the target path. No live pixel result is
claimed from those attempts. Both timed traces contained 0x00011229
draws. The verification traces showed 0x00011E29 and lacked the former
profile. The cause of this variation is unknown.

The [controlled test](../research/d3d12/test_reduction_source.cpp) passed
all 12 cases, including four single-pixel changes that invalidated reuse.
A separate offline D3D12 check compared the two recorded group orders
and vertex counts using generated textures, quad coordinates and colors.
It used independent fresh-upload and reuse instances, compared all four
bytes per output pixel, and checked the retained mirror after each group.

- On schedule, 142 scale groups, 276 matching inputs and nine single-bit
  changes at observed misses. Zero differences in 27,983,872 pixels.
- Off schedule, 139 scale groups and 279 alternating inputs constructed
  to match the prior output for the comparison. Zero differences in
  27,394,048 pixels. Reuse remained disabled during the actual off run.

This tests the reuse mechanism with representative submission patterns.
It does not reproduce the original guest pixel data or verify full-frame
equivalence to the software renderer or Xbox hardware.

## Wraith Thrust first-use stall and pipeline sharing

**Observed in the isolated Windows renderer.** Four bounded muted runs on
a Radeon RX 9070 XT used the same corrected guest objects, controller
replay, private saves, texture reuse on and native file handles. One run
per build issued the depth-writing diffuse draw followed by a 640-source
scale with six vertices and two 256-source groups of 18 vertices each.
Only that pair supports the Wraith comparison. The other pair reached
Idrial without the alternating workload. No driver cache was purged.

The original flip counters omitted compilation inside FogPass and
ScreenReduce constructors. Additional performance-counter timestamps
separated root setup, D3DCompile, CreateComputePipelineState and buffer
creation. On the first qualifying Wraith flip, fog compilation took
478.79 ms, scale 14.32 ms and alternating 14.65 ms. Their compute pipeline
creation took 0.09, 16.64 and 8.85 ms respectively. All three constructors
together took 540.85 ms. Fence waits totaled 13.22 ms with a 1.52 ms
maximum. Resource and synchronization measures overlap the enclosing
flush and must not be added to it.

**Change.** The five FogPass users previously compiled the same HLSL
independently. [FogPass](../research/d3d12/fog_pass.hpp) now prepares
one immutable root signature and compute pipeline per renderer context.
Each role retains separate mutable buffers, tiles and validity history.
The experimental combat option prepares that program and the actual
scale, alternating and feedback instances in the existing first-flip
[warmup](../research/d3d12/forest_warm.hpp). This step supplies no
guest pixels, marks no retained result valid and changes no fences,
readbacks, guest writes or semaphore ordering. The default renderer
selection is unchanged.

| Matched observation | Before | After |
| --- | ---: | ---: |
| Initial warmup | 352 ms | 913 ms |
| Fog compiles through Wraith | 5 / 2,350.50 ms | 1 / 474.18 ms |
| Opening 120 forest flips, mean FPS | 20.49 | 30.79 |
| First Wraith effect flip | 650.43 ms | 96.41 ms |
| Flush stage on that flip | 574.16 ms | 36.23 ms |
| Fence waits on that flip | 13.22 ms | 9.42 ms |
| Berethor attack, flips / FPS | 88 / 23.61 | 90 / 23.43 |
| Wraith through fall, flips / FPS | 200 / 13.40 | 198 / 13.66 |
| Combined combat, flips / FPS | 288 / 15.44 | 288 / 15.71 |
| Combined p95 / worst | 111.68 / 650.43 ms | 111.52 / 125.0 ms |
| Active scale window excluding first flip, FPS | 14.86 | 14.49 |

Use the same camera landmarks and completed-flip convention as the
preceding comparison. The exact Wraith split was flip 2451 before and
2518 after. The attack and fall boundaries were sampled every eight flips.
Berethor attacked and Idrial arrived in both captures. There were 133 and
129 scale groups, respectively. This is a comparison of similar scenes,
not identical frame streams. The additional pair had 517 and 1,196 ms
warmups. A separate 365 ms forest hitch occurred in the additional
optimized run with no shader creation at that point.

**Limits.** The matched retest removed the repeated compilation hitch.
The first optimized Wraith flip still missed budget and 276 of 288 combat
flips exceeded 33.33 ms. Even the opening window had 63 late flips.
The measurements do not demonstrate a steady-state speedup or sustained
30 FPS.

**Checks.** [test_fog_pipeline.cpp](../research/d3d12/test_fog_pipeline.cpp)
checks preparation without submission, stable program identity, disjoint
buffers and four alternating color, depth and stencil cases. The 12
reduction cases also passed. For either test, after generating the shader
include, compile from the project root in an x64 MSVC developer prompt
with the appropriate generated and NV2A include directories. For example,
with the isolated build under build/repro, run the following in PowerShell.

```powershell
$test = 'test_fog_pipeline'
cl /nologo /std:c++17 /EHsc /O2 /Ibuild/repro/gpu /Ibuild/repro/xbox/src/nv2a "research/d3d12/$test.cpp" "/Fobuild/repro/$test.obj" "/Febuild/repro/$test.exe" d3d12.lib dxgi.lib d3dcompiler.lib
if ($LASTEXITCODE -eq 0) { & "build/repro/$test.exe" }
```

Repeat with test_reduction_source. A separate private comparison using
the original and updated bridges exercised four rounds of generated
diffuse depth, scale and two alternating submissions. All 11,927,552
output bytes matched. This checks generated inputs and does not establish
full live-frame or hardware equivalence.

## Combat build and camera cost audit

### Which captures are comparable

The archived [linear-strip timing](../research/d3d12/README.md#wraith-late-frame-profile)
covered the letterboxed turn toward the Wraiths **before combat**. Shots
44–45 averaged 31.58 and 33.49 FPS, with 41/63 and 20/66 late intervals.
The [longer run](../research/d3d12/README.md#extended-muted-tutorial-gate--13i21bzz) did capture battle.
In that run shots 82–89 averaged 57.48 FPS and shots 86–88 averaged
59.17 FPS. The older capture shows a square behind the selection ring.
Its timing data cannot establish equivalent scale and alternating color
passes, camera, visibility or guest cadence. Keep the old numbers as
historical observations.

The older research renderer used a live GPU vertex path, fixed-geometry
packing and a specialized short-strip collector. The current combat path
uses the original CPU vertex interpreter, the fixed-function draw cache,
and D3D12 for eligible batches. The two paths have different geometry,
synchronization and effect coverage. Enabling a single legacy switch
cannot reproduce that renderer.

### Same combat path with different measurement costs

Two isolated muted runs used the warmed fog pipeline, reduction source
reuse, the same gameplay objects and the same controller replay. Berethor
was selected in both. Compare the 640-to-256 scale sequence after its
first flip, then the first contiguous stretch of more than 30,000 guest
draws per flip after that sequence. Check the latter against the Wraith
silhouette with green trees before the cut to Berethor. All ranges use
completed flips with an exclusive upper end. These are scene matches
with different guest timing.

| Capture | Active scale flips | Mean ms / FPS | Camera flips | Mean ms / FPS |
| --- | --- | ---: | --- | ---: |
| Prior warm pipeline | 2519–2647 | 69.03 / 14.49 | 2671–2709 | 108.93 / 9.18 |
| Sampled geometry | 2515–2642 | 71.04 / 14.08 | 2665–2702 | 112.93 / 8.86 |
| Counters only in geometry | 2530–2666 | 64.83 / 15.42 | 2689–2726 | 104.84 / 9.54 |

The control removed batch, triangle and pixel timers plus slow-batch
logging. Flush timers, counters and other diagnostics remained. All 37
heavy camera intervals missed 33.33 ms in both new runs. The control
spent 30.51 ms in flushes, **including** 15.52 ms of fence waits, and
71.73 ms consuming commands and preparing draws outside the flushes.
The sampled run measured 0.00 ms in the software pixel stage in that
cut. Software pixels still cost 4.11 ms during the active scale sequence.

An independent sampler read the renderer's current operation at roughly
0.5 ms intervals. Distribute each flip's elapsed time according to its
samples. Omit flips crossed by sampler gaps over 2 ms from this table
only (flip 2539, a 185.6 ms sampler gap). These estimates include time
descheduled in each zone. Small regions and entry/exit overhead make
them approximate.

| Exclusive sampled category, ms per flip | Active, 126 flips | Camera, 37 flips |
| --- | ---: | ---: |
| Batch setup, material selection and end | 5.20 | 19.70 |
| Index loop, cached vertex handling and other assembly | 4.91 | 12.18 |
| Attribute fetch and first-vertex color | 2.88 | 8.00 |
| Vertex interpreter and fixed position transforms | 7.64 | 4.64 |
| Clipping, projection and clipped fan setup | 1.43 | 5.07 |
| Triangle collection including its stage probes | 8.27 | 17.19 |
| Software pixels | 4.10 | 0.00 |
| Flushes including waits | 26.63 | 32.43 |
| Outside these regions | 8.35 | 13.72 |

During the camera cut the counter build averaged 36,957 guest draws,
36,748 cached fixed-function batches and 36,044 short consecutive
non-inline strips from that subset per flip. This count checks topology,
index order and length up to 32. A packed implementation must also verify
layout, stream bounds, attributes and target aliasing. Nonempty flush
groups averaged 36.73 versus 38.24 during the active effect, while their
recorded vertex counts increased from 79,118 to 321,076. Guest releases
ended 1,065 nonempty groups across the 37 camera flips. Retain those
dependencies.

Within batch setup, `forest_begin` alone sampled at 14.70 ms per camera
flip. The control counted 41,072 texture comparisons with a combined
requested length of 862,748,330 bytes per flip. Unequal comparisons
can exit early. This is neither measured memory bandwidth nor GPU upload
volume. New material copies requested 28,966,846 bytes per flip. During
the active effect there were 13,694 vertex-program calls per flip versus
3,939 during the camera cut.

**Next comparison.** Measure material identity checks separately from
other setup. Validate any reuse against original bytes before trusting it.
The old address-and-size shortcut can miss transient writes. Separately
compare short strips against the scalar collector with exact state,
clipping, depth, packed color and fallback checks. Keep guest publication,
animation and semaphore ordering fixed.

### Isolated combined candidate

[Build instructions](../BUILD.md#isolated-d3d12-combat-candidate).
The pre-existing generated renderer had no combat-effect or fixed cache
hooks. Fresh generation enabled both in one build from the current
sources. The isolated copy of XboxRecomp stayed at
`d6c032e16a0f247ff19e1171ed959229370400f5`. All 17 generated guest C
files matched the earlier generation byte-for-byte before overlays.
A fresh Release build and a repeat with `-SkipAnalysis` passed. MSVC still
reported C4717 for `sub_0017F840`. The two pre-existing playback executable
hashes remained unchanged.

For the muted test, relink a private copy from this candidate's own Release
objects. Use the diagnostic controller overlay on the manual input object
and add completed-flip timestamps, draw counts, scale and ping counters,
and a 160×120 sample every eighth flip to the renderer. No stage probes
or older private objects are required. Use isolated saves. Confirm the
Berethor portrait before replaying Attack and target selection. The
normal candidate executable contains neither replay nor these probes.

| Window | Completed flips [start, end) | FPS | Mean ms | p95 ms | Over 33.33 ms |
| --- | --- | ---: | ---: | ---: | ---: |
| First forest | 1264–1384 | 35.88 | 27.87 | 31.42 | 2/120 |
| Berethor Attack | 2632–2746 | 29.31 | 34.12 | 38.52 | 65/114 |
| Active scale after first flip | 2747–2928 | 20.47 | 48.86 | 54.96 | 181/181 |
| Heavy camera cut | 2954–2995 | 10.96 | 91.27 | 96.90 | 41/41 |
| Wraith through fall | 2746–3008 | 18.58 | 53.81 | 93.12 | 241/262 |
| Attack through fall | 2632–3008 | 20.90 | 47.84 | 92.48 | 306/376 |

The rows overlap. The first effect flip took 79.69 ms. The active sequence
included 182 scale calls and 384 alternating passes. The subsequent heavy
camera cut averaged 36,953 guest draws per flip with zero scale or ping
calls. Two earlier pre-combat windows above 30,000 draws also averaged
over 90 ms per flip. This supports investigating high geometry demand
independently of the screen effect.

The sampled images showed terrain, the leaf transition, Berethor attacking,
Wraith Thrust, Berethor falling and Idrial confronting the Wraith. The
game opened the Idrial movie and logged no unresolved call through the
bounded stop. No output audio device opened in these muted tests. The
capture establishes visible milestones only. The amount of instrumentation,
number of intervals and guest pacing differ between runs. This comparison
cannot attribute the FPS difference to one change, establish pixel parity,
verify physical input or audio, or demonstrate sustained 30 FPS.

## Short strips and pending material reuse

The isolated [combat collector profiles](../BUILD.md#combat-collector-options)
all use the same current D3D12 effects, vblank delivery, fixed cache,
original vertex interpreter and guest semaphore handling.

- **Geometry** adapts the historical short-strip approach to the current
  triangle consumer in [short_strips.h](../research/d3d12/short_strips.h).
  The fast path requires the existing fixed-function and target-alias
  checks, smooth diffuse, one texture stage, and 3–32 consecutive
  non-inline indices with the checked position, UV and color layout.
  The renderer preflights guest spans and transforms before emission.
  It projects fully inside vertices once and skips attributes for unused
  vertices. Only a shared outside bit at the first violated plane can reject
  a triangle early. Crossing triangles go to the current clipper. When a
  flush ends collection, the scalar loop resumes at the first unconsumed
  triangle.
- **Combined** also enables the existing group-local material optimization.
  After matching state, [group_material.h](../research/d3d12/group_material.h)
  uses source address and extent inside a single pending group. Other
  addresses, changed sizes and decoded camera textures retain the ordinary
  byte comparison. Reused snapshots are checked before upload. The reuse
  mask resets for a new group. No GPU completion, release, guest write
  or cross-frame ownership rule changes.
- **Verify** compares each reuse with the source bytes and checks strip
  indices, vertices, packed colors, projection and rejects against the
  original scalar helpers, drawing each triangle at most once. A mismatch
  stops execution. The muted verification replay passed the 20 million
  strip and 16 million material-hit checkpoints through Idrial. Its last
  strip checkpoint covered over 102 million triangle decisions. The
  counters print periodically, so these are lower bounds.
- **Limit.** A write reverted before upload could evade the combined
  pre-upload check. The successful verification applies to the observed
  workload. Keep the geometry-only profile for conservative texture checks.

### Host checks

From an x64 Visual Studio developer PowerShell after preparing the candidate,
run the following with assertions enabled.

~~~powershell
$c = 'build/combat-candidate'
cl /nologo /std:c11 /O2 "/I$c/xbox/src/kernel" research/d3d12/test_short_strips.c "/Fo$c/test_short_strips.obj" "/Fe$c/test_short_strips.exe"
if ($LASTEXITCODE -eq 0) { & "$c/test_short_strips.exe" }
foreach ($verify in 0,1) {
    $flags = @()
    if ($verify) { $flags += '/DTA_COMBAT_VALIDATE=1' }
    cl /nologo /std:c11 /O2 @flags research/d3d12/test_group_material.c "/Fo$c/test_group_material.obj" "/Fe$c/test_group_material.exe"
    if ($LASTEXITCODE -eq 0) { & "$c/test_group_material.exe" }
}
~~~

The strip tests covered every supported length, winding, clip boundaries,
invalid spans and attributes, a late nonfinite input and resuming after
a partial flush. Both material modes detected source changes before
upload. Verification also detected changes on the next reuse.

### Muted combat retest

The replay used the same executable-specific link procedure, private saves
and event-driven controller inputs as the preceding camera audit. The
verification, geometry-only and combined copies all displayed the forest,
Berethor's attack, Wraith Thrust, his fall and Idrial's arrival. Each
opened the Idrial movie and logged zero unresolved calls. Matching visible
landmarks establishes progression. Independent sampled images differed in
pose and effect phase and cannot establish frame-by-frame pixel equality.

Compare completed flips, using 33.33 ms as the 30 FPS budget. The camera
window covers the contiguous run above 30,000 guest draws at the green
Wraith close-up just before Berethor falls. No scale or ping calls occurred
inside this cut in the following runs.

| Profile | First 120 forest FPS | Camera flips [start, end) | Draws/flip | Mean ms | p95 ms | FPS |
| --- | ---: | --- | ---: | ---: | ---: | ---: |
| Prior candidate | 35.88 | 2954–2995 | 36,953 | 91.27 | 96.90 | 10.96 |
| Geometry | 36.17 | 3192–3240 | 36,947 | 76.33 | 80.86 | 13.10 |
| Combined | 35.79 | 3198–3252 | 36,943 | 68.41 | 73.67 | 14.62 |
| Unchanged reference rerun | 47.71 | 3853–3910 | 36,942 | 64.44 | 69.26 | 15.52 |

The unchanged reference varied from 91.27 to 64.44 ms per camera
flip across launches. Its second run beat the standalone combined
result. This variation rules out attributing separate-run differences
to the optimization alone. All 54 combined intervals exceeded budget. The two high-draw cuts
before combat averaged 71.17 and 74.44 ms with both changes, versus 90.17
and 95.22 ms in the prior candidate. The combined forest window had one
late interval. These are individual runs, with different flip counts.

Time combat from the first sample with the Attack camera and banner up
to the first close-up of the fallen Berethor. Sample every eighth eligible flip. The
geometry-only and combined timings both included the visible green attack,
but had zero calls to the measured 640-to-256 scale and alternating passes.
The prior candidate had 182 scale and 384 alternating calls. The strict
verification build exercised both optimizations with 177 scale calls.
Its extra comparisons exclude it from timing comparisons.

| Profile | Combat window | Scale calls | FPS | p95 ms | Late flips |
| --- | --- | ---: | ---: | ---: | ---: |
| Prior candidate | 2632–3008 | 182 | 20.90 | 92.48 | 306/376 |
| Geometry | 2743–3247 | 0 | 28.48 | 76.98 | 246/504 |
| Combined | 2743–3255 | 0 | 29.00 | 68.62 | 274/512 |
| Unchanged reference rerun | 3396–3916 | 0 | 33.44 | 63.89 | 109/520 |

The reference rerun used the original replay binary. The absence of
these calls also occurred without either change. These counters measure
specific GPU handlers. They do not identify the cause of the different
workloads or imply that the effect was absent on screen.

### Within-run timing control

A separate private replay rotated Reference, Geometry and Combined
between completed flips after the existing flush. It stopped if there
were pending batches or active collection at a switch. The ordinary
candidate does not rotate paths. The repeating sequence used all six
permutations in groups of three, ordered RGC, CGR, GCR, RCG, CRG, GRC.
For each window keep only triples fully inside it. Calculate elapsed
time between adjacent flip timestamps and attribute the interval to
the profile active **before** that flip. Count a win only when the
combined interval is shorter than the reference interval in its triple.
This controls for changes between launches. Adjacent frames can still
differ in pose, workload or work carried over from the previous frame.

| Window | Triples | Reference ms | Geometry ms | Combined ms | Combined wins |
| --- | ---: | ---: | ---: | ---: | ---: |
| First forest, 1546–1663 | 39 | 20.98 | 20.00 | 19.78 | 34 |
| Pre-combat cut, 2653–2674 | 7 | 63.60 | 56.78 | 51.93 | 7 |
| Second pre-combat cut, 2833–2866 | 11 | 65.54 | 56.62 | 51.64 | 11 |
| Attack, 3538–3739 | 67 | 20.26 | 18.11 | 17.56 | 65 |
| Scale after first flip, 3742–4000 | 86 | 35.97 | 34.05 | 32.55 | 84 |
| Wraith cut, 4039–4102 | 21 | 64.39 | 56.30 | 48.31 | 21 |
| Attack through fall, 3538–4102 | 188 | 33.43 | 30.53 | 28.50 | 184 |

This replay included 261 scale calls and 566 alternating passes across
all three modes. In the Wraith cut, mean guest draws per flip were 36,919,
36,921 and 36,979 respectively. Geometry saved about 8.1 ms per flip and
reuse a further 8.0 ms. All 21 combined samples in this cut missed budget.
Across the complete combat triples, the reference missed budget on
102/188 flips, geometry on 72/188 and combined on 56/188. The respective
p95 intervals were 63.92, 55.67 and 48.35 ms. The combined subset's mean
corresponds to 35.09 FPS. The actual mixed replay averaged 32.48 FPS
across all 568 intervals from Attack through fall. Neither establishes
sustained 30 FPS or standalone combined throughput with all effects.

The interleaved check reached Idrial. No unresolved calls or material
check failures were logged. The profile switching and replay overlays
stay out of the normal candidate. Both playback executable hashes and
the XboxRecomp pin were unchanged. All tests were muted. Physical
controller input, audio and later encounters were outside this check.

## Wraith camera cut and direct vertex collection

### Where the frame went

A muted, instrumented Combined replay before direct collection spent
47.77 ms per completed guest flip on the Wraith camera cut (4240–4316,
77 intervals, 36,935 guest draws per interval). All 77 exceeded 33.33 ms.
The first dense draw interval after Wraith Thrust was identified using
more than 30,000 draws per flip and checked against the camera images.
The replay reached Idrial. It did not record the preceding scale or
alternating passes, so this profile describes the cut alone.

| Work per cut interval | Mean ms | Measurement |
| --- | ---: | --- |
| Nonempty GPU flushes | 19.80 | Wall clock across 36.94 submissions |
| Short strips and other indexing | 6.34 | CPU stage samples |
| Raster setup, filter and edge preparation | 5.66 | CPU stage samples |
| Batch, fixed state, forest setup and texture accounting | 5.76 | CPU stage samples |
| Vertex interpreter, clip and projection | 2.06 | CPU stage samples |
| GPU vertex collection | 1.21 | CPU stage samples |
| Outside those stages | 6.87 | CPU stage samples |

The flush total **includes** 11.66 ms waiting for fences, 2.44 ms staging
and 2.37 ms unpacking. Waiting includes any host wake-up latency.
These are elapsed times, not GPU timestamps. The sampler estimated
19.90 ms in flushes. Its other rows above are approximate and exclusive.
The 77 intervals had no sample gap over 2 ms. About 170,637 triangles
entered raster setup and 107,022 reached collection per flip. No software
pixel loops ran in this window. The trace motivated removing redundant
setup without changing submission or guest completion order.

### Checked optimization

For eligible short strips in the isolated combat renderer, the ordinary
path must accept a triangle in the **current draw** first. This exercises
surface setup and filter selection. For subsequent fully inside triangles,
the collector checks the snapped bounds, area, depth, reciprocal W, and
capacity before writing the same ordered position, UV and diffuse values.
Mixed clipping, unsupported depth, alternate consumers, comparison passes
and capacity boundaries retain their original handling. No upload, fence,
semaphore, playback, controller or compiler changes were needed.

The host strip tests above now exercise the handoff, odd winding, final
slot, rejected inputs and degenerate triangles. In Verify, the direct
collector predicts the output in temporary storage. Only the original
path emits vertices. The muted replay reached Idrial with no difference
in the count or bytes of predicted vertices through at least 33 million
checks, including 2,702,513 empty triangles at that checkpoint.

### Adjacent frame comparison

A separate muted replay used the same Combined settings, switching only
the direct append between drained flips in a repeating A/B/B/A order.
A uses the prior short-strip collector and B enables direct append.
Only full adjacent pairs inside each interval count. The replay recorded
flip timestamps, draw counts and 160×120 samples every eighth forest
flip. No CPU sampler or vertex comparison ran during timing.

| Window | Pairs | A mean ms | B mean ms | B faster |
| --- | ---: | ---: | ---: | ---: |
| First forest, 1525–1642 | 59 | 19.47 | 19.44 | 27 |
| First dense cut, 2687–2712 | 13 | 48.51 | 46.34 | 9 |
| Second dense cut, 2885–2924 | 20 | 50.77 | 48.65 | 19 |
| Attack to fall, 3629–4282 | 327 | 27.13 | 26.43 | 208 |
| Wraith cut within that attack, 4205–4282 | 39 | 48.19 | 45.30 | 37 |
| Next Wraith shot, 4307–4354 | 24 | 41.78 | 40.36 | 21 |
| Later Wraith shot, 4573–4620 | 24 | 48.18 | 43.94 | 24 |

During the main Wraith cut, the two subsets averaged 36,951 and 36,919
guest draws per flip. The p95 fell from 51.57 to 50.71 ms. Mean throughput
increased from 20.75 to 22.08 FPS, with all 39 intervals on each path
over 33.33 ms. Across Attack to fall, p95 fell from 48.09 to 45.16 ms.
41 reference and 40 optimized intervals missed budget. The attack window
includes the cut. The replay showed Wraith Thrust and Idrial but recorded
no scale or alternating passes. Adjacent flips can differ in content.

### Optimized replay with screen effects

The standalone Combined replay kept input replay, flip timings and sparse
images. It had no collector switching, CPU sampler or verification checks.
It exercised 279 scale and 559 alternating passes. The first scale frame
took 58.06 ms and is included. Intervals below overlap. Late means longer
than 33⅓ ms. FPS measures completed guest flip throughput.

| Window, inclusive flips | FPS | Mean ms | p95 ms | Late |
| --- | ---: | ---: | ---: | ---: |
| First forest, 1532–1651 | 50.76 | 19.70 | 21.78 | 1/120 |
| Attack before scale, 3644–3834 | 48.81 | 20.49 | 23.17 | 2/191 |
| Scale, 3835–4113 | 31.03 | 32.22 | 36.23 | 80/279 |
| Wraith cut, 4152–4232 | 22.08 | 45.29 | 48.62 | 81/81 |
| Wraith through fall, 3835–4235 | 29.33 | 34.09 | 46.06 | 161/401 |
| Attack through fall, 3644–4235 | 33.67 | 29.70 | 45.52 | 163/592 |
| Attack through Idrial's arrival, 3644–4307 | 33.30 | 30.03 | 45.36 | 212/664 |

The 81 cut intervals averaged 36,934 guest draws. The cut remained
below target. The broader sequence averaged over 30 FPS with visible
variation in frame times. The captures showed Berethor's HUD, Attack,
Wraith Thrust, the green forest cut, Berethor on the ground and Idrial
confronting the Wraith. No new visual defect was apparent in those samples.
The separate Verify and optimized replays had different camera timing and
no identical detailed RGB samples. The byte check applies to the affected
vertex stream. Full-frame pixel equivalence is unverified.

All runs were bounded and muted, using the isolated combat tree and
private input replay. No unresolved calls or device failures were logged.
The playback binaries and XboxRecomp revision were unchanged. Audio,
physical input and subsequent encounters were outside this test.
