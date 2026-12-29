# Project status

**December 29, 2026 Â· Stable intro Â· Wider playtesting open**

The opening sequence is now a regression check. Testers can help most by playing past Idrial's arrival, exploring Eregion and following new saves across full exits.

## Current Windows results

- **Opening.** New Game progressed through the Ringwraith battle, Wraith Thrust and Idrial's arrival. The close-up can still dip below 30 FPS.
- **Exploration.** Local runs reached free movement and a chest reward. Loading an existing Elven Outpost save separately returned to exploration. The D3D12 path now handles more of the terrain after loading.
- **Menus.** The green background disappeared in the tested load list, battle hints and target selection. The list remained responsive during extended viewing. Hint transitions can still overlap.
- **Combat.** Local tests cleared one-, two- and three-Orc encounters. During basic Attack and Guardian Strike, the camera kept the attacker in view through impact and recovery on the retested route. A close-up can still crop the edge of a character.
- **Memory.** Released guest pages are reusable. The allocator still needs repeated area, battle and save transitions over longer sessions.

## Build validation

A clean Combined Release build completed with the pinned runtime. All six [host tests](../BUILD.md#host-regression-tests) passed, along with the separate native input, audio resource, save flush and writer guard checks. MSVC warns about unconditional recursion in generated function `sub_0017F840` (C4717). Whether normal play reaches that path is unknown.

## What remains open

Most recent checks used scripted input and muted audio on local Windows builds. Some used a local steering change that differs from clean code generation. An earlier Standard run used a physical controller through Idrial's arrival. Please test both sticks on **Combined**. We still need a new-slot save followed by a full exit, relaunch and state comparison on the public build.

These results cover selected routes and hardware. Full campaign progression, sustained performance, audio quality and later battles remain open. See the [coverage matrix](GAMEPLAY_COVERAGE.md) and [tester guide](TESTING.md).
