# The Lord of the Rings: The Third Age — Recomp

[![Standard build](https://img.shields.io/badge/standard%20build-Idrial%20arrival%20%28muted%29-107C10)](BUILD.md#standard-d3d12-combat-retest)
[![Local milestone](https://img.shields.io/badge/local%20diagnostic-Eregion%20chest%20%28muted%29-blue)](docs/STATUS.md)
[![Direct3D 12](https://img.shields.io/badge/D3D12-active%20development-blue)](research/d3d12/README.md)
[![Platform](https://img.shields.io/badge/platform-Windows-0078D4?logo=windows)](https://github.com/Revan67/ThirdAge-Recomp)
[![Original hardware](https://img.shields.io/badge/original%20hardware-Xbox-107C10?logo=xbox)](https://en.wikipedia.org/wiki/Xbox_(console))
[![Language](https://img.shields.io/github/languages/top/Revan67/ThirdAge-Recomp)](https://github.com/Revan67/ThirdAge-Recomp)
[![CMake](https://img.shields.io/badge/CMake-3.21%2B-064F8C?logo=cmake)](CMakeLists.txt)
[![Local audio checks](https://img.shields.io/badge/local%20audio%20checks-5455%20passing-brightgreen)](docs/STATUS.md#verification)
[![Issues](https://img.shields.io/github/issues/Revan67/ThirdAge-Recomp)](https://github.com/Revan67/ThirdAge-Recomp/issues)
[![Last commit](https://img.shields.io/github/last-commit/Revan67/ThirdAge-Recomp)](https://github.com/Revan67/ThirdAge-Recomp/commits/main)
[![Stars](https://img.shields.io/github/stars/Revan67/ThirdAge-Recomp?style=flat)](https://github.com/Revan67/ThirdAge-Recomp)

An early-stage static recompilation of the North American original-Xbox release
of *The Lord of the Rings: The Third Age* (`EA-095`, title ID `4541005F`,
version 8) into a native Windows executable.

The goal is playable native Windows execution using original legally supplied
assets, not Xbox hardware reproduction. See the [active playability roadmap](docs/PLAYABILITY_ROADMAP.md)
for gameplay, presentation, audio, controls and save/load acceptance criteria.
The preserved playback build and the local gameplay diagnostic serve separate
validation routes. The diagnostic has reached free exploration and a chest reward in Eregion.

This repository contains project-specific source code and research. Running the
game requires assets from a legally owned copy. Xbox SDKs, game media, extracted
assets, generated game code, and private captures are excluded from Git.

## Workspace governance

This independent project inherits the recomp workspace governance.
Read [project guidance](AGENTS.md) and [migration notes](docs/WORKSPACE_MIGRATION.md)
for preserved-build safeguards and temporary old-path compatibility.

## Current status

**The standard Windows build reached Idrial’s arrival in a muted controller test.**
The test used native XInput, skipped Gandalf’s movie and reached the first
battle with Berethor at 177 HP. Attack and target confirmation led to Wraith
Thrust and Idrial’s entrance. See the [test details](BUILD.md#standard-d3d12-combat-retest).

Two earlier builds have separate results.

- The preserved playback executable reached the menu with audible movies and menu music.
- The muted gameplay diagnostic returned control after the tutorial prompts
  and displayed the 3rd Age Gondorian Scouting Shield reward at the roadside
  chest. Equipment changes and persistence remain unverified.

**Next milestone:** use a physical controller to follow the path beyond the
chest, finish the next encounter and verify the first save after a cold start.
[Gameplay coverage](docs/GAMEPLAY_COVERAGE.md) separates verified actions
from open tests. The exploration results used additional local diagnostic changes.
The audio badge records local regression checks.

### Startup and playback

- Loads the original XBE sections and resolves the title's 117 kernel imports.
- Renders the loading ring, legal splash/logo, EA, THX and New Line movies,
  followed by a textured main menu in the diagnostic framebuffer window.
- Completes the startup command queue in roughly 38 seconds on the development
  machine; this is an observation, not a performance guarantee.
- Produces audible movie and menu audio. A listener reports clean THX, New Line
  and main-menu music after the audio pacing correction.
- Passes 5,455 local APU regression checks in both Debug and Release, covering
  sample delivery, mixer advancement, IRQ status, voice-table backing and
  audio-thread lifecycle.

## Direct3D 12 development

We are actively building a **D3D12 renderer for Windows**. The standard build
uses D3D12 for supported forest and battle draws. The separate gameplay
diagnostic also tests additional effects and shader optimizations. Other draws
still use the software renderer, which also serves as our accuracy reference.
The preserved playback build remains separate.

**30 FPS remains a target.** Performance varies during the overhead forest
shot and combat effects. The battle transition revealed a color-write problem.
Honoring the guest mask restored the forest through the leaves but slowed
battle setup. The global option stays off by default while we investigate
GPU support. See [renderer measurements](research/d3d12/README.md).

The [roadmap](docs/PLAYABILITY_ROADMAP.md) prioritizes progression and saves.
Camera clipping, combat audio balance and sustained frame pacing remain open.

## Documentation

- [Status, limitations and next milestone](docs/STATUS.md)
- [New Game transition and early audio research](docs/NEW_GAME_TRANSITION.md)
- [Native audio candidate and offline effects validation](docs/NATIVE_AUDIO_CANDIDATE.md)
- [First working-audio checkpoint](docs/WORKING_AUDIO_CHECKPOINT.md)
- [Front-end investigation and latest verification](docs/FRONTEND_STATE_TRACE.md)
- [Native/emulator startup comparison](docs/STARTUP_COMPARISON.md)
- [Disc intake and historical bring-up](docs/INTAKE.md)

## Repository layout

| Path | Purpose |
| --- | --- |
| `research/d3d12/` | Experimental live renderer, replay tools and frame comparisons |
| `src/` | Game-specific host entry point and manual recompilation overrides |
| `config/` | Validated analysis seeds |
| `docs/` | Intake notes and technical findings |
| `vendor/xboxrecomp/` | Pinned public runtime/tooling fork |
| `dump/` | Local game executable, extracted assets, and analysis output (ignored) |
| `src/recomp/` | Locally generated recompilation sources (ignored) |

## Requirements

- 64-bit Windows with a D3D12-capable GPU for the default renderer
- Visual Studio 2022 with Desktop development with C++ and a Windows SDK
- CMake 3.21 or newer for the Visual Studio 2022 generator
- 64-bit Python 3 and Capstone (tested with Python 3.14.5 and Capstone 5.0.7)
- Git with submodule support
- A legally owned North American Xbox copy of the game

## Setup

Clone the project and its runtime:

```powershell
git clone --recursive https://github.com/Revan67/ThirdAge-Recomp.git
cd ThirdAge-Recomp
```

Extract your own disc so the executable is located at:

```text
dump/game_files/default.xbe
```

The rest of the extracted disc filesystem belongs beneath
`dump/game_files/` as well. Game data is intentionally excluded by
`.gitignore` and must never be committed or redistributed.

See the [Windows build guide](BUILD.md) for prerequisites, regeneration
and troubleshooting. In a fresh checkout with the matching XBE in place:

```powershell
python -m venv .venv
.\.venv\Scripts\python.exe -m pip install capstone==5.0.7
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Generator "Visual Studio 17 2022"
```

The [script](scripts/build.ps1) applies the [compiler fixes](research/xboxrecomp-flag-joins.patch)
to a private copy of the pinned tools. The Release target is
`build/repro/cmake/Release/third_age_recomp.exe`. The build does not
launch the game or replace the playback executable. The script builds the guarded DSP
command service, gameplay callbacks, scoped event reset and hybrid D3D12
renderer. See [validation scope](BUILD.md#validation-scope) for the
distinction between this build and the separate exploration diagnostic.

Keep the full extracted game in `dump/game_files`. The executable can
locate it from the nested Release directory.
This is a development build, not an installable release. Diagnostic runs should
be bounded and stopped afterward; closing a window must not trigger a relaunch
loop.

## Local regression checks

The current working runtime includes a deterministic audio suite with a silent
fake output sink; it does not require game data or play audio through speakers:

```powershell
cmake -S vendor/xboxrecomp/tests/apu_monitor -B build/tests/apu_monitor -A x64
cmake --build build/tests/apu_monitor --config Release --target apu_monitor_test
.\build\tests\apu_monitor\Release\apu_monitor_test.exe
```

Use `Debug` in both paths/configuration to check that build too. These test
sources are included in the matching runtime submodule revision.
Additional renderer/compiler checks are described in the
[verification notes](docs/STATUS.md#verification).

## Verified reference input

The current research uses a disc matching these Redump values:

| Item | Value |
| --- | --- |
| Disc size | `7,825,162,240` bytes |
| Disc MD5 | `57e3789289a89c860067d3c770e61807` |
| Disc SHA-1 | `bc97495b5702b11c4ae2c0e53d47ab1844dd3e4b` |
| `default.xbe` SHA-256 | `a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d` |

These hashes identify the supported input; they are not links to game data.

## Contributing

Bug reports, documentation fixes and focused pull requests are welcome.
Check [open issues](https://github.com/Revan67/ThirdAge-Recomp/issues) and
the [playability roadmap](docs/PLAYABILITY_ROADMAP.md) before starting.

1. Fork the repository and follow the [Windows build guide](BUILD.md) with
   the pinned submodule. Work on a branch and keep unrelated changes separate.
2. Describe the problem and how to reproduce it. For gameplay bugs include
   the commit, Windows version, GPU, renderer, controller and last visible
   milestone. Say whether audio was muted and which movies you skipped.
3. Run the [relevant checks](#local-regression-checks). In your pull request,
   explain what changed, what you tested and what remains unverified.
4. Review `git diff --cached` and the [privacy rules](#privacy-and-repository-policy).
   Share a short, redacted description of findings. Keep SDK files, game
   content, generated code, saves and private captures out of issues and PRs.

## Privacy and repository policy

Disc dumps, extracted assets, generated binaries, logs, saves, local tools,
editor settings, credentials, signing keys, and machine-specific files stay
outside version control. Before opening a pull request, check `git status` and
confirm that no proprietary or personal data is staged.

The runtime is a separate Git checkout: its changes must be reviewed and
published before updating the parent repository's submodule pointer. A dirty
submodule alone does not carry runtime fixes into a clone.

## Licensing

This project's original code is licensed under **GPL-2.0-or-later**; see
[LICENSE](LICENSE) and [licensing and third-party scope](docs/LICENSING.md).
You may redistribute and/or modify it under version 2 of the GNU General Public
License, or (at your option) any later version. It is provided without warranty.

Third-party components retain their own licenses and copyright notices. The
runtime's existing MIT license is preserved; the imported DSP interpreter and
its adapter are GPL-2.0-or-later. A combined executable containing the GPL core
must meet GPL distribution requirements, not be advertised as MIT-only.
No permission to distribute game data or captured firmware is implied.

## Disclaimer

This is an independent preservation and compatibility research project. It is
not affiliated with or endorsed by Electronic Arts, Warner Bros., Tolkien
Enterprises, Microsoft, or the original developers. No game assets are
provided.

