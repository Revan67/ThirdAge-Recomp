# Playability roadmap

The intro is stable enough to bring in testers. Keep it as a quick regression check while expanding coverage into the wider game.

## Active gate — Eregion progression and persistence

1. Use the launcher or a fresh [developer build](../BUILD.md#first-build) with physical XInput. Record the version and check both sticks, navigation around bends and camera visibility.
2. Play through the one-, two- and three-Orc fights on the same build. Try basic Attack and Guardian Strike as finishing blows. Check both reward screens and the return to exploration.
3. Visit the Elven Outpost save point. Open and close the party menu, save to a new slot in isolated storage and enter the Waystation in the same session. Check the cutscene, quest prompts and return of control.
4. After saving finishes, exit fully, restart and reload that slot. Compare location, party, inventory and progression. Continue to the next transition.

The earlier Waystation run demonstrated a slot write. The v0.2.12 offline upgrade preserved existing save files. Neither check established that a newly written slot restores the same state after a restart. Prioritize issues that block progress, obscure a prompt or put saves at risk.

## Performance and sound

Repeat the [v0.2.12 checks](STATUS.md) on a first launch and again on a repeat run. Separate a one-off pause at impact or victory from persistently slow reward menus. Include the storage type, last move, party member and time of the pause. In a separate low-volume pass, check speech near water and after combat. Muted replays leave the mix untested.

## Follow-up — guest memory capacity

Keep the 64 MiB contiguous window for now. Revisit capacity after long sessions with repeated menu, movie, area and battle transitions. Distinguish fragmentation from peak live use and account for storage reserved for audio and graphics. If a valid workload still runs out of space, evaluate a larger pool separately against the same route.

## Broader playability acceptance routes

Expand to other areas, party members, abilities, scripted events and successive save points. Check for delays and missing scenery after loading. Track sustained frame pacing against a 30 FPS target, with short cuts reported separately. Verify audio in its own pass. Record the furthest successful milestone and the first blocker for each route.

Use the [coverage matrix](GAMEPLAY_COVERAGE.md) to pick a gap and the [tester guide](TESTING.md) to report it.
