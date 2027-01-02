# Changelog

## 3.0.0 — The Restoration Update

### Restorations

- **Classic bank location.** Moves the bank from South to West Clock Town and restores the Clock Tower’s rear wall in close and distant views.
- **N64 clock.** Adds the original clock as an optional HUD replacement. Desktop imports support US N64 dumps and 2Ship, GLideN64 or rt64 PNG packs.
- **Stone Mask.** Moves Shiro to the road to Ikana and removes the Pirates’ Fortress hint and targeting cue.
- **Song of Soaring.** Restores the owl meeting and song engraving to the swamp ledge on the way to Woodfall.
- **Bomber locations.** Moves the two crate hiders from South Clock Town and the Laundry Pool to North and East Clock Town and restores the Cucco gliding Bomber.
- **Bombers don’t share rumors.** Replaces rumors with greetings and tips based on Link’s form.
- **Notebook pop-ups.** Moved out of experimental. Restores the original Bomber's Notebook pop ups, accounting for MM3D's new rumor system and event milestones/failures.
- **Anju and Kafei.** Restores the original scheduling/requirements for Anju and Kafei.
- **Deku Palace.** Removes the shortcut in the Bean Seller’s cave and the hint about it.
- **Deku Butler race.** Restores the damaging walls of fire in place of the metal gates and hides the minimap throughout the shrine.
- **Tatl.** Restores N64 clues and skips extra MM3D hints.
- **Boss warps.** Restores functionality where a boss must be defeated to unlock its warp point.
- **Stray Fairies.** Restores the location of two fairies in Woodfall and one in Snowhead.
- **Goron Elder.** Restores Goron Elder's position changes in snowball throughout the 3 days.
- **Beneath the Well.** Restores Gibdos asking for Blue Potion, milk, 5 Magic Beans, 10 Deku Nuts or 10 Bombs.
- **Oceanside Spider House.** Restores the requirement for completion to be done on Day 1 for Adult Wallet.
- **Koume and graveyard rewards.** Restores swapped Koume and graveyard rewards (heart piece and bottle).
- **Presets.** Added four restoration presets. Changing individual settings will show Custom. Presets also apply to the Project Restoration settings under QOL.
  - **MM3D style.** Turns off all restorations for the original Majora's Mask 3D experience while maintaining some Project Restoration QOL improvements like d-pad masks, system audio, ZL/ZR for ocarina, and leaving Swordsman School while the minigame is active.
  - **Project Restoration.** Default for new profiles. Provides 19 individual settings for movement, songs, platforms, Ice Arrows, glitches, the fourth Heart Piece sound, saving, QOL and the fights with Odolwa, Goht, Gyorg, Twinmold and Captain Keeta. Starred settings require a restart.
  - **Restoration+.** Includes all restorations from Project Restoration, as well as the West Clock Town bank, Bombers Quest, Bomber locations, Notebook pop-ups, Song of Soaring, restored Tatl hints, Stray Fairies, Goron Elder locations, Deku Shrine, and Stone Mask. Retains MM3D saving and time selection.
  - **Classic.** Enables all supported Classic options.

> [!NOTE]
> - **Bombers don’t approach automatically** has ben moved to **QOL** and the new **Bombers don’t share rumors** restoration overrides it.
>
> - **Faster Elegy of Emptiness**, **Faster Song of Soaring**, **Faster Notebook transitions** and **Fewer distractions** have been moved from Restorations to QOL
>
> - **Classic Bombers** restoration has been renamed to **Classic Bombers Quest**.
>
> - **Ice Arrows** restoration now also replace the blue, sparkling Octorocks with regular red ones.
>
> - **Owl statues** previously accepted either a strike or talking to them to activate them when the **Activate owl statues with a sword or stick** restoration was off. However, when off, you now can only talk to them to activate them.
>
> - **Save prompt after rewind** moved to **QOL**. Classic saving skips the prompt and saves automatically.
>
> - Odolwa has been adjusted to only keep the center Deku Flower, and th deku nut ston has been shortened from 3.5 to 2 seconds. Below 8 HP, the chance of a sword spin rises from 50% to 75% when that attack is available.

### Difficulty

