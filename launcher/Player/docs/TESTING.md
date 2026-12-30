# Wider playtest guide

The intro is stable on our tested routes. **New testers are welcome.** A short report on one route is useful, even if everything works.

## Before you start

- Follow the [offline setup guide](../README.md#first-launch). Connect a physical XInput controller and press Play.
- Start muted. Audio quality is still under review and earlier builds produced a high-pitched tone.
- Use a separate save folder. Back up anything you want to keep and use a new slot. Keep the same folder when checking a reload.
- Record the version shown at the bottom of the launcher, your Windows version, CPU, GPU, driver version, controller and any changed settings.

## Pick a route

| Route | What to try | What to report |
| --- | --- | --- |
| Opening check | Select New Game, finish the Ringwraith fight and watch Idrial arrive. | Last visible scene if blocked, unreadable prompts or a long pause. |
| Explore Eregion | Walk, turn, release each stick, follow a bend near trees and open a chest. Press **Start** to leave the cutscene menu. | Drift, loss of control, missing scenery or a camera that hides the route. |
| Audio balance | If you opt into sound, start at low volume. Compare speech and effects before, beside and after the water in Eregion. | Exact location, approximate time, which sound dominated, and whether levels recovered. |
| Progression | Leave the party menu, finish multiple battles and advance through the experience and reward screens. | Any stall, missing input or loss of sound, and the most recent screen that worked. |
| Battle camera | Try basic Attack and Guardian Strike, including a finishing blow. Watch the target, impact, step back and return to the next turn. | Which move, actor, target and phase caused an empty view, ground-level shot or cropped character. |
| Battle and rewards | Play through the three-Orc fight. Watch the level-up effects, then wait on Experience Earned and Treasure Acquired. | Distinguish a brief freeze during a move from sustained slow motion. Note the time, actor, move or screen. Check the background, flashes and text. |
| Outpost approach | Walk to the save point from New Game, then compare with loading a save there. | Note where the frame rate changes, which way you face and whether mist, glow or foliage disappears. |
| Elven Waystation | Save near the pedestal, then enter the Waystation without restarting. Repeat after opening the party menu and completing a battle. | Whether the transition completes, if the image stops moving and whether the music continues. |
| Save and return | At a save point, use a new slot. Note location, party, inventory and progress. Exit completely, launch again with the same folder, wait on Load Game for 30 seconds and reload. | Slot visibility, scrolling speed, green panels, mismatched state and whether you can keep playing. |
| Beyond the opening | Continue past the known encounters. Visit menus, move between areas and return to battle. | Furthest milestone reached, elapsed time, the first repeatable slowdown or the last successful transition. |

If the game hangs or the display driver resets, stop that run. Record the last action and approximate time. Don't risk your only save to reproduce a problem.

## Diagnostics and privacy

Use **Settings → Diagnostics → Export diagnostics** or the button beside Play after an unexpected exit. The ZIP in `logs` contains recent filtered launcher, game and kernel logs and a system summary. Nothing is uploaded automatically. For a stall, note the elapsed time and look for nearby `[pacing]` lines. Distinguish startup from pauses during play.

Review the contents. Only post relevant, sanitized details publicly. Keep the ZIP private unless a maintainer asks for it through a private channel.

## Send a useful report

Search [existing issues](https://github.com/Revan67/ThirdAge-Recomp/issues) before opening a new one. Give each distinct problem its own report. Include a short summary and fill in what you know.

```text
Launcher version and display mode
Windows, CPU, GPU and driver
Controller and audio settings
Starting point and approximate session length
Steps to reproduce
Expected and observed result
How often it happens
Last successful milestone or state after reloading
```

If measuring performance, identify the exact scene and distinguish a brief low from sustained FPS. Remove personal paths, account names and identifiers. Keep game files, generated code, executables, saves, dumps, raw logs and captures private.
