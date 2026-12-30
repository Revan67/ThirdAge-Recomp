# The Third Age · Windows playtest

**Start with ThirdAgeLauncher.exe in the complete portable ZIP.** It includes the tools for first setup. You only provide your original Xbox game. You can stay offline while preparing and playing it. If you downloaded source from GitHub, use the [developer instructions](https://github.com/Revan67/ThirdAge-Recomp/blob/main/BUILD.md).

## First launch

1. Extract **the entire ZIP** to a short, writable path such as `C:\Games\ThirdAge`. Keep the launcher, manifest and folders together. Allow at least 6 GB of free space in addition to your original disc image.
2. Open `ThirdAgeLauncher.exe`. Choose **Add ISO** and select your own uncompressed Xbox ISO or XISO. **Choose folder** also accepts an extracted copy with `default.xbe` and `data` at its root.
3. Wait for the launcher to verify the North American Xbox version 8 executable and copy the data. Your original files stay where they are.
4. Connect your XInput controller and select **Play**. The first time, the launcher creates a native Windows game from your copy. Allow several minutes. Later launches reuse it. Audio starts muted for testing.

Use 64-bit Windows 10 or 11 and a Direct3D 12 GPU. The build runs locally. No Visual Studio, Git, Python, CMake or separate .NET installation is required. The developer instructions in `BUILD.md` are for people building the project from source.

## What to test in v0.2.12

The launcher now builds the same Combined D3D12 gameplay configuration as the developer build. It includes the steering correction, voice playback rate and stereo mix fixes, and continuous audio command processing for menus, battle rewards and area transitions. The camera, memory allocator, title text and menu glow fixes are included. Software rendering is reserved for developer analysis.

After the three-Orc fight, watch both level-up flashes, then pause on **Experience Earned** and **Treasure Acquired**. Look for flickering panels, missing effects or gaps in the forest. If the game pauses during an attack, note the character, attack name and approximate time so we can match the pause to the game log. Follow the path toward the Elven Outpost and check the glow at the save point. Report where any slowdown begins and whether it continues after closing the menu. Try saving and entering the Elven Waystation in the same session. If you enable sound, start at low volume. Please report where water or ambience overwhelms speech or effects. The mix is still being evaluated.

## Display

Select **Settings** before you press **Play**. Your choice is saved for the next launch.

- **Windowed** opens a resizable window up to 1920 × 1080, sized to fit the desktop. This is the default.
- **Borderless** fills the primary monitor at the current desktop resolution.
- **Fullscreen** requests 1920 × 1080 on the primary display. It restores the desktop mode when you switch away or close the game. If 1080p is unavailable, it falls back to borderless.

The picture keeps its original 4:3 proportions, with a centered 1440 × 1080 image on a 1080p display. New Game, Load Game and More use the original game font rendered at 1080p. The logo, other screens and 3D scenes still use the original 640 × 480 framebuffer. Use Alt+F4 to close the game window and return to the launcher. Avoid closing while a save is in progress.

## Saves and updates

Open **Settings** to view the saves folder or adjust audio and triangle edges. Start a new slot when testing. Back up saves before changing versions. The launcher keeps your data in `dump\game_files`, your progress in `saves` and your preferences in `settings.json`.

Only **Check for updates** and **Install** need the internet. The launcher looks for a newer stable GitHub Release. Commits to the source repository do not update the installation. Updates replace managed files and preserve game data, saves and settings. The first Play after an update may prepare the game again. Keep the earlier installation and backups until you have verified the new one.

## Reporting a crash

After an unexpected exit, choose **Export diagnostics** beside Play. You can also reopen the launcher and use **Settings → Diagnostics → Export diagnostics**. The launcher creates a ZIP inside its logs folder and offers to open that folder. Nothing is uploaded automatically.

Review the filtered logs for names, paths and identifying details. Post only the relevant sanitized excerpts in a public issue. Share a reviewed ZIP privately only if a maintainer requests it. Include what you selected, the last scene you saw, whether it happens again, and your graphics card and driver version. Keep your raw logs, game, disc image, saves and Windows crash dumps private.

## Troubleshooting

- If Windows cannot find a file, extract the full ZIP again into an empty folder. Avoid moving just the EXE.
- If the game version is rejected, verify that your dump is the original North American Xbox release. A PC or other console copy won't work.
- If the destination already contains an incomplete extraction, keep a backup and try setup in a new folder. The importer refuses to overwrite personal data.
- For sound issues, leave **Mute audio** enabled. An earlier build produced a high-pitched tone.
- If a setup step fails, report the step, version, Windows build and graphics hardware. Remove identifying paths. Keep your ISO, generated EXE, logs, saves and dumps private.

## Wider playtesting

The intro is stable on our tested routes. We'd especially like checks beyond the opening fight, including Eregion exploration, basic Attack, Guardian Strike and reloading a new save after a complete exit. See [playtest routes](docs/TESTING.md) and [current limitations](https://github.com/Revan67/ThirdAge-Recomp/blob/main/docs/STATUS.md).

## Verified reference input

The supported game is *The Lord of the Rings: The Third Age*, North American Xbox EA-095, title ID `4541005F`, version 8. The expected SHA-256 of `default.xbe` is `a45ca85284a12b86877ebe37e9e86741f166207bfc5a4355df990fa341a2485d`.

Unofficial local playtest build. Game content is excluded. The package includes `docs\LICENSING.md`, `portable\notices`, `portable\py\LICENSE.txt` and `LICENSE`. See the [source and release policy](https://github.com/Revan67/ThirdAge-Recomp/blob/main/docs/LICENSING.md).
