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

Function identification and ABI analysis run before split C generation.
The script sets CMake's `THIRDAGE_RECOMP_DIR` to `build/repro/recomp`.
Manual CMake builds still default to `src/recomp`.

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
