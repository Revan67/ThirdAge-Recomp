# The Third Age launcher for Windows

**Have a complete portable ZIP?** Follow the [player guide](Player/README.md). Setup and play work offline from your own supported Xbox copy. Only an update request contacts GitHub.

**Working from source?** This directory contains the WPF application, disc importer, local build service, diagnostics, updater, packaging tools and tests. The [v0.2.12 results](../docs/STATUS.md#local-v0212-checks) describe a local playtest. GitHub source archives omit the portable toolchain and game data.

## Build the interface

Use x64 Windows and the .NET 10 SDK. From the repository root run

```powershell
dotnet publish .\launcher\ThirdAgeLauncher.csproj -c Release -m:2 -o .\build\offline-ui
```

The resulting `ThirdAgeLauncher.exe` includes the .NET runtime. **Play** also needs the files in a complete portable package. Keep any installation you use for updates outside the source checkout.

## Installation flow

1. [Disc import](Import/README.md) reads a local ISO, XISO or extracted folder. It checks the North American version 8 executable, verifies the required data directories and stages the game under `dump/game_files` without replacing existing data.
2. **Play** checks the release, hand-written source, XBE and cached EXE. A fresh build copies the allowlisted inputs and manifest-listed tools into a unique `build/launcher/tmp-*` folder. Tool digests are checked before execution. Only Windows System32 is placed on the child PATH. The compiler gets its own private bin directory and System32.
3. [The embedded generator](PortableTools/README.md) runs on the local XBE. The existing shared-entry, audio and camera staging scripts prepare the guest units. `Portable/compile.py` compiles those units with two Clang workers and links them with the Combined D3D12 host libraries using LLD. The completed executable moves to `build/launcher/<id>/third_age_recomp.exe`. An atomic pointer selects it for subsequent launches. Cancellation or a failed update preserves the previous result.
4. Launch uses native XInput, a separate `saves` folder and no redirected game output. Audio starts muted. [GitHub Releases updates](Update/README.md) replace managed files and handle rollback. The first move from the old developer-tools prototype requires a fresh extraction.

## Assemble a local playtest package

Complete the [developer build](../BUILD.md#first-build) and publish the interface above first. Put Ninja and the Windows x64 LLVM-MinGW UCRT 20260616 package with LLVM 22.1.8 on PATH. Check that `Get-Command clang.exe` selects that toolchain. Work from the repository root. These are maintainer dependencies.

The [generator assembler](PortableTools/README.md) downloads pinned Python and Capstone inputs on first use. The host assembler uses `build/gameplay/recomp/gen` as a private staging reference. It selects the host libraries, three handwritten entry objects and required compiler headers. Generated guest units stay on the development machine. Use fresh output directories for every assembly.

```powershell
.\.venv\Scripts\python.exe -B .\launcher\PortableTools\assemble.py --out build\portable-py\bundle
.\.venv\Scripts\python.exe -B .\launcher\PortableTools\check.py
.\.venv\Scripts\python.exe -B .\launcher\Portable\assemble.py --work build\portable-host --out build\portable-bundle
.\.venv\Scripts\python.exe -B .\launcher\Update\package_release.py --tag v0.2.12 --launcher .\build\offline-ui\ThirdAgeLauncher.exe --allowlist .\launcher\release-files.json --base . --portable .\build\portable-bundle --player-docs .\launcher\Player --output .\build\ThirdAge-Portable-v0.2.12
```

The developer build and the portable host both stage the same gameplay code from scripts and src. The portable compiler still needs a dispatch declaration, thread-local register declarations, an allocator acquire read and inbox XInput 1.4 and XAudio 2.8 linkage. The shared runtime includes APU register decoding, voice resampling, linked stereo limiting, continuous guarded audio commands, native input, title text, display and diagnostics. The launcher removes software and analysis overrides before Play. Keep notices with the package and review redistribution requirements before a public release.

The assembler checks all four steering sites in the private generated code and verifies the generator patches. It fingerprints the gameplay inputs before compiling. Both assembly and packaging check the exact fingerprint and reject mismatched audio, input, native UI, renderer or compiler components. Use a fresh host and generator after source changes. Rebuild the complete ZIP for testers.

## Diagnostics

The portable launcher writes timestamped session logs under `logs/`. It records local setup steps, settings, game build ID, exit status and a snapshot of the kernel log when available. `THIRDAGE_GAME_LOG` gives the native player a fresh file for stdout and stderr, without pipes. The game checks the 8 MiB limit twice per second. A final exception record can include a module-relative instruction offset, thread, affected address and access type.

Export diagnostics in Settings saves up to three recent sessions in a filtered ZIP capped at 24 MiB before compression. Only recognized logs and a system summary are eligible. Five recent logs of each type are retained locally. Exports remain until the user removes them. Review ZIP contents before sharing. Raw files and memory dumps stay private.

## Display

The portable host uses [display.h](../src/display.h) in the isolated framebuffer build. The launcher passes `THIRDAGE_DISPLAY_MODE` as `windowed`, `borderless`, or `fullscreen`. The frame retains its original 4:3 aspect ratio. See [the tester guide](Player/README.md) for mode behavior and limitations.

## Artwork

The public build draws [a vector landscape](Landscape.cs) and a text title. A local build with both `launcher/Artwork/Eregion.png` and `launcher/Artwork/Title.png` embeds those images instead. Leave the overrides out of public builds. The preview uses the same selection and writes local PNGs for setup, Play, settings and different window sizes. The Play check requires an existing supported import under `dump/game_files`. It reads the import without starting the game.

```powershell
Push-Location launcher\Preview
dotnet run -c Release --project Preview.csproj -- (Resolve-Path ..\..).Path
Pop-Location
```

## Title rendering

The portable player observes font registration and A8 cache writes while the game runs. It reads the original PFR2 face from guest memory and rasterizes the three English title choices in a 1440 × 1080 viewport. The title draw capture follows the live masks, tints, shadows and selection. If any required draw is missing or the font cannot be decoded, the presenter uses the original frame. The rest of the game retains its guest rendering resolution. The D3D12 and scalar renderers both filter the title glow within its 64 × 64 source rectangle.

## Validation

Run these synthetic suites from the repository root without game media. Each uses its own working directory. The [updater checks](Update/README.md#offline-checks) include rollback, process restart and packaging.

```powershell
Push-Location launcher\Import
dotnet run -c Release --project ImportTests.csproj
Pop-Location
Push-Location launcher\BuildService
dotnet run -c Release --project Tests.csproj
Pop-Location
Push-Location launcher\Diagnostics\Tests
dotnet run -c Release --project Tests.csproj
Pop-Location
```

Keep generated logs and test installations private. For the native suites below, use the developer environment and LLVM-MinGW from the repository root.

- Run `.\.venv\Scripts\python.exe -B launcher\Portable\tests\run_voice.py` after staging the gameplay build. It exercises six input rates, dry stereo routes, the limiter, source cursor and staged APU compilation.

- Run `.\.venv\Scripts\python.exe -B launcher\Portable\tests\run_title.py` from the project root with the supported local disc files and Clang. It tests font loading, coverage, fallback and the native compositor.

- Run `.\.venv\Scripts\python.exe -B launcher\Portable\tests\run_apu.py` with Clang on PATH to test the audio MMIO decoder against the startup instruction and operand variants.
- Run `.\.venv\Scripts\python.exe -B launcher\Portable\tests\run_display.py` to check presentation geometry, the window title and simulated monitor changes.
- Run `.\.venv\Scripts\python.exe -B launcher\Portable\tests\run_game_log.py` for detached output, path checks, simulated exceptions and rollover. The diagnostics suite above covers ZIP filtering, kernel snapshots, crash details and retention.
- The host assembler runs the camera, allocator, WARP renderer, strip, material reuse and vblank tests.

### Offline installation

Set `$iso` to the full path of your own supported disc image. The [offline harness](Validation/Program.cs) requires a fresh test folder. It imports the actual game, validates release hashes, builds without installed development tools on PATH and checks reuse and cleanup. It does not launch the game.

```powershell
dotnet publish launcher\Validation\Offline.csproj -c Release -m:2 -o build\offline-validator
.\build\offline-validator\Offline.exe .\build\ThirdAge-Portable-v0.2.12\ThirdAge-windows-x64.zip $iso .\build\offline-test
```

For an offline upgrade test, pass a newer local ZIP, `--upgrade` and a previously prepared **disposable** installation with its own saves folder. This replaces the test installation's managed files, compares hashes of the imported data and saves, then rebuilds and checks reuse. The test calls staging and commit directly. It skips the GitHub request and process restart. Keep the temporary update backup until verification is complete.

Use `--quick-upgrade` in place of `--upgrade` for repeat testing on a slow volume. This still verifies all release files. It checks sizes and last-write timestamps in place of hashes for imported and save files over 1 MiB, except for the game XBE and settings which always receive full hashes. Only the regular upgrade test compares every protected file byte for byte.

Use a fresh test folder on a volume with enough room for a second extracted copy. A full test installation contains private files. Only the clean ZIP is a candidate for tester distribution. Verify a muted start with **Play** separately. A workstation test with development tools removed from PATH does not prove compatibility with every Windows install or confirm full campaign stability.
