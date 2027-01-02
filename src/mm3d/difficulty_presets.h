// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/settings.h"

namespace MM3D::DifficultyPresets {

inline DifficultySettings Hero() {
    DifficultySettings settings;
    settings.damage_multiplier = 2;
    settings.heart_drop_rate = 0;
    return settings;
}

struct Preset {
    const char* name;
    const char* description;
    DifficultySettings settings;
};

inline const Preset Choices[] = {
    {"Default", "Resets all settings on the Difficulty tab.", {}},
    {"Hero", "Double damage and no heart drops.", Hero()},
};

// Only individual settings are saved. Recognize a preset again if the player
// changes an option and later puts it back.
inline const Preset* Current(const DifficultySettings& settings) {
    for (const auto& preset : Choices) {
        if (preset.settings == settings)
            return &preset;
    }
    return nullptr;
}

} // namespace MM3D::DifficultyPresets
