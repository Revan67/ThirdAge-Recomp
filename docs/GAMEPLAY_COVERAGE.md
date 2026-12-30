# Gameplay coverage

## Windows regression checks

The opening is stable on tested routes. These observations come from separate Windows builds and saves. Versions identify local playtests. We have yet to complete a continuous campaign.

| Area | Observed locally | Next test on the shared build |
| --- | --- | --- |
| Launcher | An offline upgrade from v0.2.11 to v0.2.12 preserved the tested saves and settings. Repeat Play reused the executable. | Check first setup, repeat Play and display settings. Record the build version and any setup errors. |
| Intro and opening battle | New Game through Idrial's arrival | Check title text and glow, then repeat the opening with physical input |
| Load Game and UI | Existing Elven Outpost slot loaded, green panels cleared on the tested screens | Scroll multiple slots, open hints and switch targets |
| Eregion | Movement, turning and a chest reward | Check both sticks, slopes, foliage and area boundaries |
| Combat | The v0.2.12 replay reached the first Orc rewards without the earlier half-second stall. | Repeat from a fresh start. Record the move, time and duration of any pause. |
| Three-Orc rewards | The same renderer reached victory, level-up, both reward screens and exploration before the final sound preloading change. | Repeat all three fights with the final changes. Watch the effects and forest behind each reward screen. |
| Camera | Basic Attack and Guardian Strike impact and recovery retested | Check close angles, a falling target and other abilities |
| Elven Waystation | After the v0.2.9 audio fix, a local run saved near the Outpost, entered the Waystation, cleared the quest prompts and regained movement. | Approach from New Game. Open the party menu, save and enter without restarting. |
| Persistence | An existing Elven Outpost save loaded and a separate slot was written. | Create a new slot, exit fully, relaunch, reload that slot, compare state and continue. |
| Audio | Muted runs provide no listening evidence | Compare dialogue with water and combat effects, and check for sudden level changes |
| Later campaign | No full-game result | Record new encounters, transitions and the furthest point reached |

Use the [test routes](TESTING.md) to report results. [Current status](STATUS.md) explains the build and input differences.
