# Installation

## What you need

Use a decrypted Rev 1 cartridge dump in `.cci` or `.3ds` format. USA and European cartridges need v1.1 preinstalled. Japanese Rev 1 (CTR-P-AJRJ) support is experimental. For standalone play, keep exactly one game file beside the application.

Use a separate application folder for each region. Each region has its own save archive. Fan translation imports require the USA version.

Project Restoration and the required HUD layouts are included. Optional custom texture packs are separate.

## RecompLauncher

For Linux and Steam Deck, use the standalone AppImage instructions below. On Windows and macOS, select your cartridge dump in Easy Setup and keep it at that location. DekUI stores launcher-managed saves, settings, and logs under `recompdata/user/` inside its installation.

### Bring your 1.1.0 saves into RecompLauncher

1. Close DekUI and back up the `user` folder beside your old DekUI application. In the new RecompLauncher installation, locate `recompdata/user/`. You can transfer saves before Easy Setup by creating any missing destination folders.
2. Use a USA Rev 1 dump to continue your 1.1.0 saves. European and Japanese versions have separate save archives. In the old `user/sdmc/Nintendo 3DS/` folder, open the two consecutive all-zero folders, then `title/00040000/00125500/`. Copy the entire `data` folder to the same relative location under `recompdata/user/`. This keeps all three slots, the archive metadata, and any classic owl checkpoints together. If the destination already contains progress you want to keep, back up its `data` folder separately before replacing it. Choose one complete save set.
3. If your old `user/config/mm3d-local/pictographs/` folder exists, copy its photos into `recompdata/user/config/mm3d-local/pictographs/`. Keep any photos already at the destination.
4. Finish Easy Setup if needed, then check the file-select screen for your old slots. Keep the original backup until you have confirmed your progress.

## Windows

1. Extract `Dekui-3.0.0-Windows-x64.zip` into a writable location and open the `dekui` folder.
2. Keep `Dekui.exe`, its DLLs, and the `plugins`, `tools`, `resources`, and `runtime` folders together.
3. Put your game beside `Dekui.exe`, then open it.

Windows 10/11 x64 and a Vulkan-capable graphics driver are required. Python is bundled privately for setup; you do not need to install it or modify PATH. The application is unsigned.

## Linux / Steam Deck

1. Put `Dekui-3.0.0-Linux-x86_64.AppImage` and one supported game dump together in a writable folder. If you downloaded a GitHub Actions ZIP, extract the AppImage first.
2. In the file properties, enable **Is executable**, then open the AppImage. First launch creates `user/` beside it for saves and settings.
3. To update, close DekUI, back up `user/`, and put the new AppImage in the same folder. Make it executable and launch it. This also works if the previous release launched through `AppRun`.

If switching from RecompLauncher, close it and copy the entire `recompdata/user/` folder beside the AppImage as `user/` before first launch. Use the same region’s game dump to continue your save.

Setup requires Python 3.9 or newer. Gameplay requires a Vulkan-capable graphics driver. If FUSE is unavailable, run the AppImage with `APPIMAGE_EXTRACT_AND_RUN=1` in its environment.

## macOS (Apple Silicon)

1. Extract `Dekui-3.0.0-macOS-arm64.zip`. If downloading a build artifact from Actions, extract its outer ZIP first.
2. Move the entire `dekui` folder with Finder to a writable location, such as Documents. Keep `Dekui.app`, `tools`, and `resources` together; do not move only the app.
3. Put your game beside `Dekui.app`, then open it.
4. If macOS blocks the app because the developer cannot be verified, open **System Settings → Privacy & Security → Open Anyway**, then confirm **Open**.

An Apple Silicon Mac (M1 or newer) running macOS 13.4 or newer is required. This package does not support Intel Macs. Python and app dependencies are bundled; Homebrew and developer tools are not required. The app is ad-hoc signed and is not Apple-notarized.

If the app cannot find its adjacent files after downloading, quit it, move the entire extracted folder with Finder, and reopen it.

## First launch and later launches

First launch silently checks the game and builds the required mod files in `user/` before opening the game. Allow extra time on first launch. There are no file-selection forms or preparation progress windows; an error is shown if setup cannot finish.

The game stays in place; setup does not move or duplicate it. Later launches check for required resource upgrades and use the prepared files. Keep the game in the application folder: missing or unsupported games block gameplay.

## Settings