- **Damage**
  - Separate boss damage multiplier.
  - Options to weaken the Gilded Sword and Great Fairy’s Sword independently.
- **Magic**
  - Magic consumption multiplier.
  - Adjustable quick spin magic cost.
- **Healing**
  - Adjustable temple fairy healing.
- **Drops**
  - Separate drop rates for ammo, hearts and magic.
- **Time and death**
  - Adjustable time lost on death.
- **Economy**
  - Separate drop rates for regular and special rupees.
  - Optional cap on repeat chest rewards after rewinding.
  - Option to reduce Curiosity Shop payouts.
  - Option to reduce Light Arrow rewards.
- **Harder minigames**
  - **Deku Playground.** Daily time limits reduced to 45, 40 and 35 seconds. Platforms move 25% faster and are 15% smaller in width and depth.
  - **Honey & Darling.** Reduced daily time limits to 30, 25 and 17 seconds.
  - **Koume’s Boat Cruise.** Targets circle in either direction, swing in a semicircle or teleport once per second. Circling targets have a 50% chance to move 15% faster. Requires at least 30 hits and a new record.
  - **Town Shooting Gallery.** Shuffles all 15 waves. Octoroks dive one second earlier.
  - **Swamp Shooting Gallery.** Reduced the time limit from 100 to 72 seconds.
  - **Spirit House.** Reduced the time limit from 3 minutes to 2.
  - **Swordsman’s School.** Expert course logs stay up for 4 seconds instead of 6.
  - **Doggy Racetrack.** Shuffles speeds each race. First pays triple, second double and third returns the bet. The bonus requires first place and at least 150 rupees in winnings.
  - **Treasure Chest Shop.** Reduced the time limit from 45 to 35 seconds.
  - **Romani Ranch.** Aliens move toward the barn 75% faster and no longer appear on the minimap.
  - **Fisherman’s Jumping Game.** Score 22 points in 60 seconds. The flame has a 20% chance to move midair after you jump off a torch island and a separate 50% chance when you land in the center.
  - **Beaver Race.** The 20-ring race starts with 31 seconds (29 on rematches). The 25-ring race starts with 25 seconds (21 on rematches). Each ring adds 3 seconds.

### Controls and HUD

- **Better 3rd person aiming.** Added a reticle and 360 degree movement while aiming. Supports right stick, gyro and mouse aiming on foot and horseback. Z-targeting while aiming defaults off.
- **Controller deadzones.** Added an option to use only the controller’s deadzones (on by default). Camera movement should now feel more responsive.
- **Control prompts.** Replaced references to the sticks and D-pad with their corresponding glyphs.
- **HUD layout.** Added a single slider for padding for all four edges. Updated the default HUD layout and added a shadow at top of the item slot bar.
- **Location and day/night banners.** Added customizable day/night banners and both types now have allow darkness to be changed to the original MM3D.

### Fixes

- **Goron camera.** Fixed a camera jump when starting a roll just after entering an area.
- **Deku camera.** Fixed the camera zooming out and snapping back when moving the right stick during a water hop after targeting.
- **Day changes.** Fixed screen not turning to black before new day.
- **Great Fairy rewards.** Hearts and magic no longer stay up throughout Great Fairy dialogue.
- Fixed places where hearts wouldn’t be hidden when they should be.

### Other changes

- **Translations.** Updated quest hints, minigame rules, reward icons and Notebook entries in supported languages.
- **Code readability.** Refactored the code for readability, including clearer names for memory addresses and event flags. Added a contributor guide explaining how settings, game hooks and tests fit together.

<details>
<summary><b>Detailed interpolation improvements</b></summary>

- **Title screen and cutscenes.** Improved interpolation on the title screen and during Zelda’s Ocarina flashback.
- **Characters.** Smoothed the Rosa Sisters’ clothing and fixed jitter in Zora Link’s head fin when aiming.
- **Enemies.** Smoothed the movement of Poes’ arms and lanterns and Big Octo’s shrinking animation when defeated.
- **Deku Shrine.** Smoothed the flames and the rise and fall of the fire walls.
- **Effects.** Smoothed Tatl’s glow, sun glare, the UFO and alien glare at Romani Ranch, and the movement and rotation of sparkles when the North Clock Town balloon pops.
- **Item pickups.** Smoothed rotation and movement when Link holds up masks, elemental arrows, bottles, trade items, the Hookshot, Dungeon Map, Boss Key, Heart Container and Odolwa’s Remains. The Moon’s Tear now rotates together with its glow and sparkles.

