# Building ThirdAge-Recomp on Windows

This guide covers the **developer source build**. Testers with a complete launcher package can follow the [playtest setup](docs/TESTING.md#before-you-start) with their own ISO and skip tool installation. Both builds use the same Combined D3D12 gameplay configuration.

## Build the launcher

To work on the Windows interface alone, install the .NET 10 SDK on x64 Windows. From a source checkout run

```powershell
dotnet publish .\launcher\ThirdAgeLauncher.csproj -c Release -m:2 -o .\build\offline-ui
```

This produces `build\offline-ui\ThirdAgeLauncher.exe`. A first-play installation also needs the portable generator, compiler, host libraries, project files and release manifest. See the [launcher build guide](https://github.com/Revan67/ThirdAge-Recomp/blob/main/launcher/README.md) for assembly and validation. Use a dedicated installation folder for updates. Keep the source checkout and personal saves separate.

The [build script](scripts/build.ps1) produces `build\gameplay\cmake\Release\third_age_recomp.exe` and leaves launching up to you. The script was adapted from [ThyHolyJebus77's PR #2](https://github.com/Revan67/ThirdAge-Recomp/pull/2).

## First build

Install Git, Visual Studio 2022 with **Desktop development with C++** and a Windows SDK, CMake 3.21 or newer with the Visual Studio 2022 generator, and 64-bit Python 3.14. For playback, use 64-bit Windows, a Direct3D 12 GPU and an XInput controller.

Use PowerShell in a short, writable directory. For a new checkout run

```powershell
git clone --recursive https://github.com/Revan67/ThirdAge-Recomp.git
Set-Location ThirdAge-Recomp
py -3.14 -m venv .venv
.\.venv\Scripts\python.exe -m pip install capstone==5.0.9
```

If you already cloned the project, run `git submodule update --init --recursive` in the project root before creating the environment. If you have local changes to the runtime, use a fresh clone. If the Python launcher is unavailable, use `python -m venv .venv` with 64-bit Python 3.14 on PATH. The tested interpreter was 3.14.5. Capstone package 5.0.9 reports module version 5.0.7.

Copy your own extracted Xbox disc contents under `dump\game_files`. Keep the original directory structure. Check that these files are directly under the indicated paths.

```text
dump\game_files\default.xbe
dump\game_files\data\loadonce.scx
dump\game_files\data\game\
dump\game_files\data\movies\
```

The build needs only `default.xbe`. Playing needs the complete extracted filesystem. The script checks the [supported version](README.md#verified-reference-input). A raw ISO placed in the folder won't work.

From the project root, run the build.

```powershell
.\scripts\build.ps1
```

The first run checks inputs, imports Capstone, generates code and compiles a Release x64 executable with two jobs. To preview commands first, use `-DryRun`. Use `-Generator "Visual Studio 17 2022"` to select that generator explicitly, `-Jobs 1` for lower CPU load or `-Debug` for a Debug build. Keep the build tree private.

Combined D3D12 is the only gameplay configuration. Older commands with `-CombatCandidate -Collector Combined` are compatibility aliases for this same build and output directory. If you are upgrading from an older checkout, run the first build and update any shortcuts to the executable above.

## Launch the Release build

Connect your controller. Use a fresh PowerShell window at the repository root. This baseline uses native XInput, muted audio and the projective edge rule from the opening battle tests.

```powershell
$env:THIRDAGE_SAVE_DIR = Join-Path $PWD 'build\tester-saves'
New-Item -ItemType Directory -Force -Path $env:THIRDAGE_SAVE_DIR | Out-Null
$env:RECOMP_AUDIO_MUTE = '1'
$env:RECOMP_NV2A_PROJECTIVE_EDGE_RULE = '1'
$env:THIRDAGE_DISPLAY_MODE = 'windowed'
.\build\gameplay\cmake\Release\third_age_recomp.exe
```

Leave `RECOMP_USB` completely unset. Even `0` selects USB. Leave global color-mask overrides and `THIRDAGE_SOFTWARE_RENDERER` unset for play. Setting `THIRDAGE_SOFTWARE_RENDERER=1` explicitly selects the software path for developer analysis only. The launcher clears that variable before starting the game.

Run directly without piping output. Use the same save path again after a full exit. Back it up before changing versions. Never point it at your only copy of a save.

For a [native game log](src/game_log.h), run these two commands from the project root before launching the executable. Use a fresh filename for each run. The launcher sets its own log path automatically.

```powershell
New-Item -ItemType Directory -Force -Path .\logs | Out-Null
$env:THIRDAGE_GAME_LOG = Join-Path $PWD ("logs\game-{0}.log" -f [guid]::NewGuid())
```

The [display settings](src/display.h) accept `windowed` (default), `borderless` and `fullscreen`. Fullscreen requests 1920×1080 and falls back to borderless if the mode switch fails. The [English title overlay](src/title_present.h) draws New Game, Load Game and More with the original font in a 1440×1080 viewport. The game still uses a 640×480 framebuffer for other scenes and guest reads.

For a separate listening pass, remove the mute setting with `Remove-Item Env:RECOMP_AUDIO_MUTE -ErrorAction SilentlyContinue` and relaunch. Keep the first pass muted while audio balance is under review.

Read the [tester guide](docs/TESTING.md) before starting New Game. The [controller guide](docs/CONTROLLER_BRINGUP.md) covers missed inputs and drift.

## Repeat builds and troubleshooting

Close the game. If the first build generated code for the same inputs, reuse it with

```powershell
.\scripts\build.ps1 -SkipAnalysis
```

This checks the generation stamp, verifies the steering code and stages the gameplay sources again. A change to the runtime pin, either compiler patch, the seed list or the manual overrides requires fresh generation.

| Symptom | Next step |
| --- | --- |
| Missing or stale generated sources, failed steering check or interrupted first run | Back up any saves inside the build directory. Move only `build\gameplay` aside and repeat the first build without `-SkipAnalysis`. |
| Wrong runtime revision | Check `git submodule status`. Initialize the pinned revision in a clean clone. |
| Unsupported XBE | Compare `Get-FileHash .\dump\game_files\default.xbe` with the reference SHA-256. |
| CMake cannot find the generator | Check `cmake --help` for Visual Studio 17 2022 and install the C++ workload and Windows SDK. |
| Menus or movies fail after a successful build | Check the full disc tree and launch from the project root. Verify the executable path before reporting the issue. |

## What the script uses

The script checks the XboxRecomp submodule at `d6c032e16a0f247ff19e1171ed959229370400f5` and copies that commit to `build\gameplay\xbox`. It applies the [flag join](scripts/xboxrecomp-flag-joins.patch) and [packed RSQRTPS](scripts/xboxrecomp-rsqrtps.patch) patches in that private copy before generation. Disassembly includes the library sections and [seed list](config/seed_functions.json). Generation excludes [manual overrides](src/recomp_manual.c).

The [steering check](scripts/verify_steering.py) requires all four packed vector normalization sites. The script then stages three sets of changes in order.

1. [prepare_clean_audio.py](scripts/prepare_clean_audio.py) prepares the guest callbacks, guarded audio service, transition ordering and title font hooks. The [game defaults](src/main.c) and [binding guard](src/gp_binding_snapshot.h) service each validated GP command while its mapping remains active. The transfer budget resets only after successful writeback.
2. [prepare_renderer.py](scripts/prepare_renderer.py) prepares the [D3D12 renderer](src/d3d12/), including depth-only draws, menu handling and title glow.
3. [prepare_gameplay.py](scripts/prepare_gameplay.py) stages audio register reads, [per-voice resampling and dry stereo output](scripts/prepare_voice.py), display modes and English title text from [src](src/). The stereo mix uses a linked limiter. Playback quality and effects balance still need listening tests.

The build also includes the battle camera and memory allocator changes. No Xbox SDK or private research directory is required.

## Host regression tests

After a Release build, run these eight checks without launching the game. Make sure both `cmake` and `ctest` are on PATH. Visual Studio also provides `ctest.exe` in its CMake tools directory. The depth and two projective cases use the Windows WARP software adapter. They compare bounded and full transfers, including guest padding and packed rows. The other tests cover memory reuse, camera framing, strips, material reuse and callback ordering.

```powershell
$cm = 'build\gameplay\cmake'
cmake --build $cm --config Release --parallel 2 --target test_battle_camera test_contiguous test_depth_only test_projective_bounds test_short_strips test_group_material test_vblank_delivery
ctest --test-dir $cm -C Release --output-on-failure -R '^test_(battle_camera|contiguous|depth_only|projective_bounds|projective_packed|short_strips|group_material|vblank_delivery)$'
```

For audio resource, save flush, command progress and native input checks, run the following in the same source checkout.

```powershell
cmake -S tests/audio_resource -B build/audio-check -G "Visual Studio 17 2022" -A x64
cmake --build build/audio-check --config Release --parallel 2
ctest --test-dir build/audio-check -C Release --output-on-failure
cmake -S tests/native_input -B build/input-check -G "Visual Studio 17 2022" -A x64
cmake --build build/input-check --config Release --parallel 2
.\build\input-check\Release\native_input_test.exe
```

These checks do not cover physical input, GPU performance or progression. Follow the [playtest routes](docs/TESTING.md) separately.
