// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "mm3d/depth_of_field.h"
#include "mm3d/project_restoration.h"
#include "mm3d/textbox_indicator.h"
#include "mm3d/ambient_occlusion.h"
#include "mm3d/scene_color_settings.h"
#include "mm3d/ocarina_prompt.h"
#include "mm3d/file_select_prompt.h"
#include "mm3d/magic_border.h"
#include "mm3d/item_shadow.h"
#include "mm3d/counter_font.h"
#include "mm3d/hud_adjustments.h"
#include "mm3d/minigame_hud.h"
#include "mm3d/song_list.h"
#include "mm3d/options_menu.h"
#include "mm3d/game_controls.h"
#include "mm3d/camera_response.h"
#include "mm3d/first_person_aim.h"
#include "mm3d/double_time.h"
#include "mm3d/song_reset.h"
#include "mm3d/hud_buttons.h"
#include "mm3d/banners.h"
#include "mm3d/dungeon_map.h"
#include "mm3d/minimap_parchment.h"
#include "mm3d/world_map_prompt.h"
#include <QString>
#include <QJsonObject>
#include <memory>
#include "mm3d/submenu_header.h"
#include "mm3d/dawn_cards.h"
#include "mm3d/inventory_menu.h"
#include "mm3d/native_notebook.h"
#include "mm3d/native_file_select.h"
#include "mm3d/native_item_present.h"
#include "mm3d/show_pictograph.h"
#include "mm3d/native_startup.h"
#include "mm3d/widescreen_probe.h"

namespace MM3D {

struct MinigameDifficulty {
    bool enabled = false;
    bool deku_playground = false;
    bool honey_darling = false;
    bool koume_targets = false;
    bool town_shooting_gallery = false;
    bool swamp_shooting_gallery = false;
    bool spirit_house = false;
    bool swordsman_school = false;
    bool doggy_racetrack = false;
    bool treasure_chest_shop = false;
    bool romani_ranch = false;
    bool fisherman = false;
    bool beaver_race = false;

    bool operator==(const MinigameDifficulty&) const = default;
    bool AnySelected() const;
    void SetEnabled(bool value);

    // Pausing the harder rules leaves the saved choices intact.
    MinigameDifficulty Active() const {
        return enabled ? *this : MinigameDifficulty{};
    }
};

// Selecting Default resets just this group of settings.
struct DifficultySettings {
    int damage_multiplier = 1;
    int boss_damage_multiplier = 0;
    bool limit_repeat_chest_rupees = false;
    int special_rupee_drop_rate = 10;
    bool reduce_curiosity_payouts = false;
    bool reduce_light_arrow_rewards = false;
    MinigameDifficulty harder_minigames;
    bool weaker_enhanced_defense = false;
    bool weaker_gilded_sword = false;
    bool weaker_great_fairy_sword = false;
    float magic_consumption_multiplier = 1.f;
    int quick_spin_magic_units = 0;
    int red_potion_hearts = 20, blue_potion_hearts = 20, bottled_fairy_hearts = 10;
    int temple_fairy_hearts = 3;
    int heart_drop_rate = 10, rupee_drop_rate = 10, magic_drop_rate = 10, ammo_drop_rate = 10;
    bool disable_fairy_drops = false;
    bool lose_rupees_on_death = false;
    bool world_ends_on_death = false;
    int hours_lost_on_death = 0;
    bool fast_time = false;
    bool stop_time_in_dungeons = false;
    bool double_prices = false;
    int price_multiplier = 2;

