# Function / call-discovery audit — report only

**Title:** The Lord of the Rings: The Third Age (original Xbox) — recompilation
function/call-discovery audit
**Scope:** identify functions and call routes that the baseline `xboxrecomp`
translation of `default.xbe` does **not** cover, or covers **wrongly**, and
assess whether any of them plausibly contribute to the current instability.
**No code was changed in this project.**
**Trigger:** user hypothesis — *"we haven't found all our functions."*
**Method:** every count below is derived from an on-disk artifact or is
re-derivable from `dump/default.xbe` + the generated tree. Where a claim rests
on one signal it is labelled. Nothing here is asserted from memory.

**Inputs (all local, unchanged):**

- `dump/default.xbe` — 2,629,632 B, SHA-256
  `a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d`,
  title ID `4541005F`, version 8, base `0x00010000`, entry `0x00035326`.
- `src/recomp/gen/recomp_funcs.h` — **live** forward-declaration header,
  guard `RECOMP_FUNCS_H`, banner "14091 functions".
- `src/recomp/gen/recomp_dispatch.c` — 14,092-entry VA→function table.
- `src/recomp/gen/recomp_stubs_unresolved.c` — 130 unresolved-target stubs.
- `src/recomp/gen/recomp_0000.c … recomp_0014.c` — 15 generated chunks.
- `src/recomp/recomp_functions.h` — **untracked, stale** header, guard
  `RECOMP_FUNCTIONS_H`, referenced by nothing.
- `src/recomp_manual.c`, `src/main.c`, `config/seed_functions.json`,
  `src/recomp/summary.json`.
- `vendor/xboxrecomp/tools/disasm/functions.py`,
  `vendor/xboxrecomp/tools/recomp/translator.py`,
  `vendor/xboxrecomp/tools/recomp/analyze_unresolved.py`.
- `docs/STATUS.md`, `docs/STARTUP_COMPARISON.md`, `docs/FRONTEND_STATE_TRACE.md`
  (prior defect history).

**Sidecars (temp, not in the project):**
`%TEMP%\opencode\tta\` — `audit.py` (XBE parse),
`closure.py` (registered/body/stub reconcile + sweep), `genclosure.py`
(closure measured from the generated C), `analyze.py`, plus `closure.json`,
`genclosure.json`, `detected_starts.json`, `stub_extent.json`, `stub_sites.json`.
Capstone 5.0.7, project venv Python.

---

## 1. Headline result

**The user's hypothesis is correct — but the failure direction on this title is
the opposite of a missing-function gap. This build does not "miss" functions;
it invents too many, and every invented one walls off real code behind a no-op
stub.**

Two independent, complete measurements agree:

1. **Static call closure is complete.** Every `sub_XXXXXXXX()` invocation in the
   generated C resolves to a body, a stub, or a dispatch entry. **0 dangling
   calls. 0 bodies unregistered. 0 registered entries without a definition.**
   The dispatch table is 14,092 entries and every one has a definition (§3).

2. **The real defect is phantom function starts**: **639 pairs of overlapping
   function extents** (218,498 bytes of code claimed by two functions at once)
   and **396 starts that lie strictly inside another function's extent** —
   impossible for real functions. Each phantom boundary turns a genuine
   intra-function branch into a call to one of the **130 stubs**, whose body is
   only `g_esp += 4` (§4).

> **The 130 unresolved stubs are the visible symptom.** 457 call sites across
> 134 fragments invoke them. **177 of those sites are conditional branches
> (`jb`/`jl`/`jbe`/`loope`) that were lifted as `sub_XXXX(); return;`** — an
> early return that executes a stub which does nothing but pop the return
> address. The real target code never runs, and the fragment returns through its
> epilogue with a corrupted stack frame relative to the branch semantics (§6).

The stub-stub-stub count is not the "missing functions." The missing thing is a
**correct function *boundary* model**. `0x22850` and the fragment `0x22ABF` are
one routine; the detector split them, and the split is what breaks the branch.

This is a **translation defect of this local build**, not a statement about the
original game.

---

## 2. How the translation is built (mechanism, so the defects are explainable)

Hand-written Python translator, `vendor/xboxrecomp/tools/recomp/`.

**Function discovery** (`tools/disasm/functions.py`) is multi-pass, in order
(`detect_all`, lines ~88-160):

1. known addresses (entry point, seeds) — `_pass_known_addresses`
2. standard prologues (`push ebp; mov ebp, esp`) — `_pass_prologues`
3. `CC`-padding boundaries after `ret` — `_pass_cc_boundaries`
4. direct `call` targets — `_pass_call_targets`
5. `ret`/tail-jump bodies — `_build_functions`
6. **tail-jump targets** (`_pass_tail_jump_targets`) — *unconditional `jmp` only*
7. **immediate-reference targets** (`_pass_imm_ref_targets`)
8. gap prologues (`_pass_gap_prologues`)
9. data-pointer targets (`_pass_data_ptr_targets`)

**Lifting** (`translator.py`): per function, disassemble with Capstone, build
basic blocks, lift each block. A direct `call` becomes `sub_XXXXXXXX()`. An
indirect call becomes `RECOMP_ICALL(...)`. An intra-function branch becomes
`goto loc_XXXXXXXX;`. A branch **whose target is outside the function's own
extent** is emitted as a **call to a stub**:

```c
if (CMP_B(_fa, _fb)) { g_seh_ebp = ebp; sub_000228A0(); return; } /* jb: ... */
```

**Stub generation** (`translator.py:1636-1653, 1796-1837`): after translation,

```python
unresolved = {addr: name
              for addr, name in self.translator.lifter.referenced_calls.items()
              if name not in defined}
