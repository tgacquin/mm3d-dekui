// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/settings.h"

namespace MM3D::RestorationPresets {

enum class Style { MM3D, Project, Plus, Classic, Custom };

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
    bool in_plus;
    bool Availability::* available = nullptr;
};

inline constexpr Option ClassicOptions[] = {
    {&Settings::classic_bombers, true, &Availability::bombers},
    {&Settings::classic_bomber_locations, true},
    {&Settings::disable_bomber_approach, true},
    {&Settings::disable_bomber_rumors, true, &Availability::bombers},
    {&Settings::classic_notebook_popups, true, &Availability::notebook_popups},
    {&Settings::classic_bank, true},
    {&Settings::classic_saving, false},
    {&Settings::classic_soaring, true},
    {&Settings::classic_double_time, false},
    {&Settings::classic_tatl, true, &Availability::compatible_dialogue},
    {&Settings::classic_boss_warps, false},
    {&Settings::classic_stray_fairies, true},
    {&Settings::classic_deku_palace, false},
    {&Settings::classic_deku_shrine, false},
    {&Settings::classic_well, false},
    {&Settings::classic_goron_elder, true},
    {&Settings::classic_anju_kafei, false},
    {&Settings::classic_spider_house, false},
    {&Settings::classic_stone_mask, true, &Availability::compatible_dialogue},
    {&Settings::classic_koume_rewards, false},
    {&Settings::classic_fairy_rewards, false, &Availability::fairies},
};

inline bool Enabled(Option option, Style style, Availability support) {
    const bool selected = style == Style::Classic || (style == Style::Plus && option.in_plus);
    return selected && (!option.available || support.*option.available);
}

inline void Apply(Settings& settings, Style style, Availability support) {
    if (style == Style::Custom)
        return;
    settings.sword_activate_owls = style != Style::MM3D;
    settings.restoration_save_prompt = style != Style::MM3D;
    settings.project_restoration.fill(style != Style::MM3D);
    for (const auto& option : ClassicOptions)
        settings.*option.setting = Enabled(option, style, support);
}

// Reset only QOL settings. Preserve preferences hidden by Classic overrides.
inline void ResetQol(Settings& settings) {
    namespace PR = ProjectRestoration;
    const Settings defaults{};
    settings.free_aim = defaults.free_aim;
    settings.disable_aim_lock_on = defaults.disable_aim_lock_on;
    settings.fast_target_recenter = defaults.fast_target_recenter;
    settings.disable_low_health_beep = defaults.disable_low_health_beep;
    settings.disable_tatl_reminders = defaults.disable_tatl_reminders;
    if (!settings.classic_saving)
        settings.restoration_save_prompt = defaults.restoration_save_prompt;
    if (!settings.disable_bomber_rumors)
        settings.disable_bomber_approach = defaults.disable_bomber_approach;
    for (auto feature : {PR::Elegy, PR::Soaring, PR::Notebook, PR::Hints})
        settings.project_restoration[feature] = defaults.project_restoration[feature];
}

inline Style Current(const Settings& settings, Availability support) {
    bool none = true, plus = true, all = true;
    for (const auto& option : ClassicOptions) {
        const bool value = settings.*option.setting;
        none &= !value;
        plus &= value == Enabled(option, Style::Plus, support);
        all &= value == Enabled(option, Style::Classic, support);
    }
    if (settings.sword_activate_owls && settings.restoration_save_prompt &&
        settings.project_restoration == ProjectRestoration::Defaults) {
        if (none)
            return Style::Project;
        if (plus)
            return Style::Plus;
        if (all)
            return Style::Classic;
    }
    if (none && !settings.sword_activate_owls && !settings.restoration_save_prompt &&
        settings.project_restoration == ProjectRestoration::Options{})
        return Style::MM3D;
    return Style::Custom;
}
} // namespace MM3D::RestorationPresets