</details>

## 2.1.0

### Restoration

- **Classic Bombers** restores the original way to obtain the Bombers' Notebook. If you already have it, you keep it. Restart the game after changing this setting.
- **Classic Bomber's Notebook pop-ups (Experimental)** shows rumors, events, and new people in a textbox without opening the Notebook. It works with the original dialogue in all three regions and is disabled with imported translations. This option is off by default, requires a restart, and may cause soft locks or crashes.
- **Classic Great Fairy rewards** gives you the upgraded Spin Attack at Woodfall and Double Magic at Snowhead. Changes take effect outside the fountain. If you've only completed Snowhead, you can reload with up to 48 magic.

### Languages and HUD

- **Boss titles** under HD text sharpens boss names and subtitles in every supported desktop language.
- Added experimental desktop support for Japanese Rev 1 cartridges, including Japanese name entry and HD text.
- Compatible USA fan translation packs can now use matching text, prompts, and artwork in Brazilian Portuguese, Russian, Polish, Arabic and experimental Simplified Chinese.
- Share HUD presets through **F1 → HUD** and adjust the thickness of the magic meter border.

### Fixes

- Pause menu icons now follow the L/R and ZL/ZR swap when using custom textures.
- Fixed the camera staying zoomed out after Deku flower flight or pushing a block.
- Corrected Tatl’s glow in widescreen and improved the placement of Epona’s carrots during the final hours.

## 2.0.0

### Highlights

- **HD text.** Added high-resolution lettering for dialogue, the HUD clock and counters, action buttons, file select, maps, the Bomber’s Notebook, dawn cards, and minigame messages. Choose a resolution from 1× to 4×, enable HD text by category, and let custom texture packs take priority if you prefer.
- **Camera overhaul.** Reworked how the free camera carries its distance between gameplay, targeting, first-person items, and form changes. The camera now returns to its intended gameplay distance more consistently, making it much less likely to get stuck close to Link or far away.
- **Bomber’s Notebook overhaul.** Reproportioned the event cards, schedule rows, and portraits. Cards and rows now animate as they expand, scrolling is smoother, and the cursor and Tatl alarm follow the list through transitions.
- **Controller rumble.** Added rumble for events including explosions, fishing, nearby secrets, and cutscenes. Rumble strength is adjustable.
- **European cartridge support.** Desktop DekUI now accepts decrypted European Rev 1 cartridges alongside USA Rev 1. Added support for regional dialogue, button prompts, prices, and fees. Fan translation imports still require the USA version.

### Graphics and interpolation

