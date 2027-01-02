#include <QJsonArray>
// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include "mm3d/settings.h"
#include "mm3d/hud_preset.h"
#include "mm3d/layout_units.h"
#include "mm3d/counter_font.h"
#include "mm3d/actor_draw_distance.h"
#include "mm3d/camera_distance.h"
#include "mm3d/death_penalties.h"
#include "mm3d/magic_consumption.h"

namespace MM3D {

namespace {
// Keep the original profile keys so a partial selection survives upgrades.
constexpr struct {
    const char* key;
    bool MinigameDifficulty::* selected;
} Minigames[] = {
    {"harder_deku_playground", &MinigameDifficulty::deku_playground},
    {"harder_honey_darling", &MinigameDifficulty::honey_darling},
    {"harder_koume_targets", &MinigameDifficulty::koume_targets},
    {"harder_town_shooting_gallery", &MinigameDifficulty::town_shooting_gallery},
    {"harder_swamp_shooting_gallery", &MinigameDifficulty::swamp_shooting_gallery},
    {"harder_spirit_house", &MinigameDifficulty::spirit_house},
    {"harder_swordsman_school", &MinigameDifficulty::swordsman_school},
    {"harder_doggy_racetrack", &MinigameDifficulty::doggy_racetrack},
    {"harder_treasure_chest_shop", &MinigameDifficulty::treasure_chest_shop},
    {"harder_romani_ranch", &MinigameDifficulty::romani_ranch},
    {"harder_fisherman", &MinigameDifficulty::fisherman},
    {"harder_beaver_race", &MinigameDifficulty::beaver_race},
};

constexpr std::array PressStartColorKeys{"startup_press_start_r", "startup_press_start_g",
                                         "startup_press_start_b"};

// The same schema drives both directions. An omitted adjustment is neutral.
template <class Layout, class Field>
void HudLayoutFields(Layout& layout, Field field, bool player_preset = false) {
    const auto pose = [&](const QString& key, auto& placement) {
        field(key + "_x", placement.x, false);
        field(key + "_y", placement.y, false);
        field(key + "_scale", placement.scale, true);
    };
    for (unsigned i = 0; i < HudAdjustments::Count; ++i)
        pose(HudAdjustments::Keys[i], layout.parts[i]);
    for (unsigned i = 0; i < HudAdjustments::ButtonKeys.size(); ++i) {
        const auto key = QString("button_%1_").arg(HudAdjustments::ButtonKeys[i]);
        field(key + "x", layout.button_x[i], false);
        field(key + "y", layout.button_y[i], false);
    }
    field("overall_scale", layout.overall, true);
    pose("n64_clock", layout.n64_clock);
    field("n64_carrots_y", layout.n64_carrots_y, false);
    field("padding_all", layout.padding_all, false);
    field("padding_top", layout.top, false);
    field("padding_bottom", layout.bottom, false);
    field("padding_left", layout.left, false);
    field("padding_right", layout.right, false);
    field("banner_y", layout.banner_y, false);
    field("textbox_y", layout.textbox_y, false);
    field("textbox_scale", layout.textbox_scale, true);
    field("heart_spacing", layout.heart_spacing, true);
    field("counter_row_spacing", layout.rupee_key_spacing, false);
    field("magic_width", layout.magic_width, true);
    field("magic_height", layout.magic_height, true);
    if (player_preset)
        return; // Remaining controls are exclusive to the developer editor.
    field("magic_one_row_y", layout.magic_one_row_y, false);
    field("magic_two_row_y", layout.magic_two_row_y, false);
    pose("counter_digits", layout.counter);
    pose("ammo_digits", layout.ammo);
    field("counter_digit_spacing", layout.digit_spacing, false);
    field("ammo_digit_spacing", layout.ammo_spacing, false);
}

HudAdjustments::Layout ReadHudLayout(const QJsonObject& json) {
    HudAdjustments::Layout result;
    HudLayoutFields(result, [&](const QString& key, float& value, bool scale) {
        const double number = json.value(key).toDouble(value);
        if (std::isfinite(number) && std::abs(number) <= std::numeric_limits<float>::max())
            value = static_cast<float>(scale ? std::max(number, double(HudAdjustments::MinScale))
                                             : number);
    });
    // Older layouts used the native clock scale for both displays.
    if (!json.contains("n64_clock_scale"))
        result.n64_clock.scale = result.parts[HudAdjustments::Clock].scale;
    return result;
}

QJsonObject WriteHudLayout(const HudAdjustments::Layout& layout) {
    QJsonObject object;
    HudLayoutFields(layout, [&](const QString& key, float value, bool scale) {
        const float fallback = key == "n64_clock_scale" ? layout.parts[HudAdjustments::Clock].scale
                                                        : (scale ? 1.f : 0.f);
        if (value != fallback)
            object.insert(key, value);
    });
    return object;
}

// Geometry uses the same stable keys as the existing presentation format.
bool HudLayerKey(const QString& key) {
    return key == "hud_authored_layout" || key == "hud_player_layout";
}

bool PlacementKey(const QString& key) {
    if (key.startsWith("player_hud_") || key == "hd_text_scale")
        return false;
    return key == "scale" || key == "x" || key == "y" || key.endsWith("_x") || key.endsWith("_y") ||
           key.endsWith("_scale") || key.endsWith("_width") || key.endsWith("_height") ||
           key.endsWith("_margin") || key.endsWith("_spacing") || key.endsWith("_gap") ||
           key == "file_select_particle_size" || key == "file_select_particle_light_radius" ||
           key == "file_select_particle_2_size" || key == "file_select_particle_2_light_radius" ||
           key.endsWith("_flip_peak") || key == "file_select_focus_growth";
}
} // namespace

bool MinigameDifficulty::AnySelected() const {
    for (const auto& game : Minigames) {
        if (this->*game.selected)
            return true;
    }
    return false;
}

void MinigameDifficulty::SetEnabled(bool value) {
    enabled = value;
    if (enabled && !AnySelected()) {
        for (const auto& game : Minigames)
            this->*game.selected = true;
    }
}

// The old location slider applied extra darkness on top of the authored color.
static float LegacyBannerDarkness(float extra, float brightness) {
    return extra == 0.f ? HudAdjustments::UseBannerDefault : 1.f - brightness * (1.f - extra);
}

// Prefer an explicit day/night adjustment when an older profile set both differently.
static float SharedBannerDarkness(float location, float time) {
    return time >= 0.f ? time : location;
}

namespace HudPreset {
// Write every player control, including neutral offsets, so importing a preset
// also clears adjustments the sender left at their defaults.
template <class Profile, class Field>
static void Fields(Profile& profile, Field field) {
    auto& hud = profile.player_hud;
    HudLayoutFields(
        hud.player,
        [&](const QString& key, auto& value, bool scale) {
            field(key, value, scale ? HudAdjustments::MinScale : -LayoutLimit, LayoutLimit);
        },
        true);
    field("filtering", hud.filtering, 0, int(HudSampling::Mode::Nearest));
    field("opacity", hud.opacity, 0, 1);
    field("magic_border_scale", hud.magic_border_scale, 0, MagicBorder::MaxThickness);
    // Keep both version 1 preset keys readable by earlier builds.
    float location = hud.banner_darkness, time = hud.banner_darkness;
    field("location_banner_darkness", location, HudAdjustments::UseBannerDefault, 1);
    field("time_banner_darkness", time, HudAdjustments::UseBannerDefault, 1);
    if constexpr (!std::is_const_v<Profile>)
        hud.banner_darkness = SharedBannerDarkness(location, time);
    field("time_banner_height", hud.time_banner_height, .5, 1);
    field("time_banner_text_scale", hud.time_banner_text_scale, .5, 1.5);
    field("mirror_item_buttons", hud.mirror_item_buttons);
    field("use_n64_clock", hud.use_n64_clock);
    field("animate_clock", hud.animate_clock);
    field("bounce_rupees", hud.bounce_rupees);
    field("minimap_opacity", profile.minimap_opacity, 0, 1);
    field("minimap_parchment", profile.minimap_parchment.enabled);
    field("hd_font", profile.hd_font);
    field("hd_text_scale", profile.hd_text_scale, 1, HDFont::Scale);
    field("hd_text_types", profile.hd_text_types, 0, HDFont::AllTypes);
    field("hd_custom_overrides", profile.hd_custom_overrides);
    field("hd_file_name_outline", profile.hd_file_name_outline);
    field("hd_ammo_enabled", profile.ammo_numbers.enabled);
    field("hd_fishing_pass_enabled", profile.ammo_numbers.fishing_pass_enabled);
    field("hd_hud_clock", profile.hd_hud_clock);
    field("hd_dawn_cards", profile.dawn_cards.enabled);
}

QString Export(const Settings& settings, const QString& path) {
    QJsonObject values;
    Fields(settings, [&](const QString& key, auto value, auto...) {
        if constexpr (std::is_same_v<decltype(value), bool>)
            values.insert(key, value);
        else
            values.insert(key, static_cast<double>(value));
    });
    const QJsonObject preset{{"format", "DekUI-HUD"}, {"version", 1}, {"settings", values}};
    const auto bytes = QJsonDocument(preset).toJson();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit())
        return file.errorString();
    return {};
}

QString Import(Settings& settings, const QString& path, const QString& profile_path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return file.errorString();
    constexpr qint64 limit = 256 * 1024;
    const auto bytes = file.read(limit + 1);
    if (file.error() != QFileDevice::NoError)
        return file.errorString();
    if (bytes.size() > limit)
        return "This file is too large for a HUD preset.";
    const auto preset = QJsonDocument::fromJson(bytes).object();
    if (preset.value("format").toString() != "DekUI-HUD")
        return "Choose a DekUI preset exported from the HUD tab.";
    if (preset.value("version").toInt() != 1)
        return "Unsupported HUD preset version.";
    auto values = preset.value("settings").toObject();
    if (!values.contains("n64_clock_scale"))
        values.insert("n64_clock_scale", values.value("clock_scale"));
    // Older presets never had a choice of clock or per-clock offsets.
    if (!values.contains("use_n64_clock"))
        values.insert("use_n64_clock", settings.player_hud.use_n64_clock);
    if (!values.contains("n64_clock_x"))
        values.insert("n64_clock_x", 0);
    if (!values.contains("n64_clock_y"))
        values.insert("n64_clock_y", 0);
    if (!values.contains("padding_all"))
        values.insert("padding_all", 0);
    if (!values.contains("n64_carrots_y"))
        values.insert("n64_carrots_y", 0);
    for (const auto* key : {"time_banner_height", "time_banner_text_scale"})
        if (!values.contains(key))
            values.insert(key, 1);
    if (!values.contains("location_banner_darkness") && !values.contains("time_banner_darkness")) {
        const double extra = values.value("banner_darkness").toDouble(-1);
        if (extra < 0 || extra > 1)
            return "Invalid location banner darkness.";
        values.insert("location_banner_darkness",
                      LegacyBannerDarkness(float(extra), settings.banners.parts[0].brightness));
        values.insert("time_banner_darkness", HudAdjustments::UseBannerDefault);
    }
    Settings candidate = settings;
    QString invalid;
    Fields(candidate, [&](const QString& key, auto& target, double low = 0, double high = 1) {
        if (!invalid.isEmpty())
            return;
        using T = std::remove_reference_t<decltype(target)>;
        const auto value = values.value(key);
        if constexpr (std::is_same_v<T, bool>) {
            if (!value.isBool())
                invalid = key;
            else
                target = value.toBool();
        } else {
            const double number = value.toDouble();
            if (!value.isDouble() || !std::isfinite(number) || number < low || number > high ||
                (!std::is_floating_point_v<T> && std::trunc(number) != number))
                invalid = key;
            else
                target = static_cast<T>(number);
        }
    });
    if (!invalid.isEmpty())
        return QString("Missing or invalid HUD setting: %1").arg(invalid);
    if ((candidate.hd_text_types & ~HDFont::AllTypes) ||
        std::ranges::find(HDFont::TextScales, candidate.hd_text_scale) == HDFont::TextScales.end())
        return "Invalid HD text settings.";
    if (!candidate.Save(profile_path))
        return "Could not save the player profile.";
    settings = std::move(candidate);
    return {};
}
} // namespace HudPreset

std::shared_ptr<const Settings> Settings::LayoutOrigin(
    const SubmenuHeader::Options* installed_header) {
    if (!layout_origin) {
        auto base = std::make_shared<Settings>(*this);
        if (!live_submenu_header && installed_header)
            base->submenu_header = *installed_header;
        layout_origin = std::move(base);
    }
    return layout_origin;
}

