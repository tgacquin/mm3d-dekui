# Changelog

## 2.1.0

### Restoration

- **F1 → Restoration** adds **MM3D style**, **Project Restoration**, **Restoration+** and **Classic** presets. Restoration+ now includes **Classic bank location**, **Classic Bomber locations** and **Bombers don't share rumors** where supported. It keeps MM3D’s permanent owl saves and time selector. You can still adjust each checkbox. The single-screen HUD, controls and camera stay in place across presets.
- **Project Restoration** has 19 switches across Restoration and QOL. The 17 starred options apply after restarting the game. Owl strikes and **Save prompt after the rewind** apply immediately. Every preset keeps the initial rewind confirmation. Classic saving replaces the later save question with an automatic save.
- **Ice Arrows** now includes Classic Octoroks. Your existing Ice Arrows setting controls both after a restart.
- With **Activate owl statues with a sword or stick** on, strike each owl once to activate it, then use Talk to save. With it off, use Talk for both.
- All presets keep the three D-pad mask shortcuts and ZL/ZR ocarina controls. The extra buttons for skipping transformation animations remain optional.
- **Classic Bombers Quest** restores the original way to obtain the Bombers' Notebook. If you already have it, you keep it. Restart the game after changing this setting.
- **Classic Bomber's Notebook pop-ups** show rumors, events, and new people in a textbox without opening the Notebook. Supported versions include all three original regions and compatible imported translations. This option is off by default and requires a restart.
- **Classic Great Fairy rewards** restores the original reward order. Changes apply outside the fountain. An upgraded meter may be partially filled after reloading.

### Difficulty

- Damage, Healing and Economy now have their own headings. Drop rates display as percentages and keep your existing settings.
- **Reduce Light Arrow rewards** in Economy replaces the 50-rupee Light Arrow drop with a 5-rupee drop. Fixed enemy rewards keep their usual value.
- The harder **Town Shooting Gallery** now shuffles the 15 original waves. Octoroks dive one second sooner, and a perfect score is still 50.

### Languages and HUD

- The first launch after updating applies the new HUD layout and appearance, including the clock and minimap. Setup backs up your previous settings. Later launches keep your edits.

- **Boss titles** under HD text sharpens boss names and subtitles in every supported desktop language.
- Added experimental desktop support for Japanese Rev 1 cartridges, including Japanese name entry and HD text.
- Compatible USA fan translation packs can now use matching text, prompts, and artwork in Brazilian Portuguese, Russian, Polish, Arabic and experimental Simplified Chinese.
- Share HUD presets through **F1 → HUD** and adjust the thickness of the magic meter border.

### Fixes

- Classic Notebook pop-ups now wait for the prize textbox to close when the game skips an NPC already recorded that cycle.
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
