# DekUI: Team D4RK Edition

An unofficial community edition of [DekUI by tgacquin](https://github.com/tgacquin/mm3d-dekui) with controller button icons and ready-made control profiles.

This is a mod to make Majora's Mask 3D fully functional on one screen. In fact, the bottom screen isn't even accessible.

Every element that could only be interacted with through the bottom screen has now been brought to the top. Previously large HUD elements have also been adapted
in an effort to bring it in line with the original game. The goal was to make this game feel like any other console Zelda while also allowing for a very
customizable experience so it could feel fresh for returning players.

A custom fork of Azahar is used as the backing engine.

## Features

- Gear, Masks, Items, and Map accessible all through one screen with item models and descriptions preserved
- CPU or GPU frame interpolation up to 120 FPS. Choose a target or match your display’s refresh rate. The default is CPU at 60 FPS. Select Original for 30 FPS gameplay.
- Adjustable controller rumble for explosions, fishing, nearby secrets, and other game events
- Redesigned Bomber’s Notebook with smoother scrolling, animated event cards, and a single-screen schedule
- Song menu, song of double time, and give item menus accessible on one screen
- File select and options on one screen
- Start opens the item menu. Click the left stick to show or hide the minimap with the default controls.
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
- Difficulty options (damage multiplier, adjustable red potion, blue potion, and bottled fairy healing, no heart, rupee, fairy, or magic drops, disabled ammo pickups, rupee loss or moon crash on death, and 2×/3× purchase prices)
- Widescreen and adjustable gameplay and cutscene field of view
- References in text to the bottom screen and other 3DS specific features have been replaced with any new controls for a more console-like experience
- Correct rupee sounds for HLE audio (for the first time through a 3DS emulator!)
- Pause menu background image adapts to resolution (3DS/emulators default to 240p)
- Correct bloom lighting at higher resolutions
- Custom texture support
- English, French, and Spanish game languages, plus German and Italian with a European cartridge and Japanese with a Japanese cartridge
- Reworked free camera that recovers its gameplay distance after targeting, form changes, and first-person items
- First-person mouse and right-stick aiming, adjustable stick response, and optional shoulder-button firing

### Team D4RK additions

- **Controller button icons.** In-game prompts show Xbox, PlayStation or Steam Controller buttons instead of the 3DS ones, in the HUD, menus and HD text, including over custom texture packs.
- **Automatic controller detection.** Connect your controller, start DekUI and wait 5–10 seconds.
- **Ready-made control profiles.** Xbox, PlayStation and Steam each get a matching profile, applied automatically.
- **Manual selection.** Press **F1 → Graphics → Controller icons** and choose Automatic, Xbox, PlayStation, Steam or Original. Restart the game after changing it.
- **USA, European and Japanese** button artwork is supported.

| Action | Xbox | PlayStation | Steam |
| --- | --- | --- | --- |
| A / B | A / B | ✕ / ○ | A / B |
| X / Y | Y / X | △ / □ | Y / X |
| L / R | LT / RT | L2 / R2 | L2 / R2 |
| ZL / ZR | LB / RB | L1 / R1 | L1 / R1 |

#### Controller notes

- Connect your controller before launching the game.
- The automatic profile is applied at every launch. Choose **Original** to keep your own bindings, then select your own input profile.
- Nintendo controllers use the Xbox profile and icons, and may require Steam Input.
- Steam Controller: launch DekUI through Steam and select **Steam** manually.
- PlayStation and Steam Controller support still need more testing. Feedback is welcome.

## Screenshots

<table>
  <tr>
    <td><img width="350" alt="Team D4RK screenshot 1" src="https://github.com/user-attachments/assets/0eeb822d-2b12-4ee3-bdae-8f57c494bbb9" /></td>
    <td><img width="350" alt="Team D4RK screenshot 2" src="https://github.com/user-attachments/assets/8c1725e1-68b5-487c-9ab8-9092128fde40" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Team D4RK screenshot 3" src="https://github.com/user-attachments/assets/94058dde-6194-4397-b8a9-531cbb5d4699" /></td>
    <td><img width="350" alt="Team D4RK screenshot 4" src="https://github.com/user-attachments/assets/eef99259-2807-4d32-b194-855d65749e2b" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 32 33 PM" src="https://github.com/user-attachments/assets/82a048fd-5c66-4cf2-a3e9-2844b5ef8f58" /></td>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 48 42 PM" src="https://github.com/user-attachments/assets/ab4fefff-45f6-480f-8139-405449ac31dc" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 49 28 PM" src="https://github.com/user-attachments/assets/d982d5a0-6d99-42a0-a6a0-22ddf0b9130f" /></td>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 55 14 PM" src="https://github.com/user-attachments/assets/68aa1fc4-5b82-4742-abef-25738a46e11c" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 36 38 PM" src="https://github.com/user-attachments/assets/c9bb357f-c78d-4511-a88a-c78bca3a45f2" /></td>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 35 21 PM" src="https://github.com/user-attachments/assets/50f92568-5c2f-46b1-b062-deec3ae0fa5f" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 35 02 PM" src="https://github.com/user-attachments/assets/106d3bca-5995-456a-bb83-3fa4940bcf41" /></td>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 52 27 PM" src="https://github.com/user-attachments/assets/8f6dc5dc-d413-4809-88ff-a426d8b208ba" /></td>
  </tr>
  <tr>
    <td><img width="350" alt="Screenshot 2026-12-14 at 11 37 34 PM" src="https://github.com/user-attachments/assets/6369e57a-272a-4ae9-a351-420d30ab6c51" /></td>
    <td><img width="350" alt="Anju is added to the notebook" src="https://github.com/user-attachments/assets/34cd911a-d172-42e6-90db-2efdeb3ded38" /></td>
  </tr>
</table>

## Getting started

Use a decrypted **Rev 1** Majora’s Mask 3D cartridge dump (`.3ds` or `.cci`). USA and European cartridges need v1.1 preinstalled. Japanese Rev 1 (CTR-P-AJRJ) support is experimental. Setup selects the bundled Project Restoration HD HUD patch for your cartridge.

**RecompLauncher** (installs the original DekUI, without the Team D4RK additions)

For Linux and Steam Deck, follow the standalone AppImage instructions below. On Windows and macOS, install DekUI from the launcher, select your dump in **Easy Setup**, then launch the game. Keep the dump at the selected location. The launcher stores saves and settings in `recompdata/user/` inside the DekUI installation. [DekUI on RecompLauncher](https://recomplauncher.com/game/mm3d-dekui)

**Standalone**

1. Download the package for your platform. On Windows and macOS, extract the entire ZIP into a writable folder. On Linux and Steam Deck, place the AppImage in a writable folder and make it executable. [Download DekUI Team D4RK Edition](https://github.com/Team-D4RK/D4RK-dekui/releases/latest)
2. Place exactly one supported game dump beside the file you launch.

   | Platform | File to launch |
   | --- | --- |
   | Windows 10/11 x64 | `Dekui.exe` |
   | macOS 13.4 or newer, Apple Silicon | `Dekui.app` |
   | Linux x86-64 / Steam Deck | The AppImage |

3. Open the application. First launch checks the dump and prepares the game files automatically. On Linux, setup requires Python 3.9 or newer.

Press **F1** in game to open settings, including controls, graphics, and Restoration options (**Fn–F1** on Macs using media keys). [Installation and settings](resources/mm3d/release-docs/INSTALL.md)

## Updating

- **Linux / Steam Deck standalone.** Close DekUI, back up `user/`, and place the new AppImage beside your existing game and `user/` folder. Make it executable and launch it. For a previous extracted Linux release, use the folder that contains `AppRun` and `user/`. If switching from RecompLauncher, copy its `recompdata/user/` folder beside the AppImage as `user/` and use the same region’s game dump.
- **Windows / macOS standalone.** Close DekUI and back up the entire `user/` folder beside the old application. Put the new release in a separate writable folder, copy your old `user/` folder and game dump beside the new application, then launch it.
- **RecompLauncher (original DekUI only).** Update DekUI through the launcher. If you’re moving from standalone 1.1.0, transfer your save archive and any HD pictographs into the launcher installation. [Save transfer instructions](resources/mm3d/release-docs/INSTALL.md#bring-your-110-saves-into-recomplauncher)

**Use the USA Rev 1 dump to continue a 1.1.0 save.** European and Japanese editions each use a separate save archive. Keep each region in its own game folder.

On upgrade from 1.1.0, DekUI applies the new HUD and menu layouts once, including positions, sizes, visibility, and filtering. Graphics settings, controls and bindings, difficulty, and Restoration preferences carry over. Other presentation settings and volume return to their release defaults. Save slots, classic checkpoints, HD pictographs, and texture packs are preserved when you update your existing installation.

## Troubleshooting

#### RecompLauncher closes with an exit code

Check the last lines of `recompdata/user/log/azahar_log.txt` in the DekUI installation. Launching standalone can also help narrow down the cause.

#### On macOS, DekUI cannot find the game beside the app

Quit DekUI, move the entire extracted `dekui` folder to a writable location such as Documents using Finder, and reopen it. If macOS blocks the app, choose **System Settings → Privacy & Security → Open Anyway**.

#### Setup says the main partition is encrypted

Setup requires a decrypted Rev 1 cartridge dump. Renaming the file or changing its extension does not decrypt it.

#### The audio is very stuttery and distorted with CPU interpolation on

CPU interpolation is expensive due to relying on hardware shaders (done to prevent stuttering and hitching).

If this happens, please use GPU interpolation which is much less demanding, but expect hitches as the game builds its shader cache. These should go away after ~2 hours of playing.


## Reporting issues

Problem with controller icons or profiles? Report it to Team D4RK:
https://github.com/Team-D4RK/D4RK-dekui/issues

For other bugs or crashes, check whether they also happen in the original DekUI, then report them at:
https://github.com/tgacquin/mm3d-dekui/issues

Include your version, operating system, and steps to reproduce the issue.

## Note about this project

The Team D4RK controller additions were also developed with the help of AI. The note below is from the original author.

AI was used extensively for the purpose of identifying each element the game renders and allowing repositioning, scaling, and transforming of them from the bottom screen to the top screen. This project otherwise would not have been feasible for me to do as the game is not yet decompiled and changes have to be done at the assembly level. However, all repositioning/scaling of the elements for a clean interface was done by me and required a lot of forethought in terms of
how the layouts should look. For those unwilling to try this project because of this, please play the recompilation which is also an excellent way to enjoy this game.

Thank you to leoetlino for his work on Project Restoration!

Original project by tgacquin. Controller additions by Team D4RK.
