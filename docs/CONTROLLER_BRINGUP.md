# Controller guide

## Current input coverage

Use a physical XInput controller with the launcher or the [developer launch settings](../BUILD.md#launch-the-release-build). An earlier run on the former Standard build reached Idrial with a physical controller. The v0.2.12 combat replay used scripted input.

The launcher and developer builds share a [steering check](../scripts/verify_steering.py) for the packed `RSQRTPS` translation at four places in the generated code. We still need hands-on checks of stick response in exploration. Include your launcher version or source revision when reporting results.

## Check input

1. Connect the controller before launch. Use one input device for the first pass. The launcher clears `RECOMP_USB` for the game. For a direct launch, leave it unset. Even `0` selects USB.
2. Move the menu highlight once, release and confirm the highlighted choice. Check that one press produces one action. If you open the cutscene menu, press **Start** to leave it.
3. In exploration, move with the left stick, turn with the right and release them separately. Try partial deflection, diagonals and a slow turn near foliage.
4. Enter combat, select a target, cancel, then confirm an attack. Check that control returns after the cut and that movement stops when the stick is centered.
5. Advance through both reward screens, then open and close the party menu. Check that both sticks respond again in exploration.

If movement continues, record which stick was released, the direction, the scene and whether it repeats after a fresh launch. Note any input translation software or second controller. Report camera clipping separately from unwanted movement using the [tester guide](TESTING.md).
