// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/magic_consumption.h"
#include "mm3d/settings.h"

namespace MM3D::DifficultyPresets {

inline DifficultySettings Hero() {
    DifficultySettings settings;
    settings.damage_multiplier = 2;
    settings.heart_drop_rate = 0;
    return settings;
}

inline DifficultySettings HeroPlus() {
    auto settings = Hero();
    settings.damage_multiplier = 4;
    settings.weaker_enhanced_defense = true;
    settings.magic_consumption_multiplier = 1.25f;
    settings.quick_spin_magic_units = 2 * MagicConsumption::ChargedSpinUnits;
    settings.red_potion_hearts = settings.blue_potion_hearts = 5;
    settings.bottled_fairy_hearts = settings.temple_fairy_hearts = 1;
    settings.disable_fairy_drops = true;

    // Each rate is the number of drops kept out of ten.
    settings.rupee_drop_rate = 3;
    settings.special_rupee_drop_rate = 2;
    settings.limit_repeat_chest_rupees = true;
    settings.reduce_curiosity_payouts = true;
    settings.reduce_light_arrow_rewards = true;
    settings.lose_rupees_on_death = true;
    settings.double_prices = true;
    settings.harder_minigames.SetEnabled(true);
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
    {"Hero+", "4x damage including bosses. No heart or fairy drops. Reduces healing and rupee drops, "
              "increases magic costs and enables all Economy options and harder minigames.", HeroPlus()},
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
