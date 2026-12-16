// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <string_view>
namespace MM3D::HintStone {
inline std::atomic<bool> restored{false};
inline bool initialized=false;
inline void Initialize(bool value) {
    // Startup only. The game caches RomFS offsets, so a save state must not
    // remount these scenes at a different size after a menu change.
    if(!initialized){restored.store(value);initialized=true;}
}
// Setup installs edited Clock Tower scenes without the Sheikah Stone and its
// introduction (tools/mm3d/clock_tower.py). Skipping them uses the ROM's own.
inline bool UseOriginal(std::string_view path) {
    return restored.load()&&(path=="/scenes/z2_insidetower_info.zsi"||
                             path=="/scenes/z2_insidetower_0_info.zsi");
}
}