Press **F1** (or **Fn–F1** on a Mac using media keys) for General, Graphics, Camera, HUD, Difficulty, Restoration, QOL, Audio, Controls, and About. Game touchscreen input is disabled. Controller and keyboard mappings can be changed under Controls.

Fullscreen defaults to **F11** on Windows/Linux and **Control–Command–F** on macOS. Change the shortcut under **Controls → Fullscreen shortcut**. **Esc** leaves fullscreen. New profiles start fullscreen; your chosen windowed/fullscreen mode is remembered for later launches.

With the default controls, **Start** opens the item menu and a left-stick click toggles the minimap. If you turn off stick-click controls, the default shortcut becomes **ZR + Start**. The HUD settings show the shortcut for your selected layout. The full map remains available from the inventory Map tab.

### Share a HUD preset

Open **F1 → HUD** and scroll below the reset buttons. Choose **Export HUD settings** to save your layout, appearance, and HD text choices to `DekUI-HUD.json`. You can rename this file to keep several layouts.

Choose **Import HUD settings** to apply and save a DekUI preset immediately. Export your current setup first if you want to switch back. Other settings and game saves stay unchanged. SariaUI presets use a different format.

### Optional stick-click controls

New installations enable **Controls → Use stick-click controls** with the following layout:

| Input | Action |
| --- | --- |
| Left-stick click | Hide or show the minimap |
| Right-stick click | Enter first-person view or use the Pictograph Box |
| ZL | Equip and use Item I |
| ZR | Equip and use Item II |

Upgrades from 1.1.0 keep your previous stick-click preference. English, French, and Spanish instructions and button prompts follow the selected layout. Turning it off restores the previous controls and instructions. Existing custom controller bindings are preserved; check them under **Controls → Configure controller / keyboard** if a stick click does not respond.

### Pictograph photos

**Graphics → HD Pictograph photos (restart required)** is enabled by default. New HD photos use widescreen framing and the game's rendering resolution. If taking or viewing photos causes crashes or stalls, disable this option and restart the game. Native photos will be used, and HD capture, loading, and saving will be bypassed. Previously saved HD files remain on disk. Existing low-resolution photos cannot gain detail by enabling HD.

### Audio

**Audio → Audio mode** offers **Balanced** and **Accurate HLE**. Balanced corrects the identified rupee samples, including other effects using those same samples, while retaining standard processing for other sounds. Accurate HLE applies the broader audio-accuracy behavior.

New installations default to Balanced. When upgrading, previous audio selections migrate to Balanced once. Choosing Accurate HLE afterward is remembered.

### Fan translations

Under **General → Fan translation**, choose **Import translation folder…** and select the pack's `romfs` folder or its parent. Importing enables the pack. Restart the game to apply it. Uncheck **Use imported translation** and restart to return to your saved language.

With **Use imported translation** checked, choose **Auto-detect** or a language under **Text, prompts, and artwork**. The available languages are Brazilian Portuguese, Russian, Polish, Arabic and experimental Simplified Chinese. Chinese requires a pack with its own font. If detection fails, the imported dialogue stays in place and additional text, prompts, and artwork use English. Restart after changing the selection.

### Custom textures

For an optional texture pack, use **Graphics → Open texture folder**, install a compatible pack, enable **Use custom textures**, and restart Dekui.

## Updates and saves

1. Close Dekui and back up your entire `user` folder.
2. On Linux, follow the AppImage update instructions above. On Windows and macOS, extract the complete new release into a separate writable folder.
3. If you chose a new folder, copy your existing `user` folder and game file beside the new application.
4. Launch the new version.

When upgrading from 2.1.0 to 3.0.0, setup backs up your previous settings and resets all HUD settings to the release defaults once, including HD text settings. Later launches keep your edits.

Desktop players upgrading from 1.1.0 get the new HUD and menu layout once, including positions, sizes, visibility and filtering. Graphics, controls and bindings, difficulty, and Restoration choices carry over. Other presentation preferences and volume return to their release defaults. Later changes are saved normally. Setup backs up replaced settings and preserves save slots, classic checkpoints, pictographs and texture packs.

On Windows and macOS, keep the app with its bundled `tools`, `resources`, and runtime folders.

If the upgrade fails or is interrupted, the game will not open; relaunch to retry. Resource backups are retained under `user/setup/resource-upgrade-backup-*` after success, or `user/setup/resource-upgrade-pending/backup` while an upgrade is pending. Do not delete your `user` folder or these backups to troubleshoot.
