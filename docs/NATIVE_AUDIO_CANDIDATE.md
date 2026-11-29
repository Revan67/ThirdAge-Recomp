# Native audio candidate — 2026-11-03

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
