# DekUI

This is a mod to make Majora's Mask 3D fully functional on one screen. In fact, the bottom screen isn't even accessible.

Every element that could only be interacted with through the bottom screen has now been brought to the top. Previously large HUD elements have also been adapted
in an effort to bring it in line with the original game. The goal was to make this game feel like any other console Zelda while also allowing for a very
customizable experience so it could feel fresh for returning players.

A custom fork of Azahar is used as the backing engine.

**Update:** The Ocarina of Time 3D version of this mod has been released! Try it out [here](https://github.com/tgacquin/oot3d-sariaui)

## Features

- Gear, Masks, Items, and Map accessible all through one screen with item models and descriptions preserved
- CPU or GPU frame interpolation up to 120 FPS. Choose a target or match your display’s refresh rate. The default is CPU at 60 FPS. Select Original for 30 FPS gameplay.
- Adjustable controller rumble for explosions, fishing, nearby secrets, and other game events
- Redesigned Bomber’s Notebook with smoother scrolling, animated event cards, and a single-screen schedule
- Song menu, song of double time, and give item menus accessible on one screen
- File select and options on one screen
- Start opens the item menu. Click the left stick to show or hide the minimap with the default controls.
- **F1 → Restoration → Preset** sets individual checkboxes. **MM3D style** turns optional restorations off. **[Project Restoration](https://restoration.zora.re/)** is the default for new profiles. **Restoration+** adds selected N64 restorations. **Classic** enables all available Classic options. Manual changes can show **Custom**. The single-screen HUD, controls and camera remain available in every preset. Restart the game for starred changes.
  - **Restoration+** starts with Project Restoration and adds Classic Bombers Quest, Classic Notebook pop-ups, Song of Soaring, Tatl, Stray Fairies, Goron Elder and Stone Mask where supported. It also moves the bank to West Clock Town, restores the Bombers' original hiding spots and disables rumor sharing where supported.
  - All presets keep the D-pad mask shortcuts and ZL/ZR ocarina controls. **Use stick-click controls** assigns Items I and II directly to ZL and ZR. Turn it off to use ZR + X and ZR + Y instead. These mappings assume the default shoulder layout.
  - **Activate owl statues with a sword or stick** lets you check a closed statue for its inscription. Strike it once to open its wings. Use Talk to save on the first visit and every visit after that. Turn this off to use Talk for both activation and saving. Quill statues ignore strikes.
  - **Ice Arrows** lets you freeze more water surfaces and hides the sparkles on ice targets and the blue tint on freezable Octoroks. Restart the game after changing this setting.
- Optional **Restoration** settings
  - **Classic Song of Soaring** restores where and how you learn the song. Restart after changing this setting.
  - **Classic Anju and Kafei** lets human Link claim the room key before the Goron guest arrives. On the Final Day, meet the Curiosity Shop owner in the back room from 1 PM and deliver the letter to Madame Aroma or the Postman from 6 PM. The Notebook reflects all three times. Restart after changing this setting.
  - **Classic Boss Warps** requires you to defeat the boss to unlock the warp at the temple entrance. The warp stays unlocked across cycles. Re-enter the entrance room to apply changes.
  - **Classic Stray Fairies** restores the original locations of 2 Stray Fairies in Woodfall Temple and 1 in Snowhead Temple. Restart after changing this setting.
  - **Classic Tatl** removes Tatl's extra hints and tutorial added in MM3D. Requires compatible dialogue. Restart after changing this setting.
  - **Classic Deku Palace** removes the shortcut added in MM3D and restores the original route through Deku Palace. Restart after changing this setting.
  - **Classic Deku Shrine** replaces the metal gates in the Deku Butler’s maze with damaging walls of fire and hides the minimap throughout the shrine. Restart after changing this setting.
  - **Classic Beneath the Well** restores the original trade requirements. Restart after changing this setting.
  - **Classic Oceanside Spider House** restores the original reward conditions. Restart after changing this setting.
  - **Classic Stone Mask** restores Shiro's original location. Requires compatible dialogue. Restart after changing this setting.
  - **Classic bank location** moves the bank to West Clock Town and restores the rear wall of the Clock Tower. Restart after changing this setting.
  - **Classic Bomber locations** restores the Bombers' original hiding places. Restart after changing this setting.
  - **Classic Bombers Quest** restores the original way to obtain the Bombers' Notebook. If you already have it, you keep it. Restart the game after changing this setting.
  - **Bombers don't share rumors** stops automatic approaches and replaces rumors with greetings and tips. Jim still offers hide-and-seek. Restart after changing this setting.
  - **Classic Bomber's Notebook pop-ups** show textboxes for rumors, events, and people you meet. This separate option defaults to off and requires a restart. It works with the original dialogue in all three regions and with compatible imported translations. If any language slot in the pack has incompatible Notebook messages, the game keeps the usual Notebook updates.
  - **Classic Koume and graveyard rewards** restores the original rewards. Each save keeps its reward order after the first prize. Keep DekUI's reward history with your save when transferring it.
  - **Classic Great Fairy rewards** restores the original reward order. Changes apply outside the fountain. An upgraded meter may be partially filled after reloading.
  - **Classic saving** lets you save at owl statues and removes feather statues when an area loads. Saving at an owl statue returns you to the title screen only if you already have a save from a Song of Time reset.
  - **Classic Song of Double Time** advances to the next dawn or nightfall.
- **F1 → QOL** groups controls, time savers, and reminders. The Project Restoration preset enables Faster Elegy of Emptiness, Faster Song of Soaring, Faster Notebook transitions, and Fewer distractions. Restart the game after changing these starred options.
  - **Project Restoration → Save prompt after rewind** adds a save question after Link falls and before dawn. Turn it off to continue without saving. **Classic saving** saves automatically at that point. All presets keep the original question asking whether to return to the First Day.
  - **Reminders and interruptions → Bombers don't approach automatically** stops Bombers from running up to you. Restoration+ and Classic also enable **Bombers don't share rumors** where supported. Turn that setting off and restart to hear rumors when you talk to the Bombers.
  - Classic Notebook pop-ups skip the Notebook animation, so Faster Notebook transitions is unavailable while those pop-ups are active.
- Redesigned HUD elements (smaller and wider textboxes, thicker magic bar) meant to emulate a console-like experience
- HUD scaling, positioning, spacing, and visibility controls, with Game default, Nearest neighbor, and Linear filtering
- HD text for dialogue, menus, counters, the clock, day titles, and boss introductions. Choose a resolution from 1× to 4× and whether custom textures take priority.
- On desktop, open **F1 → HUD → Elements → Clock → Import clock textures…**.
  - Use **Choose file…** for an unmodified US Majora’s Mask N64 ROM (Z64, V64 or N64), a zipped ROM, or a PNG texture pack ZIP. Use **Choose folder…** for an extracted PNG pack. For [MM Reloaded](https://evilgames.eu/texture-packs/mm-reloaded.htm), choose **2Ship Source → PNG** or **GLideN64 / rt64 Source → PNG**. Select the full ZIP or its top-level folder. The 2Ship clock spans `parameter_static` and `week_static`. The GLideN64 / rt64 clock spans `Nerrel/UI/HUD` and `Nerrel/UI/Numerals`.
  - DekUI checks all 33 textures before replacing the set in `user/config/mm3d-local/n64-clock/` and enables the clock immediately. To change the artwork, import another set. Turn off **N64 clock** to return to the MM3D clock. **Graphics → Use custom textures** has no effect on this choice.
  - **HUD → Elements → Epona carrots → N64 clock Y offset** adjusts the carrot row when the N64 clock is active. At zero, the row sits 32 HUD pixels higher than usual. Negative values move it higher still.
- **HUD → Elements → Location and day/night banners** has one darkness slider for both backgrounds. The default is 40%. Set it to 0% for the original MM3D colors.
- **HUD → Padding → All padding** adds the same amount to each edge. Set it to zero to return to your individual edge adjustments.
- With **Better 3rd person aiming** enabled, use the right stick, gyro or mouse to aim on foot and on horseback. Turn on **Enable mouse aiming** for relative mouse input, including Steam Input’s **Gyro to Mouse**. The left stick moves Link on foot and is inactive while aiming the bow on horseback without a target lock. First-person controls stay the same.
- **Difficulty → Preset** applies Default, Hero or Hero+ to the Difficulty tab. Other combinations show **Custom**. Restart the game to apply price changes.
  - **Default** resets the Difficulty tab.
  - **Hero** doubles damage and disables heart drops.
  - **Hero+** sets general damage to 4× and links boss damage to it, increases magic costs to 1.25× and enables all Economy options and harder minigames. Rupee drops are 30% and special rupee drops are 20%. Potions heal 5 hearts and fairies heal 1. Heart and fairy drops are disabled.
- **Difficulty → Damage** lets you lower sword damage independently. **Weaker Gilded Sword** matches Razor Sword damage. **Weaker Great Fairy's Sword** matches the original Gilded Sword damage, even with both options on. Both default to off.
- **Difficulty → Magic → Magic consumption multiplier** scales spell costs and continuous drain from 1.00× (default) to 2.00× in 0.25× steps. Fractional costs carry over between uses. Free actions, refills and unlimited magic are unaffected.
- **Difficulty → Magic → Quick spin magic cost** ranges from Off to 4× in 0.5× steps. At 1×, a quick spin costs the same as a charged spin (2 units before the global multiplier). With too little magic, Link performs a regular spin. Default and Hero use Off. Hero+ uses 2× (5 units with its 1.25× global multiplier).
- **Difficulty → Economy → Special rupee drop %** applies to Light Arrow bonuses and rupees from Like Likes, Wallmasters, Floormasters, the Takkuri and Dodongos in Termina Field, and ReDeads in Ikana Castle. Each rupee gets one roll. It defaults to 100% and leaves stolen items alone.
- **Reduce Curiosity Shop payouts** sets offers for water, bugs and fish to 5 rupees, potions, milk and fairies to 10, and Poes to 25. Other offers stay the same.
- **Difficulty → Economy → Reduce Light Arrow rewards** changes the 50-rupee bonus drop to a 5-rupee blue rupee. Both amounts use only the special rupee drop rate. This option defaults to off and takes effect immediately.
- **Difficulty → Time and death → Time lost on death** advances the clock by 1–6 hours when you continue after dying. Defaults to Off. Reaching or passing the final dawn ends the world. Fairy revivals, falls into pits and deaths on the Moon are unaffected.
- **Difficulty → Harder minigames → Enabled** defaults to off. Enabling it for the first time selects all minigames. You can then uncheck individual games. Turning the group off keeps your selections for next time.
- Optional harder Deku Playground. Finish in under 45 seconds on Day 1, 40 on Day 2, and 35 on Day 3. Platforms move 25% faster and shrink by 15% in width and depth. Re-enter the playground to apply size changes.
- Optional shorter time limits at Honey & Darling's Shop. You get 30 seconds for Bombchu Gallery (Day 1), 25 for Basket Bomb (Day 2), and 17 for Target Shooting (Day 3).
- **Difficulty → Harder minigames → Koume's Boat Cruise** requires at least 30 target hits and a new record to win. Hitting Koume 10 times still ends the round. Targets circle Koume in either direction, swing through the lower half of the same circle, or teleport once per second. Circling targets have a 50% chance of moving 15% faster. Only teleporting targets briefly disappear and cannot be hit during that time.
- Optional harder Town Shooting Gallery. Each game shuffles the 15 waves and keeps their original Octorok positions. Octoroks dive one second sooner, with the usual one-second gap between waves. You get 60 seconds before penalties.
- Optional harder Swamp Shooting Gallery. The timer drops from 100 to 72 seconds. Scoring and prize requirements stay the same.
- **Difficulty → Harder minigames → Spirit House** gives you 2 minutes to defeat the four Poe Sisters instead of 3. The three-heart cutoff stays the same.
- Optional harder Swordsman's School. On the expert course, each pair of logs stays up for 4 seconds instead of 6. The one-second gap between pairs stays the same.
- **Difficulty → Harder minigames → Doggy Racetrack** shuffles the dogs' speed profiles each race. The Mask of Truth still tells you each dog's condition. First pays triple, second pays double, third returns your bet, and fourth or worse loses it. Finish first and win at least 150 Rupees for the bonus prize.
- **Difficulty → Harder minigames → Treasure Chest Shop** gives you 35 seconds to open the chest instead of 45. The change applies from the next round.
- **Difficulty → Harder minigames → Romani Ranch** makes aliens move toward the barn 75% faster and hides their minimap markers. The Inverted Song of Time still slows them down.
- **Difficulty → Harder minigames → Fisherman's Jumping Game** gives you 60 seconds to score 22 points. The flame has a 20% chance to move midair after you jump off a torch island and a separate 50% chance when you land in the center. Neither switch sends it back to the island you just left.
- **Difficulty → Harder minigames → Beaver Race** starts the 20-ring race with 31 seconds and the 25-ring race with 25 seconds. Rematches start with 2 seconds less. Each ring adds 3 seconds.
- Difficulty options (damage multiplier with an optional override for direct boss hits, a 5-rupee cap on repeat chest rewards after a time reset, adjustable red potion, blue potion, bottled fairy, and temple Stray Fairy healing, independent 0–100% drop rates for rupees, ammo, hearts, and magic (100% is normal), optional fairy drop removal, rupee loss or moon crash on death, and 2×/3× purchase prices)
- Widescreen and adjustable gameplay and cutscene field of view
- References in text to the bottom screen and other 3DS specific features have been replaced with any new controls for a more console-like experience
- Correct rupee sounds for HLE audio (for the first time through a 3DS emulator!)
- Pause menu background image adapts to resolution (3DS/emulators default to 240p)
- Correct bloom lighting at higher resolutions
- Custom texture support
- English, French, and Spanish game languages, plus German and Italian with a European cartridge and Japanese with a Japanese cartridge
- Reworked free camera that recovers its gameplay distance after targeting, form changes, and first-person items
- First-person mouse and right-stick aiming, adjustable stick response, and optional shoulder-button firing

## Screenshots

<table>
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

Press **F1** in game to open settings, including controls, graphics, and Restoration options (**Fn–F1** on Macs using media keys). [Installation and settings](resources/mm3d/release-docs/INSTALL.md)

## Updating

- **Linux / Steam Deck standalone.** Close DekUI, back up `user/`, and place the new AppImage beside your existing game and `user/` folder. Make it executable and launch it. For a previous extracted Linux release, use the folder that contains `AppRun` and `user/`. If switching from RecompLauncher, copy its `recompdata/user/` folder beside the AppImage as `user/` and use the same region’s game dump.
- **Windows / macOS standalone.** Close DekUI and back up the entire `user/` folder beside the old application. Put the new release in a separate writable folder, copy your old `user/` folder and game dump beside the new application, then launch it.
- **RecompLauncher.** Update DekUI through the launcher. If you’re moving from standalone 1.1.0, transfer your save archive and any HD pictographs into the launcher installation. [Save transfer instructions](resources/mm3d/release-docs/INSTALL.md#bring-your-110-saves-into-recomplauncher)

**Use the USA Rev 1 dump to continue a 1.1.0 save.** European and Japanese editions each use a separate save archive. Keep each region in its own game folder.

Upgrading from 2.1.0 to 3.0.0 applies the new HUD layout and appearance once. Setup backs up your previous settings under `user/setup/resource-upgrade-backup-*/backup/config/mm3d-local/presentation.json`. You can customize the HUD again in **F1 → HUD**. Future launches keep your changes.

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

Found a bug or crash? Please report it at:
https://github.com/tgacquin/mm3d-dekui/issues

Include your version, operating system, and steps to reproduce the issue.

## Note about this project

AI was used extensively for the purpose of identifying each element the game renders and allowing repositioning, scaling, and transforming of them from the bottom screen to the top screen. This project otherwise would not have been feasible for me to do as the game is not yet decompiled and changes have to be done at the assembly level. However, all repositioning/scaling of the elements for a clean interface was done by me and required a lot of forethought in terms of
how the layouts should look. For those unwilling to try this project because of this, please play the recompilation which is also an excellent way to enjoy this game.

Thank you to leoetlino for his work on Project Restoration!