```

Each such address gets its own file `recomp_stubs_unresolved.c` with:
`void sub_XXXXXXXX(void) { g_esp += 4 + popped; /* ... */ }`
(`popped` read from a trailing `ret N`, else 0). The file banner comments that
these are *"typically mid-function entry points"* — the translator knows what
they are.

**Runtime resolution**: `RECOMP_ICALL` → `recomp_lookup_manual` →
`recomp_lookup` (flat table if `recomp_dispatch_init()` succeeded, else binary
search) → `recomp_lookup_kernel`. A miss sets `g_esp += 4; eax = 0` and logs
`[ICALL] Failed to resolve VA 0x%08X`. **Note: a stub is a *registered symbol*,
not a dispatch miss — so hitting a stub produces no log at all.** That is why
this class is invisible in the runtime captures.

---

## 3. Addressed: static call closure is complete (DERIVED)

Measured two independent ways.

### 3a. From the generated C (`genclosure.py`)

Regex over all 15 chunks for `sub_XXXXXXXX(` invocations, vs. function
definitions, the dispatch table, and the stub file:

| question | count |
|---|---|
| distinct `sub_` names **called** anywhere | 14,213 |
| called, but no body / stub / dispatch entry | **0** |
| called, has a body, but **not** in dispatch | **0** |
| generated bodies **not** in dispatch | **0** |
| dispatch key ≠ symbol VA | **0** |
| called and resolved only by a stub | 130 (all 130 stubs) |
| dispatch entries with no generated body | 9 |

### 3b. Registered vs. body vs. stub (`closure.py`)

| set | count |
|---|---|
| dispatch table entries | 14,092 |
| generated function bodies | 14,082 |
| header declarations (live `recomp_funcs.h`) | 14,091 + entry = 14,092 |
| unresolved stubs | 130 |
| registered, no body, not a stub | **10** |
| bodies unregistered | **0** |
| stubs registered | **0** |
| stub ∧ body | **0** |

The 10 "registered but no generated body" entries are all accounted for and are
**not defects**:

- `0x00035326` → `xbe_entry_point` (defined in `src/main.c`).
- `0x000E4540` → manual override (`src/recomp_manual.c`).
- `0x00239E2C`, `0x0023AAFD`, `0x0023AB1F`, `0x0023AFDF`, `0x0023B035`,
  `0x0023B041`, `0x0023B219`, `0x0023B28C` → the 8 XInput wrappers
  (`src/recomp_manual.c`).

`14,082 bodies + 9 manual/runtime + 1 entry = 14,092 = dispatch table size.`
**The registry reconciles exactly.**

### 3c. Flat-dispatch span — ruled out

`recomp_dispatch.c` sets `g_flat_base = 0x00011000`, `g_flat_span = 0x00323D59`,
so the flat table covers `0x00011000 … 0x00334D59`. My first pass suspected a
cutoff because the executable sections run to ~`0x0033A8FF`. **That suspicion is
wrong and is retracted:** the **highest registered VA is `0x00334D58`** (the last
line of the dispatch table), which is below the cutoff. **0 registered entries
fall at or above it.** The bytes above `0x00334D59` are `$$XTINFO`/`$$XTIMAGE`/
`$$XSIMAGE`/`.XTLID` — XBE metadata, not the game's code. The flat table covers
exactly the registered range. **Not a defect.**

### 3d. Seeded recovery — 6/7 registered, and the 7th is documented

`config/seed_functions.json` has 7 seeds. Six are registered **and** have
bodies. The seventh:

- `0x0007E434` — registered = **False**, body = **False**, stub = **False**.

This is **not** a defect. The seed's own note reads: *"Observed indirect target;
verified internal memmove arm, not an independent function. Shared CFG recovery
folds this weak seed into `0x0007E190`."* And `0x0007E190` **is** present and
registered (`recomp_funcs.h:2681`, `recomp_dispatch.c:2691`). The declaration
`sub_0007E434` survives only in the **untracked stale** `recomp_functions.h`
(line 2681), which nothing includes. The live tree correctly reflects the fold.

**Conclusion so far:** there is no static closure gap. Whatever is breaking, it
is not an unresolved symbol, an unregistered body, or a dispatch-table hole.

---

## 4. The real defect: phantom function starts

### 4a. Correction: alignment is NOT a valid test on this image

My first pass claimed "1,339 non-4-aligned starts are provably not instruction
boundaries." **That is wrong and is retracted.**

32-bit x86 has variable-length instructions, and a one-byte `ret` (`0xC3`)
places the next function at an **odd** address. This image does that
everywhere. Independently verified against `dump/default.xbe`:

| target | mod 4 | instruction boundary reaches it from |
|---|---|---|
| `0x00035326` (the **entry point**) | 2 | `0x35324 add al,0` → but decodes cleanly at `0x35326` |
| `0x001B76E` | 2 | `0x1B76D ret` (1-byte `ret`) |
| `0x00215E3` | 3 | `0x215E0 ret 0x50` (3-byte `ret imm16`) |
| `0x003227E` | 2 | `0x3227C or [eax],al` (2-byte) |

Every one of those is a legitimate instruction boundary. **The entry point
itself (`0x00035326`) is not 4-aligned.** So "non-4-aligned ⇒ not a boundary" is
false, and alignment cannot be used as evidence on this title. The 1,339 count
survives only as a *curiosity*, not as a defect.

### 4b. The valid evidence: overlap and containment (DERIVED)

Two tests remain valid, because they are contradictions in the *extent* model,
independent of alignment.

**(i) Overlapping extents.** A function cannot overlap another. Of the 14,082
generated bodies:

| property | count |
|---|---|
| pairs of **overlapping consecutive extents** | **639** |
| total bytes claimed by two functions at once | **218,498** |
| overlaps where the later start is non-4-aligned | 395 |
| overlaps where the earlier start is non-4-aligned | 272 |

The overlap signature is unambiguous. A run of bodies that **share one end
address** and are 1-2 bytes apart in start is a **single routine** measured from
many wrong entry points:

```
0001FF10-000202F7 (999) overlaps next start 00020002 by 757
00020002-000202F7 (757) overlaps next start 00020020 by 727
00020020-000202F7 (727) overlaps next start 00020022 by 725
00020022-000202F7 (725) overlaps next start 00020024 by 723
00020024-000202F7 (723) overlaps next start 00020025 by 722
...
```

All end at `0x202F7`. `0x20020`, `0x20022`, `0x20024`, `0x20025` are 1-2 bytes
apart. Those are not ten functions; they are **one function at `0x1FF10`** whose
body the detector re-detected from a dozen internal addresses.

**(ii) Containment.** A function cannot start strictly inside another function's
extent. Tested with a proper interval test:

| misaligned starts | count |
|---|---|
| total | 1,339 |
| **strictly inside another detected body** | **396** |
| not inside any body ("standalone") | 943 |

**396 starts are provably phantom by containment alone** — no alignment argument
needed. The remaining 943 non-aligned starts are *not* provably wrong by
containment (many are the legitimate post-`ret` entries above); they are only
"needs a closer look," not established defects.

### 4c. Per-pass attribution (DERIVED — from the detector's own output)

I re-ran the detector on the local XBE (`tools.disasm dump/default.xbe --force
--seed-functions config/seed_functions.json`), producing 14,093 functions with
`detection_method` recorded. Note it emits **14,093**, while the checked-in
generated tree has **14,082** — see U6.

Counts by method, and how many of each start at a non-4-aligned address (which,
per §4a, is *descriptive only* — not a defect indicator):

| detection method | total | non-4-aligned | share non-aligned |
|---|---:|---:|---:|
| `cc_boundary` | 6,413 | 1 | ~0% |
| `call_target` | 4,902 | 461 | 9% |
| `prologue` | 1,583 | 291 | 18% |
| `tail_jump_alias` | 857 | **454** | **53%** |
| `gap_prologue` | 157 | 88 | 56% |
| `imm_ref_target` | 115 | 34 | 30% |
| `indirect_call_slot` | 29 | 3 | 10% |
| `tail_jump_target` | 29 | 11 | 38% |
| `seed_vtable_thunk` | 7 | 2 | 29% |
| `entry_point` | 1 | 1 | (legitimate: `0x35326`) |

**The passes with the highest non-aligned share are `tail_jump_alias` (53%) and
`gap_prologue` (56%), with `imm_ref_target` third (30%).** These are the passes
that admit a target as a *start* on weak evidence. `cc_boundary`
(the `ret`+padding pass) is essentially clean.

The detector also printed: **`840 function address(es) found in data tables`**
and **`115 ... taken as an immediate`**, plus `tail-jump pass 0: +28 standalone,
19 aliases` / `pass 1: +1 standalone`. TA's data-table pass is large and is the
most likely single source of the extra starts; per-pass attribution of the
*overlap* set specifically is Q2'.

### 4d. The size of the damage

The overlapping bodies account for **218,498 bytes** of doubly-claimed code.
Each such boundary is a place where a real branch can be lifted as a
cross-fragment stub call (the mechanism proven in §6). The 130 stubs are the
run-time-visible tip of this; the overlap set is the structural cause.

The detector's own authors already documented the failure mode. In
`_pass_tail_jump_targets` (lines 595-600):

> *"Deliberately NOT conditional branches. A `jcc` is not a terminator, so a
> jcc target past the end of its own function almost always means the body was
> measured short, not that a function starts there — and registering it splits
> the function instead of extending it."*

That is exactly the failure the 130 stubs expose (§6): **177 of the 457 stub
call sites are `jcc`/`loope` sites**, i.e. the "body measured short" case, surfacing at
lift time instead of detection time.

---

## 5. The 130 stubs, characterised (DERIVED)

Facts, all from the artifacts:

| property | value |
|---|---|
| distinct stub targets | 130 |
| stub targets beginning with a function prologue (`push ebp; mov ebp, esp`) | **0** |
| stub targets that decode to a `ret` | 47 |
| that decode to a `jmp` (tail) | 59 |
| that decode to neither within 60 insns | 24 |
| (non-4-aligned — **not** evidence; see §4a) | (67) |
| stub targets **inside** an existing detected body | 122 |
| stub targets **outside** every detected body | 8 |
| total call sites invoking stubs | 457 |
| — conditional-branch sites (`jcc`/`loope`) | **177** |
| — unconditional tail-jmp sites | 280 |
| enclosing fragments containing ≥1 stub site | 134 |

**0 of 130 stub targets begin with a prologue.** That is the load-bearing fact
here: none is a function entry as MSVC would emit one. (The "67 non-4-aligned"
figure is *not* evidence — see §4a; `ret` at an odd address makes odd boundaries
legitimate.)

The 8 "outside every body" targets are the only ones that could be genuine
uncalled code:

```
0x000E4677  0x00139D37  0x001F1D58  0x001F1D5D
0x00203069  0x002419F6  0x00241A06  0xE96AE9B6
```

- `0x002419F6` / `0x00241A06` sit in the **kernel-thunk region** (`.rdata`,
  `0x002419E0`+) — data, not code; the call sites are `jbe` at
  `recomp_0014.c:9999/10019`.
- `0xE96AE9B6` is **outside the image** (image ends `0x0033A8FF`). One call site:
  `recomp_0008.c:13665`, `sub_E96AE9B6(); return; /* tail jmp 0xE96AE9B6 */`.
  A computed tail-jump the lifter could not resolve; it emitted a stub with a
  nonsense address. This one is a **pure artefact of the mechanism**, and if ever
  reached would `g_esp += 4` and return into the wrong frame.

The other 122 stub targets are **inside an already-translated body**, called
from a *different* fragment — the over-split case.

---

## 6. Proof of the mechanism (worked example, DERIVED)

The clearest reproduction is `0x22850` / `0x22ABF`.

**Machine code** (`dump/default.xbe`, disassembled independently):

```
00022850  sub   esp, 0x28            ; real function entry (frameless)
...
00022880  cmp   word ptr [esi+4], 0  ; a loop head — mid-function
0002288D  jbe   0x22AE0
00022893  jmp   0x228A0
...
00022ADA  jb    0x228A0              ; backward branch to a shared block
```

`0x22880` and `0x228A0` are **blocks of the routine that starts at `0x22850`**.

**Detection split it.** `sub_00022ABF` is emitted as its own function:

```
 * sub_00022ABF
 * Original: 0x00022ABF - 0x00022AFC (61 bytes, 20 insns)
```

**Lift, in the split fragment** (`recomp_0000.c:58543, 58554`):

```c
if (CMP_B(_fa, _fb)) { g_seh_ebp = ebp; sub_000228A0(); return; } /* jb: below */
...
if (CMP_B(_fa, _fb)) { g_seh_ebp = ebp; sub_00022880(); return; } /* jb: below */
```

**Lift, in the un-split body** (`recomp_0000.c`, inside `sub_00022850`):

```c
loc_00022880: ;
    ...
    if (CMP_BE(_fa, _fb)) goto loc_00022AE0; /* jbe */
loc_00022893: ;
    goto loc_000228A0;
```

So the *same* target is lifted **correctly** (`goto loc_000228A0`) where it is
inside its own function's extent, and **incorrectly** (`sub_000228A0(); return;`)
where the detector drew a fragment boundary across it. The stub is
`void sub_000228A0(void) { g_esp += 4; }` — a no-op that pops the return address.

**Consequences when the fragment runs:**

1. The branch is taken; the real target block (`0x228A0`, which continues the
   loop: `ebx = esi + 0x48; … call 0x267B0`) **never executes**.
2. The fragment `return`s immediately through its own epilogue at
   `loc_00022AF5` — `POP32 edi/ebx/ebp; esp += 0x28; esp += 4`. On the original
   machine, `jb 0x228A0` is an **intra-procedural branch**, not a call/return;
   its register and stack effects differ from what the generated fragment now
   does. This is a divergence that can corrupt callee-saved state and the frame,
   and it surfaces far from here.

`fpo_leaf` / `g_seh_ebp` handling means the fragment inherits the caller's
frame, so the mis-modelled epilogue writes back into the caller's frame.

This is a **wrong translation**, not merely an incomplete one, and it is exactly
the class the user's gut was pointing at.

---

## 7. Wrong translations in the generated chunks (open)

Beyond the stub class, the following are **candidate** wrong translations;
each is labelled by the strength of its evidence.

### 7a. The `0xE96AE9B6` stub (STRONG — artefact)

A stub for an address outside the image (§5). Any tail jump resolving there is
mis-translated by construction. Whether it is *reachable* is unproven without a
runtime hit; it is in `recomp_0008.c` in a large chunk.

### 7b. `jbe`/`jl`/`jb`-as-call sites (STRONG — mechanism proven in §6)

177 conditional-branch sites invoke stubs. `0x22850`/`0x22ABF` proves the shape
is wrong for at least one of them. The others share the exact emitted form
`if (COND) { g_seh_ebp = ebp; sub_XXXX(); return; }`.

### 7c. Kernel-region stubs (MEDIUM)

`0x2419F6` / `0x241A06` are called from `jbe` sites and point into `.rdata`. If
those branches are real, either the branch is mis-lifted or the target is a
thunk the detector did not model. Needs the same decode-to-terminator analysis
applied per site.

### 7d. The 122 in-body stubs (STRONG — over-split)

Each is a cross-fragment branch whose real target is already lifted, just not in
the fragment's extent. These are recoverable by fixing boundaries, not by
adding functions.

### 7e. Not examined here

The 15 chunks total ~1.5M generated lines. This audit measured **closure and
boundary structure**, and proved the stub class by example. A line-by-line
correctness review of non-stub liftings (flag modelling, FPU, SEH) was **not**
done and is **out of scope** for this report.

---

## 8. Artifact hygiene findings (report-only; not defects in the game)

These affect reproducibility of any future measurement, so they are recorded.

**U1 — `summary.json` is stale relative to `gen/` (CONFIRMED).**
`src/recomp/summary.json` says `total: 14089`, `unresolved_stubs: 131`, while
`recomp_dispatch.c` has **14,092** entries and `recomp_stubs_unresolved.c` has
**130** stubs (130 unique names, no duplicates). The stub writer emits one line
per `unresolved` entry, so 131 entries would give 131 lines — the file has 130.
Conclusion: `summary.json` was written by a **different run** than the `gen/`
tree it sits beside. **Treat `summary.json` as non-authoritative.**

**U2 — `src/recomp/recomp_functions.h` is dead (CONFIRMED).**
- Not tracked by git (`git ls-files --error-unmatch` fails).
- Referenced by **no** file (`grep` for `recomp_functions.h` returns nothing in
  `src/` or `CMakeLists.txt`).
- Guard `RECOMP_FUNCTIONS_H`; the live header uses `RECOMP_FUNCS_H`.
- It is the **only** place the dangling `sub_0007E434` declaration exists.

`src/recomp/gen/recomp_funcs.h` (guard `RECOMP_FUNCS_H`) is the live header and
**does exist**, so the generated tree compiles. `recomp_functions.h` only
creates confusion; it should not be treated as evidence.

**U3 — `vendor/xboxrecomp/tools/recomp/analyze_unresolved.py` hard-codes a
section table for a different binary (CONFIRMED).**
Its `SECTIONS` list gives `.text` size **2,863,616** at `0x00011000` and an
`XMV` section at `0x002CC200`. The on-disk XBE has `.text` size **2,142,988**
(`0x20B30C`) and no `XMV` section. `TEXT_END = 0x00011000 + 2863616`. Any output
from this tool describes some other title. **Do not use it as evidence for this
build.**

**U4 — `audit.py` header parse gotcha (recorded).**
All XBE header address fields are VAs relative to base `0x00010000`. The
section-header table is at VA `0x10370` → file offset `0x370`. Reading the raw
value as a file offset yields code bytes and an empty section list. The parse in
`closure.py` handles this correctly.

**U5 — build tree works, but is generated elsewhere.** The generated chunks
`#include "recomp_funcs.h"`, which exists in `gen/`. `build/Release/
third_age_recomp.exe` was produced from a tree consistent with the current
`gen/`. No inconsistency found here beyond U1/U2.

**U6 — the detector is non-deterministic between runs (NEW, this audit).**
Re-running the detector on the same local XBE with the same seed file
(`tools.disasm dump/default.xbe --force --seed-functions config/seed_functions.json`)
produced **14,093** functions, while the checked-in `gen/` tree has **14,082**
dispatch entries. The re-run also printed `Realigned 2 seeded address(es) the
sweep stepped over` and `Realigned 2 call targets the sweep stepped over`, i.e.
a repair step whose effect depends on sweep state. My earlier claim that the
tree "cannot compile" was already retracted (U2), but this adds a second
reproducibility hazard: **the function set is not bit-reproducible across runs**,
so a defect count quoted from one run may not match another. Every count in this
report is therefore tied to a named artifact (§12), not to "the detector".

---

## 9. Addressed vs. unaddressed

**Addressed (closed, with evidence):**

- A1 — direct-call closure from generated code: complete (§3a).
- A2 — body ↔ registry closure: complete (§3b).
- A3 — flat-dispatch span: covers all registered VAs; earlier concern retracted
  (§3c).
- A4 — seeded recovery: 6/7 registered; the 7th is a documented fold, not a gap
  (§3d).
- A5 — stub geometry: 0/130 start with a prologue; 122/130 land inside an
  existing body, 8 outside (§5). **Non-alignment of stub targets is explicitly
  *not* counted as evidence** (§4a).
- A6 — mechanism of the stub class: proven by example (§6).
- A7 — alignment question **settled and retracted as a defect class**: this
  image legitimately places function starts at non-4-aligned addresses after a
  1-byte `ret` (§4a). No defect is claimed on alignment anywhere in this report.

**Unaddressed (open, needs work — outside this report's remit to fix):**

- O1 — **396 function starts that lie strictly inside another detected body's
  extent** (§4b-ii). A start inside another body is impossible for real
  functions; these are provably phantom on containment alone. Root cause is
  detection passes that admit targets as starts without a containment
  requirement.
- O2 — **639 overlapping extents** (218,498 doubly-claimed bytes) (§4b-i). A run
  of bodies sharing one end address and starting 1-2 bytes apart is one routine
  measured from many wrong entry points. Same root cause.
- O3 — **177 conditional-branch stub sites** (§5, §7b). Each is a
  body-measured-short case; the detector's own comment predicted them.
- O4 — **`0xE96AE9B6` out-of-image stub** (§7a).
- O5 — **kernel-region stubs** `0x2419F6`/`0x241A06` (§7c).
- O6 — whether any wrong translation **outside** the stub class contributes to
  the current instability (§7e, not examined).
- O7 — a runtime **stub-hit counter**. Stubs produce no log (§2); until they do,
  reachability is unprovable from captures.

---

## 10. Ruled out / corrections to prior framing

- **"We're missing functions"** → on this title, static closure is complete;
  the defect is **over-detection**, not under-detection (§3, §4).
- **"The flat dispatch span is short of the executable end"** → retracted: the
  highest registered VA (`0x00334D58`) is inside the span; the bytes above it are
  XBE metadata (§3c).
- **"`0x0007E434` is a dangling seed defect"** → retracted: the fold into
  `0x0007E190` is intentional, documented in the seed note, and reflected in the
  live tree; only the dead `recomp_functions.h` still names it (§3d, U2).
- **"The checked-in `gen/` tree cannot compile (missing `recomp_funcs.h`)"** →
  retracted: `recomp_funcs.h` exists (370,527 B) in `gen/`; the **older**
  `recomp_functions.h` is the dead one (U2).
- **"1,339 non-4-aligned function starts are provably phantom"** → **retracted
  (this was my own error, made during this audit).** 32-bit x86 has
  variable-length instructions; a 1-byte `ret` (`0xC3`) places the next function
  at an odd address. The XBE **entry point `0x00035326` is itself non-4-aligned
  (mod 4 = 2) and decodes cleanly**. Non-alignment is therefore normal, not a
  defect. The valid phantom evidence is **overlap (639)** and **containment
  (396)**, and only those are claimed (§4a, §4b).
- **"183 `// ERROR` parents"** (RRXX form) → **does not apply**; this translator
  has no `// ERROR` marker. Its analogue is the 130-stub / fragment-boundary
  class, and the analogue of "truncated parent" is the **fragment `return;`
  that skips an intra-function branch target**.

---

## 11. Open questions

- **Q1.** Does the lifter's "target outside extent" test use the fragment's
  *detected* extent, or a repaired (merged) extent? §6 implies the former. If
  fragments were merged before lifting, how many of the 130 stubs disappear?
- **Q2.** ~~What fraction of the 1,339 misaligned starts come from
  `_pass_imm_ref_targets` vs. `_pass_data_ptr_targets` vs. seed aliases?~~
  **ANSWERED (§4c)** by re-running the detector with `detection_method`
  recorded: the non-aligned bulk comes from `tail_jump_alias` (454 of 857, 53%),
  `prologue` (291), `call_target` (461), `gap_prologue` (88), `imm_ref_target`
  (34); `cc_boundary` contributes 1. *Per-pass attribution of the **overlap**
  set specifically was not computed* and is the remaining form of Q2.
- **Q3.** ~~Would requiring 4-alignment (and non-containment) on immediate/tail
  candidates remove the phantom starts?~~ **4-alignment is invalid (§4a)** and
  must not be used as a filter — it would reject the genuine non-aligned entry
  points this image legitimately has. **Non-containment is the filter that
  matters**: any candidate target already inside another body's extent should be
  merged, not registered. Whether that loses genuine "address taken" functions
  (the Half-Life 2 `CUtlRBTree` case) is the design tension to test.
  - **Q2'.** What fraction of the **639 overlapping extents** come from each
    detection pass? (re-run output carries `detection_method`, so this is
    computable.)
  - **Q3'.** How many of the 130 stubs disappear if fragments are merged to
    their true parent before lifting (i.e. does containment-repair fold them)?
- **Q4.** Is `0xE96AE9B6` reachable? A tail jump to it implies a computed target
  the lifter could not model; identifying the instruction (jump table / vtable
  slot) would say whether it is live.
- **Q5.** Are the 8 "outside every body" stub targets genuinely uncalled code,
  or further branch mis-lifts? Decode-to-terminator plus a call-site review
  settles it.
- **Q6.** Given §6, does the title's current instability correlate with entry
  into any of the 134 fragments? That needs a `g_current_guest_function` trace
  intersected with the fragment start set.

---

## 12. Reproduction

All sidecars are in `%TEMP%\opencode\tta\` and read
only; none writes into the project.

```
# registered / body / stub reconcile + sweep
<proj>\.venv\Scripts\python.exe closure.py

# closure measured from the generated C (authoritative for calls)
<proj>\.venv\Scripts\python.exe genclosure.py

# classification + decode probes
<proj>\.venv\Scripts\python.exe analyze.py
```

Outputs: `closure.json`, `disasm.json`, `genclosure.json`, `detected_starts.json`
(live tree: 1,339 non-4-aligned starts [*not* a defect, §4a], 639 overlaps,
396 contained), `stub_extent.json` (122 in-body / 8 outside), `stub_sites.json`
(457 sites: 177 conditional / 280 tail), `detect/functions.json` (detector
re-run, 14,093 functions with `detection_method`).

Independent re-derivation of any number here needs only `dump/default.xbe`
(base `0x00010000`, section-header table VA `0x10370`) and the three generated
files in `§Inputs`.

---

## 13. Bottom line

- The user's intuition is **right**: this build does not faithfully execute all
  of the game's code.
- But on The Third Age the cause is **phantom function boundaries**, not missing
  functions. Static closure — calls, bodies, registry, seeds — is **complete**.
- The concrete, proven defect: **639 overlapping function extents** (218,498
  doubly-claimed bytes) and **396 starts that lie strictly inside another
  body's extent**. These phantom boundaries fragment real routines; fragments
  lift genuine intra-function branches as `sub_XXXX(); return;` against **130
  no-op stubs**, and the real target code never runs (§4, §6).
  *(An earlier draft also claimed "1,339 non-4-aligned starts are provably
  phantom" — that claim is **retracted**: alignment is not valid evidence on
  this image, §4a.)*
- **177 conditional-branch call sites** are the sharpest sub-class; the
  detector's own code comments already predicted this exact failure mode (§4d).
- **Next step is a boundary-model fix, not a function-discovery pass.** Merging
  contained/overlapping fragments to their true parents (a **containment** rule —
  *not* an alignment rule, which would be wrong here) should make most of the 130
  stubs evaporate and restore the branches they currently drop.

**No project code was changed.**
