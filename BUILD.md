# Building ThirdAge-Recomp on Windows

Adapted from [ThyHolyJebus77's PR #2](https://github.com/Revan67/ThirdAge-Recomp/pull/2).
Use the [build script](scripts/build.ps1) from the repository root.
It generates native code from the North American version 8 XBE, prepares
the runtime and builds an executable. It never starts the game.

| Purpose | Script option | Private build directory |
| --- | --- | --- |
| Unified gameplay and D3D12 checkpoint | `-CombatCandidate` (defaults to `-Collector Combined`) | `build/combat-candidate` |
| Earlier standard renderer for comparison | Omit `-CombatCandidate` and `-Collector` | `build/repro` |

Both builds use the same pinned tools and guarded gameplay fixes. Neither
overwrites the playback reference in `build/Release`. No old diagnostic
build, saved object list, game capture, or Xbox SDK is needed.

## First build

Use 64-bit Windows, Git, Visual Studio 2022 with Desktop development with
C++ and a Windows SDK, CMake 3.21 or newer with the VS 2022 generator,
and 64-bit Python 3.14. The clean build used Python 3.14.5, CMake 3.31.12
and the Capstone **package** version 5.0.9. Its module reports 5.0.7.

From a checkout of this revision with submodules initialized, run these
commands in PowerShell. If the checkout already has a virtual environment,
use a fresh clone for these steps.

```powershell
git submodule update --init --recursive
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install capstone==5.0.9
```

Place your own `default.xbe` at `dump/game_files/default.xbe`. The script
checks the [SHA-256](README.md#verified-reference-input). Compilation needs
only this file. Playback also requires the original extracted filesystem.

Run the preview, then the full build. The preview checks the inputs and
prints commands. Only the second command generates and compiles the game.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -CombatCandidate -DryRun -Generator "Visual Studio 17 2022"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -CombatCandidate -Generator "Visual Studio 17 2022"
```

The default is x64 Release with two jobs. Use `-Jobs 1` for lower
concurrency or `-Debug` for Debug. The expected output is
`build/combat-candidate/cmake/Release/third_age_recomp.exe`. Keep the
whole build directory private. It contains generated code and analysis.
See [repeat builds](#repeat-builds-and-troubleshooting) for subsequent runs.

## Launch the Release build

Use a D3D12-capable GPU and a physical XInput controller. In a fresh
PowerShell window at the project root, run the following for a muted
comparison. The example creates a separate save directory on first use.
Keep this path for reload tests or choose another empty folder for a new run.

```powershell
$env:THIRDAGE_SAVE_DIR = Join-Path $PWD 'build\combat-candidate\test-saves'
New-Item -ItemType Directory -Force -Path $env:THIRDAGE_SAVE_DIR | Out-Null
$env:RECOMP_AUDIO_MUTE = '1'
$env:RECOMP_NV2A_PROJECTIVE_EDGE_RULE = '1'
.\build\combat-candidate\cmake\Release\third_age_recomp.exe
```

The edge rule matches the Wraith benchmark. Omit that line for the default
raster settings. Leave `RECOMP_USB` **unset** for native XInput. Even a
value of `0` selects the USB research path. To compare software rendering,
set `$env:THIRDAGE_SOFTWARE_RENDERER = '1'` before launching. Remove the
variable entirely to restore D3D12. Closing the PowerShell window discards
these session settings. The executable does not include the automated
benchmark controller or frame sampler.

## Isolated D3D12 combat candidate

The unified build includes the per-draw vertex cache, camera and combat
effects, short strips and group-local material reuse. The wrapper passes
a single `THIRDAGE_RENDER_PROFILE` to CMake. It clears the previous
individual experimental switches when reconfiguring. Use the script for
the first rebuild of an old candidate tree. The standard comparison
executable is `build/repro/cmake/Release/third_age_recomp.exe`.

### Combat collector options

The candidate defaults to `-Collector Combined`. To compare profiles in
the same candidate tree, run one build at a time with the game closed.
Each build replaces only the candidate executable.

~~~powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -CombatCandidate -SkipAnalysis -Collector Verify -Generator "Visual Studio 17 2022"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -CombatCandidate -SkipAnalysis -Collector Combined -Generator "Visual Studio 17 2022"
~~~

| Collector | Fixed-function short strips | Texture comparison within a pending group |
| --- | --- | --- |
| Reference | Original triangle loop | Compare every lookup |
| Geometry | Optimized | Compare every lookup |
| Verify | Optimized with scalar checks | Compare every reuse and recheck before upload |
| Combined | Optimized | Reuse matching sources and recheck before upload |

All four retain the current combat effects and per-draw vertex cache.
For eligible strips, `Verify` compares predicted direct vertex counts and
bytes with the ordinary collector and stops on discrepancies. Use it
before timing a new workload. See the [Wraith cut measurements](docs/GPU_EFFECTS_COMPARISON.md#wraith-camera-cut-and-direct-vertex-collection).
`Combined` assumes that the guest leaves each reused source unchanged
inside the pending group. A transient change restored before upload can
escape its check. Use `Geometry` for the fast strip path with conservative
material comparisons. The standard build does not select these options.

### Collector tests

Run the [host-only tests](docs/GPU_EFFECTS_COMPARISON.md#host-checks)
in an x64 Developer PowerShell. They cover clip edges, strip winding,
buffer capacity, fallback and material changes. The [vblank test](docs/NEW_GAME_TRANSITION.md#opening-party-and-vblank-publication)
checks callback ordering. These tests require no game launch. Running
`Verify` through combat is a separate runtime check.

## What the script uses

The submodule HEAD must match `d6c032e16a0f247ff19e1171ed959229370400f5`.
In the selected build directory, the script clones that commit into `xbox/`, checks and
applies the [flag-join patch](research/xboxrecomp-flag-joins.patch) there,
and runs the tools from that copy. No manual patching is needed. Changes
in the original submodule working tree are excluded.

After XBE parsing, these options matter for this title:

| Step | Option | Why |
| --- | --- | --- |
| Disassembly | `--text-only --extra-sections D3D,XPP,XGRPH,D3DX,DSOUND,DOLBY` | Include the library sections alongside the main code. Partial analysis can leave missing targets during startup. |
| Disassembly | `--seed-functions config/seed_functions.json` | Start analysis at additional verified entries. A seed may become a shared entry. |
| Recompilation | `--exclude-manual src/recomp_manual.c` | Preserve handwritten overrides and wrappers. A duplicate `sub_000E4540` can produce LNK2005/LNK1169. |

The standard seeds include eight registered script callbacks recovered in
the gameplay build. Both full and incremental builds check their dispatch
entries before compilation. Regenerate after changing the seed list.

| Original address | Callback |
| --- | --- |
| `001B2E20` | SSActor.DisableActor |
| `001B2530` | Tutorial.EventRegistered |
| `001B2870` | Tutorial.RegisterEvent |
| `001B3620` | DisplayStatementPopup |
| `001B38A0` | SetChoice |
| `001B4540` | SubscribeToEvent |
| `001B7840` | SwitchToCombatCam |
| `001B7E70` | GetActiveEncTemplateID |

Eleven other addresses enter existing functions. The shared-entry
generator replaces their unresolved stubs with alternate entries into
eight intact owners. It checks the original labels, preserves caller
state and derives the dispatch length from the resulting sorted array.
Within the selected build directory the replacements live under `shared/`.
The untouched compiler output stays in `recomp/gen/`. See the
[shared-entry tests](docs/GHIDRA_EXTRACTOR_RECONCILIATION.md#muted-shared-entry-gameplay-regression).

Function identification and ABI analysis run before split C generation.
The script sets `THIRDAGE_RECOMP_DIR` to that build's `recomp/` directory.
Manual CMake builds still default to `src/recomp`.

The script also prepares the guarded GP command service from the generated
guest publication site and isolated APU source. This runs on incremental
builds too, so keep the Python environment available. Neither input is
rewritten. The clean executable enables the relocated command-3 service
and up to three live command-2 updates by default. Set
`THIRDAGE_GP_SERVICE=0` in an otherwise clean environment to compare
without automatic activation. No command capture file is required.
This limited service retains the exact zero-only 49E2 guard and does
not replace the entire audio path.

Keep the full extracted game under `dump/game_files` for play. The executable
checks its directory and up to four parent directories for
`dump/game_files/default.xbe` before falling back to the launch directory.

## Standard gameplay renderer

The script uses the pinned kernel sources and the repository's D3D12
generator in `--standard` mode. CMake compiles the indexed command scanner,
hybrid rasterizer and C++17 bridge directly. No diagnostic link log,
private shader trace or previous replay is required. The projective
shader include comes from the pinned source. The runtime uses the
original vertex interpreter, GPU batching for supported forest and battle
draws and software rendering for other draws. The separate diagnostic's
capture-specialized vertex programs, profiling and input replay stay out
of this target.

Set `THIRDAGE_SOFTWARE_RENDERER=1` before startup to disable D3D12.
Both builds use read-ahead for eligible disc archives and wait for the
matching vblank notification before resuming the game. Each mirrors
the original clear in `001986C0` only for the event at `0023824C` and
serializes it against the corresponding native signal. It uses native
XInput by default. Use `RECOMP_AUDIO_MUTE=1` for muted tests.

## Repeat builds and troubleshooting

After successful generation, use the same profile and generator.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -CombatCandidate -SkipAnalysis -Generator "Visual Studio 17 2022"
```

- For the standard comparison build, omit `-CombatCandidate` on both
  the full and incremental commands. Its cache and generated inputs are
  independent. Keep the Python environment for both.
- A second full run refuses to overwrite an existing profile. To start
  fresh after moving a checkout, changing generators or changing generation
  inputs, move only that profile's directory to private storage. Preserve
  test saves. Never delete the build tree to reset one profile.
- `-SkipAnalysis` checks the pin, patch, seeds and manual source stamp
  plus key generated files. It cannot detect arbitrary edits to generated C.
- If the pin differs, check for local work before updating submodules.
  A fresh checkout avoids disturbing a modified runtime.
- If Git rejects the patch, check that its working-tree line endings are LF
  with `git ls-files --eol research/xboxrecomp-flag-joins.patch`.
- A blank screen can have multiple causes. For the contributor's early
  static initialization failure, check section coverage and missing call
  targets first. Function counts vary with the compiler and seeds.

## Validation scope

### Unified checkpoint, December 26, 2026

A fresh export of the checkpoint sources built x64 Release with two jobs,
a clean local checkout of the pinned runtime and only the matching XBE.
The dry run left no build tree. Reference, Geometry, Verify and Combined
then rebuilt in order with `-SkipAnalysis`. The final Combined renderer
definitions matched the benchmark build. All 34 generated and overlay
files in `recomp/gen`, `shared`, `gp` and `gpu` matched after normalizing
line endings. The dispatch table has 14,118 distinct addresses. There
are still 117 unresolved stub definitions and a C4717 recursion warning
for `sub_0017F840`.

The fresh export passed the strip test, both material modes and 4,096
early-wake trials with no ordering errors. The standard profile was
previewed. Neither executable was launched during this packaging check.
The [muted combat evidence](docs/GPU_EFFECTS_COMPARISON.md#optimized-replay-with-screen-effects)
comes from the earlier Combined replay with the same renderer settings.

### Earlier standard build checks

A clean checkout of parent `7f125be` with these build changes, the pinned
submodule and only the matching XBE as game input produced a Windows x64
Release executable with Visual Studio 2022. The analysis found 14,100
functions and excluded one manual definition. Eight functions were wrapped.
The generated code used the corrected COMISS branch at `0x00175521`
and OR-result test at `0x001D0E48`. An incremental Release build reused
the output. A second full run refused to overwrite it.

The generator emitted 128 unresolved-target stubs. MSVC reported warnings,
including the existing C4717 recursion warning for `sub_0017F840`.
These are static findings. The executable was not launched. Startup,
audio, controller support and gameplay need separate validation.

### Subsequent muted New Game check

The nested Release executable launched from the build directory, opened
the logo movie and accepted controller input. The relocated command at
`81708810` executed, matched and published. Both Eregion resources opened
and the tester saw the loading screen. Two live updates published before
dispatch failed at `001B2E20` (SSActor.DisableActor). The opening movie
was not observed. The separate gameplay build enters that callback and
opens the movie. See [transition evidence](docs/NEW_GAME_TRANSITION.md).

### Clean callback regeneration and muted movie retest

Full generation with the five callback seeds available at that stage produced 14,104 dispatch mappings,
up from 14,099, with no old mappings removed. DisableActor matched the
previously verified 524-instruction extent. The build check rejects the
old dispatch table. The 128 static unresolved-target stubs remain.

With native XInput, isolated saves, mastering-voice mute and the same
projective rendering options as the prior check, New Game opened both
Eregion packages, published all three guarded updates and played
`e1c1f01.vid` through to the real-time forest scene. Successive frames
showed the mounted rider advancing behind branches. No unresolved
indirect call was logged before the manual stop. The four later callbacks
were verified statically in this build. Audible output, combat, exploration
and parity with the separate D3D12 build were outside this run.

### Standard D3D12 combat retest

A fresh generation in the existing workspace produced 14,118 unique
dispatch addresses after the shared-entry step, with 117 stub definitions.
MSVC still warns about recursion in `sub_0017F840`. The standard Release
executable, launched outside the project root with isolated saves and
mastering-voice mute, accepted native controller input after the idle
trailer. The test skipped Gandalf's movie, showed forest terrain and
Berethor at 177 HP, accepted attack inputs and displayed Wraith Thrust.
The game opened `e1c1idri.vid` and showed Idrial facing the Ringwraith.
No unresolved indirect call was logged through the stop. No replay object
was linked into this executable.

The trace sampled D3D12 groups during the forest. It did not measure
per-pass combat coverage, frame parity or sustained FPS. Audible playback
and subsequent exploration were not tested in this run.
