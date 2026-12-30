# The Lord of the Rings: The Third Age — Recomp

[![Intro stable](https://img.shields.io/badge/intro-stable-28794d)](docs/STATUS.md)
[![Testers welcome](https://img.shields.io/badge/wider_playtesting-testers_welcome-2766a4)](docs/TESTING.md)
[![Windows x64](https://img.shields.io/badge/Windows_x64-Direct3D_12-0078D4)](BUILD.md)

**The intro is stable on the routes we've tested. We're opening up wider game testing and welcome testers.** We're especially interested in what happens after the opening battle when you explore Eregion, finish encounters and reload a new save.

This project recompiles the North American original Xbox version of *The Lord of the Rings: The Third Age* into a native Windows executable. It uses Direct3D 12 and the assets from your own disc. The full campaign is still unverified.

## Start playing

Use a Windows x64 PC with a D3D12 GPU, a physical XInput controller and your own [supported Xbox copy](#verified-reference-input). The launcher and the source build share one **Combined D3D12** gameplay configuration.

| What you have | Where to start |
| --- | --- |
| A complete portable playtest ZIP | Extract the whole ZIP to a writable folder. Open `ThirdAgeLauncher.exe`, select **Add ISO** or **Choose folder**, then **Play**. The [launcher guide](launcher/Player/README.md) covers first setup, saves and updates. The package includes the tools to build locally. |
| A source checkout and your extracted game | Follow the [Windows build guide](BUILD.md#first-build). Run `.\scripts\build.ps1` from the repository root, then [launch with isolated saves](BUILD.md#launch-the-release-build). |
| A source checkout to work on the launcher | Start with the [WPF launcher and package instructions](launcher/README.md). You can build the interface and run synthetic tests without a disc. |

**v0.2.12** is the latest locally tested launcher version. GitHub's **Download ZIP** contains source. A playable portable installation also needs the toolchain and manifest from a complete playtest package. A commit to this repository does not trigger an update.

Start muted for the first pass. Pick a [playtest route](docs/TESTING.md) and [report your result](https://github.com/Revan67/ThirdAge-Recomp/issues). A successful save and reload is useful, too.

## What works so far

The opening Ringwraith fight and Idrial's arrival are our baseline. Local runs reached Eregion, fought groups of one, two and three Orcs, and advanced through the level-up and reward screens. A separate run loaded an Elven Outpost save and entered the Elven Waystation.

Recent work targets combat pauses, forest rendering behind rewards, audio continuity and the battle camera. The English title choices render at 1080p. Other screens and 3D scenes retain the original framebuffer. Please check the three-Orc rewards, movement with a physical controller, water and dialogue balance, and reloading a fresh save. See [current results](docs/STATUS.md#local-v0212-checks) and the [coverage matrix](docs/GAMEPLAY_COVERAGE.md) for the limits of those tests.

## Verified reference input

Use the North American Xbox release, **EA-095**, title ID `4541005F`, version **8**. The build checks the extracted executable.

| Item | Reference value |
| --- | --- |
| Full disc size | 7,825,162,240 bytes |
| Disc MD5 | `57e3789289a89c860067d3c770e61807` |
| Disc SHA-1 | `bc97495b5702b11c4ae2c0e53d47ab1844dd3e4b` |
| `default.xbe` SHA-256 | `a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d` |

## Contributing

Start with the [documentation index](docs/README.md) and [playability roadmap](docs/PLAYABILITY_ROADMAP.md). Focused fixes, reproducible bug reports and documentation improvements are welcome. Keep dumps, assets, generated game code, builds, saves, research and private logs out of commits and issue attachments. The launcher exports diagnostics locally. [Review and redact them](docs/TESTING.md#diagnostics-and-privacy) before sharing any details.

Original project code is [GPL-2.0-or-later](LICENSE). See [licensing and distribution](docs/LICENSING.md) for third-party notices and scope. This unofficial project has no affiliation with or endorsement from Electronic Arts, Warner Bros., Tolkien Enterprises, Microsoft or the original developers. No game content is provided.
