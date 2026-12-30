# Project status

**The intro is stable on tested Windows routes. Wider playtesting is open.**

The opening sequence is now a regression check. Testers can help most by playing past Idrial's arrival, exploring Eregion and following new saves across full exits.

## Shared gameplay build

The Windows launcher and [developer build](../BUILD.md#what-the-script-uses) share the Combined D3D12 configuration. They include the steering correction, per-voice resampling, a dry stereo mix, continuous guarded audio updates and three display modes. The 1080p text overlay covers the three English title choices. The logo, other menus and 3D scenes retain the original 640 × 480 framebuffer.

The repository contains launcher source. **v0.2.12** identifies the local build used for testing. Publishing a portable package and testing online updates are separate steps.

## Local v0.2.12 checks

The gameplay measurements came from muted, instrumented Windows replays with scripted inputs and isolated saves. The two routes used the same D3D12 renderer. The final replay with sound preloading went through the first Orc rewards. The longer route through the three-Orc encounter ran before that change.

| Check | Observation | Remaining test |
| --- | --- | --- |
| First Orc fight through Experience Earned | The worst frame was 570 ms with v0.2.11 and 50.5 ms with v0.2.12. A 555 ms sound read accounted for most of the earlier frame. | The victory sound differed between runs. Repeat with other attacks, storage devices and a cold file cache. |
| Three-Orc rewards | Alternating blocks on a stationary Experience Earned screen averaged 19.33 FPS with terrain grouping and bounded transfers disabled and 26.73 FPS with both enabled. Treasure Acquired improved from 19.18 to 25.97 FPS. | Repeat the full route with sound preloading. Sustained 30 FPS remains a target. |
| Offline launcher upgrade | A separate v0.2.11 installation upgraded with developer tools hidden. All 425 managed files matched the package. The six copied save and settings files retained their hashes. Repeat Play reused the executable. | The check used size and timestamp for large imports. Online updates and a full save, restart and reload require separate tests. |

All eight local [host regression cases](../BUILD.md#host-regression-tests) passed, including two memory layouts for bounded surface transfers. These tests cover implementation behavior. GPU performance and physical input need in-game checks.

## Eregion rendering

The D3D12 renderer now handles large reward panels after the opening battle. It recognizes terrain on the approach to the Elven Outpost during New Game as well as on a direct load. The save point glow and matching battle particles use the same GPU path. Small or incompatible draws keep their existing handling to preserve draw order and blending.

The renderer now groups two more forest texture sizes on the GPU behind the three-Orc rewards. It limits eligible transfers to the area each draw can cover and draws more of the level-up effects on the GPU. Depth and stencil still use full D3D12 plane copies.

The [background reader](../src/eregion_read_ahead.h) preloads 45 MiB of selected combat, speech and victory sounds into the Windows file cache per pass. It also warms another 256 KiB of Eregion sound for the transition to Idrial. Other sounds and video reads can still cause pauses. The [tester guide](TESTING.md) explains how to match a pause to the game log.

## Elven Waystation

In v0.2.8 the audio service stopped after 12 updates and left the game waiting at the Waystation. The v0.2.9 fix keeps servicing commands while the audio mapping is valid. A muted test loaded a copied Outpost save, wrote a new slot, opened the party menu and entered the Waystation. The cutscene played, the quest completed and movement resumed. A separate menu test completed 93 updates on the same mapping.

## Earlier Windows results through December 29, 2026

These observations come from separate local builds. Use them as regression checks when testing a new package.

- **Opening.** New Game progressed through the Ringwraith battle, Wraith Thrust and Idrial's arrival. The close-up can still dip below 30 FPS.
- **Exploration.** Local runs reached free movement and a chest reward. Loading an existing Elven Outpost save separately returned to exploration. The D3D12 path now handles more of the terrain after loading.
- **Menus.** The green background disappeared in the tested load list, battle hints and target selection. The list remained responsive during extended viewing. Hint transitions can still overlap.
- **Combat.** Local tests cleared one-, two- and three-Orc encounters. During basic Attack and Guardian Strike, the camera kept the attacker in view through impact and recovery on the retested route. A close-up can still crop the edge of a character.
- **Memory.** Released guest pages are reusable. The allocator still needs repeated area, battle and save transitions over longer sessions.

## Source build checks

A clean Windows x64 source build using the pinned runtime and both compiler patches produced the Combined D3D12 Release executable. The eight [host regression cases](../BUILD.md#host-regression-tests), four audio and save cases and 1,833 synthetic input checks passed. MSVC still warns about unconditional recursion in generated function `sub_0017F840` (C4717). Whether normal play reaches that path is unknown.

The public launcher built with the vector landscape. Synthetic tests covered import, first-build caching and cancellation, diagnostic filtering, update rollback and restart. A separate packaging check staged 7,015 synthetic tool files. The optional filesystem link checks depend on host permissions. The tests use local packages and do not exercise a live GitHub update.

## What remains open

Most of the earlier checks used scripted input and muted audio. Some used a local steering change. A physical controller reached Idrial's arrival on the former Standard build. Please check both sticks on the shared build. Listen separately for water or effects masking dialogue. We still need a new-slot save followed by a full exit, relaunch and state comparison on that same build.

These results cover selected routes and hardware. Full campaign progression, sustained performance, audio quality and later battles remain open. See the [coverage matrix](GAMEPLAY_COVERAGE.md) and [tester guide](TESTING.md).
