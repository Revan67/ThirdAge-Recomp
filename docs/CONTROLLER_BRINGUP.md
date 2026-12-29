# Controller guide

## Current input coverage

Use a physical XInput controller with the [Combined launch settings](../BUILD.md#launch-the-release-build). A physical controller reached Idrial in Standard. Newer local routes used scripted input. Hands-on testing beyond the intro is a priority.

## Check input

1. Connect the controller before launch. Use one input device for the first pass. Leave `RECOMP_USB` unset. A value of `0` still selects USB.
2. Move the menu highlight once, release and confirm the highlighted choice. Check that one press produces one action.
3. In exploration, move with the left stick, turn with the right and release them separately. Try partial deflection, diagonals and a slow turn near foliage.
4. Enter combat, select a target, cancel, then confirm an attack. Check that control returns after the cut and that movement stops when the stick is centered.

If movement continues, record which stick was released, the direction, the scene and whether it repeats after a fresh launch. Note any input translation software or second controller. Report camera clipping separately from unwanted movement using the [tester guide](TESTING.md).
