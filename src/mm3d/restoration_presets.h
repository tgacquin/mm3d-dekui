// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/settings.h"

namespace MM3D::RestorationPresets {

enum class Style { MM3D, Project, Classic, Custom };

struct Availability {
    bool compatible_dialogue = true;
    bool bombers = true;
    bool fairies = true;
    bool notebook_popups = true;
};

// Keep the individual settings as the only persisted state. This also lets
// existing profiles and manual changes show the matching preset immediately.
struct Option {
    bool Settings::* setting;
    bool Availability::* available = nullptr;
};

inline constexpr Option ClassicOptions[] = {
    {&Settings::classic_saving},
    {&Settings::classic_double_time},
    {&Settings::classic_koume_rewards},
    {&Settings::classic_fairy_rewards, &Availability::fairies},
    {&Settings::classic_bombers, &Availability::bombers},
    {&Settings::classic_bomber_locations},
    {&Settings::classic_stray_fairies},
    {&Settings::classic_anju_kafei},
    {&Settings::classic_boss_warps},
    {&Settings::classic_soaring},
    {&Settings::classic_stone_mask, &Availability::compatible_dialogue},
    {&Settings::classic_tatl, &Availability::compatible_dialogue},
    {&Settings::classic_deku_palace},
    {&Settings::classic_goron_elder},
    {&Settings::classic_well},
    {&Settings::classic_spider_house},
    {&Settings::classic_octoroks},
    {&Settings::classic_notebook_popups, &Availability::notebook_popups},
    {&Settings::disable_bomber_approach},
};

inline bool Enabled(Option option, Availability support) {
    return !option.available || support.*option.available;
}

inline void Apply(Settings& settings, Style style, Availability support) {
    if (style == Style::Custom)
        return;
    settings.sword_activate_owls = style != Style::MM3D;
    settings.restoration_save_prompt = style != Style::MM3D;
    settings.project_restoration.fill(style != Style::MM3D);
    for (const auto& option : ClassicOptions)
        settings.*option.setting = style == Style::Classic && Enabled(option, support);
}

// Only four Project Restoration settings belong to the QOL tab. Applying
// the entire Project preset would also clear the player's Classic choices.
inline void ResetQol(Settings& settings) {
    namespace PR = ProjectRestoration;
    const Settings defaults{};
    settings.free_aim = defaults.free_aim;
    settings.disable_aim_lock_on = defaults.disable_aim_lock_on;
    settings.fast_target_recenter = defaults.fast_target_recenter;
    settings.disable_low_health_beep = defaults.disable_low_health_beep;
    settings.disable_tatl_reminders = defaults.disable_tatl_reminders;
    for (auto feature : {PR::Elegy, PR::Soaring, PR::Notebook, PR::Hints})
        settings.project_restoration[feature] = defaults.project_restoration[feature];
}

inline Style Current(const Settings& settings, Availability support) {
    bool none = true, all = true;
    for (const auto& option : ClassicOptions) {
        const bool value = settings.*option.setting;
        none &= !value;
        all &= value == Enabled(option, support);
    }
    if (settings.sword_activate_owls && settings.restoration_save_prompt &&
        settings.project_restoration == ProjectRestoration::Defaults) {
        if (none)
            return Style::Project;
        if (all)
            return Style::Classic;
    }
    if (none && !settings.sword_activate_owls && !settings.restoration_save_prompt &&
        settings.project_restoration == ProjectRestoration::Options{})
        return Style::MM3D;
    return Style::Custom;
}
} // namespace MM3D::RestorationPresets