    bool operator==(const DifficultySettings&) const = default;
};

struct Settings {
    SubmenuHeader::Options submenu_header;
    SubmenuHeader::ClockMotionOptions header_clock;
    bool live_submenu_header = false;
    InventoryMenu::Options inventory_menu;
    ItemsMapPrompt::ReturnOptions map_items_prompt;
    NativeNotebook::Options notebook_live;
    OcarinaPrompt::Options ocarina_prompt;
    FileSelectPrompt::Options file_select_prompt;
    SongList::Options song_list;
    OptionsMenu::Options options_menu;
    DoubleTime::Options double_time;
    SongReset::Options song_reset;
    HudButtons::Options hud_buttons;
    HudAdjustments::Options player_hud;
    Banners::Options banners;
    float boss_title_scale = 1.f;
    bool banners_migrated = false;
    DungeonMap::Options dungeon_map;
    NativeInventory::ButtonPose world_map_banner;
    NativeInventory::ButtonPose soaring_native_select = WorldMapPrompt::DefaultNativeSelect;
    NativeInventory::ButtonPose soaring_select_prompt = WorldMapPrompt::DefaultSelect;
    // Retain retired individual dungeon poses for profile roundtrips only.
    // Rendering uses dungeon_map.prompts for all four rows.
    NativeInventory::ButtonPose world_map_zoom_prompt{0, 0, .8f}, world_map_native_zoom,
        dungeon_map_zoom_prompt{0, -28, .69f}, dungeon_map_move_prompt{0, -44, .69f};
    NativeFileSelect::Options file_select;
    int show_pictograph_dimness = ShowPictograph::DefaultDimness;
    int show_pictograph_speed = ShowPictograph::DefaultSpeed,
        show_pictograph_ease_out = ShowPictograph::DefaultEaseOut;
    int show_pictograph_fade_ms = ShowPictograph::DefaultDurationMs,
        show_pictograph_move_ms = ShowPictograph::DefaultDurationMs;
    ShowPictograph::Options show_pictograph = ShowPictograph::Defaults;
    NativeItemPresent::Options item_present;
    NativeItemPresent::Options mask_present;
    NativeStartup::Options startup;
    float actor_draw_distance = 1.f;
    float prop_draw_distance = 1.f;
    DifficultySettings difficulty;
    bool fast_target_recenter = false;
    int hle_audio_accuracy =
        1; // 1: Balanced, 2: Accurate HLE. All pre-migration preferences become 1.
    bool mute_music = false;
    bool disable_low_health_beep = false;
    bool disable_tatl_reminders = false;
    bool single_screen_text = true;
    bool controller_rumble = true;
    int rumble_strength = 100;
    GameControls::Values game_controls = GameControls::Defaults;
    bool swap_start_select = false, swap_shoulders = false;
    bool shoulder_fire = false;
    bool controller_deadzones_only = false;
    bool free_aim = false;
    bool disable_aim_lock_on = true;
    bool right_stick_tabs = false;
    bool stick_click_controls = true; // First launch only; legacy settings retain their controls.
    bool fxaa = false;
    bool bloom = false;
    bool bloom_sky_only = false;
    int bloom_intensity = Bloom::DefaultIntensity;
    ColorGrading::Options color_grading{};
    bool hd_font = true;
    unsigned hd_text_types = HDFont::AllTypes;
    bool hd_custom_overrides = true;
    float hd_text_scale = HDFont::Scale;
    bool hd_file_name_outline = true;
    bool hd_hud_clock = true;
    DawnCards::Options dawn_cards;
    int hd_counter_extra_border = 0;
    int hd_prompt_digit_border = HDFont::BaseStrokeRadius;
    CounterFont::Ammo ammo_numbers;
    bool disable_fog = false;
    DepthOfField::Options depth_of_field;
    AmbientOcclusion::Options ambient_occlusion;
    int target_fps = 60;
    bool match_refresh_rate = false;
    bool interpolation_60fps = true;
    bool interpolation_cpu_vertices = true;
    bool restoration_save_prompt = true;
    bool classic_saving = false;
    bool classic_double_time = false;
    bool classic_fairy_rewards = false;
    bool classic_koume_rewards = false;
    bool classic_bombers = false;
    bool classic_stone_mask = false;
    bool classic_bank = false;
    bool classic_bomber_locations = false;
    bool classic_stray_fairies = false;
    bool classic_anju_kafei = false;
    bool classic_boss_warps = false;
    bool classic_soaring = false;
    bool classic_tatl = false;
    bool classic_deku_palace = false;
    bool classic_deku_shrine = false;
    bool classic_goron_elder = false;
    bool classic_spider_house = false;
    ProjectRestoration::Options project_restoration = ProjectRestoration::Defaults;
    bool classic_well = false;
    bool classic_notebook_popups = false;
    bool sword_activate_owls = true;
    bool disable_bomber_approach = false;
    bool disable_bomber_rumors = false;
    TextboxIndicator::Options textbox_indicator;
    bool fractional_dialogue_text = false;
    float dialogue_scale = 1.f;
    float dialogue_y = 0.f;
    float dialogue_background_width = 1.f;
    float dialogue_indicator_x = 0.f, dialogue_indicator_y = 0.f;
    bool indicator = true;
    bool show_performance = false;
    bool show_startup_settings_hint = true;
#if defined(ENABLE_MM3D_GAME_FOLDER) || defined(__ANDROID__)
    static constexpr bool widescreen = true;
#else
    bool widescreen = false;
#endif
    float camera_zoom_out = 1.f;
    float game_camera_fov = 65.f;
    bool use_c_stick_distance = false;
    bool smooth_camera_pullback = true;
    float camera_distance = 1.f;
    std::array<int, 5> form_camera_distance_percent{};
    CameraResponse::Options camera_response;
    float first_person_sensitivity = 1.f;
    float first_person_acceleration = FirstPersonAim::StockSmoothing,
          first_person_deceleration = FirstPersonAim::StockSmoothing;
    bool first_person_mouse = false;
    float first_person_mouse_sensitivity = 1.f;
    float cutscene_camera_fov = 49.f;
    float restoration_hud_scale = 1.f;
    MagicBorder::Options magic_border;
    ItemShadow::Options item_shadow;
    ItemShadow::CarrotOptions carrot_shadow;
    HudAppearance::Hearts hearts{};
    MinigameHud::Options minigame_hud;
    NativeInventory::ButtonPose rupee_keys, carrots;
    float carrots_final_hours_y = HudAdjustments::FinalHoursCarrotY;
    bool rupee_leading_zeros = false;
    float magic_bar_y = 0.f;
    float magic_bar_height = 1.f;
    float dpad_y = 0.f;
    float dpad_offset_x = 0.f, dpad_offset_y = 0.f;
    MinimapParchment::Options minimap_parchment;
    bool minimap = true;
    float minimap_scale = .36f, minimap_opacity = .75f;
    float minimap_right_margin = 8.f, minimap_bottom_margin = 8.f;
    std::vector<WidescreenProbe::Draw> fullscreen_draws;
    float scale = 1.f;
    float opacity = .9f;
    float x = .02f, y = .02f;
    QJsonObject Values() const;
    bool Load(const QString& path);
    bool Load(const QJsonObject& object);
    bool Save(const QString& path) const;
    // Created after startup migrations so the actual installed layout is zero.
    std::shared_ptr<const Settings> LayoutOrigin(
        const SubmenuHeader::Options* installed_header = nullptr);

    float HudReferenceScale() const {
        const auto& original = layout_origin ? layout_origin->player_hud : player_hud;
        return HudAdjustments::Baseline().overall * original.authored.overall;
    }

private:
    void ReadValues(const QJsonObject& object);
    std::shared_ptr<const Settings> layout_origin;
    bool save_blocked = false;
};
}
