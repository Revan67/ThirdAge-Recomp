# The Lord of the Rings: The Third Age — Recomp

[![Intro stable](https://img.shields.io/badge/intro-stable-28794d)](docs/STATUS.md)
[![Testers welcome](https://img.shields.io/badge/wider_playtesting-testers_welcome-2766a4)](docs/TESTING.md)
[![Windows x64](https://img.shields.io/badge/Windows_x64-Direct3D_12-0078D4)](BUILD.md)

**The intro is stable on the routes we've tested. We're opening up wider game testing and welcome testers.** We're especially interested in what happens after the opening battle when you explore Eregion, finish encounters and reload a new save.

This project recompiles the North American original Xbox version of *The Lord of the Rings: The Third Age* into a native Windows executable. It uses Direct3D 12 and the assets from your own disc. The full campaign is still unverified.

## Start playing

1. Bring your own extracted game files, a Windows x64 PC with a D3D12 GPU and an XInput controller.
2. Follow the [Windows build guide](BUILD.md#first-build) for the **Combined** profile. This is a source build and requires Visual Studio's C++ tools and Python.
3. [Launch with isolated saves](BUILD.md#launch-the-release-build). Start muted for the first pass.
4. Pick a [playtest route](docs/TESTING.md) and [report your result](https://github.com/Revan67/ThirdAge-Recomp/issues). A successful save and reload is useful, too.

## What works so far

The opening Ringwraith fight and Idrial's arrival are our baseline. Local Windows runs have also reached exploration, cleared groups of one, two and three Orcs, and reached victory and level-up. A separate run loaded an existing Elven Outpost save.

Look out for tight battle shots, short frame-rate drops, overlapping hint text and scenery that changes as you turn. Audio, controller steering and save persistence need more coverage. See [current status](docs/STATUS.md) and the [coverage matrix](docs/GAMEPLAY_COVERAGE.md) for the limits of those results.

## Verified reference input

Use the North American Xbox release, **EA-095**, title ID `4541005F`, version **8**. The build checks the extracted executable.

| Item | Reference value |
| --- | --- |
| Full disc size | 7,825,162,240 bytes |
| Disc MD5 | `57e3789289a89c860067d3c770e61807` |
| Disc SHA-1 | `bc97495b5702b11c4ae2c0e53d47ab1844dd3e4b` |
| `default.xbe` SHA-256 | `a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d` |

## Contributing

Start with the [documentation index](docs/README.md) and [playability roadmap](docs/PLAYABILITY_ROADMAP.md). Focused fixes, reproducible bug reports and documentation improvements are welcome. Keep dumps, assets, generated game code, builds, saves, research and private logs out of commits and issue attachments.

Original project code is [GPL-2.0-or-later](LICENSE). See [licensing and distribution](docs/LICENSING.md) for third-party notices and scope. This unofficial project has no affiliation with or endorsement from Electronic Arts, Warner Bros., Tolkien Enterprises, Microsoft or the original developers. No game content is provided.
