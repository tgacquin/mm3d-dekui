# Installation

## What you need

Use a decrypted Rev 1 cartridge dump in `.cci` or `.3ds` format. USA and European cartridges need v1.1 preinstalled. Japanese Rev 1 (CTR-P-AJRJ) support is experimental. For standalone play, keep exactly one game file beside the application.

Use a separate application folder for each region. Each region has its own save archive. Fan translation imports require the USA version.

Project Restoration and the required HUD layouts are included. Optional custom texture packs are separate.

## Windows

1. Extract `Dekui-3.0.0-Windows-x64.zip` into a writable location and open the `dekui` folder.
2. Keep `Dekui.exe`, its DLLs, and the `plugins`, `tools`, `resources`, and `runtime` folders together.
3. Put your game beside `Dekui.exe`, then open it.

Windows 10/11 x64 and a Vulkan-capable graphics driver are required. Python is bundled privately for setup; you do not need to install it or modify PATH. The application is unsigned.

## Linux / Steam Deck

1. Put `Dekui-3.0.0-Linux-x86_64.AppImage` and one supported game dump together in a writable folder. If you downloaded a GitHub Actions ZIP, extract the AppImage first.
2. In the file properties, enable **Is executable**, then open the AppImage. First launch creates `user/` beside it for saves and settings.
3. To update, close DekUI, back up `user/`, and put the new AppImage in the same folder. Make it executable and launch it. This also works if the previous release launched through `AppRun`.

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

The game stays in place; setup does not move or duplicate it. Later launches use the prepared files. Keep the game in the application folder: missing or unsupported games block gameplay. Older installations using `game/mm3d.cci` remain supported.

## Settings

Press **F1** (or **Fn–F1** on a Mac using media keys) for General, Graphics, Camera, HUD, Difficulty, Restoration, QOL, Audio, Controls, and About. Game touchscreen input is disabled. Controller and keyboard mappings can be changed under Controls.

Fullscreen defaults to **F11** on Windows/Linux and **Control–Command–F** on macOS. Change the shortcut under **Controls → Fullscreen shortcut**. **Esc** leaves fullscreen. New profiles start fullscreen; your chosen windowed/fullscreen mode is remembered for later launches.

With the default controls, **Start** opens the item menu and a left-stick click toggles the minimap. The full map remains available from the inventory Map tab.

For an optional texture pack, use **Graphics → Open texture folder**, install a compatible pack, enable **Use custom textures**, and restart Dekui.

## Updates and saves

Back up `user/` before updating. Preserve your game and the entire `user/` folder, including saves. Replace application files with the complete new package; keep its runtime and resource folders together.

When upgrading from 2.1.0 to 3.0.0, setup backs up your previous settings and resets all HUD settings to the release defaults once, including HD text settings. Later launches keep your edits.

Desktop players upgrading from 1.1.0 get the new HUD and menu layout once, including positions, sizes, visibility and filtering. Graphics, controls and bindings, difficulty, and Restoration choices carry over. Other presentation preferences and volume return to their release defaults. Later changes are saved normally. Setup backs up replaced settings and preserves save slots, classic checkpoints, pictographs and texture packs. If setup reports an incomplete or incompatible installation, preserve that folder and try a fresh application folder. Do not delete saves to troubleshoot.