bool Settings::Load(const QString& path) {
    QFile file(path);
    // A missing file is a normal first launch. An existing unreadable or
    // invalid file must never be replaced by defaults after a failed load.
    save_blocked = file.exists();
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
        return false;
    QJsonParseError error;
    const auto document = QJsonDocument::fromJson(file.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return false;
    return Load(document.object());
}

bool Settings::Load(const QJsonObject& object) {
    if (object.value("version").toInt() != 1)
        return false;
    layout_origin.reset();
    ReadValues(object);
    const auto saved_placements = object.value("editor_layout_origin").toObject();
    if (!saved_placements.isEmpty()) {
        auto origin_settings = std::make_shared<Settings>(*this);
        auto origin_values = object;
        for (auto it = saved_placements.begin(); it != saved_placements.end(); ++it)
            if ((PlacementKey(it.key()) && it.value().isDouble()) ||
                (HudLayerKey(it.key()) && it.value().isObject()))
                origin_values[it.key()] = it.value();
        origin_settings->ReadValues(origin_values);
        layout_origin = std::move(origin_settings);
    }
    save_blocked = false;
    return true;
}

// Load calls this for both the live profile and the editor's original layout.
// Keep the JSON keys paired with Values below when adding a setting.
void Settings::ReadValues(const QJsonObject& object) {
    const auto saved_placements = object.value("editor_layout_origin").toObject();
    const auto read_number = [&](const char* key, float fallback, float minimum, float maximum) {
        const double number = object.value(key).toDouble(fallback);
        if (!std::isfinite(number) || std::abs(number) > std::numeric_limits<float>::max())
            return fallback;
        if (saved_placements.contains(key) && PlacementKey(key)) {
            // The old limits still apply when importing legacy layouts.
            const QString name = QLatin1String(key);
            if (name.endsWith("_flip_peak") || name == "file_select_focus_growth")
                return float(std::clamp(number, double(minimum), double(maximum)));
            const bool requires_positive_scale =
                (name.endsWith("_scale") || name.contains("_scale_") || name.endsWith("_height") ||
                 name.endsWith("_width") || name == "file_select_particle_size" ||
                 name == "file_select_particle_light_radius" ||
                 name == "file_select_particle_2_size" ||
                 name == "file_select_particle_2_light_radius") &&
                minimum > 0;
            return float(std::clamp(number,
                                    requires_positive_scale ? double(HudAdjustments::MinScale)
                                                            : -double(LayoutLimit),
                                    double(LayoutLimit)));
        }
        return static_cast<float>(std::clamp(number, double(minimum), double(maximum)));
    };

    // Menu clock and page layouts
    header_clock.rotate_sun = object.value("header_rotate_sun").toBool(false);
    header_clock.sun_rpm = read_number("header_sun_rpm", 3.f, .5f, 60.f);
    header_clock.rock_moon = object.value("header_rock_moon").toBool(false);
    header_clock.moon_degrees = read_number("header_moon_degrees", 4.f, 0.f, 30.f);
    header_clock.moon_seconds = read_number("header_moon_seconds", 6.f, 1.f, 30.f);
    live_submenu_header = object.value("live_submenu_header").toBool(false);
    for (const auto& f : SubmenuHeader::Fields)
        submenu_header.*f.member =
            read_number(f.key, SubmenuHeader::Options{}.*f.member, f.lo, f.hi);
    if (object.contains("inventory_native")) {
        inventory_menu.enabled = object.value("inventory_native").toBool(true);
        inventory_menu.x = read_number("inventory_panel_x", 0.f, -320.f, 320.f);
        inventory_menu.y = read_number("inventory_panel_y", 32.f, -240.f, 240.f);
        inventory_menu.scale = read_number("inventory_panel_scale", .8f, .5f, 1.5f);
    }
    inventory_menu.masks_x = read_number("inventory_masks_x", 0.f, -320.f, 320.f);
    notebook_live.schedule_prompt = object.value("notebook_schedule_prompt").toBool(true);
    notebook_live.schedule_prompt_y = read_number("notebook_schedule_prompt_y", -40, -240, 240);
    notebook_live.map_prompt = object.value("notebook_map_prompt").toBool(true);
    notebook_live.map_prompt_y = read_number("notebook_map_prompt_y", -20, -240, 240);
    notebook_live.event_prompt = object.value("notebook_event_prompt").toBool(true);
    notebook_live.prompt_x = read_number("notebook_buttons_x", 0, -400, 400);
    notebook_live.prompt_y = read_number("notebook_prompt_y", 0, -240, 240);
    notebook_live.prompt_scale = read_number("notebook_buttons_scale", 1, .5f, 2);
    notebook_live.prompt_icon_scale = read_number("notebook_buttons_icon_scale", 1, .5f, 2);
    if (!object.contains("notebook_buttons_x") &&
        notebook_live.map_prompt_y == notebook_live.prompt_y)
        notebook_live.map_prompt_y = std::max(-240.f, notebook_live.prompt_y - 20.f);
    notebook_live.alarm_speed = read_number("notebook_alarm_speed", 1.f, .25f, 4.f);
    notebook_live.alarm_ease_in = read_number("notebook_alarm_ease_in", .08f, 0.f, .5f);
    notebook_live.alarm_ease_out = read_number("notebook_alarm_ease_out", .12f, 0.f, .5f);
    notebook_live.popup_width = read_number("notebook_popup_width", 1.f, .5f, 3.f);
    notebook_live.popup_height = read_number("notebook_popup_height", 1.f, .5f, 3.f);
    notebook_live.expanded_rows = object.value("notebook_expanded_rows").toBool(true);
    notebook_live.show_tenth_event_row =
        object.value("notebook_show_tenth_event_row").toBool(false);
    notebook_live.smooth_scroll = object.value("notebook_smooth_scroll").toBool(true);
    notebook_live.scroll_seconds = read_number("notebook_scroll_seconds", .1f, 0.f, .3f);
    notebook_live.enlarge_schedule_row =
        object.value("notebook_enlarge_schedule_row").toBool(false);
    notebook_live.smooth_schedule_scroll =
        object.value("notebook_smooth_schedule_scroll").toBool(true);
    notebook_live.schedule_scroll_seconds =
        read_number("notebook_schedule_scroll_seconds", .1f, 0.f, .3f);
    notebook_live.event_focus_seconds = read_number("notebook_event_focus_seconds", .1f, 0.f, .3f);
    notebook_live.immediate_event_exit =
        object.value("notebook_immediate_event_exit").toBool(false);
    notebook_live.hide_event_colors = object.value("notebook_hide_event_colors").toBool(false);
    notebook_live.extend_last_event_color =
        object.value("notebook_extend_last_event_color").toBool(false);
    notebook_live.fade_last_event_color =
        object.value("notebook_fade_last_event_color").toBool(false);
    notebook_live.event_fade_rows = read_number("notebook_event_fade_rows", .5f, 0.f, 4.f);
    notebook_live.background_darkness = read_number("notebook_background_darkness", 0.f, 0.f, 1.f);
    notebook_live.enabled = object.value("notebook_native").toBool(true);
    soaring_native_select = {read_number("world_map_soaring_native_x", 0, -800, 800),
                             read_number("world_map_soaring_native_y", 400, -480, 480),
                             read_number("world_map_soaring_native_scale", 1, .1f, 3)};
    soaring_select_prompt = {read_number("world_map_soaring_select_x", 0, -400, 400),
                             read_number("world_map_soaring_select_y", 0, -240, 240),
                             read_number("world_map_soaring_select_scale", .8f, .25f, 2)};
    world_map_banner = {read_number("world_map_banner_x", 0, -800, 800),
                        read_number("world_map_banner_y", 0, -480, 480),
                        read_number("world_map_banner_scale", 1, .1f, 3)};
    dungeon_map.no_map_label = {read_number("no_map_x", 0, -800, 800),
                                read_number("no_map_y", 0, -480, 480),
                                read_number("no_map_scale", 1, .1f, 3)};
    world_map_native_zoom = {read_number("world_map_native_zoom_x", 0, -800, 800),
                             read_number("world_map_native_zoom_y", 0, -480, 480),
                             read_number("world_map_native_zoom_scale", 1, .1f, 3)};
    world_map_zoom_prompt = {read_number("world_map_zoom_prompt_x", 0, -400, 400),
                             read_number("world_map_zoom_prompt_y", 0, -240, 240),
                             read_number("world_map_zoom_prompt_scale", .8f, .25f, 2)};
    dungeon_map_move_prompt = {read_number("dungeon_map_move_prompt_x", 0, -400, 400),
                               read_number("dungeon_map_move_prompt_y", -44, -240, 240),
                               read_number("dungeon_map_move_prompt_scale", .69f, .25f, 2)};
    dungeon_map_zoom_prompt = {read_number("dungeon_map_zoom_prompt_x", 0, -400, 400),
                               read_number("dungeon_map_zoom_prompt_y", -28, -240, 240),
                               read_number("dungeon_map_zoom_prompt_scale", .69f, .25f, 2)};
    // The old dungeon hints borrowed Notebook scale/icon scale and the
    // difference between its two Y values. Notebook X never affected them.
    // Fall back only for missing keys; saving makes the map values independent.
    dungeon_map.prompts = {
        true,
        read_number("dungeon_map_prompts_x", 0, -400, 400),
        read_number("dungeon_map_prompts_y", 0, -240, 240),
        read_number("dungeon_map_prompts_scale", notebook_live.prompt_scale, .5f, 2),
        read_number("dungeon_map_prompts_icon_scale", notebook_live.prompt_icon_scale, .5f, 2),
        read_number("dungeon_map_prompts_spacing",
                    notebook_live.prompt_y - notebook_live.map_prompt_y, -480, 480)};
    // New global adjustments start neutral; retain every existing local pose.
    dungeon_map.prompt_group = {read_number("dungeon_map_buttons_x", 0, -400, 400),
                                read_number("dungeon_map_buttons_y", 0, -240, 240),
                                read_number("dungeon_map_buttons_scale", 1, .5f, 2),
                                read_number("dungeon_map_buttons_icon_scale", 1, .5f, 2)};
    dungeon_map.enabled = object.value("dungeon_map_top").toBool(true);
    dungeon_map.side_panels = object.value("dungeon_map_side_panels").toBool(true);
    dungeon_map.top_strip = object.value("dungeon_map_top_strip").toBool(true);
    dungeon_map.top_panel = {read_number("dungeon_map_top_panel_x", 0, -1024, 1024),
                             read_number("dungeon_map_top_panel_y", 0, -480, 480),
                             read_number("dungeon_map_top_panel_scale", .3125f, .1f, 3)};
    dungeon_map.panel_darkness = read_number("dungeon_map_panel_darkness", 0, 0, 1);
    dungeon_map.shadow_extension_up =
        read_number("dungeon_map_shadow_extension_up", 12.f, 0.f, 240.f);
    dungeon_map.item_floor_shadow_up =
        read_number("dungeon_map_item_floor_shadow_up", 12.f, 0.f, 240.f);
    dungeon_map.top_blend = read_number("dungeon_map_top_blend", 12.f, 0.f, 64.f);
    dungeon_map.edge_fade = read_number("dungeon_map_edge_fade", 12, 0, 64);
    dungeon_map.arrow_scale = read_number("dungeon_map_arrows_scale", 1, .1f, 3);
    for (unsigned i = 0; i < 4; ++i) {
        const auto key = QString("dungeon_map_arrow_%1_").arg(DungeonMap::ArrowNames[i]);
        dungeon_map.arrow_offsets[i] = {
            read_number((key + "x").toUtf8().constData(), 0, -800, 800),
            read_number((key + "y").toUtf8().constData(), 0, -480, 480)};
    }
    for (unsigned i = 0; i < 2; ++i) {
        const auto key = QString("dungeon_map_panel_%1_").arg(i);
        const auto d = DungeonMap::Options{}.panels[i];
        dungeon_map.panels[i] = {
            read_number((key + "x").toUtf8().constData(), d.x, -512, 512),
            read_number((key + "y").toUtf8().constData(), d.y, -480, 480),
            read_number((key + "scale").toUtf8().constData(), d.scale, .1f, 3)};
    }
    for (unsigned i = 0; i < DungeonMap::Count; ++i) {
        const auto key = QString("dungeon_map_%1_").arg(i);
        auto& p = dungeon_map.poses[i];
        const bool model = i == DungeonMap::Model, description = i == DungeonMap::Description;
        p = {read_number((key + "x").toUtf8().constData(), model || description ? 0 : 40,
                         model         ? -20
                         : description ? -320
                                       : -512,
                         model         ? 20
                         : description ? 320
                                       : 512),
             read_number((key + "y").toUtf8().constData(), 0, model ? -20 : -240, model ? 20 : 240),
             read_number((key + "scale").toUtf8().constData(), 1, model || description ? .25f : .1f,
                         model || description ? 2.f : 3.f)};
    }
    boss_title_scale = read_number("boss_title_scale", 1.f, .1f, 3.f);
    banners.settled_location_text = object.value("banner_0_settled_text").toBool(false);
    banners_migrated = object.value("banners_native").toBool(false);
    for (unsigned i = 0; i < 2; ++i) {
        const auto key = QString("banner_%1_").arg(i);
        auto& p = banners.parts[i];
        p.height = read_number((key + "height").toUtf8().constData(), 1, .25f, 3);
        p.y = read_number((key + "y").toUtf8().constData(), 0, -240, 240);
        p.text_scale = read_number((key + "text_scale").toUtf8().constData(), 1, .25f, 3);
        p.text_x = read_number((key + "text_x").toUtf8().constData(), i ? 200 : 40, -400, 400);
        p.text_y = read_number((key + "text_y").toUtf8().constData(), 0, -240, 240);
        p.brightness = read_number((key + "brightness").toUtf8().constData(), Banners::DefaultBrightness, 0, 1);
    }
    const auto read_diamond = [&](const QString& key, HudButtons::Diamond& d) {
        d.enabled = object.value(key + "enabled").toBool(false);
        d.x = read_number((key + "x").toUtf8().constData(), 350, -512, 512);
        d.y = read_number((key + "y").toUtf8().constData(), 55, -240, 240);
        d.spacing = read_number((key + "spacing").toUtf8().constData(), 24, 0, 160);
        d.rotation = read_number((key + "rotation").toUtf8().constData(), 0, -180, 180);
    };
    read_diamond("hud_diamond_", hud_buttons.diamond);
    for (unsigned i = 0; i < 3; ++i)
        read_diamond(QString("hud_button_layout_%1_diamond_").arg(i + 1),
                     hud_buttons.preset_diamonds[i]);
    const auto read_buttons = [&](const QString& prefix, HudButtons::Layout& layout) {
        for (unsigned i = 0; i < HudButtons::Count; ++i) {
            const auto key = prefix + QString::number(i) + "_";
            layout[i] = {read_number((key + "x").toUtf8().constData(), 0, -512, 512),
                         read_number((key + "y").toUtf8().constData(), HudButtons::Default()[i].y,
                                     -240, 240),
                         read_number((key + "scale").toUtf8().constData(), 1, .1f, 3)};
        }
    };
    read_buttons("hud_button_", hud_buttons.buttons);
    hud_buttons.flip_peak = read_number("hud_buttons_flip_peak", 1.2f, 1, 1.2f);
    hud_buttons.scale = read_number("hud_buttons_scale", hud_buttons.buttons[1].scale, .1f, 3);
    for (unsigned i = 0; i < 3; ++i) {
        const auto key = QString("hud_button_layout_%1_").arg(i + 1);
        hud_buttons.saved[i] = object.value(key + "saved").toBool(false);
        read_buttons(key, hud_buttons.presets[i]);
        hud_buttons.preset_flip_peaks[i] =
            read_number((key + "flip_peak").toUtf8().constData(), 1.2f, 1, 1.2f);
        hud_buttons.preset_scales[i] = read_number((key + "scale").toUtf8().constData(),
                                                   hud_buttons.presets[i][1].scale, .1f, 3);
    }
    song_reset.enabled = object.value("song_reset_top").toBool(true);
    song_reset.background_x = read_number("song_reset_background_x", 40, -512, 512);
    for (unsigned i = 0; i < SongReset::Count; ++i) {
        const auto key = QString("song_reset_%1_").arg(i);
        const bool desc = i == SongReset::Description;
        song_reset.poses[i] = {
            read_number((key + "x").toUtf8(), SongReset::Options{}.poses[i].x, desc ? -320 : -512,
                        desc ? 320 : 512),
            read_number((key + "y").toUtf8(), 0, -240, 240),
            read_number((key + "scale").toUtf8(), 1, desc ? .25f : .1f, desc ? 2 : 3)};
    }
    double_time.enabled = object.value("double_time_top").toBool(true);
    double_time.current_day_only = object.value("double_time_current_day").toBool(true);
    for (unsigned i = 0; i < DoubleTime::Count; ++i) {
        const auto key = QString("double_time_%1_").arg(i);
        double_time.poses[i] = {read_number((key + "x").toUtf8().constData(), 40, -512, 512),
                                read_number((key + "y").toUtf8().constData(), 0, -240, 240),
                                read_number((key + "scale").toUtf8().constData(), 1, .1f, 3)};
    }
    song_list.enabled = object.value("song_list_top").toBool(true);
    const auto read_songs = [&](SongList::Layout& layout, const QString& prefix) {
        const auto field = [&](const char* key, float fallback, float low, float high) {
            return read_number((prefix + key).toUtf8().constData(), fallback, low, high);
        };
        layout.background_x = field("song_list_background_x", -230.f, -512.f, 512.f);
        layout.panel_color = {field("song_panel_color_r", 1.f, 0.f, 1.f),
                              field("song_panel_color_g", 1.f, 0.f, 1.f),
                              field("song_panel_color_b", 1.f, 0.f, 1.f)};
        layout.panel_color_opacity = field("song_panel_color_opacity", 0.f, 0.f, 1.f);
        layout.panel_darkness = field("song_panel_darkness", 0.f, 0.f, 1.f);
        layout.stone_darkness = field("song_stone_darkness", 0.f, 0.f, 1.f);
        layout.column_spacing = field("song_list_column_spacing", 62.f, 40.f, 180.f);
        layout.songs = {field("song_list_x", 24.f, -512.f, 512.f),
                        field("song_list_y", 12.f, -240.f, 240.f),
                        field("song_list_scale", .35f, .1f, 2.f)};
        // Fit seven rows into the old five-row sidebar. Keep a small gap between
        // stones unless the user had already chosen a tighter spacing.
        const float old_pitch = field("song_list_spacing", 16.f, 0.f, 60.f);
        const float fitted_pitch =
            std::clamp(44.f * layout.songs.scale, old_pitch * 2.f / 3.f, old_pitch);
        layout.spacing = field("song_list_row_spacing", fitted_pitch, 0.f, 60.f);
        // Seed independent banner placement from the old grid-derived position once.
        const float song_banner_height = std::clamp(layout.songs.y - 2.f, 10.f, 18.f);
        layout.banner = {
            field("song_banner_x", layout.songs.x, -512.f, 512.f),
            field("song_banner_y", layout.songs.y - song_banner_height - 2.f, -240.f, 240.f),
            field("song_banner_scale", 1.f, .1f, 3.f)};
        layout.banner_width = field(
            "song_banner_width", (2 * layout.column_spacing + 54) * layout.songs.scale, 2.f, 600.f);
        layout.banner_height = field("song_banner_height", song_banner_height, 1.f, 40.f);
        // Preserve the old fitted bounds on migration, then save independent edges.
        layout.panel_left =
            field("song_panel_left_x",
                  std::clamp(std::min(layout.songs.x, layout.banner.x) - 4.f, -512.f, 496.f),
                  -512.f, 496.f);
        layout.panel_right =
            field("song_panel_right_x",
                  std::clamp(std::max(layout.songs.x +
                                          (2 * layout.column_spacing + 54) * layout.songs.scale,
                                      layout.banner.x + layout.banner_width * layout.banner.scale) +
                                 4.f,
                             layout.panel_left + 16.f, std::max(512.f, layout.panel_left + 16.f)),
                  layout.panel_left + 16.f, std::max(512.f, layout.panel_left + 16.f));
        layout.staff = {field("song_staff_x", 90.f, -512.f, 512.f),
                        field("song_staff_y", 0.f, -240.f, 240.f),
                        field("song_staff_scale", .8f, .1f, 2.f)};
    };
    read_songs(song_list, {});
    if (object.contains("without_scarecrow_song_list_x"))
        read_songs(song_list.without_scarecrow, "without_scarecrow_");
    else
        song_list.without_scarecrow = song_list;
    ocarina_prompt.enabled = object.value("ocarina_prompts").toBool(true);
    ocarina_prompt.x = read_number("ocarina_prompt_x", 0.f, -400.f, 400.f);
    ocarina_prompt.y = read_number("ocarina_prompt_y", 0.f, -240.f, 240.f);
    ocarina_prompt.scale = read_number("ocarina_prompt_scale", 1.f, .5f, 2.f);
    ocarina_prompt.spacing = read_number("ocarina_prompt_spacing", 22.f, 0.f, 60.f);
    ocarina_prompt.icon_scale = read_number("ocarina_icon_scale", 1.f, .5f, 2.f);

    // File selection and prompts
    file_select_prompt.enabled = object.value("file_select_prompts").toBool(true);
    file_select_prompt.x = read_number("file_select_prompt_x", 0.0f, -400.0f, 400.0f);
    file_select_prompt.y = read_number("file_select_prompt_y", 0.0f, -240.0f, 240.0f);
    file_select_prompt.scale = read_number("file_select_prompt_scale", 1.0f, 0.5f, 2.0f);
    file_select_prompt.spacing = read_number("file_select_prompt_spacing", 22.0f, 0.0f, 60.0f);
    file_select_prompt.icon_scale = read_number("file_select_prompt_icon_scale", 1.0f, 0.5f, 2.0f);
    file_select.stone_spacing = read_number("file_select_stone_spacing", 0.f, 0.f, 80.f);
    file_select.entrance_ease = read_number("file_select_entrance_ease", 2.f, 1.f, 3.f);
    file_select.focus_growth = read_number("file_select_focus_growth", .05f, 0.f, .5f);
    file_select.detail_ease = read_number("file_select_detail_ease", 3.f, 1.f, 4.f);
    file_select.focus_seconds = read_number("file_select_focus_seconds", .1f, 0.f, .3f);
    file_select.shading.shadow_opacity = read_number("file_select_shadow_opacity", .58f, 0.f, 1.f);
    file_select.shading.vignette = object.value("file_select_vignette_enabled").toBool(true);
    file_select.shading.strength = read_number("file_select_vignette_strength", .35f, 0.f, 1.f);
    file_select.shading.bottom_right = read_number("file_select_vignette_bottom_right",
                                                   FileSelectShading::BottomRightDefault, 0.f, 1.f);
    file_select.shading.width = read_number("file_select_vignette_width", .85f, .05f, 1.f);
    file_select.shading.height = read_number("file_select_vignette_height", .85f, .05f, 1.f);
    file_select.shading.softness = read_number("file_select_vignette_softness", .85f, .05f, 1.f);
    file_select.brown_panels = object.value("file_select_brown_panels").toBool(true);
    const auto read_particles = [&](const QByteArray& prefix,
                                    const FileParticles::Settings& defaults) {
        auto p = defaults;
        p.enabled = object.value(prefix + "enabled").toBool(p.enabled);
        p.custom_color = object.value(prefix + "custom_color").toBool(p.custom_color);
        for (unsigned i = 0; i < 3; ++i)
            p.color[i] = read_number(prefix + "color_" + "rgb"[i], p.color[i], 0, 1);
        p.density = std::clamp(object.value(prefix + "density").toInt(p.density), 0,
                               int(FileParticles::MaxParticles));
        p.glow = read_number(prefix + "glow", p.glow, 0, 2);
        p.opacity = read_number(prefix + "opacity", p.opacity, 0, 1);
        p.light_strength = read_number(prefix + "light_strength", p.light_strength, 0, 1);
        p.light_radius = read_number(prefix + "light_radius", p.light_radius, .25f, 3);
        p.size = read_number(prefix + "size", p.size, .25f, 3);
        p.speed = read_number(prefix + "speed", p.speed, 0, 3);
        p.spin = read_number(prefix + "spin", p.spin, 0, 3);
        p.variations = object.value(prefix + "variations").toBool(p.variations);
        return p;
    };
    file_select.particles = read_particles("file_select_particle_", {});
    file_select.secondary_particles =
        read_particles("file_select_particle_2_", FileParticles::SecondaryDefaults);
    file_select.panel_darkness = {read_number("file_select_left_panel_darkness", .6f, 0.f, 1.f),
                                  read_number("file_select_right_panel_darkness", .6f, 0.f, 1.f)};
    file_select.enabled = object.value("file_select_native").toBool(true);
    file_select.header.x = read_number("file_select_header_x", 0.f, -512.f, 512.f);
    file_select.header.y = read_number("file_select_header_y", 0.f, -512.f, 512.f);
    file_select.header.scale_x = read_number("file_select_header_scale_x", 1.f, .01f, 3.f);
    file_select.header.scale_y = read_number("file_select_header_scale_y", 1.f, .01f, 3.f);
    const NativeFileSelect::Options keyboard_defaults_colors;
    for (unsigned i = 0; i < 3; ++i) {
        const QByteArray prefix = "file_select_keyboard_";
        const char channel = "rgb"[i];
        file_select.keyboard_shadow_color[i] = read_number(prefix + "shadow_" + channel, 0, 0, 1);
        file_select.keyboard_caret_color[i] = read_number(
            prefix + "caret_" + channel, keyboard_defaults_colors.keyboard_caret_color[i], 0, 1);
        file_select.keyboard_line_color[i] = read_number(
            prefix + "line_" + channel, keyboard_defaults_colors.keyboard_line_color[i], 0, 1);
    }

    constexpr NameKeyboard::Pose keyboard_defaults;
    file_select.keyboard.x =
        read_number("file_select_keyboard_x", keyboard_defaults.x, -512.f, 512.f);
    file_select.keyboard.y =
        read_number("file_select_keyboard_y", keyboard_defaults.y, -512.f, 512.f);
    file_select.keyboard.cursor_x = read_number("file_select_keyboard_cursor_x", 0.f, -32.f, 32.f);
    file_select.keyboard.cursor_y = read_number("file_select_keyboard_cursor_y", 0.f, -32.f, 32.f);
    file_select.keyboard.scale =
        read_number("file_select_keyboard_scale", keyboard_defaults.scale, .1f, 3.f);
    file_select.title.x = read_number("file_select_title_x", 0.f, -512.f, 512.f);
    file_select.title.y = read_number("file_select_title_y", 0.f, -512.f, 512.f);
    file_select.title.scale = read_number("file_select_title_scale", 1.f, .01f, 3.f);
    fast_target_recenter = object.value("fast_target_recenter").toBool(false);
    disable_tatl_reminders = object.value("disable_tatl_reminders").toBool(false);
    disable_bomber_approach = object.value("disable_bomber_approach").toBool(false);
    disable_bomber_rumors = object.value("disable_bomber_rumors").toBool(false);
    sword_activate_owls = object.value("sword_activate_owls").toBool(true);

    // Restored gameplay options
    classic_saving = object.value("classic_saving").toBool(false);
    classic_double_time = object.value("classic_double_time").toBool(false);
    classic_fairy_rewards = object.value("classic_fairy_rewards").toBool(false);
    classic_koume_rewards = object.value("classic_koume_rewards").toBool(false);
    classic_bombers = object.value("classic_bombers").toBool(false);
    classic_stone_mask = object.value("classic_stone_mask").toBool(false);
    classic_bank = object.value("classic_bank").toBool(false);
    classic_bomber_locations = object.value("classic_bomber_locations").toBool(false);
    classic_stray_fairies = object.value("classic_stray_fairies").toBool(false);
    classic_anju_kafei = object.value("classic_anju_kafei").toBool(false);
    classic_boss_warps = object.value("classic_boss_warps").toBool(false);
    classic_soaring = object.value("classic_soaring").toBool(false);
    classic_tatl = object.value("classic_tatl").toBool(false);
    classic_deku_palace = object.value("classic_deku_palace").toBool(false);
    classic_deku_shrine = object.value("classic_deku_shrine").toBool(false);
    classic_goron_elder = object.value("classic_goron_elder").toBool(false);
    classic_spider_house = object.value("classic_spider_house").toBool(false);
    const auto restoration = object.value("project_restoration").toObject();
    project_restoration = ProjectRestoration::FromJson(restoration);
    restoration_save_prompt = restoration.value("song_of_time_save_prompt").toBool(true);
    classic_well = object.value("classic_well").toBool(false);
    classic_notebook_popups = object.value("classic_notebook_popups").toBool(false);
    startup.logo.x = read_number("startup_logo_x", 0, -400, 400);
    startup.logo.y = read_number("startup_logo_y", 0, -240, 240);
    startup.logo.scale = read_number("startup_logo_scale", 1, .1f, 3);
    startup.copyright.x = read_number("startup_copyright_x", 0, -400, 400);
    startup.copyright.y = read_number("startup_copyright_y", 0, -240, 240);
    startup.copyright.scale = read_number("startup_copyright_scale", 1, .1f, 3);
    for (unsigned c = 0; c < 3; ++c)
        startup.press_color[c] = read_number(PressStartColorKeys[c], 1.f, 0.f, 1.f);
    startup.press_glow_percent = std::clamp(object.value("startup_press_glow_percent").toInt(100),
                                            0, CounterFont::MaxPressGlowPercent);
    startup.press_start.x = read_number("startup_press_start_x", 0, -400, 400);
    startup.press_start.y = read_number("startup_press_start_y", 0, -240, 240);
    startup.press_start.scale = read_number("startup_press_start_scale", 1, .1f, 3);
    startup.loading_icon.x = read_number("startup_loading_icon_x", 0, -400, 400);
    startup.loading_icon.y = read_number("startup_loading_icon_y", 0, -240, 240);
    startup.loading_icon.scale = read_number("startup_loading_icon_scale", 1, .1f, 3);
    show_pictograph_fade_ms =
        int(read_number("show_pictograph_fade_ms", ShowPictograph::DefaultDurationMs, 0,
                        ShowPictograph::MaxDurationMs));
    show_pictograph_move_ms =
        int(read_number("show_pictograph_move_ms", ShowPictograph::DefaultDurationMs, 0,
                        ShowPictograph::MaxDurationMs));
    show_pictograph_speed = int(read_number("show_pictograph_speed", ShowPictograph::DefaultSpeed,
                                            ShowPictograph::MinSpeed, ShowPictograph::MaxSpeed));
    show_pictograph_ease_out =
        int(read_number("show_pictograph_ease_out", ShowPictograph::DefaultEaseOut, 0, 100));
    show_pictograph_dimness =
        int(read_number("show_pictograph_dimness", ShowPictograph::DefaultDimness, 0, 100));
    for (unsigned i = 0; i < ShowPictograph::Count; ++i) {
        const QByteArray key = ShowPictograph::Keys[i];
        const auto defaults = ShowPictograph::Defaults[i];
        show_pictograph[i] = {read_number(key + "x", defaults.x, -512, 512),
                              read_number(key + "y", defaults.y, -240, 240),
                              read_number(key + "scale", defaults.scale, .25f, 2)};
    }
    item_present.enabled = object.value("item_present_native").toBool(true);
    item_present.help_pose = {read_number("item_present_help_x", 280, -512, 512),
                              read_number("item_present_help_y", 180, -512, 512),
                              read_number("item_present_help_scale", .8f, .1f, 2)};
    item_present.help_spacing = read_number("item_present_help_spacing", 6, 0, 100);
    item_present.horizontal = object.value("item_present_horizontal").toBool(false);
    for (unsigned i = 0; i < NativeItemPresent::Count; ++i) {
        const QString key = QString("item_present_%1_").arg(i);
        auto& p = item_present.poses[i];
        const bool desc = i == NativeItemPresent::Description;
        p.x = read_number((key + "x").toUtf8().constData(), p.x, desc ? -320 : -512,
                          desc ? 320 : 512);
        if (i == NativeItemPresent::Background)
            continue;
        p.y = read_number((key + "y").toUtf8().constData(), p.y, desc ? -240 : -512,
                          desc ? 240 : 512);
        p.scale =
            read_number((key + "scale").toUtf8().constData(), p.scale, desc ? .25f : .1f, 2.f);
    }

    // Seed the independent moon-mask controls from the former shared placement.
    // Preserve the description's previous global dialogue pose on first load.
    mask_present = item_present;
    mask_present.horizontal = false;
    mask_present.poses[NativeItemPresent::Description] = {
        0, read_number("dialogue_y", 0, -120, 120), read_number("dialogue_scale", 1, .5f, 1)};
    mask_present.enabled = object.value("mask_present_native").toBool(mask_present.enabled);
    mask_present.help_pose = {
        read_number("mask_present_help_x", mask_present.help_pose.x, -512, 512),
        read_number("mask_present_help_y", mask_present.help_pose.y, -512, 512),
        read_number("mask_present_help_scale", mask_present.help_pose.scale, .1f, 2)};
    mask_present.help_spacing =
        read_number("mask_present_help_spacing", mask_present.help_spacing, 0, 100);
    for (unsigned i = 0; i < NativeItemPresent::Count; ++i) {
        if (i == NativeItemPresent::Background || i == NativeItemPresent::Right)
            continue;
        const QString key = QString("mask_present_%1_").arg(i);
        auto& p = mask_present.poses[i];
        const bool desc = i == NativeItemPresent::Description;
        p.x = read_number((key + "x").toUtf8().constData(), p.x, desc ? -320 : -512,
                          desc ? 320 : 512);
        p.y = read_number((key + "y").toUtf8().constData(), p.y, desc ? -240 : -512,
                          desc ? 240 : 512);
        p.scale = read_number((key + "scale").toUtf8().constData(), p.scale, desc ? .25f : .1f, 2);
    }
    for (unsigned i = 0; i < NativeFileSelect::Count; ++i) {
        const QString key = QString("file_select_%1_").arg(i);
        auto& p = file_select.poses[i];
        p.x = read_number((key + "x").toUtf8().constData(), p.x, -512.f, 512.f);
        p.y = read_number((key + "y").toUtf8().constData(), p.y, -512.f, 512.f);
        p.scale = read_number((key + "scale").toUtf8().constData(), p.scale, .1f, 2.f);
    }
    for (unsigned i = 0; i < NativeNotebook::Count; ++i) {
        const QString key = QString("notebook_live_%1_").arg(i);
        auto& p = notebook_live.poses[i];
        // Older profiles positioned the resting timeline with the description.
        if (i == NativeNotebook::ScheduleCard)
            p = notebook_live.poses[1];
        p.x = read_number((key + "x").toUtf8().constData(), p.x, -512.f, 512.f);
        p.y = read_number((key + "y").toUtf8().constData(), p.y, -512.f, 512.f);
        p.scale = read_number((key + "scale").toUtf8().constData(), p.scale, .1f, 2.f);
    }
    inventory_menu.gear.enabled = object.value("gear_enabled").toBool(true);
    inventory_menu.gear.horizontal = object.value("gear_horizontal").toBool(true);
    for (unsigned i = 0; i < GearMenu::Count; ++i) {
        if (i == GearMenu::Background || i == GearMenu::Model || i == GearMenu::Description)
            continue; // Shared inventory settings.
        const QString key = QString("gear_%1_").arg(i);
        auto& p = inventory_menu.gear.poses[i];
        const auto def = GearMenu::Options{}.poses[i];
        const bool model = i == GearMenu::Model;
        p.x = read_number((key + "x").toUtf8().constData(), def.x, model ? -20.f : -320.f,
                          model ? 20.f : 320.f);
        if (i == GearMenu::Background)
            continue;
        p.y = read_number((key + "y").toUtf8().constData(), def.y, model ? -20.f : -240.f,
                          model ? 20.f : 240.f);
        p.scale = read_number((key + "scale").toUtf8().constData(), def.scale, .25f, 2.f);
    }
    inventory_menu.masks_y = read_number("inventory_masks_y", 0.f, -240.f, 240.f);
    inventory_menu.masks_scale = read_number("inventory_masks_scale", 1.f, .5f, 1.5f);
    inventory_menu.high_res_pause = object.value("inventory_high_res_pause").toBool(true);
    inventory_menu.equip_speed =
        read_number("pause_equip_speed", NativeMenuRate::DefaultEquipSpeed,
                    NativeMenuRate::MinEquipSpeed, NativeMenuRate::MaxEquipSpeed);
    inventory_menu.selection_grow_seconds =
        read_number("pause_selection_grow_seconds", PauseIconFocus::DefaultSeconds, 0.f, 1.f);
    inventory_menu.shared_slide = object.value("inventory_shared_slide").toBool(true);
    inventory_menu.bar_enabled = object.value("inventory_bar_enabled").toBool(true);
    inventory_menu.bar_header_shadow = object.value("inventory_bar_header_shadow").toBool(true);
    inventory_menu.bar_shadow_depth = read_number("inventory_bar_shadow_depth", 4.f, .5f, 24.f);
    inventory_menu.bar_shadow_opacity = read_number("inventory_bar_shadow_opacity", .5f, 0.f, 1.f);
    inventory_menu.bar_scale = read_number("inventory_bar_scale", .65f, .35f, 1.5f);
    inventory_menu.bar_spacing = read_number("inventory_bar_spacing", 64.f, 40.f, 120.f);
    inventory_menu.bar_x = read_number("inventory_bar_x", inventory_menu.x, -320.f, 320.f);
    inventory_menu.bar_y = read_number(
        "inventory_bar_y", inventory_menu.y - 64.f * inventory_menu.bar_scale - 4.f, -240.f, 240.f);
    inventory_menu.bar_letters.x = read_number("inventory_bar_letters_x", 0.f, -64.f, 64.f);
    inventory_menu.bar_letters.y = read_number("inventory_bar_letters_y", 0.f, -64.f, 64.f);
    inventory_menu.bar_letters.scale = read_number("inventory_bar_letters_scale", 1.f, .25f, 3.f);
    inventory_menu.bar_items.x = read_number("inventory_bar_items_x", 0.f, -64.f, 64.f);
    inventory_menu.bar_items.y = read_number("inventory_bar_items_y", 0.f, -64.f, 64.f);
    inventory_menu.bar_items.scale = read_number("inventory_bar_items_scale", 1.f, .25f, 3.f);
    inventory_menu.description_x = read_number("inventory_description_x", 0.f, -320.f, 320.f);
    inventory_menu.description_y = read_number("inventory_description_y", 0.f, -240.f, 240.f);
    inventory_menu.description_scale = read_number("inventory_description_scale", 1.f, .25f, 2.f);
    inventory_menu.model_x = read_number("inventory_model_x", 0.f, -20.f, 20.f);
    inventory_menu.model_y = read_number("inventory_model_y", 0.f, -20.f, 20.f);
    inventory_menu.model_scale = read_number("inventory_model_scale", 1.f, .25f, 2.f);
    inventory_menu.gear_button.x = read_number("inventory_button_gear_x", 0.f, -400.f, 400.f);
    inventory_menu.gear_button.y = read_number("inventory_button_gear_y", 0.f, -240.f, 240.f);
    inventory_menu.gear_button.scale = read_number("inventory_button_gear_scale", 1.f, .25f, 2.f);
    inventory_menu.help.enabled = object.value("inventory_help_enabled").toBool(true);
    auto& vignette = inventory_menu.help.vignette;
    vignette.enabled = object.value("inventory_bottom_vignette_enabled").toBool(true);
    vignette.width = read_number("inventory_bottom_vignette_width", 100, 0, 100);
    vignette.height = read_number("inventory_bottom_vignette_height", 23, 1, 240);
    vignette.opacity = read_number("inventory_bottom_vignette_opacity", .49f, 0, 1);
    inventory_menu.help.horizontal = object.value("inventory_help_horizontal").toBool(false);
    inventory_menu.help.spacing = read_number("inventory_help_spacing", 6, 0, 100);
    inventory_menu.help.button_gap = read_number("inventory_help_button_gap", 4, 0, 40);
    inventory_menu.help.button_scale = read_number("inventory_help_button_scale", 1, .25f, 3);
    inventory_menu.help.text_scale = read_number("inventory_help_text_scale", 1, .25f, 3);
    inventory_menu.help.opacity = read_number("inventory_prompt_opacity", 1, 0, 1);
    inventory_menu.help.pose = {read_number("inventory_help_0_x", 280, -512, 512),
                                read_number("inventory_help_0_y", 148, -240, 240),
                                read_number("inventory_help_0_scale", .8f, .1f, 2)};
    inventory_menu.map_prompt.x =
        read_number("inventory_map_prompt_x", ItemsMapPrompt::DefaultPose.x, -400.f, 400.f);
    inventory_menu.map_prompt.y =
        read_number("inventory_map_prompt_y", ItemsMapPrompt::DefaultPose.y, -240.f, 240.f);
    inventory_menu.map_prompt.scale =
        read_number("inventory_map_prompt_scale", ItemsMapPrompt::DefaultPose.scale, .25f, 2.f);
    for (unsigned i = 0; i < 3; ++i) {
        const char* names[] = {"r", "arrow", "text"};
        const auto prefix = QString("inventory_map_prompt_%1_").arg(names[i]);
        auto& p = inventory_menu.map_prompt_elements[i];
        p.x = read_number((prefix + "x").toUtf8().constData(), ItemsMapPrompt::DefaultElements[i].x,
                          -400.f, 400.f);
        p.y = read_number((prefix + "y").toUtf8().constData(), ItemsMapPrompt::DefaultElements[i].y,
                          -240.f, 240.f);
        p.scale = read_number((prefix + "scale").toUtf8().constData(),
                              ItemsMapPrompt::DefaultElements[i].scale, .25f, 4.f);
    }

    // Older settings mirrored the inventory prompt; carry that exact layout
    // forward until the map prompt receives its own saved controls.
    map_items_prompt.pose = {
        read_number("map_items_prompt_x", -inventory_menu.map_prompt.x, -400, 400),
        read_number("map_items_prompt_y", inventory_menu.map_prompt.y, -240, 240),
        read_number("map_items_prompt_scale", inventory_menu.map_prompt.scale, .25f, 2.f)};
    for (unsigned i = 0; i < 3; ++i) {
        const char* names[] = {"l", "arrow", "text"};
        const auto prefix = QString("map_items_prompt_%1_").arg(names[i]);
        const auto& old = inventory_menu.map_prompt_elements[i];
        auto& p = map_items_prompt.elements[i];
        p.x = read_number((prefix + "x").toUtf8().constData(), -old.x, -400, 400);
        p.y = read_number((prefix + "y").toUtf8().constData(), old.y, -240, 240);
        p.scale = read_number((prefix + "scale").toUtf8().constData(), old.scale, .25f, 4.f);
    }
    inventory_menu.buttons_enabled = object.value("inventory_buttons_enabled").toBool(true);
    inventory_menu.shadow_width = read_number(
        "brown_shadow_width", read_number("inventory_shadow_width", 1.f, 0.f, 3.f), 0.f, 3.f);
    inventory_menu.shadow_opacity = read_number(
        "brown_shadow_opacity", read_number("inventory_shadow_opacity", 1.f, 0.f, 1.f), 0.f, 1.f);
    inventory_menu.background_darkness =
        read_number("inventory_background_darkness", 0.f, 0.f, 1.f);
    inventory_menu.background_enabled = object.value("inventory_background_enabled").toBool(true);
    inventory_menu.background.x = read_number("inventory_background_x", 0.f, -400.f, 400.f);
    inventory_menu.background_y_offset =
        read_number("inventory_background_y_offset", 0.f, -240.f, 240.f);
    inventory_menu.background.y =
        read_number("brown_background_y", read_number("inventory_background_y", 0.f, -240.f, 240.f),
                    -240.f, 240.f);
    inventory_menu.background.scale =
        read_number("brown_background_scale",
                    read_number("inventory_background_scale", 1.f, .25f, 2.f), .25f, 2.f);
    for (unsigned i = 0; i < inventory_menu.buttons.size(); ++i) {
        const char* names[] = {"back", "masks", "items"};
        const auto prefix = QString("inventory_button_%1_").arg(names[i]);
        auto& b = inventory_menu.buttons[i];
        b.x = read_number((prefix + "x").toUtf8().constData(), 0.f, -400.f, 400.f);
        b.y = read_number((prefix + "y").toUtf8().constData(), 0.f, -240.f, 240.f);
        b.scale = read_number((prefix + "scale").toUtf8().constData(), 1.f, .25f, 2.f);
    }

    // Older versions stored a single absolute player layout. Start both new
    // layers at their reference positions and read appearance independently.
    player_hud = {};
    if (object.value("player_hud_layout_version").toInt() == HudAdjustments::LayoutVersion) {
        player_hud.authored = ReadHudLayout(object.value("hud_authored_layout").toObject());
        player_hud.player = ReadHudLayout(object.value("hud_player_layout").toObject());
    }
    player_hud.mirror_item_buttons = object.value("player_hud_mirror_item_buttons").toBool(false);
    constexpr float pivot_limit = HudAdjustments::SunPivot::Radius;
    player_hud.sun_pivot.x = read_number("hud_sun_pivot_x", 0.f, -pivot_limit, pivot_limit);
    player_hud.sun_pivot.y = read_number("hud_sun_pivot_y", 0.f, -pivot_limit, pivot_limit);
    using Motion = HudAdjustments::RupeeBounceMotion;
    player_hud.rupee_motion.duration_ms =
        std::clamp(object.value("rupee_bounce_duration_ms").toInt(Motion{}.duration_ms),
                   Motion::MinMs, Motion::MaxMs);
    player_hud.rupee_motion.height_px =
        read_number("rupee_bounce_height_px", Motion{}.height_px, 0.f, Motion::MaxHeight);
    player_hud.bounce_rupees = object.value("player_hud_bounce_rupees").toBool(false);
    player_hud.use_n64_clock = object.value("player_hud_use_n64_clock").toBool(false);
    player_hud.animate_clock = object.value("player_hud_animate_clock").toBool(false);
    player_hud.filtering = HudSampling::FromSetting(
        object.value("player_hud_filtering").toInt(int(HudSampling::DefaultMode)));
    player_hud.opacity = read_number("player_hud_opacity", 1.f, 0.f, 1.f);
    player_hud.magic_border_scale =
        read_number("player_hud_magic_border_scale", 1.f, 0.f, MagicBorder::MaxThickness);
    const float extra = read_number("player_hud_banner_darkness", 0.f, 0.f, 1.f);
    const float location_darkness = read_number("player_hud_location_banner_darkness",
        LegacyBannerDarkness(extra, banners.parts[0].brightness), HudAdjustments::UseBannerDefault, 1.f);
    const float time_darkness = read_number("player_hud_time_banner_darkness",
        HudAdjustments::UseBannerDefault, HudAdjustments::UseBannerDefault, 1.f);
    player_hud.banner_darkness = SharedBannerDarkness(location_darkness, time_darkness);
    // Move the previous 36% default to 40% only after resolving legacy adjustments.
    if (!object.contains("player_hud_location_banner_darkness")) {
        for (auto& part : banners.parts)
            if (part.brightness == .64f)
                part.brightness = Banners::DefaultBrightness;
    }
    player_hud.time_banner_height = read_number("player_hud_time_banner_height", 1.f, .5f, 1.f);
    player_hud.time_banner_text_scale = read_number("player_hud_time_banner_text_scale", 1.f, .5f, 1.5f);
    player_hud.hide_minimap = object.value("player_hud_hide_minimap").toBool(false);
    player_hud.hide_menu_prompts = object.value("player_hud_hide_menu_prompts").toBool(false);
    // One-time migration of every older audio preference to Balanced. Keep the
    // stored mode IDs stable; the marker preserves later Accurate HLE choices.
    const auto audio_mode = object.value("hle_audio_accuracy");
    const int requested_mode = audio_mode.toInt(-1);
    hle_audio_accuracy = object.value("hle_audio_mode_version") == QJsonValue(1) &&
                                 audio_mode.isDouble() && audio_mode.toDouble() == requested_mode &&
                                 requested_mode >= 1 && requested_mode <= 2
                             ? requested_mode
                             : 1;
    mute_music = object.value("mute_music").toBool(false);
    disable_low_health_beep = object.value("disable_low_health_beep").toBool(false);

    // Older profiles stored a disable switch. Use that switch only when the
    // profile has no valid numeric rate. Each unit is a ten percent chance.
    const auto drop_rate = [&](const char* key, const char* legacy_key) {
        const int fallback = object.value(legacy_key).toBool(false) ? 0 : 10;
        return std::clamp(object.value(key).toInt(fallback), 0, 10);
    };
    difficulty.heart_drop_rate = drop_rate("heart_drop_rate", "disable_heart_drops");
    difficulty.rupee_drop_rate = drop_rate("rupee_drop_rate", "disable_rupee_drops");
    difficulty.magic_drop_rate = drop_rate("magic_drop_rate", "disable_magic_drops");
    difficulty.ammo_drop_rate = drop_rate("ammo_drop_rate", "disable_ammo_pickups");
    difficulty.disable_fairy_drops = object.value("disable_fairy_drops").toBool(false);
    difficulty.lose_rupees_on_death = object.value("lose_rupees_on_death").toBool(false);
    difficulty.world_ends_on_death = object.value("world_ends_on_death").toBool(false);
    const int legacy_hours = object.value("advance_six_hours_on_death").toBool() ? 6 : 0;
    difficulty.hours_lost_on_death = std::clamp(object.value("hours_lost_on_death").toInt(legacy_hours),
                                     0, DeathPenalties::MaxHoursLost);
    difficulty.fast_time = object.value("fast_time").toBool(false);
    difficulty.stop_time_in_dungeons = object.value("stop_time_in_dungeons").toBool(false);
    prop_draw_distance =
        ActorDrawDistance::Clamp(float(object.value("prop_draw_distance").toDouble(1.)));
    actor_draw_distance =
        ActorDrawDistance::Clamp(float(object.value("actor_draw_distance").toDouble(1.)));

    // Combat, minigames and rewards
    difficulty.weaker_enhanced_defense = object.value("weaker_enhanced_defense").toBool(false);
    difficulty.weaker_gilded_sword = object.value("weaker_gilded_sword").toBool(false);
    difficulty.weaker_great_fairy_sword = object.value("weaker_great_fairy_sword").toBool(false);
    difficulty.magic_consumption_multiplier = MagicConsumption::Quarters(
        read_number("magic_consumption_multiplier", 1.f, 1.f, 2.f)) / 4.f;
    const int legacy_spin_cost = object.value("quick_spin_uses_magic").toBool()
                                     ? MagicConsumption::ChargedSpinUnits : 0;
    difficulty.quick_spin_magic_units = std::clamp(
        object.value("quick_spin_magic_units").toInt(legacy_spin_cost), 0, MagicConsumption::MaxQuickSpinUnits);
    difficulty.damage_multiplier = int(read_number("damage_multiplier", 1.f, 1.f, 16.f));
    difficulty.boss_damage_multiplier = std::clamp(object.value("boss_damage_multiplier").toInt(), 0, 16);
    for (const auto& game : Minigames)
        difficulty.harder_minigames.*game.selected = object.value(game.key).toBool();
    // Older profiles had only the nine individual switches.
    difficulty.harder_minigames.enabled =
        object.value("harder_minigames_enabled").toBool(difficulty.harder_minigames.AnySelected());
    difficulty.special_rupee_drop_rate = std::clamp(object.value("special_rupee_drop_rate").toInt(10), 0, 10);
    difficulty.reduce_curiosity_payouts = object.value("reduce_curiosity_payouts").toBool();
    difficulty.reduce_light_arrow_rewards = object.value("reduce_light_arrow_rewards").toBool();
    difficulty.limit_repeat_chest_rupees = object.value("limit_repeat_chest_rupees").toBool();
    const TextboxIndicator::Options indicator_defaults;
    textbox_indicator.stable =
        object.value("dialogue_indicator_stable").toBool(indicator_defaults.stable);
    textbox_indicator.spring =
        object.value("dialogue_indicator_spring").toBool(indicator_defaults.spring);
    textbox_indicator.japanese_y_offset =
        read_number("dialogue_indicator_japanese_y_offset", 0.f, -64.f, 64.f);
    textbox_indicator.stable_y =
        read_number("dialogue_indicator_stable_y", 0.f, -LayoutLimit, LayoutLimit);
    textbox_indicator.scale = read_number("dialogue_indicator_scale", indicator_defaults.scale,
                                          HudAdjustments::MinScale, LayoutLimit);
    textbox_indicator.small =
        read_number("dialogue_indicator_small", indicator_defaults.small, .2f, 1.f);
    textbox_indicator.big =
        read_number("dialogue_indicator_big", indicator_defaults.big, 1.f, 1.8f);
    textbox_indicator.speed =
        read_number("dialogue_indicator_speed", indicator_defaults.speed, .25f, 3.f);
    fractional_dialogue_text = object.value("fractional_dialogue_text").toBool(false);
    dialogue_scale = read_number("dialogue_scale", 1.f, .5f, 1.f);
    dialogue_y = read_number("dialogue_y", 0.f, -120.f, 120.f);
    dialogue_background_width = read_number("dialogue_background_width", 1.f, 1.f, 2.f);
    dialogue_indicator_x = read_number("dialogue_indicator_x", 0.f, -200.f, 200.f);
    dialogue_indicator_y = read_number("dialogue_indicator_y", 0.f, -64.f, 64.f);
    difficulty.double_prices = object.value("double_prices").toBool(false);
    difficulty.price_multiplier = std::clamp(object.value("price_multiplier").toInt(2), 2, 3);
    // Existing profiles without this setting keep the original controls.
    controller_rumble = object.value("controller_rumble").toBool(true);
    rumble_strength = std::clamp(object.value("rumble_strength").toInt(100), 0, 100);
    for (unsigned i = 0; i < GameControls::Fields.size(); ++i) {
        const auto& f = GameControls::Fields[i];
        const int saved = object.value(f.key).toInt(-1);
        game_controls[i] = saved >= 0 && saved < f.count ? saved : GameControls::Defaults[i];
    }
    swap_start_select = object.value("swap_start_select").toBool(false);
    swap_shoulders = object.value("swap_shoulders").toBool(false);
    shoulder_fire = object.value("shoulder_fire").toBool(false);
    controller_deadzones_only = object.value("controller_deadzones_only").toBool(false);
    // Keep the original bow-only keys for existing profiles.
    free_aim = object.value("free_bow_aim").toBool(false);
    disable_aim_lock_on = object.value("disable_aim_lock_on").toBool(true);
    right_stick_tabs = object.value("right_stick_tabs").toBool(false);
    stick_click_controls = object.value("stick_click_controls").toBool(false);
    single_screen_text = object.value("single_screen_text").toBool(true);
    fxaa = object.value("fxaa").toBool(false);
    bloom_sky_only = object.value("bloom_sky_only").toBool(false);
    bloom = object.value("bloom").toBool(false);
    bloom_intensity =
        std::clamp(object.value("bloom_intensity").toInt(Bloom::DefaultIntensity), 0, 100);
    color_grading = {ColorGrading::Bounded(object.value("scene_shadows").toInt()),
                     ColorGrading::Bounded(object.value("scene_midtones").toInt()),
                     ColorGrading::Bounded(object.value("scene_highlights").toInt()),
                     ColorGrading::Bounded(object.value("scene_temperature").toInt(),
                                           ColorGrading::TemperatureLimit)};
    hd_font = object.value("hd_font").toBool(true);
    hd_custom_overrides = object.value("hd_custom_overrides").toBool(true);
    const auto text_types = object.value("hd_text_types").toObject();
    hd_text_types = 0;
    for (const auto& choice : HDFont::Choices)
        if (text_types.value(choice.key).toBool(true))
            hd_text_types |= choice.type;
    hd_text_scale = HDFont::TextScales[HDFont::ScaleIndex(
        read_number("hd_text_scale", HDFont::Scale, 1, HDFont::Scale))];
    hd_file_name_outline = object.value("hd_file_name_outline").toBool(true);
    hd_hud_clock = object.value("hd_hud_clock").toBool(true);
    const DawnCards::Options dawn_defaults;
    dawn_cards.enabled = object.value("hd_dawn_cards").toBool(dawn_defaults.enabled);
    dawn_cards.heading_face = std::clamp(object.value("dawn_heading_face").toInt(0), 0, 1);
    dawn_cards.hours_face = std::clamp(object.value("dawn_hours_face").toInt(0), 0, 1);
    const auto weight = [&](const char* key, int fallback, int low) {
        const int v = std::clamp(object.value(key).toInt(fallback), low, low + 300);
        return ((v + 12) / 25) * 25;
    };
    dawn_cards.heading_weight = weight("dawn_heading_weight", dawn_defaults.heading_weight, 600);
    dawn_cards.hours_weight = weight("dawn_hours_weight", dawn_defaults.hours_weight, 400);
    dawn_cards.heading_width = std::clamp(
        read_number("dawn_heading_width", dawn_defaults.heading_width, 90, 115), 1.f, 400.f);
    dawn_cards.heading_spacing = std::clamp(
        read_number("dawn_heading_spacing", dawn_defaults.heading_spacing, -1.25f, 1.25f), -256.f,
        256.f);
    // Adopt the day presets for old default layouts. Keep customized legacy headings.
    dawn_cards.archivo_headings =
        object.value("dawn_archivo_headings")
            .toBool(dawn_cards.heading_face == dawn_defaults.heading_face &&
                    dawn_cards.heading_weight == dawn_defaults.heading_weight &&
                    dawn_cards.heading_width == dawn_defaults.heading_width &&
                    dawn_cards.heading_spacing == dawn_defaults.heading_spacing);
    hd_counter_extra_border = std::clamp(object.value("hd_counter_extra_border").toInt(0), 0,
                                         CounterFont::MaxExtraBorder);
    const int previous_prompt_border = HDFont::BaseStrokeRadius + hd_counter_extra_border;
    hd_prompt_digit_border =
        std::clamp(object.value("hd_prompt_digit_border").toInt(previous_prompt_border), 0,
                   CounterFont::MaxStrokeRadius);
    const CounterFont::Ammo ammo_defaults;
    ammo_numbers.enabled = object.value("hd_ammo_enabled").toBool(ammo_defaults.enabled);
    ammo_numbers.fishing_pass_enabled =
        object.value("hd_fishing_pass_enabled").toBool(ammo_numbers.enabled);
    ammo_numbers.spacing = read_number("hd_ammo_spacing", ammo_defaults.spacing, -8.0f, 24.0f);
    ammo_numbers.menu.x = read_number("hd_ammo_menu_x", ammo_defaults.menu.x, -100.0f, 100.0f);
    ammo_numbers.menu.y = read_number("hd_ammo_menu_y", ammo_defaults.menu.y, -100.0f, 100.0f);
    ammo_numbers.menu.scale =
        read_number("hd_ammo_menu_scale", ammo_defaults.menu.scale, 0.1f, 3.0f);
    disable_fog = object.value("disable_fog").toBool(false);
    ambient_occlusion =
        AmbientOcclusion::Sanitize({object.value("ambient_occlusion").toBool(false),
                                    float(object.value("ambient_occlusion_strength").toDouble(.6)),
                                    float(object.value("ambient_occlusion_radius").toDouble(40))});
    depth_of_field =
        DepthOfField::Sanitize({object.value("depth_of_field").toBool(false),
                                float(object.value("depth_of_field_focus").toDouble(600)),
                                float(object.value("depth_of_field_transition").toDouble(1200)),
                                float(object.value("depth_of_field_strength").toDouble(1.5))});
    target_fps = std::clamp(
        object.value("target_fps").toInt(object.value("native_menu_fps").toInt(60)), 30, 120);
    match_refresh_rate = object.value("match_refresh_rate").toBool(false);
    interpolation_60fps = object.value("interpolation_60fps").toBool(true);
    interpolation_cpu_vertices = object.value("interpolation_cpu_vertices").toBool(true);
    difficulty.red_potion_hearts = std::clamp(object.value("red_potion_hearts").toInt(20), 1, 20);
    difficulty.blue_potion_hearts = std::clamp(object.value("blue_potion_hearts").toInt(20), 1, 20);
    difficulty.bottled_fairy_hearts = std::clamp(object.value("bottled_fairy_hearts").toInt(10), 1, 20);
    difficulty.temple_fairy_hearts = std::clamp(object.value("temple_fairy_hearts").toInt(3), 0, 20);
    show_performance = object.value("show_performance").toBool(false);
    show_startup_settings_hint = object.value("show_startup_settings_hint").toBool(true);
    indicator = object.value("indicator").toBool(true);
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    widescreen = object.value("widescreen").toBool(false);
#endif
    camera_zoom_out = read_number("camera_zoom_out", 1.f, 1.f, 1.5f);
    first_person_sensitivity =
        read_number("first_person_sensitivity", 1.f, CameraResponse::MinimumSensitivity,
                    CameraResponse::MaximumSensitivity);
    // Earlier builds saved only added easing, in seconds. Zero was stock.
    const auto aim_smoothing = [&](const char* key, const char* old_key) {
        const float stock = FirstPersonAim::StockSmoothing;
        return read_number(key, stock + stock * read_number(old_key, 0.f, 0.f, 1.f), 0.f, 100.f);
    };
    first_person_acceleration =
        aim_smoothing("first_person_acceleration_percent", "first_person_acceleration");
    first_person_deceleration =
        aim_smoothing("first_person_deceleration_percent", "first_person_deceleration");
    first_person_mouse = object.value("first_person_mouse").toBool(false);
    first_person_mouse_sensitivity = read_number("first_person_mouse_sensitivity", 1.f, .05f, 4.f);
    camera_response.sensitivity =
        read_number("camera_sensitivity", 1.f, CameraResponse::MinimumSensitivity,
                    CameraResponse::MaximumSensitivity);
    camera_response.acceleration =
        read_number("camera_acceleration_time", CameraResponse::NativeTime, 0.f, 1.f);
    camera_response.deceleration =
        read_number("camera_deceleration_time", CameraResponse::NativeTime, 0.f, 1.f);
    use_c_stick_distance = object.value("use_c_stick_distance").toBool(false);
    smooth_camera_pullback = object.value("smooth_camera_pullback").toBool(true);
    camera_distance =
        read_number("camera_distance", 1.f, CameraDistance::Minimum, CameraDistance::Maximum);
    const auto distances = object.value("form_camera_distance_percent").toObject();
    for (unsigned i = 0; i < CameraDistance::Forms.size(); ++i) {
        const int percent = distances.value(CameraDistance::Forms[i].key).toInt();
        form_camera_distance_percent[i] =
            std::clamp(percent, -CameraDistance::MaxFormPercent, CameraDistance::MaxFormPercent);
    }
    game_camera_fov = read_number("game_camera_fov", 65.f, 45.f, 70.f);
    cutscene_camera_fov = read_number("cutscene_camera_fov", 49.f, 45.f, 70.f);
    restoration_hud_scale = read_number("restoration_hud_scale", 1.f, .5f, 1.5f);
    const OptionsMenu::Options options_defaults;
    options_menu.x = read_number("options_menu_x", options_defaults.x, -400.f, 400.f);
    options_menu.y = read_number("options_menu_y", options_defaults.y, -240.f, 240.f);
    options_menu.scale = read_number("options_menu_scale", options_defaults.scale, .1f, 2.f);
    options_menu.spacing =
        read_number("options_menu_spacing", options_defaults.spacing, 0.f, 120.f);
    options_menu.description.x = read_number("options_description_x", 0.f, -320.f, 320.f);
    options_menu.description.y = read_number("options_description_y", 0.f, -240.f, 240.f);
    options_menu.description.scale = read_number("options_description_scale", 1.f, .25f, 2.f);
    carrots.x = read_number("carrots_x", 0.f, -400.f, 400.f);
    carrots.y = read_number("carrots_y", 0.f, -240.f, 240.f);
    carrots_final_hours_y =
        read_number("carrots_final_hours_y", HudAdjustments::FinalHoursCarrotY, -240.f, 240.f);
    carrots.scale = read_number("carrots_scale", 1.f, .25f, 3.f);
    carrot_shadow.enabled = object.value("carrot_shadow_enabled").toBool(true);
    carrot_shadow.x = read_number("carrot_shadow_x", 1.5f, -12.f, 12.f);
    carrot_shadow.y = read_number("carrot_shadow_y", 1.4f, -12.f, 12.f);
    carrot_shadow.opacity = read_number("carrot_shadow_opacity", .4f, 0.f, 1.f);
    item_shadow.enabled = object.value("rupee_shadow_enabled").toBool(true);
    item_shadow.x = read_number("rupee_shadow_x", 2.1f, -3.f, 3.f);
    item_shadow.y = read_number("rupee_shadow_y", 1.2f, -3.f, 3.f);
    item_shadow.blur = read_number("rupee_shadow_blur", .3f, 0.f, 2.f);
    item_shadow.strength = read_number("rupee_shadow_strength", 1.f, 0.f, 1.f);
    rupee_keys.x = read_number("rupee_keys_x", 0.f, -400.f, 400.f);
    rupee_keys.y = read_number("rupee_keys_y", 0.f, -240.f, 240.f);
    rupee_keys.scale = read_number("rupee_keys_scale", 1.f, .25f, 3.f);
    rupee_leading_zeros = object.value("rupee_leading_zeros").toBool(false);
    minigame_hud.x = read_number("minigame_hud_x", 0.f, -400.f, 400.f);
    minigame_hud.y = read_number("minigame_hud_y", 0.f, -240.f, 240.f);
    minigame_hud.scale = read_number("minigame_hud_scale", 1.f, .25f, 3.f);
    for (unsigned i = 0; i < hearts.layers.size(); ++i) {
        const auto key = QString::fromLatin1(HudAppearance::Keys[i]);
        auto& style = hearts.layers[i];
        style.enabled = object.value(key + "_enabled").toBool(false);
        const float legacy = read_number((key + "_thickness").toUtf8(), 1.f, 0.f, 3.f);
        style.width = read_number((key + "_width").toUtf8(), legacy, 0.f, 3.f);
        style.height = read_number((key + "_height").toUtf8(), legacy, 0.f, 3.f);
        style.x = read_number((key + "_x").toUtf8(), 0, -20, 20);
        style.y = read_number((key + "_y").toUtf8(), 0, -20, 20);
        style.softness = read_number((key + "_softness").toUtf8(), 0, 0, 1);
        style.opacity = read_number((key + "_opacity").toUtf8(), .65f, 0.f, 1.f);
        for (unsigned c = 0; c < 3; ++c)
            style.color[c] = read_number((key + "_" + QString("rgb")[c]).toUtf8(),
                                         i == HudAppearance::Shadow ? 0.f : 1.f, 0.f, 1.f);
    }
    for (unsigned c = 0; c < 3; ++c)
        hearts.pigment[c] = read_number((QString("heart_color_") + QString("rgb")[c]).toUtf8(),
                                        HudAppearance::NativeRed[c], 0, 1);
    hearts.brightness = read_number("heart_brightness", 1, 0, 2);
    magic_border.roundness = read_number(
        "magic_outer_roundness",
        read_number("magic_border_roundness", 8 * MagicBorder::Options{}.roundness, 0, 8) / 8, 0,
        1);
    magic_border.softness = read_number("magic_border_softness", 0, 0, 1);
    magic_border.x = read_number("magic_border_x", 0, -20, 20);
    magic_border.y = read_number("magic_border_y", 0, -20, 20);
    magic_border.opacity = read_number("magic_border_opacity", 1.f, 0.f, 1.f);
    magic_border.enabled = object.value("magic_border_enabled").toBool(true);
    magic_border.shadow_enabled = object.value("magic_shadow_enabled").toBool(true);
    const float old_shadow = read_number("magic_shadow_size", 1.f, 0, 8);
    magic_border.shadow_softness = read_number("magic_shadow_softness", old_shadow, 0, 12);
    magic_border.shadow_x = read_number("magic_shadow_x", 1.5f, -20, 20);
    magic_border.shadow_y = read_number("magic_shadow_y", 2.f, -20, 20);
    magic_border.shadow_opacity = read_number("magic_shadow_opacity", .8f, 0.f, 1.f);
    magic_border.thickness = read_number("magic_border_thickness", MagicBorder::Options{}.thickness,
                                         0.f, MagicBorder::MaxThickness);
    magic_border.color = {read_number("magic_border_r", 1.f, 0.f, 1.f),
                          read_number("magic_border_g", 1.f, 0.f, 1.f),
                          read_number("magic_border_b", 1.f, 0.f, 1.f)};
    magic_bar_y = read_number("magic_bar_y", 0.f, -64.f, 64.f);
    magic_bar_height = read_number("magic_bar_height", 1.f, .5f, 2.f);
    dpad_y = read_number("dpad_y", 0.f, -120.f, 120.f);
    dpad_offset_x = read_number("dpad_offset_x", 0.f, -400.f, 400.f);
    dpad_offset_y = read_number("dpad_offset_y", 0.f, -240.f, 240.f);
    minimap = object.value("minimap").toBool(true);
    minimap_scale = read_number("minimap_scale", .36f, .2f, .6f);
    minimap_opacity = read_number("minimap_opacity", .85f, 0.f, 1.f);
    minimap_right_margin = read_number("minimap_right_margin", 8.f, -64.f, 120.f);
    minimap_bottom_margin = read_number("minimap_bottom_margin", 8.f, -64.f, 120.f);
    const MinimapParchment::Options parchment_defaults;
    minimap_parchment.enabled = object.value("minimap_parchment").toBool(false);
    minimap_parchment.opacity =
        read_number("minimap_parchment_opacity", parchment_defaults.opacity, 0, 1);
    minimap_parchment.brightness =
        read_number("minimap_parchment_brightness", parchment_defaults.brightness, 0, 2);
    minimap_parchment.fade =
        read_number("minimap_parchment_edge_fade", parchment_defaults.fade, 0, 1);
    minimap_parchment.x = read_number("minimap_parchment_x", 0, -LayoutLimit, LayoutLimit);
    minimap_parchment.y = read_number("minimap_parchment_y", 0, -LayoutLimit, LayoutLimit);
    minimap_parchment.scale =
        read_number("minimap_parchment_scale", 1, HudAdjustments::MinScale, LayoutLimit);
    fullscreen_draws.clear();
    auto draws = object.value("fullscreen_draws").toArray();
    // Older versions saved one rule. An explicit new empty array stays empty.
    if (!object.contains("fullscreen_draws") && object.value("fullscreen_draw").isObject())
        draws.append(object.value("fullscreen_draw"));
    for (const auto& entry : draws) {
        if (fullscreen_draws.size() >= 128)
            break;
        const auto draw = entry.toObject();
        bool shader_ok = false, swizzle_ok = false;
        WidescreenProbe::Draw rule;
        rule.shader = draw.value("shader").toString().toULongLong(&shader_ok, 16);
        rule.swizzle = draw.value("swizzle").toString().toULongLong(&swizzle_ok, 16);
        bool valid = shader_ok && swizzle_ok;
        const auto read = [&](const char* key, unsigned& out) {
            const double n = draw.value(key).toDouble(-1);
            if (!std::isfinite(n) || n < 0 || n > 4294967295.0 || std::floor(n) != n)
                valid = false;
            else
                out = static_cast<unsigned>(n);
        };
        read("vertices", rule.vertices);
        read("width", rule.width);
        read("height", rule.height);
        read("textures", rule.textures);
        read("blend", rule.blend);
        read("depth", rule.depth);
        if (valid && rule.vertices > 0 && rule.vertices <= 24 && rule.width > 0 && rule.height > 0)
            if (rule != WidescreenProbe::TransitionOverlay &&
                std::find(fullscreen_draws.begin(), fullscreen_draws.end(), rule) ==
                    fullscreen_draws.end())
                fullscreen_draws.push_back(rule);
    }
    scale = std::clamp(read_number("scale", 1, .5f, 2.f), .5f, 2.f);
    opacity = read_number("opacity", .9f, .2f, 1.f);
    x = read_number("x", .02f, 0.f, .75f);
    y = read_number("y", .02f, 0.f, .9f);
}

QJsonObject Settings::Values() const {
    QJsonObject object{
        {"fractional_dialogue_text", fractional_dialogue_text},
        {"dialogue_indicator_stable", textbox_indicator.stable},
        {"dialogue_indicator_japanese_y_offset", textbox_indicator.japanese_y_offset},
        {"dialogue_indicator_stable_y", textbox_indicator.stable_y},
        {"dialogue_indicator_scale", textbox_indicator.scale},
        {"dialogue_indicator_spring", textbox_indicator.spring},
        {"dialogue_indicator_small", textbox_indicator.small},
        {"dialogue_indicator_big", textbox_indicator.big},
        {"dialogue_indicator_speed", textbox_indicator.speed},
        {"version", 1},
        {"accurate_hle_audio", hle_audio_accuracy == 2},
        {"hle_audio_accuracy", hle_audio_accuracy},
        {"hle_audio_mode_version", 1},
        {"damage_multiplier", difficulty.damage_multiplier},
        {"special_rupee_drop_rate", difficulty.special_rupee_drop_rate},
        {"reduce_curiosity_payouts", difficulty.reduce_curiosity_payouts},
        {"reduce_light_arrow_rewards", difficulty.reduce_light_arrow_rewards},
        {"harder_minigames_enabled", difficulty.harder_minigames.enabled},
        {"boss_damage_multiplier", difficulty.boss_damage_multiplier},
        {"limit_repeat_chest_rupees", difficulty.limit_repeat_chest_rupees},
        {"heart_drop_rate", difficulty.heart_drop_rate},
        {"rupee_drop_rate", difficulty.rupee_drop_rate},
        {"magic_drop_rate", difficulty.magic_drop_rate},
        {"ammo_drop_rate", difficulty.ammo_drop_rate},
        {"disable_fairy_drops", difficulty.disable_fairy_drops},
        {"lose_rupees_on_death", difficulty.lose_rupees_on_death},
        {"world_ends_on_death", difficulty.world_ends_on_death},
        {"hours_lost_on_death", difficulty.hours_lost_on_death},
        {"fast_time", difficulty.fast_time},
        {"stop_time_in_dungeons", difficulty.stop_time_in_dungeons},
        {"double_prices", difficulty.double_prices},
        {"price_multiplier", difficulty.price_multiplier},
        {"inventory_panel_x", inventory_menu.x},
        {"inventory_panel_y", inventory_menu.y},
        {"inventory_panel_scale", inventory_menu.scale},
        {"dialogue_scale", dialogue_scale},
        {"dialogue_y", dialogue_y},
        {"dialogue_background_width", dialogue_background_width},
        {"dialogue_indicator_x", dialogue_indicator_x},
        {"dialogue_indicator_y", dialogue_indicator_y},
        {"indicator", indicator},
        {"show_performance", show_performance},
        {"show_startup_settings_hint", show_startup_settings_hint},
        {"scale", scale},
        {"opacity", opacity},
        {"x", x},
        {"y", y},
        {"controller_rumble", controller_rumble},
        {"rumble_strength", rumble_strength},
        {"swap_start_select", swap_start_select},
        {"swap_shoulders", swap_shoulders},
        {"shoulder_fire", shoulder_fire},
        {"controller_deadzones_only", controller_deadzones_only},
        {"free_bow_aim", free_aim},
        {"disable_aim_lock_on", disable_aim_lock_on},
        {"right_stick_tabs", right_stick_tabs},
        {"single_screen_text", single_screen_text},
        {"stick_click_controls", stick_click_controls},
        {"fxaa", fxaa},
        {"bloom", bloom},
        {"bloom_sky_only", bloom_sky_only},
        {"bloom_intensity", bloom_intensity},
        {"hd_font", hd_font},
        {"scene_shadows", color_grading.shadows},
        {"scene_midtones", color_grading.midtones},
        {"scene_highlights", color_grading.highlights},
        {"scene_temperature", color_grading.temperature},
        {"hd_text_scale", hd_text_scale},
        {"hd_file_name_outline", hd_file_name_outline},
        {"disable_fog", disable_fog},
        {"hd_ammo_enabled", ammo_numbers.enabled},
        {"hd_fishing_pass_enabled", ammo_numbers.fishing_pass_enabled},
        {"hd_ammo_spacing", ammo_numbers.spacing},
        {"hd_ammo_menu_x", ammo_numbers.menu.x},
        {"hd_ammo_menu_y", ammo_numbers.menu.y},
        {"hd_ammo_menu_scale", ammo_numbers.menu.scale},
        {"hd_hud_clock", hd_hud_clock},
        {"hd_dawn_cards", dawn_cards.enabled},
        {"dawn_archivo_headings", dawn_cards.archivo_headings},
        {"dawn_heading_face", dawn_cards.heading_face},
        {"dawn_heading_weight", dawn_cards.heading_weight},
        {"dawn_heading_width", dawn_cards.heading_width},
        {"dawn_heading_spacing", dawn_cards.heading_spacing},
        {"dawn_hours_face", dawn_cards.hours_face},
        {"dawn_hours_weight", dawn_cards.hours_weight},
        {"hd_counter_extra_border", hd_counter_extra_border},
        {"hd_prompt_digit_border", hd_prompt_digit_border},
        {"ambient_occlusion", ambient_occlusion.enabled},
        {"ambient_occlusion_strength", ambient_occlusion.strength},
        {"ambient_occlusion_radius", ambient_occlusion.radius},
        {"depth_of_field", depth_of_field.enabled},
        {"depth_of_field_focus", depth_of_field.focus},
        {"depth_of_field_transition", depth_of_field.transition},
        {"depth_of_field_strength", depth_of_field.strength},
        {"interpolation_60fps", interpolation_60fps},
        {"red_potion_hearts", difficulty.red_potion_hearts},
        {"blue_potion_hearts", difficulty.blue_potion_hearts},
        {"bottled_fairy_hearts", difficulty.bottled_fairy_hearts},
        {"temple_fairy_hearts", difficulty.temple_fairy_hearts},
        {"widescreen", widescreen},
        {"camera_zoom_out", camera_zoom_out},
        {"game_camera_fov", game_camera_fov},
        {"camera_distance", camera_distance},
        {"smooth_camera_pullback", smooth_camera_pullback},
        {"use_c_stick_distance", use_c_stick_distance},
        {"first_person_sensitivity", first_person_sensitivity},
        {"first_person_acceleration_percent", first_person_acceleration},
        {"first_person_deceleration_percent", first_person_deceleration},
        {"first_person_mouse", first_person_mouse},
        {"first_person_mouse_sensitivity", first_person_mouse_sensitivity},
        {"camera_sensitivity", camera_response.sensitivity},
        {"camera_acceleration_time", camera_response.acceleration},
        {"camera_deceleration_time", camera_response.deceleration},
        {"cutscene_camera_fov", cutscene_camera_fov},
        {"restoration_hud_scale", restoration_hud_scale},
        {"minigame_hud_x", minigame_hud.x},
        {"minigame_hud_y", minigame_hud.y},
        {"minigame_hud_scale", minigame_hud.scale},
        {"magic_shadow_enabled", magic_border.shadow_enabled},
        {"magic_shadow_softness", magic_border.shadow_softness},
        {"magic_shadow_opacity", magic_border.shadow_opacity},
        {"magic_border_enabled", magic_border.enabled},
        {"magic_border_thickness", magic_border.thickness},
        {"magic_border_r", magic_border.color[0]},
        {"magic_border_g", magic_border.color[1]},
        {"magic_border_b", magic_border.color[2]},
        {"magic_bar_y", magic_bar_y},
        {"magic_bar_height", magic_bar_height},
        {"dpad_y", dpad_y},
        {"minimap_parchment", minimap_parchment.enabled},
        {"minimap_parchment_opacity", minimap_parchment.opacity},
        {"minimap_parchment_brightness", minimap_parchment.brightness},
        {"minimap_parchment_edge_fade", minimap_parchment.fade},
        {"minimap_parchment_x", minimap_parchment.x},
        {"minimap_parchment_y", minimap_parchment.y},
        {"minimap_parchment_scale", minimap_parchment.scale},
        {"minimap", minimap},
        {"minimap_scale", minimap_scale},
        {"minimap_opacity", minimap_opacity},
        {"minimap_right_margin", minimap_right_margin},
        {"minimap_bottom_margin", minimap_bottom_margin}};
    QJsonObject distances;
    for (unsigned i = 0; i < CameraDistance::Forms.size(); ++i)
        distances.insert(CameraDistance::Forms[i].key, form_camera_distance_percent[i]);
    object.insert("form_camera_distance_percent", distances);
    object.insert("header_rotate_sun", header_clock.rotate_sun);
    object.insert("header_sun_rpm", header_clock.sun_rpm);
    object.insert("header_rock_moon", header_clock.rock_moon);
    object.insert("header_moon_degrees", header_clock.moon_degrees);
    object.insert("header_moon_seconds", header_clock.moon_seconds);
    object.insert("live_submenu_header", live_submenu_header);
    for (const auto& f : SubmenuHeader::Fields)
        object.insert(f.key, submenu_header.*f.member);
    for (unsigned i = 0; i < GameControls::Fields.size(); ++i)
        object.insert(GameControls::Fields[i].key, game_controls[i]);
    object.insert("target_fps", target_fps);
    object.insert("match_refresh_rate", match_refresh_rate);
    object.insert("interpolation_cpu_vertices", interpolation_cpu_vertices);
    object.insert("prop_draw_distance", ActorDrawDistance::Clamp(prop_draw_distance));
    object.insert("actor_draw_distance", ActorDrawDistance::Clamp(actor_draw_distance));
    object.insert("weaker_enhanced_defense", difficulty.weaker_enhanced_defense);
    object.insert("weaker_gilded_sword", difficulty.weaker_gilded_sword);
    object.insert("weaker_great_fairy_sword", difficulty.weaker_great_fairy_sword);
    object.insert("magic_consumption_multiplier", difficulty.magic_consumption_multiplier);
    object.insert("quick_spin_magic_units", difficulty.quick_spin_magic_units);
    object.insert("player_hud_layout_version", HudAdjustments::LayoutVersion);
    object.insert("player_hud_mirror_item_buttons", player_hud.mirror_item_buttons);
    for (unsigned i = 0; i < hearts.layers.size(); ++i) {
        const auto key = QString::fromLatin1(HudAppearance::Keys[i]);
        const auto& style = hearts.layers[i];
        object.insert(key + "_enabled", style.enabled);
        object.insert(key + "_width", style.width);
        object.insert(key + "_height", style.height);
        object.insert(key + "_x", style.x);
        object.insert(key + "_y", style.y);
        object.insert(key + "_softness", style.softness);
        object.insert(key + "_opacity", style.opacity);
        for (unsigned c = 0; c < 3; ++c)
            object.insert(key + "_" + QString("rgb")[c], style.color[c]);
    }
    for (unsigned c = 0; c < 3; ++c)
        object.insert(QString("heart_color_") + QString("rgb")[c], hearts.pigment[c]);
    object.insert("heart_brightness", hearts.brightness);
    object.insert("magic_outer_roundness", magic_border.roundness);
    object.insert("magic_border_softness", magic_border.softness);
    object.insert("magic_border_x", magic_border.x);
    object.insert("magic_border_y", magic_border.y);
    object.insert("magic_shadow_x", magic_border.shadow_x);
    object.insert("magic_shadow_y", magic_border.shadow_y);
    object.insert("magic_border_opacity", magic_border.opacity);
    object.insert("rupee_bounce_duration_ms", player_hud.rupee_motion.duration_ms);
    object.insert("rupee_bounce_height_px", player_hud.rupee_motion.height_px);
    object.insert("player_hud_bounce_rupees", player_hud.bounce_rupees);
    object.insert("player_hud_use_n64_clock", player_hud.use_n64_clock);
    object.insert("player_hud_animate_clock", player_hud.animate_clock);
    object.insert("hud_sun_pivot_x", player_hud.sun_pivot.x);
    object.insert("hud_sun_pivot_y", player_hud.sun_pivot.y);
    object.insert("player_hud_filtering", int(player_hud.filtering));
    object.insert("player_hud_opacity", player_hud.opacity);
    object.insert("player_hud_magic_border_scale", player_hud.magic_border_scale);
    object.insert("player_hud_location_banner_darkness", player_hud.banner_darkness);
    object.insert("player_hud_time_banner_darkness", player_hud.banner_darkness);
    object.insert("player_hud_time_banner_height", player_hud.time_banner_height);
    object.insert("player_hud_time_banner_text_scale", player_hud.time_banner_text_scale);
    object.insert("hud_authored_layout", WriteHudLayout(player_hud.authored));
    object.insert("hud_player_layout", WriteHudLayout(player_hud.player));
    object.insert("player_hud_hide_minimap", player_hud.hide_minimap);
    object.insert("mute_music", mute_music);
    object.insert("disable_low_health_beep", disable_low_health_beep);
    object.insert("player_hud_hide_menu_prompts", player_hud.hide_menu_prompts);
    object.insert("inventory_native", inventory_menu.enabled);
    object.insert("notebook_alarm_speed", notebook_live.alarm_speed);
    object.insert("notebook_alarm_ease_in", notebook_live.alarm_ease_in);
    object.insert("notebook_alarm_ease_out", notebook_live.alarm_ease_out);
    object.insert("notebook_popup_width", notebook_live.popup_width);
    object.insert("notebook_popup_height", notebook_live.popup_height);
    object.insert("notebook_schedule_prompt", notebook_live.schedule_prompt);
    object.insert("notebook_schedule_prompt_y", notebook_live.schedule_prompt_y);
    object.insert("options_menu_x", options_menu.x);
    object.insert("options_menu_y", options_menu.y);
    object.insert("options_menu_scale", options_menu.scale);
    object.insert("options_menu_spacing", options_menu.spacing);
    object.insert("options_description_x", options_menu.description.x);
    object.insert("options_description_y", options_menu.description.y);
    object.insert("options_description_scale", options_menu.description.scale);
    object.insert("dpad_offset_x", dpad_offset_x);
    object.insert("dpad_offset_y", dpad_offset_y);
    object.insert("carrots_x", carrots.x);
    object.insert("carrots_y", carrots.y);
    object.insert("carrots_final_hours_y", carrots_final_hours_y);
    object.insert("carrots_scale", carrots.scale);
    object.insert("carrot_shadow_enabled", carrot_shadow.enabled);
    object.insert("carrot_shadow_x", carrot_shadow.x);
    object.insert("carrot_shadow_y", carrot_shadow.y);
    object.insert("carrot_shadow_opacity", carrot_shadow.opacity);
    object.insert("rupee_shadow_enabled", item_shadow.enabled);
    object.insert("rupee_shadow_x", item_shadow.x);
    object.insert("rupee_shadow_y", item_shadow.y);
    object.insert("rupee_shadow_blur", item_shadow.blur);
    object.insert("rupee_shadow_strength", item_shadow.strength);
    object.insert("rupee_keys_x", rupee_keys.x);
    object.insert("rupee_keys_y", rupee_keys.y);
    object.insert("rupee_keys_scale", rupee_keys.scale);
    object.insert("rupee_leading_zeros", rupee_leading_zeros);
    object.insert("notebook_map_prompt", notebook_live.map_prompt);
    object.insert("notebook_map_prompt_y", notebook_live.map_prompt_y);
    object.insert("notebook_event_prompt", notebook_live.event_prompt);
    object.insert("notebook_buttons_x", notebook_live.prompt_x);
    object.insert("notebook_prompt_y", notebook_live.prompt_y);
    object.insert("notebook_buttons_scale", notebook_live.prompt_scale);
    object.insert("notebook_buttons_icon_scale", notebook_live.prompt_icon_scale);
    object.insert("notebook_hide_event_colors", notebook_live.hide_event_colors);
    object.insert("notebook_extend_last_event_color", notebook_live.extend_last_event_color);
    object.insert("notebook_fade_last_event_color", notebook_live.fade_last_event_color);
    object.insert("notebook_event_fade_rows", notebook_live.event_fade_rows);
    object.insert("notebook_background_darkness", notebook_live.background_darkness);
    object.insert("notebook_native", notebook_live.enabled);
    object.insert("notebook_show_tenth_event_row", notebook_live.show_tenth_event_row);
    object.insert("notebook_smooth_scroll", notebook_live.smooth_scroll);
    object.insert("notebook_scroll_seconds", notebook_live.scroll_seconds);
    object.insert("notebook_enlarge_schedule_row", notebook_live.enlarge_schedule_row);
    object.insert("notebook_smooth_schedule_scroll", notebook_live.smooth_schedule_scroll);
    object.insert("notebook_schedule_scroll_seconds", notebook_live.schedule_scroll_seconds);
    object.insert("notebook_event_focus_seconds", notebook_live.event_focus_seconds);
    object.insert("notebook_immediate_event_exit", notebook_live.immediate_event_exit);
    object.insert("notebook_expanded_rows", notebook_live.expanded_rows);
    object.insert("world_map_soaring_native_x", soaring_native_select.x);
    object.insert("world_map_soaring_native_y", soaring_native_select.y);
    object.insert("world_map_soaring_native_scale", soaring_native_select.scale);
    object.insert("world_map_soaring_select_x", soaring_select_prompt.x);
    object.insert("world_map_soaring_select_y", soaring_select_prompt.y);
    object.insert("world_map_soaring_select_scale", soaring_select_prompt.scale);
    object.insert("world_map_banner_x", world_map_banner.x);
    object.insert("world_map_banner_y", world_map_banner.y);
    object.insert("world_map_banner_scale", world_map_banner.scale);
    object.insert("no_map_x", dungeon_map.no_map_label.x);
    object.insert("no_map_y", dungeon_map.no_map_label.y);
    object.insert("no_map_scale", dungeon_map.no_map_label.scale);
    object.insert("world_map_native_zoom_x", world_map_native_zoom.x);
    object.insert("world_map_native_zoom_y", world_map_native_zoom.y);
    object.insert("world_map_native_zoom_scale", world_map_native_zoom.scale);
    object.insert("dungeon_map_move_prompt_x", dungeon_map_move_prompt.x);
    object.insert("dungeon_map_move_prompt_y", dungeon_map_move_prompt.y);
    object.insert("dungeon_map_move_prompt_scale", dungeon_map_move_prompt.scale);
    object.insert("dungeon_map_zoom_prompt_x", dungeon_map_zoom_prompt.x);
    object.insert("dungeon_map_zoom_prompt_y", dungeon_map_zoom_prompt.y);
    object.insert("dungeon_map_zoom_prompt_scale", dungeon_map_zoom_prompt.scale);
    object.insert("world_map_zoom_prompt_x", world_map_zoom_prompt.x);
    object.insert("world_map_zoom_prompt_y", world_map_zoom_prompt.y);
    object.insert("world_map_zoom_prompt_scale", world_map_zoom_prompt.scale);
    object.insert("dungeon_map_prompts_x", dungeon_map.prompts.x);
    object.insert("dungeon_map_prompts_y", dungeon_map.prompts.y);
    object.insert("dungeon_map_prompts_scale", dungeon_map.prompts.scale);
    object.insert("dungeon_map_prompts_icon_scale", dungeon_map.prompts.icon_scale);
    object.insert("dungeon_map_prompts_spacing", dungeon_map.prompts.spacing);
    object.insert("dungeon_map_buttons_x", dungeon_map.prompt_group.x);
    object.insert("dungeon_map_buttons_y", dungeon_map.prompt_group.y);
    object.insert("dungeon_map_buttons_scale", dungeon_map.prompt_group.scale);
    object.insert("dungeon_map_buttons_icon_scale", dungeon_map.prompt_group.icon_scale);
    object.insert("dungeon_map_top", dungeon_map.enabled);
    object.insert("dungeon_map_side_panels", dungeon_map.side_panels);
    object.insert("dungeon_map_top_strip", dungeon_map.top_strip);
    object.insert("dungeon_map_top_panel_x", dungeon_map.top_panel.x);
    object.insert("dungeon_map_top_panel_y", dungeon_map.top_panel.y);
    object.insert("dungeon_map_top_panel_scale", dungeon_map.top_panel.scale);
    object.insert("dungeon_map_panel_darkness", dungeon_map.panel_darkness);
    object.insert("dungeon_map_shadow_extension_up", dungeon_map.shadow_extension_up);
    object.insert("dungeon_map_item_floor_shadow_up", dungeon_map.item_floor_shadow_up);
    object.insert("dungeon_map_top_blend", dungeon_map.top_blend);
    object.insert("dungeon_map_edge_fade", dungeon_map.edge_fade);
    object.insert("dungeon_map_arrows_scale", dungeon_map.arrow_scale);
    for (unsigned i = 0; i < 4; ++i) {
        const auto key = QString("dungeon_map_arrow_%1_").arg(DungeonMap::ArrowNames[i]);
        object.insert(key + "x", dungeon_map.arrow_offsets[i][0]);
        object.insert(key + "y", dungeon_map.arrow_offsets[i][1]);
    }
    for (unsigned i = 0; i < 2; ++i) {
        const auto key = QString("dungeon_map_panel_%1_").arg(i);
        const auto p = dungeon_map.panels[i];
        object.insert(key + "x", p.x);
        object.insert(key + "y", p.y);
        object.insert(key + "scale", p.scale);
    }
    for (unsigned i = 0; i < DungeonMap::Count; ++i) {
        const auto key = QString("dungeon_map_%1_").arg(i);
        const auto p = dungeon_map.poses[i];
        object.insert(key + "x", p.x);
        object.insert(key + "y", p.y);
        object.insert(key + "scale", p.scale);
    }
    object.insert("boss_title_scale", boss_title_scale);
    object.insert("banner_0_settled_text", banners.settled_location_text);
    object.insert("banners_native", banners_migrated);
    for (unsigned i = 0; i < 2; ++i) {
        const auto key = QString("banner_%1_").arg(i);
        const auto& p = banners.parts[i];
        object.insert(key + "height", p.height);
        object.insert(key + "y", p.y);
        object.insert(key + "text_scale", p.text_scale);
        object.insert(key + "text_x", p.text_x);
        object.insert(key + "text_y", p.text_y);
        object.insert(key + "brightness", p.brightness);
    }
    const auto write_diamond = [&](const QString& key, const HudButtons::Diamond& d) {
        object.insert(key + "enabled", d.enabled);
        object.insert(key + "x", d.x);
        object.insert(key + "y", d.y);
        object.insert(key + "spacing", d.spacing);
        object.insert(key + "rotation", d.rotation);
    };
    write_diamond("hud_diamond_", hud_buttons.diamond);
    for (unsigned i = 0; i < 3; ++i)
        write_diamond(QString("hud_button_layout_%1_diamond_").arg(i + 1),
                      hud_buttons.preset_diamonds[i]);
    const auto write_buttons = [&](const QString& prefix, const HudButtons::Layout& layout) {
        for (unsigned i = 0; i < HudButtons::Count; ++i) {
            const auto key = prefix + QString::number(i) + "_";
            const auto& p = layout[i];
            object.insert(key + "x", p.x);
            object.insert(key + "y", p.y);
            object.insert(key + "scale", p.scale);
        }
    };
    write_buttons("hud_button_", hud_buttons.buttons);
    object.insert("hud_buttons_scale", hud_buttons.scale);
    object.insert("hud_buttons_flip_peak", hud_buttons.flip_peak);
    for (unsigned i = 0; i < 3; ++i) {
        const auto key = QString("hud_button_layout_%1_").arg(i + 1);
        object.insert(key + "saved", hud_buttons.saved[i]);
        write_buttons(key, hud_buttons.presets[i]);
        object.insert(key + "scale", hud_buttons.preset_scales[i]);
        object.insert(key + "flip_peak", hud_buttons.preset_flip_peaks[i]);
    }
    object.insert("song_reset_top", song_reset.enabled);
    object.insert("song_reset_background_x", song_reset.background_x);
    for (unsigned i = 0; i < SongReset::Count; ++i) {
        const auto key = QString("song_reset_%1_").arg(i);
        const auto& p = song_reset.poses[i];
        object.insert(key + "x", p.x);
        object.insert(key + "y", p.y);
        object.insert(key + "scale", p.scale);
    }
    object.insert("double_time_top", double_time.enabled);
    object.insert("double_time_current_day", double_time.current_day_only);
    for (unsigned i = 0; i < DoubleTime::Count; ++i) {
        const auto key = QString("double_time_%1_").arg(i);
        const auto p = double_time.poses[i];
        object.insert(key + "x", p.x);
        object.insert(key + "y", p.y);
        object.insert(key + "scale", p.scale);
    }
    object.insert("song_list_top", song_list.enabled);
    const auto write_songs = [&](const SongList::Layout& layout, const QString& prefix) {
        object.insert(prefix + "song_panel_left_x", layout.panel_left);
        object.insert(prefix + "song_panel_right_x", layout.panel_right);
        object.insert(prefix + "song_panel_color_r", layout.panel_color[0]);
        object.insert(prefix + "song_panel_color_g", layout.panel_color[1]);
        object.insert(prefix + "song_panel_color_b", layout.panel_color[2]);
        object.insert(prefix + "song_panel_color_opacity", layout.panel_color_opacity);
        object.insert(prefix + "song_panel_darkness", layout.panel_darkness);
        object.insert(prefix + "song_stone_darkness", layout.stone_darkness);
        object.insert(prefix + "song_list_column_spacing", layout.column_spacing);
        object.insert(prefix + "song_list_background_x", layout.background_x);
        object.insert(prefix + "song_list_row_spacing", layout.spacing);
        object.insert(prefix + "song_list_x", layout.songs.x);
        object.insert(prefix + "song_list_y", layout.songs.y);
        object.insert(prefix + "song_list_scale", layout.songs.scale);
        object.insert(prefix + "song_banner_x", layout.banner.x);
        object.insert(prefix + "song_banner_y", layout.banner.y);
        object.insert(prefix + "song_banner_scale", layout.banner.scale);
        object.insert(prefix + "song_banner_width", layout.banner_width);
        object.insert(prefix + "song_banner_height", layout.banner_height);
        object.insert(prefix + "song_staff_x", layout.staff.x);
        object.insert(prefix + "song_staff_y", layout.staff.y);
        object.insert(prefix + "song_staff_scale", layout.staff.scale);
    };
    write_songs(song_list, {});
    write_songs(song_list.without_scarecrow, "without_scarecrow_");
    object.insert("ocarina_prompts", ocarina_prompt.enabled);
    object.insert("ocarina_prompt_x", ocarina_prompt.x);
    object.insert("ocarina_prompt_y", ocarina_prompt.y);
    object.insert("ocarina_prompt_scale", ocarina_prompt.scale);
    object.insert("ocarina_prompt_spacing", ocarina_prompt.spacing);
    object.insert("ocarina_icon_scale", ocarina_prompt.icon_scale);
    object.insert("file_select_prompts", file_select_prompt.enabled);
    object.insert("file_select_prompt_x", file_select_prompt.x);
    object.insert("file_select_prompt_y", file_select_prompt.y);
    object.insert("file_select_prompt_scale", file_select_prompt.scale);
    object.insert("file_select_prompt_spacing", file_select_prompt.spacing);
    object.insert("file_select_prompt_icon_scale", file_select_prompt.icon_scale);
    object.insert("file_select_stone_spacing", file_select.stone_spacing);
    object.insert("file_select_entrance_ease", file_select.entrance_ease);
    object.insert("file_select_focus_growth", file_select.focus_growth);
    object.insert("file_select_detail_ease", file_select.detail_ease);
    object.insert("file_select_focus_seconds", file_select.focus_seconds);
    object.insert("file_select_shadow_opacity", file_select.shading.shadow_opacity);
    object.insert("file_select_vignette_enabled", file_select.shading.vignette);
    object.insert("file_select_vignette_strength", file_select.shading.strength);
    object.insert("file_select_vignette_bottom_right", file_select.shading.bottom_right);
    object.insert("file_select_vignette_width", file_select.shading.width);
    object.insert("file_select_vignette_height", file_select.shading.height);
    object.insert("file_select_vignette_softness", file_select.shading.softness);
    object.insert("file_select_brown_panels", file_select.brown_panels);
    const auto write_particles = [&](const QString& prefix, const FileParticles::Settings& p) {
        object.insert(prefix + "enabled", p.enabled);
        object.insert(prefix + "custom_color", p.custom_color);
        for (unsigned i = 0; i < 3; ++i)
            object.insert(prefix + "color_" + QLatin1Char("rgb"[i]), p.color[i]);
        object.insert(prefix + "density", p.density);
        object.insert(prefix + "glow", p.glow);
        object.insert(prefix + "opacity", p.opacity);
        object.insert(prefix + "light_strength", p.light_strength);
        object.insert(prefix + "light_radius", p.light_radius);
        object.insert(prefix + "size", p.size);
        object.insert(prefix + "speed", p.speed);
        object.insert(prefix + "spin", p.spin);
        object.insert(prefix + "variations", p.variations);
    };
    write_particles("file_select_particle_", file_select.particles);
    write_particles("file_select_particle_2_", file_select.secondary_particles);
    object.insert("file_select_left_panel_darkness", file_select.panel_darkness[0]);
    object.insert("file_select_right_panel_darkness", file_select.panel_darkness[1]);
    object.insert("file_select_native", file_select.enabled);
    object.insert("file_select_header_x", file_select.header.x);
    object.insert("file_select_header_y", file_select.header.y);
    object.insert("file_select_header_scale_x", file_select.header.scale_x);
    object.insert("file_select_header_scale_y", file_select.header.scale_y);
    for (unsigned i = 0; i < 3; ++i) {
        const QString prefix = QStringLiteral("file_select_keyboard_");
        const auto channel = QLatin1Char("rgb"[i]);
        object.insert(prefix + "shadow_" + channel, file_select.keyboard_shadow_color[i]);
        object.insert(prefix + "caret_" + channel, file_select.keyboard_caret_color[i]);
        object.insert(prefix + "line_" + channel, file_select.keyboard_line_color[i]);
    }
    object.insert("file_select_keyboard_x", file_select.keyboard.x);
    object.insert("file_select_keyboard_y", file_select.keyboard.y);
    object.insert("file_select_keyboard_cursor_x", file_select.keyboard.cursor_x);
    object.insert("file_select_keyboard_cursor_y", file_select.keyboard.cursor_y);
    object.insert("file_select_keyboard_scale", file_select.keyboard.scale);
    object.insert("file_select_title_x", file_select.title.x);
    object.insert("file_select_title_y", file_select.title.y);
    object.insert("file_select_title_scale", file_select.title.scale);
    object.insert("classic_saving", classic_saving);
    object.insert("classic_double_time", classic_double_time);
    object.insert("classic_fairy_rewards", classic_fairy_rewards);
    object.insert("classic_koume_rewards", classic_koume_rewards);
    object.insert("classic_bombers", classic_bombers);
    object.insert("classic_stone_mask", classic_stone_mask);
    object.insert("classic_bank", classic_bank);
    object.insert("classic_bomber_locations", classic_bomber_locations);
    object.insert("classic_stray_fairies", classic_stray_fairies);
    object.insert("classic_anju_kafei", classic_anju_kafei);
    object.insert("classic_boss_warps", classic_boss_warps);
    object.insert("classic_soaring", classic_soaring);
    object.insert("classic_tatl", classic_tatl);
    object.insert("classic_deku_palace", classic_deku_palace);
    object.insert("classic_deku_shrine", classic_deku_shrine);
    object.insert("classic_goron_elder", classic_goron_elder);
    object.insert("classic_spider_house", classic_spider_house);
    QJsonObject restoration;
    restoration.insert("song_of_time_save_prompt", restoration_save_prompt);
    for (unsigned i = 0; i < ProjectRestoration::Count; ++i)
        restoration.insert(ProjectRestoration::Keys[i], project_restoration[i]);
    object.insert("project_restoration", restoration);
    object.insert("classic_well", classic_well);
    object.insert("classic_notebook_popups", classic_notebook_popups);
    object.insert("sword_activate_owls", sword_activate_owls);
    object.insert("disable_bomber_approach", disable_bomber_approach);
    object.insert("disable_bomber_rumors", disable_bomber_rumors);
    object.insert("fast_target_recenter", fast_target_recenter);
    object.insert("disable_tatl_reminders", disable_tatl_reminders);
    object.insert("startup_logo_x", startup.logo.x);
    object.insert("startup_logo_y", startup.logo.y);
    object.insert("startup_logo_scale", startup.logo.scale);
    object.insert("startup_copyright_x", startup.copyright.x);
    object.insert("startup_copyright_y", startup.copyright.y);
    object.insert("startup_copyright_scale", startup.copyright.scale);
    for (unsigned c = 0; c < 3; ++c)
        object.insert(PressStartColorKeys[c], startup.press_color[c]);
    object.insert("startup_press_glow_percent", startup.press_glow_percent);
    object.insert("startup_press_start_x", startup.press_start.x);
    object.insert("startup_press_start_y", startup.press_start.y);
    object.insert("startup_press_start_scale", startup.press_start.scale);
    object.insert("startup_loading_icon_x", startup.loading_icon.x);
    object.insert("startup_loading_icon_y", startup.loading_icon.y);
    object.insert("startup_loading_icon_scale", startup.loading_icon.scale);
    object.insert("show_pictograph_fade_ms", show_pictograph_fade_ms);
    object.insert("show_pictograph_move_ms", show_pictograph_move_ms);
    object.insert("show_pictograph_speed", show_pictograph_speed);
    object.insert("show_pictograph_ease_out", show_pictograph_ease_out);
    object.insert("show_pictograph_dimness", show_pictograph_dimness);
    for (unsigned i = 0; i < ShowPictograph::Count; ++i) {
        const QString key = ShowPictograph::Keys[i];
        const auto& pose = show_pictograph[i];
        object.insert(key + "x", pose.x);
        object.insert(key + "y", pose.y);
        object.insert(key + "scale", pose.scale);
    }
    object.insert("item_present_native", item_present.enabled);
    object.insert("item_present_help_x", item_present.help_pose.x);
    object.insert("item_present_help_y", item_present.help_pose.y);
    object.insert("item_present_help_scale", item_present.help_pose.scale);
    object.insert("item_present_help_spacing", item_present.help_spacing);
    object.insert("item_present_horizontal", item_present.horizontal);
    for (unsigned i = 0; i < NativeItemPresent::Count; ++i) {
        const QString key = QString("item_present_%1_").arg(i);
        const auto& p = item_present.poses[i];
        object.insert(key + "x", p.x);
        if (i != NativeItemPresent::Background) {
            object.insert(key + "y", p.y);
            object.insert(key + "scale", p.scale);
        }
    }
    object.insert("mask_present_native", mask_present.enabled);
    object.insert("mask_present_help_x", mask_present.help_pose.x);
    object.insert("mask_present_help_y", mask_present.help_pose.y);
    object.insert("mask_present_help_scale", mask_present.help_pose.scale);
    object.insert("mask_present_help_spacing", mask_present.help_spacing);
    for (unsigned i = 0; i < NativeItemPresent::Count; ++i) {
        if (i == NativeItemPresent::Background || i == NativeItemPresent::Right)
            continue;
        const QString key = QString("mask_present_%1_").arg(i);
        const auto& p = mask_present.poses[i];
        object.insert(key + "x", p.x);
        object.insert(key + "y", p.y);
        object.insert(key + "scale", p.scale);
    }
    for (unsigned i = 0; i < NativeFileSelect::Count; ++i) {
        const QString key = QString("file_select_%1_").arg(i);
        const auto& p = file_select.poses[i];
        object.insert(key + "x", p.x);
        object.insert(key + "y", p.y);
        object.insert(key + "scale", p.scale);
    }
    for (unsigned i = 0; i < NativeNotebook::Count; ++i) {
        const QString key = QString("notebook_live_%1_").arg(i);
        const auto& p = notebook_live.poses[i];
        object.insert(key + "x", p.x);
        object.insert(key + "y", p.y);
        object.insert(key + "scale", p.scale);
    }
    object.insert("gear_enabled", inventory_menu.gear.enabled);
    object.insert("gear_horizontal", inventory_menu.gear.horizontal);
    for (unsigned i = 0; i < GearMenu::Count; ++i) {
        if (i == GearMenu::Background || i == GearMenu::Model || i == GearMenu::Description)
            continue; // Shared inventory settings.
        const QString key = QString("gear_%1_").arg(i);
        const auto& p = inventory_menu.gear.poses[i];
        object.insert(key + "x", p.x);
        if (i != GearMenu::Background) {
            object.insert(key + "y", p.y);
            object.insert(key + "scale", p.scale);
        }
    }
    object.insert("inventory_masks_x", inventory_menu.masks_x);
    object.insert("inventory_masks_y", inventory_menu.masks_y);
    object.insert("inventory_masks_scale", inventory_menu.masks_scale);
    object.insert("inventory_high_res_pause", inventory_menu.high_res_pause);
    object.insert("pause_equip_speed", inventory_menu.equip_speed);
    object.insert("pause_selection_grow_seconds", inventory_menu.selection_grow_seconds);
    object.insert("inventory_shared_slide", inventory_menu.shared_slide);
    object.insert("inventory_bar_enabled", inventory_menu.bar_enabled);
    object.insert("inventory_bar_header_shadow", inventory_menu.bar_header_shadow);
    object.insert("inventory_bar_shadow_depth", inventory_menu.bar_shadow_depth);
    object.insert("inventory_bar_shadow_opacity", inventory_menu.bar_shadow_opacity);
    object.insert("inventory_bar_x", inventory_menu.bar_x);
    object.insert("inventory_bar_y", inventory_menu.bar_y);
    object.insert("inventory_bar_scale", inventory_menu.bar_scale);
    object.insert("inventory_bar_spacing", inventory_menu.bar_spacing);
    object.insert("inventory_bar_letters_x", inventory_menu.bar_letters.x);
    object.insert("inventory_bar_letters_y", inventory_menu.bar_letters.y);
    object.insert("inventory_bar_letters_scale", inventory_menu.bar_letters.scale);
    object.insert("inventory_bar_items_x", inventory_menu.bar_items.x);
    object.insert("inventory_bar_items_y", inventory_menu.bar_items.y);
    object.insert("inventory_bar_items_scale", inventory_menu.bar_items.scale);
    object.insert("inventory_description_x", inventory_menu.description_x);
    object.insert("inventory_description_y", inventory_menu.description_y);
    object.insert("inventory_description_scale", inventory_menu.description_scale);
    object.insert("inventory_model_x", inventory_menu.model_x);
    object.insert("inventory_model_y", inventory_menu.model_y);
    object.insert("inventory_model_scale", inventory_menu.model_scale);
    object.insert("inventory_button_gear_x", inventory_menu.gear_button.x);
    object.insert("inventory_button_gear_y", inventory_menu.gear_button.y);
    object.insert("inventory_button_gear_scale", inventory_menu.gear_button.scale);
    object.insert("inventory_help_enabled", inventory_menu.help.enabled);
    const auto& vignette = inventory_menu.help.vignette;
    object.insert("inventory_bottom_vignette_enabled", vignette.enabled);
    object.insert("inventory_bottom_vignette_width", vignette.width);
    object.insert("inventory_bottom_vignette_height", vignette.height);
    object.insert("inventory_bottom_vignette_opacity", vignette.opacity);
    object.insert("inventory_help_horizontal", inventory_menu.help.horizontal);
    object.insert("inventory_help_spacing", inventory_menu.help.spacing);
    object.insert("inventory_help_button_gap", inventory_menu.help.button_gap);
    object.insert("inventory_help_button_scale", inventory_menu.help.button_scale);
    object.insert("inventory_help_text_scale", inventory_menu.help.text_scale);
    object.insert("inventory_prompt_opacity", inventory_menu.help.opacity);
    object.insert("inventory_help_0_x", inventory_menu.help.pose.x);
    object.insert("inventory_help_0_y", inventory_menu.help.pose.y);
    object.insert("inventory_help_0_scale", inventory_menu.help.pose.scale);
    object.insert("inventory_map_prompt_x", inventory_menu.map_prompt.x);
    object.insert("inventory_map_prompt_y", inventory_menu.map_prompt.y);
    object.insert("inventory_map_prompt_scale", inventory_menu.map_prompt.scale);
    for (unsigned i = 0; i < 3; ++i) {
        const char* names[] = {"r", "arrow", "text"};
        const auto prefix = QString("inventory_map_prompt_%1_").arg(names[i]);
        const auto& p = inventory_menu.map_prompt_elements[i];
        object.insert(prefix + "x", p.x);
        object.insert(prefix + "y", p.y);
        object.insert(prefix + "scale", p.scale);
    }
    object.insert("map_items_prompt_x", map_items_prompt.pose.x);
    object.insert("map_items_prompt_y", map_items_prompt.pose.y);
    object.insert("map_items_prompt_scale", map_items_prompt.pose.scale);
    for (unsigned i = 0; i < 3; ++i) {
        const char* names[] = {"l", "arrow", "text"};
        const auto prefix = QString("map_items_prompt_%1_").arg(names[i]);
        const auto& p = map_items_prompt.elements[i];
        object.insert(prefix + "x", p.x);
        object.insert(prefix + "y", p.y);
        object.insert(prefix + "scale", p.scale);
    }
    object.insert("inventory_buttons_enabled", inventory_menu.buttons_enabled);
    object.insert("brown_shadow_width", inventory_menu.shadow_width);
    object.insert("brown_shadow_opacity", inventory_menu.shadow_opacity);
    object.insert("inventory_background_darkness", inventory_menu.background_darkness);
    object.insert("inventory_background_enabled", inventory_menu.background_enabled);
    object.insert("inventory_background_x", inventory_menu.background.x);
    object.insert("inventory_background_y_offset", inventory_menu.background_y_offset);
    object.insert("brown_background_y", inventory_menu.background.y);
    object.insert("brown_background_scale", inventory_menu.background.scale);
    for (unsigned i = 0; i < inventory_menu.buttons.size(); ++i) {
        const char* names[] = {"back", "masks", "items"};
        const auto prefix = QString("inventory_button_%1_").arg(names[i]);
        const auto& b = inventory_menu.buttons[i];
        object.insert(prefix + "x", b.x);
        object.insert(prefix + "y", b.y);
        object.insert(prefix + "scale", b.scale);
    }
    QJsonArray saved_draws;
    for (const auto& d : fullscreen_draws) {
        saved_draws.append(QJsonObject{{"shader", QString::number(d.shader, 16)},
                                       {"swizzle", QString::number(d.swizzle, 16)},
                                       {"vertices", double(d.vertices)},
                                       {"width", double(d.width)},
                                       {"height", double(d.height)},
                                       {"textures", double(d.textures)},
                                       {"blend", double(d.blend)},
                                       {"depth", double(d.depth)}});
    }
    object.insert("fullscreen_draws", saved_draws);
    for (const auto& game : Minigames)
        object.insert(game.key, difficulty.harder_minigames.*game.selected);
    QJsonObject text_types;
    for (const auto& choice : HDFont::Choices)
        text_types.insert(choice.key, bool(hd_text_types & choice.type));
    object.insert("hd_text_types", text_types);
    object.insert("hd_custom_overrides", hd_custom_overrides);
    return object;
}

bool Settings::Save(const QString& path) const {
    if (save_blocked)
        return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return false;
    auto object = Values();
    if (layout_origin) {
        const auto base = layout_origin->Values();
        QJsonObject differences;
        for (auto it = base.begin(); it != base.end(); ++it)
            if (((PlacementKey(it.key()) && it.value().isDouble()) || HudLayerKey(it.key())) &&
                it.value() != object.value(it.key()))
                differences.insert(it.key(), it.value());
        if (!differences.isEmpty())
            object.insert("editor_layout_origin", differences);
    }
    const auto bytes = QJsonDocument(object).toJson();
    if (file.write(bytes) != bytes.size())
        return false;
    return file.commit();
}
}