- **HUD texture filtering.** Choose **Game default**, **Nearest neighbor**, or **Linear** for HUD and menu artwork. Game default uses the game’s original mix of filters. Linear is the DekUI default.
- **Graphics options.** Added FXAA and a sky bloom toggle. The draw distance setting now covers additional scenery and props, including palm trees, rocks, and Gossip Stones.
- **Expanded interpolation and added support for up to 120 FPS.** Choose a target frame rate or match your display’s refresh rate.

  <details>
  <summary><b>Detailed interpolation improvements</b></summary>

  **Characters, enemies, and objects**

  - Tingle’s balloon now stretches and compresses smoothly as he bobs up and down.
  - The Great Bay turtle’s body and flippers move smoothly as it swims away.
  - Smoothed the giant Goron’s animation in Snowhead, the Ice ChuChu’s wobble, and the Big Poe’s body and lantern.
  - Stalchild bones now continue moving smoothly after they detach, including the last piece to fall.
  - Fixed the tips of Majora’s Wrath’s whips swinging past their intended positions between frames.
  - Bushes follow Link’s hands smoothly while he carries them.
  - Smoothed the held Bombchu’s rotation, the spinning Fishing Hole Pass and milk bottle rewards, and the spikes and core of hanging mines.
  - Honey & Darling’s targets now move smoothly as they split in half and the pieces scatter.
  - Smoothed an additional sliding door in Pirates’ Fortress as it opens and closes.
  - Smoothed the ground moving beneath Link as Epona drags him in the opening cutscene.

  **Water and swimming**

  - Smoothed the water surfaces and layered currents in Pirates’ Fortress, along with the rising water spout and its cap.
  - Smoothed the scrolling green water in Great Bay and additional current layers and pipe water in Great Bay Temple. The layers keep their individual speeds as they loop.
  - Smoothed the waterfalls in the Great Fairy Fountains, including additional layers in Great Bay.
  - Smoothed the waterfalls, spray, and pool surface in the Gossip Stone grotto.
  - The spinning wakes behind the beavers now move continuously during their race.
  - Smoothed the camera’s field-of-view change as Zora Link enters the water.

  **Particles, lighting, and song effects**

  - Smoothed the scrolling and rotating layers behind the Scarecrow’s Song.
  - Smoothed the expanding rings and ground shockwave from Goron Link’s pound, including on slopes.
  - Smoothed Skulltula landing effects under the Swamp Spider House lighting.
  - Improved falling snow where overlapping groups of flakes previously moved at 30 FPS.
  - Smoothed cut grass fragments in Snowhead and vine fragments in the Swamp Spider House.
  - Smoothed the stretching fairy bubbles, bubbles from hitting slimes, and snoring bubbles of different sizes.
  - Expanded coverage for the ice particles that appear when an enemy freezes.
  - Smoothed the movement and flicker of individual torches, the green Gibdo flames, and the rotating rays in the sun glare.

  **HUD, dialogue, and screen transitions**

  - Smoothed the black circle as it opens and closes during screen transitions.
  - Fixed the Lens of Truth causing interpolation to drop to 30 FPS in Snowhead Temple’s pillar room.
  - Dialogue letters now appear more evenly in both CPU and GPU interpolation modes when several letters are revealed together.
  - Expanded heart-pulse interpolation to cover more heart states and outlines. The rounded edge of the magic meter now follows the fill smoothly.
  - Smoothed the floating point values in the Shooting Gallery and the layered “Perfect” lettering in minigames.

  **Title and file-select animation**

  - The title and file-select screens now animate natively at 60–120 FPS. This includes the title logo and background characters, along with the file stones, buttons, and cursor on file select.

  </details>

### Controls

- Added right-stick aiming in first person and optional mouse aiming. Mouse and stick input can be used together. First-person stick acceleration and deceleration are independently adjustable.
- Added optional shoulder-button firing for the bow, Hookshot, and Pictograph Box. It uses the shoulder button available in your control layout so equipped items stay accessible. Link can still shield while walking with the bow drawn.
- Added options to swap shoulder buttons, swap Start and Select, and switch pause tabs with a sideways flick of the right stick. Start opens the item menu by default.

### HUD and menus

- Updated the default HUD and pause-menu layouts. HUD elements now support fractional pixel offsets and percentage scaling. Adjusted heart borders, timer placement, and the spacing between the clock and Epona’s carrots at smaller HUD sizes.
- Added optional leading zeros for rupees based on wallet capacity. Minigame counters use the same digit spacing as rupees.
- Updated HUD visibility for messages that let you keep playing, including fairy, Skulltula, and Gossip Stone notifications. The clock and minimap fade out for these messages, and the full HUD fades during doors and other transitions. Fixed several dialogue and minigame prompts that showed only the hearts.
- Epona’s carrots now start fading as Link mounts or dismounts.
- Equipped-item cursors now appear as the Items and Masks pages open. Improved selection animations and cursor layering across Items, Masks, and Gear, and added wraparound navigation.
- Stabilized the dungeon-map parchment when switching floors and extended it behind the green banner. Areas without a map now show **No Map** on the top screen.
- Updated file-select transitions, the name-entry keyboard, and particle colors. Custom-colored particles retain variation in shade.
- The **Show Pictograph** prompt now uses the same even frame around the photo as the Gear viewer.
- Added **Return to Title** from the pause menu, with a localized confirmation prompt and an audio fade. Fixed the menu exit sound being cut off after assigning an item or switching tabs.

