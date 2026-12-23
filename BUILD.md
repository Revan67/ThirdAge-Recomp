# Building ThirdAge-Recomp on Windows

Adapted from [ThyHolyJebus77's PR #2](https://github.com/Revan67/ThirdAge-Recomp/pull/2).
The [build script](scripts/build.ps1) produces the native project target
from the North American version 8 XBE. It does not launch the game or
reconstruct the private D3D12 gameplay diagnostic.

## First build

Use 64-bit Windows, Git, Visual Studio 2022 with Desktop development with
C++ and a Windows SDK, CMake 3.21 or newer with the VS 2022 generator,
and 64-bit Python. The validation environment used Python 3.14.5,
Capstone 5.0.7 and CMake 3.31.12. A separately installed Xbox SDK is
unnecessary.

From a checkout of this revision with submodules initialized, run these
commands in PowerShell. If the checkout already has a virtual environment,
use a fresh clone for these steps.

```powershell
git submodule update --init --recursive
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install capstone==5.0.7
```

Place your own `default.xbe` at `dump/game_files/default.xbe`. The script
checks the [SHA-256](README.md#verified-reference-input). Compilation needs
only this file. Playback also requires the original extracted filesystem.

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -DryRun -Generator "Visual Studio 17 2022"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Generator "Visual Studio 17 2022"
```

The first command checks paths and input identity and previews commands.
The second analyzes, generates, configures and builds Release with two
parallel jobs. Omit `-Generator` to use CMake's default Visual Studio
generator. Use `-Jobs 1` to lower build concurrency or `-Debug` for Debug.

The expected Release output is
`build/repro/cmake/Release/third_age_recomp.exe`. Keep the entire
`build/repro/` tree private. It contains generated game code and analysis.
The script leaves the existing `build/Release/`, `src/recomp/`, and
`vendor/xboxrecomp/` working trees alone.

## Launch the Release build

Use a D3D12-capable GPU for the default renderer. For a muted test,
connect an XInput controller and run from the repository root in PowerShell.

~~~powershell
$env:RECOMP_AUDIO_MUTE = '1'
.\build\repro\cmake\Release\third_age_recomp.exe
~~~

The mute variable applies to this PowerShell session and its children.
To clear it before another launch, run `Remove-Item Env:RECOMP_AUDIO_MUTE`.
For software rendering, set `$env:THIRDAGE_SOFTWARE_RENDERER = '1'` before
launch. Remove that variable to return to D3D12.

## What the script uses

The submodule HEAD must match `d6c032e16a0f247ff19e1171ed959229370400f5`.
The script clones that commit locally into `build/repro/xbox`, checks and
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
The replacements live under `build/repro/shared`. The untouched compiler
output stays in `build/repro/recomp/gen`. See the
[shared-entry tests](docs/GHIDRA_EXTRACTOR_RECONCILIATION.md#muted-shared-entry-gameplay-regression).

Function identification and ABI analysis run before split C generation.
The script sets CMake's `THIRDAGE_RECOMP_DIR` to `build/repro/recomp`.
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
Leave diagnostic environment variables unset. The standard build mirrors
the original clear in `001986C0` only for the event at `0023824C` and
serializes it against the corresponding native signal. It uses native
XInput by default. Use `RECOMP_AUDIO_MUTE=1` for muted tests.

## Repeat builds and troubleshooting

After successful generation, reuse that output for an incremental build:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -SkipAnalysis -Generator "Visual Studio 17 2022"
```

- A second full run refuses to overwrite `build/repro`. For a fresh build,
  move **only** that directory aside to a private location. Also do this
  after moving the checkout, switching generators or changing generation
  inputs. Never delete the entire build tree to clear this cache.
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

Full generation with the five seeds above produced 14,104 dispatch mappings,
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
