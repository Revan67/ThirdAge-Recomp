# Wider playtest guide

The intro is stable on our tested routes. **New testers are welcome.** A short report on one route is useful, even if everything works.

## Before you start

- Use your own [supported Xbox copy](../README.md#verified-reference-input). Follow the [Combined build and launch instructions](../BUILD.md) with a physical XInput controller.
- Start muted. Audio quality is still under review and earlier builds produced a high-pitched tone.
- Use a separate save folder. Back up anything you want to keep and use a new slot. Keep the same folder when checking a reload.
- Record `git rev-parse --short HEAD`, your Windows version, CPU, GPU, driver version, controller and any changed settings.

## Pick a route

| Route | What to try | What to report |
| --- | --- | --- |
| Opening check | Select New Game, finish the Ringwraith fight and watch Idrial arrive. | Last visible scene if blocked, unreadable prompts or a long pause. |
| Explore Eregion | Walk, turn, release each stick, follow a bend near trees and open a chest. | Drift, loss of control, missing scenery or a camera that hides the route. |
| Battle camera | Try basic Attack and Guardian Strike, including a finishing blow. Watch the target, impact, step back and return to the next turn. | Which move, actor, target and phase caused an empty view, ground-level shot or cropped character. |
| Save and return | At a save point, use a new slot. Note location, party, inventory and progress. Exit completely, launch again with the same folder, wait on Load Game for 30 seconds and reload. | Slot visibility, scrolling speed, green panels, mismatched state and whether you can keep playing. |
| Beyond the opening | Continue past the known encounters. Visit menus, move between areas and return to battle. | Furthest milestone reached, elapsed time, the first repeatable slowdown or the last successful transition. |

If the game hangs or the display driver resets, stop that run. Record the last action and approximate time. Don't risk your only save to reproduce a problem.

## Send a useful report

Search [existing issues](https://github.com/Revan67/ThirdAge-Recomp/issues) before opening a new one. Give each distinct problem its own report. Include a short summary and fill in what you know.

```text
Revision and build profile
Windows, CPU, GPU and driver
Controller and audio settings
Starting point and approximate session length
Steps to reproduce
Expected and observed result
How often it happens
Last successful milestone or state after reloading
```

If measuring performance, identify the exact scene and distinguish a brief low from sustained FPS. Remove personal paths, account names and identifiers. Keep game files, generated code, executables, saves, dumps, raw logs and captures private.