### Saving, setup, and stability

- With Classic Saving enabled, feather statues stay inactive even when strike activation is enabled. Updated the European save confirmation to match the USA version’s flash and fade.
- Fixed bottled fairies sometimes leaving Link at zero hearts after revival.
- Improved custom texture handling during area changes. Pending replacements are discarded when their original textures are no longer in use.
- Fixed the desktop Quit confirmation buttons and improved Vulkan shutdown on Windows.
- Startup messages now identify unsupported cartridge dumps, multiple game files in the same folder, and game files moved after RecompLauncher setup.

### Upgrading from 1.1.0

- **The new HUD and menu layouts apply automatically once.** This includes positions, sizes, visibility, and filtering. Graphics settings, controls and bindings, difficulty, and Restoration preferences carry over. Other presentation settings and volume reset to the 2.0.0 defaults. Setup backs up the settings it replaces.
- **Use a USA Rev 1 cartridge to continue a 1.1.0 save.** The European version uses a separate save archive. The upgrade preserves save slots, classic checkpoints, pictographs, and texture packs.
- Configure DekUI in game with **F1** when using RecompLauncher. Players moving from standalone DekUI can transfer all three save slots, classic checkpoints, and HD pictographs. [Save transfer instructions](INSTALL.md#bring-your-110-saves-into-recomplauncher)

## 1.1.0

### Added

- **ZL and ZR for item slots I and II**
  - Enable **Use stick-click controls** under Controls.
  - **Right-stick click:** enter first-person view or use the Pictograph Box.
  - **Left-stick click:** toggle the minimap.
  - **ZL:** equip and use Item I.
  - **ZR:** equip and use Item II.

- **Fan translation support**
  - Import a compatible translation pack under **General → Fan translation**.
  - Made primarily to allow for the Portuguese translation.

- **Widescreen + HD Pictograph photos**
  - Pictograph photos are now taken in widescreen and at the resolution of the window.

### Improved

- &nbsp;&nbsp;&nbsp;&nbsp;**Numerous 60 FPS interpolation improvements**
  - Expanded coverage for previously missed actor parts, moving objects, water, and particle effects.
  - Brought additional CPU particle-interpolation coverage to GPU mode.
  - Improved recovery from interpolation interruptions when entering water.

  <details>

  <summary><b>&nbsp;Detailed interpolation improvements</b></summary>

  > &nbsp;&nbsp;&nbsp;&nbsp;**Actors, Bosses & Objects**
  >
  > - Horseback bowstring motion, including firing, and Bunny Hood ears.
  > - Burrowed Deku Link's protruding head.
  > - Additional sliding doors in Spider House, Ikana, Pirate Fortress, and Great Bay Temple.
  > - Marine Research Lab fish and Bombchus.
  > - Freezard shrinking during defeat and Snowhead's rising pillar ice sections.
  > - Great Bay Temple's spinning machinery.
  > - Wart's body, eye, and bubbles.
  > - Gekko's small green jelly bubbles and combined jelly.
  > - Deku Princess's eyes following her head and Koume's target.
  > - Cow tails and the ghost balloon.
  > - Eyegore's previously missed meshes.
  > - Giant Link's hands when holding a boulder.
  > - Red and blue Twinmold during punching and swinging.

  > &nbsp;&nbsp;&nbsp;&nbsp;**Particles & Environmental Effects**
  >
  > - More waterfall effects in Great Bay and Zora Hall.
  > - Swimming Zora bubbles and popped-bubble particles.
  > - Mirror-shield reflected light and its animated glow.
  > - Stone Tower's fire rings and updrafts.
  > - Garo Master's sword flames.

  > &nbsp;&nbsp;&nbsp;&nbsp;**GPU Interpolation**
  >
  > - Expanded coverage for bubbles, ice particles, sparks, sword trails, shockwaves, and Garo sword flames.
  > - Added missing handling for fireworks, chest particles, fire impacts, droplets, ripples, and splashes.
  > - Expanded coverage for snow, forest particles, leaves, debris, moths, and torch animation.

  </details>

- **Audio modes**
  - Replaced the previous choices with **Balanced** and **Accurate HLE**.
  - **Balanced** corrects only incorect emulator sounds while maintaining the crispness of standard HLE audio.
  - **Accurate HLE** applies the broader audio-accuracy behavior, can sound more muffled.


### Fixed

- Fixed annoying switches to 30fps when underwater which were especially prevalent in the Great Bay Temple
- Fixed a softlock when striking an owl statue with a Deku Stick while strike activation is enabled.
- Fixed black screen on start up caused by a presentation deadlock when interpolation was on.
- Fixed a GPU-specific interpolation rejection during the day-closing transition.
- Fixed the Gear Pictograph retaining its old centered position after an update.
- Fixed the Moon mask-selection description box retaining its old centered position after an update.

## 1.0.0

### Added

- Optional “Fast time” difficulty setting, disabled by default. Uses the first-cycle clock rate (50% faster than normal) and speeds up time under Inverted Song of Time while keeping NPC schedules synchronized. Song of Double Time is unchanged.

- Optional “Dying moves time forward 6 hours” difficulty setting, disabled by default. Continuing after death advances the clock and updates the day when crossing dawn; reaching or passing the final dawn triggers the world ending. Fairy revivals, pit falls and deaths on the Moon are unaffected.

### Changed

- Expanded interpolation coverage for actor attachments, held items, particles, water effects, textboxes, inventory screens, file select, map zoom, and HUD animations. Coverage remains incomplete; some effects still animate at 30fps.
- Select Item retains its native timing with interpolated opening and closing animations.
- Improved notebook scrollbars and overlays, mask selection layout, and dawn/dusk sounds when advancing time after death.

## 1.0.0-beta.2

### Added

- 60fps CPU interpolation (default) and GPU interpolation, with an Original 30fps option under Graphics.
  Interpolation is still a work in progress; expect artifacts and some textures/models running at 30fps.
- New toggleable restoration features:
  - **Classic saving:** Saving that closely mimics the N64 original. Saving at an owl statue creates a temporary
    save. Saving returns to the title screen only if a save from a Song of Time reset already exists.
    A glowing icon will be visible next to your profile name indicating
    the temporary save. The temporary save is consumed when loaded; the permanent Song of Time save remains.
    You cannot save at feather statues while Classic Saving is enabled.
    Avoid switching this on and off to avoid unexpected behavior. The default is Project Restoration behavior.
  - **Classic Song of Double Time:** Mimics N64 behavior of advancing time to only dawn or night.
  - **Bombers don't approach automatically:** Stops Bombers from running up to you.
  - **Activate owl statues with a sword:** Owl statues can only be activated by hitting
    them. Skips Tatl telling you about the statue in Clock Town and automatic activation.
- Draw-distance sliders for NPCs and other distant objects.
- New QoL tab to disable Tatl interruptions and low health beeping.
- New 3x prices and fees difficulty option.
- New double defense difficulty option (reduces damage by 1/3 instead of 1/2).
- New modifiable HUD elements (minimap opacity and location banner positioning).
- Apple Silicon macOS support.
- French and Spanish language support that includes the new button prompts and messages.
- Configurable hotkeys for fullscreen and custom textures.

### Improved

- Reduced CPU interpolation overhead and frame-presentation stalls.
- Reworked the brown Majora-themed sidebar on "Select an item" and "Songs" screens. Select an item
  now doesn't use a background and the song list uses a cleaner semi-transparent background.
- Menus now adapt to screen shrinking at the end of Days 1 and 2.
- Ocarina prompts now remain visible while the song list is open.
- Added a fading backdrop behind the Song of Double Time selector.
- Added F1 hint at startup so users know how to access the settings menu.
- Fullscreen/windowed preference is now remembered; Esc exits fullscreen.

### Fixed

- Removed accidentally left in unused editor profiles and stopped automatic editor snapshots in release builds.
- Reduced cutscene FOV by 2 degrees to prevent missing geometry being visible.
- Fixed gyro input failing after controller reconnection.
- Fixed Gear-screen issues, including particles and rain still moving while paused.
- Fixed controller mapping incorrectly detecting stick movement when assigning buttons.

Android support is planned next...

## 1.0.0-beta.1 (2026-10-02)

- Initial release.
