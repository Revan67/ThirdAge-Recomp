# Playability roadmap

The intro is stable enough to bring in testers. Keep it as a quick regression check while expanding coverage into the wider game.

## Active gate — Eregion progression and persistence

1. Play on a clean [Combined build](../BUILD.md#first-build) with physical XInput. Check both sticks, navigation around bends and camera visibility.
2. Complete a fight beyond the opening, collect rewards and regain control in exploration. Try basic Attack and Guardian Strike as finishing blows.
3. Save to a new slot in isolated storage. Exit fully, restart, reload and compare location, party, inventory and progression. Continue to the next transition.

An existing Elven Outpost save covers loading only. Track new-slot persistence separately. Prioritize issues that block progress, obscure a prompt or put saves at risk.

## Follow-up — guest memory capacity

Keep the 64 MiB contiguous window for now. Revisit capacity after long sessions with repeated menu, movie, area and battle transitions. Distinguish fragmentation from peak live use and account for storage reserved for audio and graphics. If a valid workload still runs out of space, evaluate a larger pool separately against the same route.

## Broader playability acceptance routes

Expand to other areas, party members, abilities, scripted events and successive save points. Check for delays and missing scenery after loading. Track sustained frame pacing against a 30 FPS target, with short cuts reported separately. Verify audio in its own pass. Record the furthest successful milestone and the first blocker for each route.

Use the [coverage matrix](GAMEPLAY_COVERAGE.md) to pick a gap and the [tester guide](TESTING.md) to report it.
