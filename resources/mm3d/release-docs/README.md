# DekUI

This is a mod to make Majora's Mask 3D fully functional on one screen. In fact, the bottom screen isn't even accessible.

Every element that could only be interacted with through the bottom screen has now been brought to the top. Previously large HUD elements have also been adapted in an effort to bring it in line with the original game. The goal was to make this game feel like any other console Zelda while also allowing for a very customizable experience so it could feel fresh for returning players.

A custom fork of Azahar is used as the backing engine.

## Features

- Gear, Masks, Items, and Map accessible all through one screen with item models and descriptions preserved
- CPU or GPU frame interpolation up to 120 FPS. Choose a target or match your display’s refresh rate. The default is CPU at 60 FPS. Select Original for 30 FPS gameplay.
- Adjustable controller rumble for explosions, fishing, nearby secrets, and other game events
- Redesigned Bomber’s Notebook with smoother scrolling, animated event cards, and a single-screen schedule
- Song menu, song of double time, and give item menus accessible on one screen
- File select and options on one screen
- Start opens the item menu. Click the left stick to show or hide the minimap with the default controls.
- Optional stick-click controls: ZL/ZR equip and use Items I/II, and right-stick click opens first-person view or the Pictograph Box
- Project Restoration features (https://restoration.zora.re/)
- Optional **Restoration** settings
  - **Classic Bombers** restores the original way to obtain the Bombers' Notebook. If you already have it, you keep it. Restart the game after changing this setting.
  - **Classic Bomber's Notebook pop-ups (Experimental)** shows textboxes for rumors, events, and people you meet. This separate option defaults to off and requires a restart. It works with the original dialogue in the USA, European, and Japanese versions. Enabling an imported translation disables these pop-ups. It may cause soft locks or crashes. Use at your own risk.
  - **Bombers don't approach automatically** lets you start conversations yourself. You can still hear rumors when you talk to the Bombers.
  - **Classic Great Fairy rewards** gives you the upgraded Spin Attack at Woodfall and Double Magic at Snowhead. Changes apply during normal play outside the fountain and update completed Notebook entries. Saves keep the original 3DS rewards, so if you've completed only Snowhead, you can reload with at most 48 magic. If DekUI can't recognize the reward dialogue or Notebook entries, it keeps the standard rewards.
  - **Classic saving** lets you save at owl statues and disables feather statues. Saving at an owl statue returns you to the title screen only if you already have a save from a Song of Time reset.
  - **Activate owl statues with a sword or stick** lets you activate statues by striking them. **Classic Song of Double Time** advances to the next dawn or nightfall.
- Redesigned HUD elements (smaller and wider textboxes, thicker magic bar) meant to emulate a console-like experience
- HUD scaling, positioning, spacing, and visibility controls, with Game default, Nearest neighbor, and Linear filtering
- HD text for dialogue, menus, counters, the clock, day titles, and boss introductions. Choose a resolution from 1× to 4× and whether custom textures take priority.
- Difficulty options (damage multiplier, adjustable red potion, blue potion, and bottled fairy healing, no heart, rupee, fairy, or magic drops, disabled ammo pickups, rupee loss, a six-hour time advance, or moon crash on death, fast first-cycle time, and 2×/3× purchase prices). The optional six-hour death penalty ends the world if it reaches or passes the final dawn.
- Widescreen and adjustable gameplay and cutscene field of view
- References in text to the bottom screen and other 3DS specific features have been replaced with any new controls for a more console-like experience
- Correct rupee sounds for HLE audio (for the first time through a 3DS emulator!)
- Pause menu background image adapts to resolution (3DS/emulators default to 240p)
- Widescreen HD Pictograph photos, with a native-photo fallback under Graphics
- Correct bloom lighting at higher resolutions
- Custom texture support
- English, French, and Spanish game languages, plus German and Italian with a European cartridge and Japanese with a Japanese cartridge
- Optional USA-compatible fan translation packs with matching text, prompts, and artwork under **General → Fan translation**. Restart the game after changing the selection.
- Reworked free camera that recovers its gameplay distance after targeting, form changes, and first-person items
- First-person mouse and right-stick aiming, adjustable stick response, and optional shoulder-button firing

## Screenshots

<table>
  <tr>
    <td><img width="350" alt="Screenshot 2026-10-02 at 12 47 23 PM" src="https://github.com/user-attachments/assets/b8789b85-ba46-4597-8620-2cb74fd189dd" /></td>
    <td><img width="350" alt="Screenshot 2026-10-02 at 12 22 54 PM" src="https://github.com/user-attachments/assets/d5ad8081-d427-42d9-a425-e6a5142bbe0f" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-10-02 at 12 24 03 PM" src="https://github.com/user-attachments/assets/db42b110-943d-4cd7-994e-61dc4f5cd797" /></td>
    <td><img width="350" alt="Screenshot 2026-10-02 at 12 24 33 PM" src="https://github.com/user-attachments/assets/a4b8a4ff-8c8c-4422-939f-098599a2931b" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-10-03 at 2 44 17 PM" src="https://github.com/user-attachments/assets/91f4d8e8-f15e-4e51-a6d0-2977a7d18b1e" /></td>
    <td><img width="350" alt="Screenshot 2026-10-02 at 12 24 57 PM" src="https://github.com/user-attachments/assets/a86a93a6-683f-4d57-81f0-09e11770c374" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-10-02 at 12 26 27 PM" src="https://github.com/user-attachments/assets/a98b6072-cf63-4340-8103-a65139892c8f" /></td>
    <td><img width="350" alt="Screenshot 2026-10-02 at 12 27 38 PM" src="https://github.com/user-attachments/assets/168108f2-0b24-4d58-8428-b6c44977741e" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-10-03 at 2 47 16 PM" src="https://github.com/user-attachments/assets/b2301c2d-3763-48db-a270-5b316f288752"/></td>
    <td></td>
  </tr>
</table>

## Getting started

Use a decrypted **Rev 1** Majora’s Mask 3D cartridge dump (`.3ds` or `.cci`). USA and European cartridges need v1.1 preinstalled. Japanese Rev 1 (CTR-P-AJRJ) support is experimental. Setup selects the bundled Project Restoration HD HUD patch for your cartridge.

**RecompLauncher**

For Linux and Steam Deck, follow the standalone AppImage instructions below. On Windows and macOS, install DekUI from the launcher, select your dump in **Easy Setup**, then launch the game. Keep the dump at the selected location. The launcher stores saves and settings in `recompdata/user/` inside the DekUI installation. [DekUI on RecompLauncher](https://recomplauncher.com/game/mm3d-dekui)

**Standalone**

1. Download the package for your platform. On Windows and macOS, extract the entire ZIP into a writable folder. On Linux and Steam Deck, place the AppImage in a writable folder and make it executable. [Download DekUI](https://github.com/tgacquin/mm3d-dekui/releases/latest)
2. Place exactly one supported game dump beside the file you launch.

   | Platform | File to launch |
   | --- | --- |
   | Windows 10/11 x64 | `Dekui.exe` |
   | macOS 13.4 or newer, Apple Silicon | `Dekui.app` |
   | Linux x86-64 / Steam Deck | The AppImage |

3. Open the application. First launch checks the dump and prepares the game files automatically. On Linux, setup requires Python 3.9 or newer.

Press **F1** in game to open settings (**Fn–F1** on Macs using media keys). [Installation and settings](INSTALL.md)

## Updating

- **Linux / Steam Deck standalone.** Close DekUI, back up `user/`, and place the new AppImage beside your existing game and `user/` folder. Make it executable and launch it. For a previous extracted Linux release, use the folder that contains `AppRun` and `user/`. If switching from RecompLauncher, copy its `recompdata/user/` folder beside the AppImage as `user/` and use the same region’s game dump.
- **Windows / macOS standalone.** Close DekUI and back up the entire `user/` folder beside the old application. Put the new release in a separate writable folder, copy your old `user/` folder and game dump beside the new application, then launch it.
- **RecompLauncher.** Update DekUI through the launcher. If you’re moving from standalone 1.1.0, transfer your save archive and any HD pictographs into the launcher installation. [Save transfer instructions](INSTALL.md#bring-your-110-saves-into-recomplauncher)

**Use the USA Rev 1 dump to continue a 1.1.0 save.** European and Japanese editions each use a separate save archive. Keep each region in its own game folder.

On upgrade from 1.1.0, DekUI applies the new HUD and menu layouts once, including positions, sizes, visibility, and filtering. Graphics settings, controls and bindings, difficulty, and Restoration preferences carry over. Other presentation settings and volume return to their release defaults. Save slots, classic checkpoints, HD pictographs, and texture packs are preserved when you update your existing installation.

## Reporting issues

Found a bug or crash? Please report it at:
https://github.com/tgacquin/mm3d-dekui/issues

Include your version, operating system, and steps to reproduce the issue.

## Note about this project

AI was used extensively for the purpose of identifying each element the game renders and allowing repositioning, scaling, and transforming of them from the bottom screen to the top screen. This project otherwise would not have been feasible for me to do as the game is not yet decompiled and changes have to be done at the assembly level. However, all repositioning/scaling of the elements for a clean interface was done by me and required a lot of forethought in terms of
how the layouts should look. For those unwilling to try this project because of this, please play the recompilation which is also an excellent way to enjoy this game.

See [Known issues](KNOWN_ISSUES.md) for remaining limitations.

Thank you to leoetlino for his work on Project Restoration!
