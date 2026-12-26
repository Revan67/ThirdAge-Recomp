# Native audio candidate — 2026-11-03

## Current validation scope

The December 26 [unified combat replay](GPU_EFFECTS_COMPARISON.md#optimized-replay-with-screen-effects)
and the earlier Eregion chest test ran muted. The [guarded service](../BUILD.md#what-the-script-uses)
handles the relocated load and a bounded set of updates. These runs add
progression evidence only.
The isolated per-voice rate, stereo mix and limiter experiments below
still need combat listening and synchronization checks. The working
playback reference and DSP removal gates remain separate.

## Command-3 contract comparison — 2026-11-28

**GP register synchronization.** The local runtime now takes `d->lock`
for writes to `GPSADDR` and `GPSMAXSGE`, matching the reset and frame paths.
The separate Release gameplay build compiled with SHA256
`F36E978FE2F714B3ACE62D692D6DB0F30FEBCA4778104E7A9BEB9C1F5E79E2AA`.
This serializes each register store individually. The register pair is
still published in two writes, and guest RAM table writes follow their
own synchronization. The existing attach-only observer can read the new
build at its existing path. Its next smoke test should distinguish menu
arrival, relocation at New Game, and GP reset from command completion.
The historical gameplay hash applies to earlier captures only.

**Allocation provenance.** Original `22369D` initializes the allocation
records via `21E481`, whose XBE thunk at `241AB0` is ordinal 166
(`MmAllocateContiguousMemoryEx`). The wrapper supplies low zero and high
FFFFFFFF, so the recomp bridge takes its ordinary `xbox_ContiguousAlloc`
bump-arena branch. This accounts for records 12 and 13 backing the command
and GP SG table. The appended effects pool follows `222E02 -> 21E422` and
thunk `241B14` (ordinal 15, `ExAllocatePoolWithTag`), which goes through
the recyclable `xbox_HeapAlloc` with 16-byte alignment. The two paths need
separate lifetime checks. In the current runtime the contiguous free bridge
calls `xbox_HeapFree`, which does not reclaim bump-arena allocations.
Stale contiguous writeback still requires guarding against GP table and
request replacement. A recyclable heap lease is relevant to pool-backed
effects ranges, while the captured command-3 header, program and resource
inputs end at scratch3577 in the contiguous base mapping.

**Reset and free paths.** Original teardown `21F247` calls `21EBF2`,
which can enter `23B8F` to assert GP reset at `FE83FFFC`. The explicit
reinitialization route through `223C0C` also calls `23B8F` before
rebuilding allocation records through `223917`. `21F247` later calls
`2237A5`, which destroys scratch objects and walks all 16 allocation
records. It frees owned contiguous backing through `21E4D0` and clears
the records. Its scratch-object teardown reaches `222CA7`, which releases
the separately owned pool via `21E469`. `222E02` also frees an older pool
after publishing its replacement. The backing lifetime therefore extends
beyond the per-vector ISR lock. A live service must serialize with these
producers or acquire a lease that teardown and replacement honor. On the
traced paths GP reset is a usable invalidation signal, but a generation
check by itself cannot pin either backing allocation through a later store.

The direct destructor chain `21F39A -> 21F247 -> 2237A5` has no
acquisition of the load caller's `224C1C` critical section in the traced
functions. Caller-held protection through indirect destruction remains
unverified. The runtime's contiguous-free bridge goes through
`xbox_HeapFree`; a pointer into the contiguous arena can remain addressable
after that allocator releases its block. Addressability or a matching SGE
therefore cannot establish ownership. For the first isolated transaction,
model allocation identity independently of the GP generation and SGE,
then exercise release and reuse of the same address between load and
publication. Live integration needs a binding that keeps that identity
valid through the store and covers pool-backed segments separately.

**Guest-thread boundary.** `21E8AC` publishes command 3 and falls through
to the poll at `21E8AE` inside the same lifted function (`21E747`). The
manual function dispatcher has no entry at that instruction boundary.
A synchronous service there would need narrow lift support or a broader
function replacement. `21C751` calls `21C615` before the load and balances
its successful acquisition after return. The retail XBE thunk entries
at `2419E4` and `2419E8` are ordinals 277 and 294, the guest critical
section enter and leave operations on `224C1C`. `21C615` can skip acquisition
depending on guest context. The protected load caller is evidence for a
candidate serialization boundary, with coverage of the `21E948` and
`21E95C` scratch mapping mutations and other reset/free paths still to prove.

**Remap caller audit.** The Ghidra instruction export shows that both
wrappers reach `222D88`, which appends SG entries and updates `FE8020D4`.
The `21E95C` path is called from `223261`. The `21E948` path is called
from `224574` within `224675`, itself called by `223261`. One observed
direct chain to `223261` is `21F56E -> 21F4D2 -> 21EE5B -> 223261`.
The native New Game log identifies `21F56E` as the vector-5 handler.
Another direct chain runs through `21F57A -> 223C0C -> 223756 -> 223261`.
No acquisition of `224C1C` appears on the traced interrupt chain.
Therefore the load caller's critical section alone is insufficient evidence
of exclusion. A candidate needs to account for vector-5 interrupt delivery
and the shared APU lock, with lock order checked before any live binding.
This is static reachability plus observed handler registration, with no
claim that an ISR remap actually raced the captured request.

The targeted `_3` export of the pinned XBE narrows that concern. In
`21F4D2`, status bit 0 gates ISR handling and bit 3 selects `21EE5B`.
That branch writes EP reset at `FE85FFFC` before calling `223261`.
The earlier full export of `222D88` shows that both append wrappers write
at SGE index `total - reserved` before increasing the published limit.
For the captured New Game object (524 total, 512 reserved), that starts
at index 12, beyond the command page and the first four pages holding
the load. This rules out replacement by that append loop for that object
state. It leaves independent GP reset, table republish and teardown paths
as distinct lifetime concerns.

**Host lock order.** `src/main.c` registers `mcpx_apu_irq_pending` as the
vector-5 source. `kernel_device_interrupt_tick` calls that poll first;
the poll releases `d->lock` before `kernel_raise_interrupt` acquires
`g_interrupt_locks[5]` and dispatches the handler. The bridged
`KeSynchronizeExecution` uses the same vector lock while invoking the
guest routine. A synchronous service covering both domains would acquire
the vector lock first, then the APU lock if needed, and avoid calling a
guest routine or any helper that can release the APU lock during the
transaction. This is a candidate lock order, pending review of the other
guest-thread mapping/allocator paths and of synchronization between the
publishing and polling threads. The existing vector lock is private to
`kernel_bridge.c`; reaching it requires an explicit kernel boundary.

**Runtime synchronization audit.** In `vendor/xboxrecomp/src/apu/apu_core.c`,
GP reset and the effects frame enter under `d->lock`. GP scratch base and
limit writes take the main-register path via `mcpx_apu_write`, whose default
branch uses individual atomic stores without `d->lock`. The original guest
also writes SG entries directly in RAM (`222E02`, `222D88`). Taking the
APU lock alone therefore cannot keep the register pair, table entries, and
backing lifetime stable through an owner check and writeback. The existing
scatter-gather helper requires the caller to provide that lifetime. Before
connecting completion, establish a serialized publication boundary with
the guest mapping producer, or bind a request-specific lease that covers
the command and every load segment. A repeated snapshot can detect some
changes but leaves a race between validation and the store.

Both Third Age captures have header `0 4E0 1B98 678 3 0` (hex).
Byte comparison of the historical startup low-scratch snapshot and New Game
artifacts matched the entire header and both payloads. Startup command VA is
804D0810. The relocated request has command VA81708810 in record12, with
VA81708000, PA01708000 and size C000. Identical bytes do not establish
identical session state or allocation lifetime.

Verified guest instruction sequence from the original GP listing. P5C–5E
reads the header at scratch800. P66–82 prepares program loading, then
transfers scratch818–1B97 to encoded destination2971 (P171–650 under the
tested decoding). P84–94 transfers scratch1B98–3577 to X80–6F7.
P96–98 clears local X4, P99–9B submits the reverse descriptor at X18
to write it back to CPU-visible scratch810, and P37 calls P171 after
command service. The offline replay exercised the reverse write on private
memory. The xemu guest was observed at the CPU exit with the word zero.

Mercenaries independently reports 2020 program words and an interpreted
P171–954 range in docs/NATIVE_AUDIO_PLAN.md. Third Age's P7FF ceiling is
the isolated candidate's storage/validation bound. Neither Third Age
capture establishes a platform limit there. Debug and Release passed 5,861
checks each, including word-for-word placement under distinct startup and
New Game owners, session reset, stale generation and wrong-owner rejection,
and no mutation on a synthetic program span ending at P954.

The test verifies staging only. Ordering comes from the original instructions
and the earlier private replay. The smallest missing live operation is an
owner-validated publication of the result of the ordered load to the
current scratch810 word, after the program/resource state is installed in
the state that subsequent effects execution will use. Staging into an
isolated copy does not establish that state for the live consumer. The live
binding, request revalidation and publication remain pending. The working
playback executable retained SHA256
1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09.

## Entry-relative parameter lineage

### Live capture follow-up — November 27, 2026

**xemu reference observation.** The pinned xemu binary (SHA256
7DA537938EA2AC09F894186BA793C9AE51DFF37C95903B0002273B8D363818B7)
ran the original guest for 240 seconds with snapshot storage, private
EEPROM and CPU execution breakpoints. Private result:
`dump/analysis/xemu-usb-1795821841351626200.json`.
At 53.863 seconds the later load reached 21E8AC with command address
833A8810 and the familiar program/resource fields. It reached 21E8B3
at 53.878 seconds with that same command word zero. These are debugger
timestamps; they do not establish uninstrumented latency. The user
confirmed New Game progressed into video, in-engine cinematic and gameplay.
No original DSP instruction PC or GP/EP sample output was captured.

At 60.427 seconds the update-publication site 21E931 had header words
`32 4E0 1C60 84 0 0` (hex). The observation precedes the instruction
that writes command2. Displacement32 and count84 map to XB2..X135,
matching the earlier entry-1 parameter-range derivation. This records
the prepared update, not its later consumption. Duplicate breakpoint
observations in the startup portion must not be counted as distinct
guest publications without execution evidence.

**Human audio observation in this reference run.** The opening video
had audio; the following in-engine cinematic had neither music nor
sound effects; gameplay had sound effects but no music. Thus this run
provides successful progression/completion evidence but incomplete audio
reference behavior. Breakpoint perturbation and emulator limitations
remain possible explanations; no cause is established. The owned emulator
was stopped at the bounded limit.

**Subsequent correction and observation.** The observer additionally required
the derived pool address to be page-aligned. That requirement was absent
from the inspected CPU publication loop. The saved SG entries start at
pool address 02F89060 and advance in 1000-byte increments. Removing the
observer's alignment check retains exact VA-to-PA/SGE equality validation;
it changes no runtime DMA acceptance. A synthetic unaligned-pool fixture
and mismatched-SGE rejection pass.

A second muted run, private prefix
`dump/analysis/effects-pool-1795821590262352900`, captured the request at
40.451 observer seconds. The active scratch object reports 524 total
entries, 512 reserved entries, pool VA 02F89060 and length 5D000. Its
pool-relative page 5 matches SGE 17 at 02F8E060; adding intra-page B20
resolves scratch 11B20 to guest VA 02F8EB80. Repeated pool metadata,
payload, table and command reads agree. The 64 captured bytes are zero,
SHA256 `F5A5FD42D16A20302798EF6ED309979B43003D2320D9F0E8EA9831A92759FB4B`.
The three request artifacts still match the pinned earlier hashes.
This is an observed recomp mapping and payload under the circular model;
it does not establish hardware semantics or actual DSP consumption.
The harness recorded the game as still running immediately before its
deliberate shutdown. Both owned processes were stopped.

The isolated original-instruction inventory now follows all 31 read
descriptors from X1CD through X29F to EOL4000. Each reads 16 words with
control4BD0. Their modeled scratch ranges span multiple ring bases from
C000 through44E20; the single captured span covers only the first
descriptor. Full first-frame processing still requires those other owned
input ranges and validated scratch writeback. The observer alignment
mistake explains the first capture's rejection. It does not explain or
fix the game's pending DSP command.

**OBSERVED / IMPLEMENTATION RESULT.** One user-authorized muted run of the
pinned F5C1D3DC gameplay executable recorded New Game command 3 after
41.882 observer seconds. Header, program and resource hashes match the
earlier capture; metadata and payload double reads agreed. The new object
chain passed its pointer, GP record and pool-extent checks, but the
derived pool page did not match the captured SGE. The observer rejected
the candidate payload read. This does not distinguish stale pool state,
an incorrect lineage/address assumption, or a live mapping mismatch.
The current error record omits the compared addresses, so another
capture needs explicit failure metadata before drawing a causal claim.

Private evidence prefix: `dump/analysis/effects-pool-1795821437707224900`.
The harness detected the capture and terminated its owned game and
observer processes. The user described the window closing as a crash;
the harness termination explains that closure, but it did not record
the game's pre-termination exit status, so an independent coincident
fault cannot be excluded. No crash is established by these logs.

**Original code and historical capture derivation.** `21E8BC` bounds the
selected index against the count in the retained table at object `+0x20`
and returns `table + 8 + index * 0x20`. `21EA4D` uses entry `+8` and
forms the scratch byte offset `entry[2] + 4 * header[1] + 0x17D0618 + offset`
with 32-bit wrap. `222DDA` copies into that scratch range. Flag 1 queues
the range for publication. `21E8E3` encodes the pending scratch byte start
as `(start >> 2) - header[1] - 0x206`, with length in dwords. GP P84–P94
adds the displacement to X:80 and stages the resource transfer.

The historical `natural-command-a-final` low-scratch capture contains the
two retained records at `0x3578` (`0x818 + 4*(0x4E0 + 0x678)`). Their
entry `+8` values are `0xFE830200` and `0xFE8302B8`, yielding scratch bases
`0x1B98` and `0x1C50`, respectively. Those map to X:80 and X:AE in that
capture. Thus **for entry 1**, the four-byte update at `+0x10` sets the
flags at X:B2 (bit 2 set by `21F1C8` and consumed at P1D9–P1DD), and
`+0x118` for `0x108` bytes updates X:F4 through X:135. With no earlier
pending range, these two preparations publish one span covering X:B2
through X:135, including the intervening existing scratch words. The
individual writes and the published range are distinct. The historical
capture establishes the entry layout, while the current New Game capture
confirms matching program and resource bytes. Neither observation records
the runtime index or an actual command-2 publication by `21F168`.

The X:AE node has distinct initialization (P310), parameter update (P319),
and recurring processing (P335). Initialization and update both call P32C
to regenerate the pointer sequence from X:B9. Their later helpers differ
and reach scratch-transfer code.

**Offline comparison.** `tests/audio_resource/test_effect_state.c` enters
P195 with the captured New Game program and resource and explicitly chosen
flags. Debug and Release agree with the instruction-derived expectations
across all 4,096 X words in each of three cases:

- Initial flags 2 reach P51B in 210 instructions. Initialization sets
  bit 0, builds the 14 scratch addresses and 31 pointers, installs
  coefficients, and seeds transition state.
- Initial flags 7 reach P5D8 in 86 instructions. Update clears bit 2,
  rebuilds the 31 pointers, and seeds a different transition state.
- Initial flags 3 reach P335 in seven instructions with X memory unchanged.

Instruction counts include the diagnostic JSR. The update fixture takes
initialized X memory into a fresh interpreter and sets synthetic flags.
Starting the update from raw resource words exhausted the budget in
the descriptor setup path. It is not a valid initialized fixture.

P51B and P5D8 build or adjust descriptors in X memory. Both paths
reach P335 without a peripheral callback. From the two comparison stops
this takes 1,268 and 263 more instructions, respectively, in both builds.
Five steps into the initialized P335 path reach P626, immediately before
the first peripheral write. The seven words at X:1CD match the historical
shadow descriptor `0001D4 004BD0 000010 0002F8 005B20 00C000 005DBF`.
This run stops before submitting it and uses no timing or DMA profile.

**Backing evidence.** Under the existing experimental circular
interpretation, base C000 plus offset 5B20 makes a 64-byte read at
scratch 11B20–11B5F. The saved New Game command-3 snapshot has stable
metadata on double read and nonzero, zero-flags SG entries at both
candidate pages. Its sixteen contiguous allocation records uniquely
cover the literal 5B20 span but do not uniquely cover 11B20. Neither
span's payload was captured. Original CPU 21E747 calls 222E02 with the
resource metadata's requested pool size (5D000 in the historical capture);
222E02 can append pool pages outside those sixteen records. A follow-up
capture must identify the pool's VA and extent from the active scratch
object at offsets +14/+1C and corroborate the relevant SGE before reading
the effective candidate span. Selecting 5B20 merely because its ownership
is easier to resolve would change the interpretation without evidence.

**Capture preparation.** The New Game caller reads the audio interface
from VA 3023D8. Original instruction flow through C3D55, 21D102, 21C751,
21C633 and 21E9B4 resolves the DSP object as
`*(*(interface + 4) + 0x14)` and the scratch object as `*(dsp + 8)`.
`research/observe_dsp_command.py --capture-relocated --capture-effects-pool`
uses that chain, validates the scratch object's GP record and pool extent,
and compares the candidate page against the captured SGE using the pinned
recomp's VA-to-PA rule. It saves the 64 bytes only when pool, table, header
and payload double reads agree. The flag adds a single opt-in read to the
existing attach-only capture and changes no guest state. Synthetic checks
passed for two address domains and eight rejection cases. Live validation
of the object chain and backing remains pending.

## First processing slice (subsequent increment, 2026-11-03)

**IMPLEMENTATION / TEST RESULT:** src/audio_gain_node.h implements the bounded
first loaded effects node P171..193: eight gain destinations,32 samples each,
low24 signed fractional multiplication, overwrite or accumulation in original
sequential order, initialization flag and state-pointer publication. The captured
resource selects inputX6D8, eight repeated destinationsX2D8 and gain3FFED0.
The next node starts atP194 with state baseXAE and is NOT implemented here.

Isolated tests/audio_resource/test_gain.c loads the captured original program
and enters its first node through an explicit diagnostic JSR operand. No
peripheral callbacks, DMA service, counter or frame models are attached. It
stops atP194 before executing the next node. Comparison uses synthetic signed
input samples, flags0..3 and positive/negative gains; every supported X-memory
word matches native state after this block in all four vectors. Both Debug and
Release pass66,897 checks including setup, instruction stepping, whole-X-memory
comparison and invalid-range/unsupported-flag/overflow rejection. This is four
comparison vectors, not66,897 independent audio workloads. Reference interpreter
agreement is implementation evidence, not hardware verification or full numeric
mode coverage. Private game program bytes remain outside Git.

The bounded native profile rejects overflow instead of guessing saturation and
rejects unimplemented flag/count forms without modifying state. General SR
scaling/rounding modes and full graph output remain unsupported. Resource staging
tests still pass31 checks. Playback/gameplay executable hashes remain unchanged.

**Plan1–3 status:** phase1 now has a first actual processing component, not merely
byte retention. Phase2 live service and phase3 New Game/battle validation remain
pending. The original command-3 completion follows the load transfers and
precedes the call to P171. An isolated gain-node result cannot establish a
live load service or sustained effects playback. Next bounded
slice is the XAE node's parameter/state/scratch dependencies; if translating it
native is not economical, revisit a narrow interpreter processing component
rather than reintroducing whole-hardware fidelity as a goal. No live launch,
listening, ACK change, gate bypass or profile expansion in this increment.

User authorized trace, boundary choice and isolated candidate development.
Status: resource-state component implemented/tested; NOT a runnable gameplay
candidate, guest completion service or native effects engine. Working playback
and existing ACK/passthrough remain unchanged; no live mode added.

## Trace and boundary choice

Exporter callsite leads connect gameC3D40 through21D102 ->21C751 ->21C633
->21E9B4 ->21E747. Original XBE instruction cross-check confirmsC3D65 pushes
35D0, C3D6A pushes resource277A08, andC3D81 calls21D102. Input identity is the
retail hash pinned in AUDIO_SERVICE_DECISION.md. Decompiler signatures/callgraph
are navigation only; this does not establish every caller or runtime frequency.

Parameter route: exported21F168 reads a resource span via21EAF6, invokes21CFE1,
prepares two21EA4D updates, then calls21E8E3. Original21F1D2..1E5 passes
flag1/size4/destination-offset10 to the first update;21F1ED..202 passes
flag1/size108 to the second.21F20A..20E submits with two zero arguments.
Exported21CFE1 leads into222905 for parameter conversion; its formulas and
loaded DSP processing still require instruction/dataflow validation. The
exported21EAF6 reads CPU-visible resource memory; it is not a DSP sample read.

**Choice for the isolated slice:** native owned resource state below the
load/update contract, retaining guest callers and proven VP/output. This avoids
changing caller ABI/error behavior before it is recovered. No live interception
is selected yet. The native-effects path remains conditional on implementing
the actual processing; program-byte retention alone cannot satisfy command3.

## Implemented / implementation-test result

src/audio_resource_model.h stages the original captured program words at171 and
resource words at80+header[0], using padded low24-bit decoding. Command2 applies
bounded updates without erasing other state. Host session identity is an explicit
monotonic generation plus owner; new sessions clear private state and stale
requests cannot mutate it. Validation precedes all mutation. Unsupported command,
reserved-field and unbound-update forms return diagnostic errors, not success.
The result is deliberately STAGED, never completion. No guest pointer/ACK,
thread, device, timing, firmware execution or host audio is bound.

This is a bounded candidate profile, not universal command support: command3
requires displacement0 and program extent within171..7FF; updates require a
loaded matching program length; resource data must fit supported X-memory.
Unrepresented fields/forms remain unsupported. Host generation reset is a
lifetime safeguard, not a hardware-reset model. Caller serialization and
nonaliasing immutable source spans are required; live ownership/leases, work
queue ordering and guest error propagation have not been implemented.

tests/audio_resource builds separately in build/tests/audio_resource with two
jobs. Debug and Release each pass31 synthetic checks. Release also reads the
existing private New Game header/program/resource capture and passes2,945 checks,
including every staged word. This neither runs the DSP worker nor executes
original code or proves audible effects. No new game/capture/GPU test launched.

Preserved executable hashes checked unchanged:
playback1D263A842E73346A8C01E6135DA545D098039E3FB9CE69EAB46904F163D94D09;
gameplayF5C1D3DC52E1305B3D2B81C80E736896665CDBA2ED71214220248AE862C2A5C2.

## Remaining gate / next work

Trace222905 parameter outputs and their loaded-program consumers; recover actual
effect operations/routing and required results. Implement/test a finite effect
slice or revisit interpreter use if opaque. Then bind an explicit opt-in live
candidate, errors, serialization, ownership and completion-after-work. Existing
DSP-lane NO-GOs are not expanded, and native-lane validation is not waived.

User steps1–2 have an initial trace/boundary disposition. Step3 has only its
isolated resource component, not a game candidate or validation pass. Muted
startup/New Game/opening-battle testing is deferred until the missing processing
and integration are ready and user availability is confirmed. No listening test,
gate removal, commit or push. Do not advertise this increment as unblocking play.

## Matched New Game follow-up

The muted pinned-runtime capture in the transition notes observed command 3 at
relocated VA `0x81708810` and matched the earlier watchdog signature. The
startup compatibility handler still targets `0x804D0810`. The production
runtime has no caller for `ta_audio_stage_gp_load`. Its owner and generation
checks compare values supplied by the caller. Its scatter/gather reads assume
that the caller keeps the mapping stable. Neither the fixture writeback nor an
external observer supplies that guarantee in the live runtime.

Release rerun with the private New Game captures passed 5,920 staging and
ordering checks covering both owners. The original-code offline effects test
with captured pool and xemu command 2 also passed, servicing 135 descriptors
across three frames on the reported replay. These results cover private copies.
The preserved playback SHA-256 still matches the documented reference.

Next implementation boundary is a bounded host-side owner token tied to
allocation and GP table lifetime. Invalidate it on reset, remap and reuse,
and validate the request and all source mappings under serialization before
accepting a staged result. Exercise that boundary without guest writeback
first. The existing page-lock import is a stub and cannot act as a lease.
Keep capture files local and require an implemented effects/completion path
before publishing success into guest memory.

The isolated contiguous-scratch staging helper now validates the request against
an active binding containing separate table and scratch allocation IDs. It
checks each accessed descriptor against the bound page and rejects replacement
of a middle page before staged state changes. Release passed 5,930 checks with
the captured payload for both owners, including reuse of the same address under
a different allocation ID. This helper assumes serialized access and a caller
that holds the allocations alive. The live runtime does not yet supply either.

The fixture now uses the observed `0x1060` table allocation and `0xC000`
contiguous scratch extent. Its synthetic inclusive table limit is 523, derived
from capacity, not a captured register value. Release still passes all 5,930
checks. The original `222D64` sequence publishes GP scratch address and limit
in separate stores after filling entries. The command-3 publication at
`21E8AC` is a later boundary where the request can be correlated with both
allocation records. For live evidence, observe that point on the publishing
thread and capture both allocation identities and all load descriptors before
attempting an asynchronous lease or any completion. Appended effects pages
have a different owner and stay outside this contiguous-load fixture.

The isolated binding now matches the observer in requiring a zero second
descriptor word for this captured profile. Release passed 5,942 checks with
the captured payload. Added cases reject table allocation reuse, an invalidated
generation, a shortened table, and a nonzero second word on the last required
page without changing staged state or either command slot.

The opt-in publishing-thread probe recorded both command-3 publications.
Startup slot was 804D0810 with table 804DC000. The relocated slot was
81708810 with table 81714000. Each publication used its own 0xC000 scratch
allocation and a 0x1060 table, with the first four descriptors mapping
consecutive scratch pages and zero second words. These are observations at
publication and do not provide a lifetime lease or a completion result.

The muted publishing-thread shadow run accepted the relocated command-3
snapshot at 81708810 and staged 1,248 program words and 1,656 resource words
in private host state. The probe compared two reads of the bounded sources
and checked the four descriptors and allocation records around the capture.
The launcher stopped the process after the staging result. No guest completion
was published, no DSP effects executed in this probe, and equal reads do not
establish a lease. The next useful check is whether the existing offline
effects replay accepts the publishing-time bytes without substituted inputs.

## Captured-input comparison

Seven stored relocated command-3 captures have byte-identical headers,
programs and resources within each artifact type. The two stored full
effects-pool captures also match byte for byte. The publication-time shadow
run logged counts and equality between two in-process reads. It did not retain
payload bytes or digests, so the seven-way comparison does not include it.

The existing Release effects replay passed using program, resource and full
pool from one captured relocated request, without an external command-2 file.
In the initial unmodified-pool case the replay serviced 45 descriptors per
frame for three frames and changed zero pool bytes. The marked-sample and
synthetic update cases are separate runs within the same harness. The harness
preloads P and X, selects a diagnostic entry and supplies flags, so this pass
does not exercise the command-3 boot-to-writeback path.

The separate original GP command shadow establishes local X4 clear and reverse
writeback to private scratch before the effects call. A live replacement still
needs to install runnable state and publish the result to the current owner.
Sustained effects processing remains a separate runtime requirement. The next
trace can retrieve the bytes with the existing read-only relocated capture
mode. A byte-exact comparison at publication itself needs the probe to record
digests and is deferred pending approval to code.

## Investigation backlog and command return contract

The existing startup shadow manifest identifies the scratch capture as a
window relative to scratch offset zero. Reading its six dwords at offset
0x800 and the same offset in the corresponding private low-after image
shows:
  before: 00000000 000004E0 00001B98 00000678 00000003 00000000
  after:  00000000 000004E0 00001B98 00000678 00000000 00000000
This compares the actual replay artifacts. The original reverse DMA writes
six words, with only the command word changed in this sample. In original
CPU control flow the wait at 21E8AE polls only the command word. After it
clears, 21E8B3 returns zero. Caller 21E9B4 checks the sign before optionally
returning object+20 and copying six shared dwords from its CPU-side source.
This supports treating command clear as the final publication of an installed
load, while preserving the six-word transfer semantics if the original DMA
lane is used. The observed lane is startup shadow, not relocated live execution.

Open investigation queue, ordered by the New Game blocker:

1. Correlate raw relocated command-3 bytes with publication. Seven retained
   relocated captures match. The latest exact publication shadow proves
   consistent reads and staged counts only. A publication probe digest needs
   a code change. Existing attach-only captures can corroborate pending bytes
   during a user-driven run without edits.
2. Verify a joined offline command-to-effects path. Existing startup replay
   performs original private writeback. The separate relocated effects harness
   begins with preloaded P/X and a diagnostic entry. Connecting those evidence
   lanes without substituting state requires an offline harness change.
3. Establish lifetime and serialization for the live installation plus final
   publication. Audit now covers independent record teardown, thread-local
   IRQL, vector delivery and the runtime arena. Live enforcement remains open.
4. Verify post-load command 2, sustained effects, FIFO or native output and
   audio/video timing using matched gameplay milestones. The current fallback
   is the playback reference. Full hardware fidelity remains a separate lane.

### Post-load update replay comparison

The retained xemu trace records three command-2 publisher hits, with two
distinct payload hashes. The later relocated hit at 64.748 s matches the
first startup payload (a5402666 prefix); a second startup hit has distinct
bytes (33e505c7 prefix). At all three hits the prepared header specifies the
same source 1C60, displacement 32 and count 84. The source begins C8 bytes
into the resource loaded by command 3. The relocated update differs from
the corresponding original load bytes in 56 of 132 padded words. Replaying
the load's initial parameters would therefore discard a real update.

Both distinct payloads were extracted from the existing trace event JSON,
verified against their event digests, and supplied separately to the existing
Release audio_effect_state_test with the same captured command-3 inputs and
pool. Both replays reached P319 in frame two and consumed the update flag.
The reported final pool checksums matched between the two inputs on both
the captured-pool and marked-sample runs. This test stimulus therefore cannot
distinguish their effects on final pool bytes. It inserts the parameters into
private X memory and does not test original command transport or live output.
A later differential test needs an input that excites the affected parameter
paths and observations beyond only the final pool checksum.

### Joined original replay feasibility

Compared SHA-256 of scratch windows 800..817, 818..1B97 and 1B98..3577 in
the retained startup shadow with the separate relocated full-pool capture.
All three match byte-for-byte. The startup replay therefore demonstrated
original command-handler processing for identical load bytes in its private
mapping. It did not use the relocated owner. Comparing two retained startup
GP PRAM artifacts found identical words at P:000..1FF and 1,367 differences
above that range. Do not substitute the entire GP image across captures.

The existing worker pins 16 KiB low scratch and 12 KiB of ring data. Its probe
constructs a synthetic sparse SG table for 0000..3FFF plus 8000..AFFF, and its
startup trace stops on descriptor 1CD/control 4BD0 at P:64E. The modeled first
effects input is at pool base C000 plus offset 5B20. This address is beyond
both retained windows accepted by the worker. The existing relocated pool
artifact is large enough as data, but cannot be passed to this worker as its
ring input. A joined replay needs an explicit binding for the separate pool,
an approved effects transport and clearly labeled provenance for each source.
Do not pad, truncate or relabel a capture to bypass its input contract.

### Nonzero input distinguishes the captured updates

Reran the existing Release audio_effect_state_test with the same captured
program and resource, and each digest-verified command-2 payload extracted
from the xemu event JSON. For the pool only, used a synthetic 0x5D000-byte
format-2 stimulus. For each word index i, byte zero is zero and bytes 1..3
hold the little-endian low 24 bits of ((257*i + 71) mod 16381) - 8190.
Pool SHA-256 is 6D334A1345F29C9137F0C50D84FCABC8169BC9EB937E67B61517F73322CF4932.

Both runs exited zero. Before using their captured updates, the matching
control cases produced the same final pool checksums. With the update,
the 33e505c7 variant ended at B978C87C and the a5402666 variant at 38E22E79.
The respective marked-sample cases ended at 689EA9FC and 7307A0F9.
Thus the two captured parameter states produce different pool results
under this deterministic stimulus. The zero-pool result is retained as
a separate stimulus. The test still inserts parameters directly into
private X memory after frame one and measures pool bytes, not FIFO PCM
or live transport. The temporary inputs were removed after the runs.

A one-word substitution sweep with the same stimulus isolated the
difference between the two captured updates. The 132-word updates differ
from each other in 41 padded words. Starting from a5402666, replacing one
word at a time with its 33e505c7 counterpart completed successfully in all
41 trials. Thirty-six substitutions individually changed both final pool
checksums relative to a5402666. The sensitive X addresses were FA..101,
107..110, and 11C/11D, 11F/120, 122/123, 125/126, 128/129, 12B/12C,
12E/12F, 131/132, 134/135 (hex). For example, replacing X:FA changed
the unmarked pool checksum from 38E22E79 to 956AC3EE. The remaining
five differences could still matter under other input or in combination.
The hybrid parameter vectors are synthetic and do not appear in the game
capture. This provides regression targets for an implementation, but
does not establish parameter names or audible behavior.

A combined substitution checks whether the five individually quiet words
interact under the same input. Those words are X:106, X:115, X:116, X:119
and X:11A. On the a5402666 baseline, changing all five together preserved
both observed checksums (38E22E79 / 7307A0F9). Changing the other 36 together
produced B978C87C / 689EA9FC, matching the full 33e505c7 variant in this
three-frame replay. These are checksum observations for the fixed stimulus,
with no claim that the five words are unused or safe to discard in general.

For the one-word X:FA regression, the analysis composite's packed 24-bit
words at P:5D8..616 match the corresponding captured load-program words
after removing the source padding. With R5=AE, the command-2 effects path
P319 -> P5D8 sets R2 to R5+4C (FA). P603 reads X:(R2)+ before calling
P60A. On the first iteration R0=16B and R1=228. P60A reads the source offset
at X:16F, subtracts the parameter, aligns with mask FFFFF0, adds the ring
length as needed for a negative result, and P615 writes the resolved offset
to X:22C. This is a statically derived instruction-level checkpoint for the
sensitive parameter, independent of the final-pool checksum. A future
dynamic trace should corroborate the actual first-iteration offsets on both
payloads. The static decode alone does not establish a named acoustic effect.

## Joined offline replay

The Release audio_joined_test starts one GP interpreter from the retained
startup PRAM. Its private scatter/gather table binds relocated New Game
header, program and resource bytes, startup ring bytes and a relocated
effects pool at distinct physical ranges. The historical VP frame is
cross-session input. No coherence across these artifacts is asserted.
It uses the previously approved offline counter, halt, single-frame,
DMA timeline and exact control profiles with the separately tested
effects transport. No new peripheral semantics are enabled.

The test checks the original command DMA order (nodes 6, 12, C, 18 in
hex), the private six-word header writeback, and every installed
program/resource word at P:171. The same interpreter reaches P:650
after 45 effects descriptors and 22,075 instructions with either of
the two retained VP inputs. The opt-in replay uses one frame event.
Repeated frame delivery, command-2 transport in the same VM, live
completion, and audio output are separate pending tests.

To reproduce locally with the existing private captures:

    $a = 'dump/analysis/dsp-research/captures/natural-command-a-final'
    $b = 'dump/analysis/gp-full-pool-1795916140235455300.mapping.jsonl'
    & build/tests/audio_resource/Release/audio_joined_test.exe "$a/pram.bin" "$b.header.bin" "$b.program.bin" "$b.resource.bin" "$a/rings.bin" "$b.effects-pool.bin" dump/analysis/vp-live-frame-a-20261012.bin

Release resource staging also passed 5,942 checks. The preserved
playback executable SHA-256 still matches the documented checkpoint.

The joined replay now continues past the first effects return. Both VP
captures reach the already identified post-frame descriptor X:1E at
P:12B: 00401E 0049E2 000280 001560 00B000 000000 00B000. The approved
profiles reject it before a second frame event, with the private
command-3 slot still clear. The test treats this specific rejection
as the expected boundary and fails on other stops. This connects the
earlier static GP-to-EP candidate to executed control flow after a
complete private effects frame. The joined fixture also has no B000
backing, so both descriptor semantics and backing remain required to
continue this lane. This observation does not lift the existing 49E2
NO-GO or establish a live dependency of the CPU command-3 return.

The opt-in GP shadow build captured 11,640 bytes at the relocated
publication after matching payload, table and record reads. Splitting
the file at offsets 0, 18 and 1398 (hex) yields the header, program and
resource. Each SHA-256 matches the previously stored relocated capture.
The joined offline test run with those newly captured slices again
verified private writeback and 45 effects DMAs, stopping at the same
unsupported 49E2 descriptor. It still used the older PRAM/ring/pool/VP
inputs. The muted live process was deliberately stopped after capture.
No guest completion was written and no allocation lease was established.

The offline prepare/install candidate now retains the load binding and
decoded image, then re-stages through the active table at installation.
It rejects changed generations, reused allocations, malformed descriptors,
changed decoded payload, and already installed generations. The tests
exercise both captured owners and confirm that these operations leave
both guest command slots unchanged. Release passed 5,964 checks.
Caller-held backing lifetime and serialization are still prerequisites.
The installed image is private host data and has no live effects consumer
or guest completion path.

The Release effects regression now obtains its P/X image from the
owner-validated prepare/install path before entering the original
effects code. It checks that installation leaves the private header
intact. The captured-update replay still consumes the update at P:319
and services 135 descriptors in three diagnostic frames. The nonzero
baseline and X:FA-only substitution retain checksums 38E22E79 and
956AC3EE. This connects the private installed resource image to a
working offline consumer. The harness still seeds the diagnostic
entry and supplies command 2 directly to X memory. Live lifetime
enforcement and guest completion are pending.

The opt-in paired capture extends the device-lock read with the relocated
GP PRAM and SG entries 8..10, cross-checked against record 14 before
writing the private file. The layout is 0x2D78 publication bytes,
0x2000 PRAM bytes, then 0x3000 ring bytes; the joined runner accepts
this directly with separate pool and VP inputs. The Release runner
passed using a file assembled from the existing mixed fixtures. The
paired diagnostic build compiled and its temporary overlays were
removed. A live paired capture still needs a New Game press. Even
with the paired capture, effects pool and VP inputs retain separate
provenance. No playback build or guest completion changes.

The first live paired capture (private gp-paired-1796342491626872700)
passed the same-view and same-bytes checks at 81708810 and wrote all
0x7D78 bytes. Compared each span byte for byte: the header, program and
resource match the retained relocated request; all 8,192 PRAM bytes and
12,288 ring bytes match the older startup shadow. The joined replay used
this live bundle with the retained pool and each historical VP input.
Both runs verified private command writeback and reached P:650 after
45 effects DMAs, at 22,075 instructions, before the expected 49E2 stop.
The launcher stopped the muted game after capture. This resolves the
PRAM/rings provenance gap for this replay; pool and VP data are still
separate, and live command completion was not exercised.

In the next muted run, the paired publication probe and attach-only
observer sampled the same relocated New Game request in one process.
The observer validated every effects-pool SGE and obtained stable
metadata, payload and pool reads. The 380,928-byte pool and 32,120-byte
publication bundle match their respective prior captures. A bounded
joined replay with that same-run bundle and pool passed for both
historical VP inputs, reaching 45 effects DMAs before the known 49E2
boundary. The pool sample is later than publication and not atomic
with it. The VP input is still cross-session. Both owned processes
stopped and no guest completion was published.

The muted guarded install accepted the relocated request at epoch 18.
While holding the device lock and guest-writer reservation it checked
both allocation records, the four descriptors and the prepared bytes,
then copied the prepared resource image into diagnostic APU-owned host
storage. The APU frame loop subsequently observed P:171=65F400 and
X:80=00C000 at the same epoch. That loop drops its private image after a
device epoch mismatch; guest-only changes after release are not covered
by that check. This test did not execute the installed image, publish
guest completion, or change audio output. The owned test stopped after
the frame observation and source overlays were restored.

An opt-in APU-frame probe consumed the guarded private image and ran the
original effects initialization instructions to P:51B. It used the
installed P/X image, including the captured X:B2 flags, and the resident
bootstrap JSR opcode with diagnostic entry P:195. The muted test
observed 210 instructions, flags 3, coefficient X:161=424778, and cursor
X:D8=00C000, matching the selected offline checkpoints. No peripheral
handlers were attached and the private VM was destroyed at the selected
stop. The owned game stopped after the result. This exercises execution
from the live-derived image, not continued live GP frames, DMA servicing,
audio output, or guest completion.

### Guarded New Game effects frame — December 3, 2026

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Muted diagnostic run
`gp-effect-frame-1796344996284034200` recorded port 0 A input, relocated
slot 81708810, and successful guarded private installation at epoch 18.
The private VM initialized at P:51B in 210 instructions, then reached
P:650 after 45 descriptors using the retained 380,928-byte captured pool.
The resulting FNV-1a checksum was AEDADDC5. The owned process stopped at
the success marker. The pool was copied from a previous run and the VM
used a diagnostic entry. The probe did not publish guest completion.

**VERIFIED / IMPLEMENTATION / TEST RESULT:** Re-running the joined Release
test on the retained paired New Game capture, its pool and historical VP
frame A reproduced the original command-3 transfers (nodes 6, 12, C and
18), including the private header writeback, before entry at P:171.
That same VM reached P:650 after 45 effects descriptors and 22,075 total
instructions, then rejected the unsupported 49E2 descriptor at P:12B.
The replay establishes that the command-3 writeback precedes the effects
frame and the 49E2 boundary in this execution.

The first live completion candidate therefore needs the original command
handler and its reverse DMA writeback, rather than using the effects-frame
marker as a completion signal. It must retain the installed P/X state and
revalidate the epoch, owner, request bytes and writeback destination at the
publication boundary. Test stale-owner and reset rejection in private
backing before any CPU-visible publication. Live playback and cinematic
entry remain open.

**VERIFIED / IMPLEMENTATION / TEST RESULT:** `audio_joined_test
<paired-capture> --command-only` executes the original New Game command
through P:171 in 12,988 instructions and one modeled frame event. The
resolver exposes only the SG table and command scratch. The measured
scratch read extent is [0800,3578) and the write extent is [0800,0818),
both relative to scratch. The write rewrites the six-word header.
A private Release run reproduced these results without ring or effects
backing and without historical voice samples. The experimental counter,
halt/frame and descriptor timeline profiles remain in use.

The same Release fixture injects a reset, owner relocation, recycled
scratch allocation, changed header, changed raw payload or remapped
destination at the completion boundary. Each fault rejects the DMA
and preserves the current request bytes. A raw-payload variant changes
a byte dropped by the 24-bit decoder. These are private replay tests.
Publishing a live completion still requires a matching active request
and destination under the runtime's device lock and writer reservation.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** In muted run
`gp-command-compact-1796350372070432100`, port 0 A input reached the
relocated request at 81708810. The device-lock capture matched the
observed request bytes at epoch 18 and wrote a 0x4D78-byte file with
the publication and GP PRAM. Guarded private installation accepted
the same epoch. The launcher stopped the owned process after capture.
The command-only Release replay of the fresh compact file reproduced
P:171 in 12,988 instructions and the same read/write extents. No older
ring, pool or voice file was used. The original DSP completion was
verified in private backing; no result was published to the live game.

**OBSERVED / IMPLEMENTATION / TEST RESULT:** Muted opt-in run
`gp-command-publish-1796354062112110800` executed the original GP command
handler from this process's guarded New Game capture. At P:171 it retained
the interpreter and, under the device lock and writer reservation, published
the validated DSP-produced command word to the original pending slot
81708810 using compare-exchange. The guest's original poll remained in place.
The subsequent legacy shadow install rejected the now-changed request, as
expected after publication. The retained interpreter was observed at P:171
in epoch 18. Subsequent opens included e98c02.scx, e98c02.sas and
Movies/attrl/attrloop.vid. These paths establish progress beyond the command-3
wait but do not identify the Gandalf cinematic or verify movie playback.
The launcher stopped the owned process after its bounded observation.
The startup compatibility ACK and playback baseline remain in place.
THIRDAGE_GP_COMMAND_PUBLISH=1 is an experimental mute-only option.

**VERIFIED / IMPLEMENTATION / TEST RESULT:** The stable native command-2
capture from Eregion had the same header as the relocated xemu reference.
Its 528-byte payload differed in 14 raw bytes across six decoded DSP
words. Replaying both through the same effects harness, with matching
program, resource, pool and synthetic sample, reached P:319, consumed the
update flag, and serviced 135 descriptors in three private frames.
With the captured zero pool both checksum results were AEDADDC5. With the
marked sample the native result was C3961685 and xemu was 1ED7FF45.
This shows the native update is observably different under the marked
stimulus. The effects harness seeds X memory directly. It does not run
the original command-2 transport, publish completion, or test live sound.

### Audible tutorial diagnostic — supersedes mute-only publication

The user retired the mute prerequisite. The explicit GP publication flag
and normal execution, identity, memory, epoch and atomic write checks
remain. D3D12 build_live.py links a private APU object to account for
the old embedded check in the cached gameplay source. run_clock.py
defaults to muted. --unmuted removes only the process output mute.

Old audible runs 8tlp1kcv and wg3zf36k stopped after New Game with
81708810 executed=1 matched=1 published=0. Muted 6kvynat0 and revised
audible 6ucn4w7g published successfully. The audible run completed all
three updates and reached exploration. Existing playback fallback remains.

Listener report: clean through New Game. After Gandalf, messy or seemingly
random sounds until Berethor attacked. Rushing sound also during combat,
possibly river ambience. The listener described the rushing sound as
initially normal in level, then gradually getting louder. Track active
voice counts, per-voice gain and mix levels from onset through combat
to distinguish a rising source level from overlapping sounds. Dialogue and effects audible, Idrial
intro and subsequent audio sounded fine. Source and mix unverified.
Windows session peak reached 0.99997 in forest and battle samples. This
alone cannot identify clipping or the dominant voice. Compare active
voices, peak and gain before and after Attack before changing levels.

### Eregion voice levels and DirectSound calls

Two unmuted diagnostic runs with separate saves. No output-volume edits.
Use the D3D12 lean + bounds build with --forest-ee --ee-materials and
--voice-levels. Add --sound-calls at build time for guest entry/FE and
pre-filter data. run_clock.py --unmuted plus --voice-levels alone keeps
the full opening movie (attack pulses 2 and 3). Use --sound-calls alone
at launch for the movie skip and attack pulses 3 and 4. Record shot IDs
from each run, as elapsed times differ. Both runs reached Idrial.
See research/d3d12/voice_levels.py and voice_report.py. Raw captures stay
ignored. One 32-sample frame in eight, timestamps in host QPC. Treated
the last incomplete write as unavailable. No unbroken PCM claim.

**Observed** glmqr_l8 full narration. Listener placed water onset near
shot 167, reported pulsing before battle, intermittent sounds during
Berethor's idle movement and loud water and scream near Idrial.
nge1eqwu skipped narration and reproduced the rise. In [26,97) the
latter captured 720859 entries at 119 of 337 instrumented translated
DSOUND sites and 140229 FE methods (26 distinct). Original XBE DSOUND
range [21C3E0,22546C). 736 entries lack a usable return word. These are
entry and method counts, not complete stacks or every internal game
audio producer. Game return C1040 follows the call to 21D17D. The
FE voice-on store FE820124 is inside 221422, following the 220357 helper.

**Derived** from nge1eqwu, linear RMS before final clamp. [28,32) to
[38,40) active count 8 to 12, pair 68/69 RMS 0.1067 to 0.3646 (+10.7 dB),
other voices 0.0244 to 0.0925, entire mix 0.1099 to 0.3753.
No 360/364/368 volume writes, restarts or base changes on this pair
in [28,40). 4512 sampled blocks per voice matched pre/post filtering.
Voices 64–67 were silent. The ramp is already present after resampling,
before filters and VP gain. Same result direction with full narration
[162,166) to [172,174), pair 0.1058 to 0.3689.

**Implementation** fallback adds the same mono sample via primary gain
0.500 and same-side secondary 0.423 (bins 0/4 or 1/5), about +5.3 dB
relative to primary alone. Fixed reinforcement does not explain the ramp.
Reconstructed summed mono routes reproduce sampled output within 0.000001
in checked windows. Offline bins 0/1 only still rose 0.0597 to 0.1982.
This is a diagnostic comparison only. Dropping sends could silence effects.

**Other events** [51,57) voices 79/81 shared base 67638 and 40256
sample loop (~0.839 s). Identical sampled waveform offset by 1280 samples
versus 768 in the full movie trial. A pulse candidate. [61,84) 37 starts
on 79/81 with 14 distinct base values, plus six starts on 83. No proof
of incorrect triggering or animation causality. Near defeat [89,90)
peak 2.075 with 3.97% of sampled channel values beyond unity. Near
Idrial [94,95) 70/71 dominated (0.4232 of 0.4324 RMS, residual 0.0940),
peak 1.195 versus primary-only 0.541. Slot assignments change between
runs. No isolated asset identification or retail loudness reference.
Next compare the decoded rotating buffers with the original stream and
attribute game-side play requests before changing routing or gain.

### Offline source and pitch checks — nge1eqwu

Correction to the earlier term "after resampling": the captured pre-filter
signal is after voice_resample, which in this diagnostic fetches exactly
the requested number of samples and explicitly ignores rate. No rate
conversion occurred. No playback edit or live run for this follow-up.

Use python -B research/d3d12/voice_archive.py CAPTURE ARCHIVE A:B:VOICE
with one or more native shot intervals. It compares all 32 PCM values in
each sampled second half of a mono block using a separate Python
implementation of the current decoder math. An exact match establishes
archive correspondence, not a unique offset, a hardware decoder reference
or an asset name. Full captures remain private.

Archive under Data/Game | Shots | Slots | Exact 32-sample matches per slot
---|---|---|---:
e01c/e01c01.sas | 28–40 | 68,69,72,73 | 4512/4512
e01c/e01c01.sas | 65–82 | 68,69 | 6381/6381
e01c/e01c01.sas | 94–95 | 70,71 | 380/380
globscen.scx | 51–57 | 79,81 | 2256/2256
e01c/e01c01.scx | 61–84 | 78,80 | 8628/8628

Eight samples of 32 values per global loop needed 64-byte ONOS/TADS
headers excluded at block splits. Both loop slots use the same archive
data. The forest 68/69 sequence advanced by 144 bytes 4491 times and
33208 bytes 20 times on each channel, with no backward jumps. The rise
is in the archived signal at the sampled points, independently of the
fallback mixer's additional gain. This does not establish retail balance.

voice_report.py CAPTURE A B VOICE ... correlates FE 037C pitch writes,
0308 envelope pitch scale and sampled cursors. Zero pitch scale observed.
For constant signed high-word p, source Hz = 48000 * 2^(p/4096)
under the existing VP formula. Every measured step below was 256
source samples per 256 output samples. No change to DSP or audio output.

Shots | Slots | p | Requested Hz | Observed Hz
---|---|---:|---:|---:
28–40 | 68,69 | 0 | 48000 | 48000
28–40 | 72,73 | -4096 | 24000 | 48000
51–57 | 79,81 | -4096 | 24000 | 48000
65–82 | 68,69 | -4096 | 24000 | 48000
65–82 | 78 | -2972 | 29028 | 48000
65–82 | 80 | -3185 | 28000 | 48000
94–95 | 70,71 | 0 | 48000 | 48000
94–95 | 74,75 | -4096 | 24000 | 48000

The 40256-sample global loop therefore wraps in 0.839 s versus the
requested 1.677 s. Mistimed playback is demonstrated. Its contribution
to the reported pulse, jitter and random effects requires an isolated
listening comparison. Future experiments should keep per-voice phase
through block boundaries, preserve unity playback, handle pitch changes,
and verify cursor, loop, stop and notification behavior before promotion.

## Per-voice rate diagnostic

Opt in with build_live.py --voice-resample. The isolated VP uses the existing
pitch/envelope ratio. Each slot retains a fractional interval and stereo
history across blocks, reset on voice start and VP reset. Stretching uses
linear interpolation at interval ends with first-sample extension. Compression
averages the covered source intervals (box filter). This is a native model.
It does not establish MCPX filtering. Fetches still use the existing decoder,
loop, SSL and notifier path. Consume the inclusive EBO before advancing.
Mix the final valid prefix with a zero-filled tail when a voice retires.
No gain, DSP, routing or preserved playback changes.

MSVC x64 test_voice_rate.py CAPTURE 28 40 used the previous prefilter PCM
windows as a concatenated fixture. Six ratios, 4096 outputs each, maximum
absolute error below 7.5e-8 against NumPy. Exact unity and 2:1 expansion.
Block sizes 1, 17, 32 and 4096 agreed. Partial reads, EOF, independent
slots, pitch change and reset passed. Exact guest notifier timing and
arbitrary seeks remain unverified.

Full movie plus battle diagnostic with --voice-levels --sound-calls,
game audio active internally and Windows muted. Local capture 7p52jsc1.
Shot intervals are half-open. FE pitch and cursor movement agreed.

Shots | Slots | Requested Hz | Source advance per 256 outputs
---|---|---:|---:
163–173 | 68,69 | 48000 | 256
163–173 | 72,73 | 24000 | 128
184–189 | 79,81 | 24000 | 128
184–189 | 78 | 29136 | 155 or 156
198–208 | 78 | 28000 | 149 or 150
198–208 | 80 | 25220 | 134 or 135
225–228 | 70,71 | 24000 | 128
225–228 | 74,75 | 48000 | 256

voice_archive.py matched all 3758 sampled windows per forest slot against
e01c01.sas and all 2254 per global loop slot against globscen.scx (184–190).
Use --half for 24 kHz slots separately. It checks 16 original samples
and 15 internal midpoints per window. Successive sampled wraps for both
40256-frame loops alternated 1.680 and 1.67467 seconds of mixer time.
Visual checks included the opening movie, Attack, 0 HP and Idrial (226).

Residual mix issue: forest RMS rose from 0.122 (163–168) to 0.312
(170–175) with unity-rate slots 68/69 dominant. At 218–222 the sampled
preclip peak was 2.41 and 1.75% of channel values exceeded unity.
Check simultaneous voice contributions and headroom before changing gain.
No listening or retail balance claim. Diagnostic remains opt-in.

## Offline headroom trace, resampled tutorial

Run python -B research/d3d12/voice_headroom.py CAPTURE on local 7p52jsc1.
Shot ranges are half-open. Replaying each voice by route, channel and
gain reproduced the sampled pre-clamp mix within 4.8e-7. No FE headroom
writes (0x200 through 0x280) were recorded through shot 228. This only
covers the logged path. The VP reset initializes headroom shifts to zero.

* 163–168 vs 170–175: prefilter RMS on 68 rose from .148 to .312 and
  on 69 from .106 to .336 with unchanged eight-route gains. The archive
  matches above support a source swell. Identifying the sound as water
  remains a listening correlation. The all-bin fallback reinforces these
  voices via 0/4 and 1/5. At the later left peak bins 0,4,10 contributed
  -.512, -.432, -.231. Only bins 0/1 would yield zero overs in this window.
* 218–222: 1661/95104 sampled channel values exceeded unity (1282 left,
  379 right). The peak left value -2.410 came from bins 0,4,10 at
  -1.165, -.767, -.478. Concurrent slots 74,79,90 contributed -.804,
  -.675, -.515 across routes at that instant. Slots are reused. These
  are not persistent sound identities. Isolating bins 0/1 offline still
  gave 15 overs. The fallback in apu_dsp.c sums by parity and clamps
  before int16 conversion. Removing routes is not a validated fix.

Next trace the intended processing of 4/5 and 10 and stereo output
headroom. These measurements do not establish retail DSP routing,
hardware behavior, or continuous peak rates. No playback changes.

## Native dry stereo, isolated gameplay diagnostic

Build with --voice-resample --voice-stereo. For same-input comparisons add
--voice-levels --sound-calls. The SDK 5849.17 DSound.h labels bins 0/1
front, 2 center, 3 LFE, 4/5 rear, 10 I3DL2. Reference for channel roles
only. In 7p52jsc1 shots 163–229, 93050 non-silent voice blocks had
a nonzero bin 10 send. 51006 had higher right than left front gain.
The old parity mix added every such send to the left. No active
nonzero-gain block depended solely on LFE or effects during that window.

Native policy: fold center and same-side surround at -3.01 dB relative
to front, reserve -3.01 dB overall, exclude dedicated LFE and raw FX
sends, link both channels at .98 peak with immediate attack and 80 ms
exponential recovery at 48 kHz. No I3DL2 return yet. No claim of retail
equivalence. Test_voice_stereo.c exercised individual feeds, linked
peaks and release. voice_stereo.py checks old parity, dry matrix and
limited output on the same data, taps 256/257/258, every eighth block.

Local _p5tbh3e ran the full movie, combat and Idrial. Windows initially
muted, user independently enabled listening. Shots 218–222 had 2374
old over-range channel samples, 2 dry, 0 limited. Peaks 2.406/1.118/.980.
User reported good playback through forest then imbalance or distortion.
At 194–210 no sampled gain limiting; at 219–222 reduction averaged
about 0.1 dB RMS. Speaker balance and synchronization remain open.
