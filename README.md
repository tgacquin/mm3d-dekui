# DekUI

<a href="https://recomplauncher.com/game/mm3d-dekui"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

In RecompLauncher, choose your decrypted USA or European Rev 1 cartridge dump (`.3ds` or `.cci`) in Easy Setup and keep it at that location. DekUI keeps launcher-managed saves, settings, and logs under `recompdata/user/` in the installation. For standalone play, put the same dump beside the application. [Transfer your 1.1.0 saves](resources/mm3d/release-docs/INSTALL.md#bring-your-110-saves-into-recomplauncher)

This is a mod to make Majora's Mask 3D fully functional on one screen. In fact, the bottom screen isn't even accessible.

Every element that could only be interacted with through the bottom screen has now been brought to the top. Previously large HUD elements have also been adapted
in an effort to bring it in line with the original game. The goal was to make this game feel like any other console Zelda while also allowing for a very
customizable experience so it could feel fresh for returning players.

A custom fork of Azahar is used as the backing engine.

## Features

- Gear, Masks, Items, and Map accessible all through one screen with item models and descriptions preserved
- 60fps interpolation with CPU (default) and GPU options; select Original in Graphics for 30fps
- Full Bomber's Notebook functionality on one screen
- Song menu, song of double time, and give item menus accessible on one screen
- File select and options on one screen
- On-screen minimap (hold ZR and press SELECT to hide or show it)
- Project Restoration features (https://restoration.zora.re/)
- New toggleable restoration features (classic saving, classic owl statue behavior, classic Song of Double Time, stop Bombers from running up to you)
  - Classic Saving allows saving at owl statues, but not feather statues. Saving returns to the title screen only when a save from a Song of Time reset already exists.
- Redesigned HUD elements (smaller and wider textboxes, thicker magic bar) meant to emulate a console-like experience
- HUD scaling, positioning, spacing, and visibility controls
- Difficulty options (damage multiplier, adjustable red potion, blue potion, and bottled fairy healing, no heart, rupee, fairy, or magic drops, disabled ammo pickups, rupee loss or moon crash on death, and 2×/3× purchase prices)
- Widescreen and adjustable gameplay and cutscene field of view
- References in text to the bottom screen and other 3DS specific features have been replaced with any new controls for a more console-like experience
- Correct rupee sounds for HLE audio (for the first time through a 3DS emulator!)
- Pause menu background image adapts to resolution (3DS/emulators default to 240p)
- Correct bloom lighting at higher resolutions
- Custom texture support
- French and Spanish support with translations for custom button prompts and new dialogue
- Many other minor changes in camera and HUD elements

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

1. Download the latest release corresponding to your platform
2. Put Majora's Mask 3D (USA or European Rev 1) in the same folder as the application
3. Run the app. First launch silently checks the game and prepares its files automatically.

**Press F1 to open settings and adjust camera zoom, HUD layout, controls, audio, graphics, and difficulty.**


## Updating

1. Close DekUI and back up your entire `user` folder.
2. Extract the complete new release into a separate writable folder.
3. Copy your existing `user` folder and game file beside the new application.
4. Launch the new version.

Desktop players upgrading from 1.1.0 get the new HUD and menu layout once, including positions, sizes, visibility and filtering. Graphics, controls and bindings, difficulty, and Restoration choices carry over. Other presentation preferences and volume return to their release defaults. Later changes are saved normally. Setup backs up replaced settings and preserves save slots, classic checkpoints, pictographs and texture packs.

If the upgrade fails or is interrupted, the game will not open; relaunch to retry. Resource backups are retained under `user/setup/resource-upgrade-backup-*` after success, or `user/setup/resource-upgrade-pending/backup` while an upgrade is pending. Do not delete your `user` folder or these backups to troubleshoot.

## Troubleshooting

#### On Mac, it doesn't detect my .3ds or .cci file even though they're beside the app
Try this:

1. Close DekUI and open Terminal.
2. Type xattr -dr com.apple.quarantine , including the trailing space.
3. Drag Dekui.app into Terminal, then press Return.
4. Reopen DekUI.

Dragging it into the terminal will give the full path of it. It should work from there on out.

#### I get an error saying the main partition is encrypted despite having the right version of the game

Please use another legally acquired file of the supported USA or European Rev 1 .cci or .3ds. Some don't work for some reason.

#### The game freezes right after starting up

Try the following:

1. Open the user folder beside Dekui.exe
2. Open config/mm3d-local/presentation.json in a text editor.
3. Find "interpolation_60fps": true and change it to:

```json
"interpolation_60fps": false
```

4. Save file and boot up game

The game will run at 30fps, however. I am currently investigating what causes freezing for some users with interpolation on.

#### The I and II buttons seem to have text behind them

There's actually no way around this as MM3D has two bubble textures, and both have A and B baked into them.
That means for the new I and II buttons, I and II have to be overlaid onto the B button. If this bothers you,
please use a texture pack that removes the letter B from the B button texture. This is the one Project Restoration
uses: https://zora.re/dl/tex1_512x256_E2CEBCB19DA2608F_13.png

## Reporting issues

Found a bug or crash? Please report it at:
https://github.com/tgacquin/mm3d-dekui/issues

Include your version, operating system, and steps to reproduce the issue.

## Note about this project

AI was used extensively for the purpose of identifying each element the game renders and allowing repositioning, scaling, and transforming of them from the bottom screen to the top screen. This project otherwise would not have been feasible for me to do as the game is not yet decompiled and changes have to be done at the assembly level. However, all repositioning/scaling of the elements for a clean interface was done by me and required a lot of forethought in terms of
how the layouts should look. For those unwilling to try this project because of this, please play the recompilation which is also an excellent way to enjoy this game.

This project is currently in beta and likely has many bugs I've yet to see so make sure you save frequently!

Thank you to leoetlino for his work on Project Restoration!
