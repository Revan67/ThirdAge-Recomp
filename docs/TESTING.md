# Wider playtest guide

The intro is stable on our tested routes. **New testers are welcome.** A short report on one route is useful, even if everything works.

## Before you start

- Use 64-bit Windows, a Direct3D 12 GPU, your own [supported Xbox copy](../README.md#verified-reference-input) and a physical XInput controller.
- **Source checkout** — follow the [developer build and launch instructions](../BUILD.md). The repository contains launcher source. The self-contained tools come with a complete portable package.
- **If you have a portable package** — extract the entire ZIP to a writable folder. Open `ThirdAgeLauncher.exe`, choose **Add ISO** for your uncompressed ISO or XISO, or **Choose folder** for an extracted disc. Select **Play** after import. Allow several minutes for the first build.
- Start muted. Audio quality is still under review and earlier builds produced a high-pitched tone.
- Back up existing saves and use a new slot. The launcher stores progress in `saves` beside the launcher. For direct launches, use an isolated `THIRDAGE_SAVE_DIR`. Keep the same folder when checking a reload.
- Record the launcher version or, for a source build, `git rev-parse --short HEAD` and any local changes. Include your Windows version, CPU, GPU, driver version, controller and display mode.

## Pick a route

| Route | What to try | What to report |
| --- | --- | --- |
| Title and opening | Move between New Game, Load Game and More. Start New Game, finish the Ringwraith fight and watch Idrial arrive. | Blurry labels, blocks around the glow, unreadable prompts, long pauses or the last visible scene if blocked. |
| Explore Eregion | Walk, turn, release each stick, follow a bend near trees and open a chest. Press **Start** to leave the cutscene menu. | Drift, loss of control, missing scenery or a camera that hides the route. |
| Battle camera | Try basic Attack and Guardian Strike, including a finishing blow. Watch the target, impact, step back and return to the next turn. | Which move, actor, target and phase caused an empty view, ground-level shot or cropped character. |
| Menus and rewards | Open and close the party menu. Play through the first Orc fight and continue to the [three-Orc rewards](#three-orc-rewards). | Last responsive screen and whether movement and sound resumed. |
| Outpost and Waystation | Approach the save pedestal from New Game. Check the glow, open and close the party menu, save and enter the Waystation without restarting. | Missing effects, stalls, whether the cutscene and quest prompts finish and whether you regain control. |
| Separate listening pass | At low volume, unmute for a familiar scene. Walk toward water, turn away and compare voices, music and effects. | Which sound masks the others, where the level changes and whether it repeats. |
| Save and return | At a save point, use a new slot. Note location, party, inventory and progress. Exit completely, launch again with the same folder, wait on Load Game for 30 seconds and reload. | Slot visibility, scrolling speed, green panels, mismatched state and whether you can keep playing. |
| Beyond the opening | Continue past the known encounters. Visit menus, move between areas and return to battle. | Furthest milestone reached, elapsed time, the first repeatable slowdown or the last successful transition. |

If the game hangs or the display driver resets, stop that run. Record the last action and approximate time. Don't risk your only save to reproduce a problem.

## Three-Orc rewards

Watch the level-up effects and leave **Experience Earned** open for ten seconds. Advance to **Treasure Acquired**, then return to exploration. Check for missing effects, flickering panels and gaps in the forest. Note whether the slowdown ends when you close the menu.

For a sudden pause, include the elapsed time, approximate duration, actor, move and camera angle. Mention whether this was your first run or a repeat, and whether the game is on an SSD or hard drive. A single long frame and a menu that stays slow are useful separate observations.

## Diagnostics and privacy

- **Launcher** — use **Settings → Diagnostics → Export diagnostics** or the button beside **Play** after an unexpected exit. The launcher creates a filtered ZIP in `logs` with a system summary and recent launcher, game and kernel log excerpts. Nothing is uploaded automatically.
- **Direct launch** — enable the [native game log](../BUILD.md#launch-the-release-build) before starting. Avoid piping game output. For a stall, look for `[pacing]` lines near the event and note slow read times or long gaps between command buffers. Startup can also produce a gap.
- **Before sharing** — review the contents. Post only the relevant, sanitized details in public issues. Remove personal paths, account names and identifiers. Keep the ZIP private unless a maintainer requests it through a private channel. Never attach raw logs, disc images, game files, generated code, executables, saves, memory dumps or captures.

## Send a useful report

Search [existing issues](https://github.com/Revan67/ThirdAge-Recomp/issues) before opening a new one. Give each distinct problem its own report. Include a short summary and fill in what you know.

```text
Launcher version or source revision and local changes
Windows, CPU, GPU and driver
Controller, display mode and audio settings
Starting point and approximate session length
Steps to reproduce
Expected and observed result
How often it happens
Last successful milestone or state after reloading
```

If measuring performance, identify the exact scene and distinguish a brief low from sustained FPS. Include the last successful step even if you cannot reproduce the problem.
