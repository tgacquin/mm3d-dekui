// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <mutex>
#include <future>
#include <limits>
#include <stdexcept>
#include <vector>
#include <QDir>
#include <QUuid>
#include <QDateTime>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QSaveFile>
#include <QSet>
#include <QFileInfo>

#include "common/file_util.h"
#include "common/logging/log.h"
#include "common/scm_rev.h"
#include "common/settings.h"
#ifdef ANDROID
#include "common/android_utils.h"
#endif
#include "mm3d/diagnostics.h"
#include "mm3d/boss_titles.h"
#include "mm3d/qt_user_path.h"
#include "mm3d/shader_cache_reset.h"
#include "mm3d/classic_saving.h"
#include "mm3d/classic_double_time.h"
#include "mm3d/classic_fairies.h"
#include "mm3d/classic_koume.h"
#include "mm3d/classic_deku_palace.h"
#include "mm3d/classic_deku_shrine.h"
#include "mm3d/classic_goron_elder.h"
#include "mm3d/classic_bombers.h"
#include "mm3d/classic_soaring.h"
#include "mm3d/classic_stone_mask.h"
#include "mm3d/classic_tatl.h"
#include "mm3d/classic_bank.h"
#include "mm3d/classic_bomber_locations.h"
#include "mm3d/classic_stray_fairies.h"
#include "mm3d/audio_capture.h"
#include "audio_core/hle/accuracy.h"
#include "mm3d/input_latency.h"
#include "mm3d/interpolation_performance.h"
#include "mm3d/draw_probe.h"
#include "mm3d/pause_control.h"
#include "mm3d/pause_quit.h"
#include "mm3d/prompt_layer.h"
#include "mm3d/doggy_racetrack.h"
#include "mm3d/deku_playground.h"
#include "mm3d/honey_darling.h"
#include "mm3d/koume_targets.h"
#include "mm3d/town_shooting_gallery.h"
#include "mm3d/swamp_shooting_gallery.h"
#include "mm3d/spirit_house.h"
#include "mm3d/treasure_chest_shop.h"
#include "mm3d/romani_ranch.h"
#include "mm3d/beaver_race.h"
#include "mm3d/fisherman.h"
#include "mm3d/swordsman_school.h"
#include "mm3d/classic_boss_warps.h"
#include "mm3d/classic_anju_kafei.h"
#include "mm3d/classic_well.h"
#include "mm3d/difficulty.h"
#include "mm3d/repeat_chests.h"
#include "mm3d/actor_draw_distance.h"
#include "mm3d/prop_draw_distance.h"
#include "mm3d/death_penalties.h"
#include "mm3d/fast_time.h"
#include "mm3d/target_recenter.h"
#include "mm3d/prices.h"
#include "mm3d/single_screen_text.h"
#include "mm3d/rumble.h"
#include "mm3d/hd_font.h"
#include "mm3d/counter_font.h"
#include "mm3d/stick_controls.h"
#include "mm3d/menu_page_switch.h"
#include "mm3d/notebook.h"
#include "mm3d/notebook_inspector.h"
#include "mm3d/profiles.h"
#include "mm3d/texture_picker.h"
#include "mm3d/overlay.h"
#include "mm3d/first_person_aim.h"
#include "mm3d/aim_reticle.h"
#include "mm3d/player_defaults_editor.h"
#if defined(ENABLE_MM3D_GAME_FOLDER) || defined(__ANDROID__)
#include "player_parchment.h"
#endif
#include "mm3d/layout_units.h"
#include "mm3d/bloom_sampling.h"
#include "mm3d/fog.h"
#include "mm3d/bottle_healing.h"
#include "mm3d/player_settings.h"
#include "mm3d/hud_preset.h"
#include "mm3d/settings.h"
#include "mm3d/restoration_presets.h"
#include "mm3d/difficulty_presets.h"
#include "mm3d/magic_consumption.h"
#include "mm3d/restoration_hud.h"
#include "mm3d/player_hud.h"
#include "mm3d/minimap.h"
#include "mm3d/native_minimap.h"
#include "mm3d/dialogue_scale.h"
#include "mm3d/inventory_menu.h"
#include "mm3d/widescreen.h"
#include "mm3d/widescreen_probe.h"
#include "mm3d/control_swap.h"
#include "mm3d/trace.h"
#include "mm3d/camera_writer.h"
#include "mm3d/camera_live.h"
#include "mm3d/camera_midpoint.h"
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
#include "mm3d/hold_up_preview.h"
#endif
#include "mm3d/link_pose_capture.h"
#include "mm3d/effect_capture.h"
#include "mm3d/form_camera.h"
#include "mm3d/camera_distance.h"
#include "mm3d/music.h"
#include "mm3d/tatl_reminders.h"
#include "mm3d/owl_sword.h"
#include "mm3d/owl_intro.h"
#include "mm3d/simple_cheats.h"
#include "mm3d/poe_preview.h"
#include "mm3d/photo_capture.h"
#include "mm3d/bomber_approach.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include <imgui.h>
#include "mm3d/name_keyboard_draw.h"
#include "mm3d/n64_clock_draw.h"
#include "mm3d/n64_clock_import.h"
#include "mm3d/item_cursor_art.h"
#include <backends/imgui_impl_vulkan.h>
#include "mm3d/cpu_interpolation.h"

namespace MM3D {
namespace {
// Only presentation.json settings are snapshotted; installed ROM overrides are separate.
QString SettingsBackupPath(const QString& directory,const QString& kind) {
    const QString folder=directory+"settings-backups/";
    if(!QDir().mkpath(folder))return {};
    return folder+QDateTime::currentDateTimeUtc().toString("yyyy-MM-dd_HH-mm-ss-zzz")+
        "-"+kind+"-"+QUuid::createUuid().toString(QUuid::WithoutBraces)+".json";
}
void ApplyFrameInterpolation(bool enabled, bool cpu_vertices) {
    CpuInterpolation::enabled.store(cpu_vertices);
    CameraMidpoint::enabled=enabled;
    CameraMidpoint::present_60=enabled;
    CameraMidpoint::native_preview=false;
    CameraMidpoint::capture_pair_at_us=0;
    ++CameraMidpoint::generation;
    LinkPoseCapture::interpolate=enabled;
    LinkPoseCapture::interpolate_actors=enabled;
    ++LinkPoseCapture::interpolation_generation;
    LinkPoseCapture::replaced_draws=0;LinkPoseCapture::replaced_bones=0;
    if(enabled) {
        PlayerSettings::set_vsync.store(1);
        PlayerSettings::set_hardware_shaders.store(CpuInterpolation::Enabled() ? 0 : 1);
    }
    LOG_INFO(Render_Vulkan, "Interpolation settings: enabled={} vertex_processing={}",
             enabled, cpu_vertices ? "CPU" : "GPU");
}
static void ApplyHDText(const Settings& settings) {
    HDFont::types.store(settings.hd_text_types);
    HDFont::custom_overrides.store(settings.hd_custom_overrides);
    CounterFont::hd_hud_clock.store(settings.hd_hud_clock);
    CounterFont::extra_border.store(settings.hd_counter_extra_border);
    CounterFont::prompt_digit_border.store(settings.hd_prompt_digit_border);
    HDFont::text_scale.store(settings.hd_text_scale);
    HDFont::enabled.store(settings.hd_font);
    DawnCards::Configure(settings.dawn_cards);
    HDFont::smooth_file_names.store(settings.hd_file_name_outline);
}

static void ApplyHudLayout(const Settings& settings) {
    const auto layout=settings.player_hud.Resolved();
    HudAdjustments::ApplyResolved(settings.player_hud,layout,settings.HudReferenceScale());
    const auto& digits=layout.counter;
    PlayerHud::ApplyRupeeNumber({digits.x,digits.y,digits.scale},layout.digit_spacing);
    PlayerHud::rupee_leading_zeros.store(settings.rupee_leading_zeros);
    PlayerHud::carrots_final_hours_y.store(settings.carrots_final_hours_y);
    auto ammo=settings.ammo_numbers;
    ammo.hud={layout.ammo.x,layout.ammo.y,layout.ammo.scale};
    ammo.hud_spacing=layout.ammo_spacing;
    CounterFont::Apply(ammo);
}
// Read the pose that this installation already renders. Older editors applied
// the header to the archive independently of the sliders in presentation.json.
static SubmenuHeader::Options InstalledSubmenuHeader() {
    QFile file(QtUserPath(FileUtil::UserPath::LoadDir) +
               "mods/" + TitleDirectory() + "/romfs/layout/Joker.Main.gar");
    if (!file.open(QIODevice::ReadOnly) || !file.seek(0xb2b8)) return SubmenuHeader::Original();
    const auto data = file.read(0x1a30);
    if (data.size()!=0x1a30 || !data.startsWith("MFL ") || !data.contains("SubMenuTitle"))
        return SubmenuHeader::Original();
    const auto read_float=[&](int offset) { float value; std::memcpy(&value,data.constData()+offset,4); return value; };
    SubmenuHeader::Options header;
    header.width=read_float(0x1138); header.height=read_float(0x113c); header.y=read_float(0xcec);
    header.title_scale=read_float(0x7e8); header.time_scale=read_float(0x870);
    header.title_x=read_float(0x7dc)-6.f*(1-header.title_scale);
    header.title_y=read_float(0x7e0)-header.y-4.f*(1-header.title_scale);
    header.time_x=read_float(0x864)-400.f*(1-header.time_scale);
    header.time_y=read_float(0x868)-header.y-14.f*(1-header.time_scale);
    for(const auto& field:SubmenuHeader::Fields)
        if(!std::isfinite(header.*field.member) || header.*field.member<field.lo || header.*field.member>field.hi)
            return SubmenuHeader::Original();
    return header;
}
void ApplyMinimapParchment(const MinimapParchment::Options& parchment) {
#if defined(ENABLE_MM3D_GAME_FOLDER) || defined(__ANDROID__)
    MinimapParchment::Apply(MinimapParchment::PlayerPreset(parchment.enabled));
#else
    MinimapParchment::Apply(parchment);
#endif
}

static void ApplyFirstPersonSettings(const Settings& settings) {
    FirstPersonAim::sensitivity.store(settings.first_person_sensitivity);
    FirstPersonAim::acceleration.store(settings.first_person_acceleration);
    FirstPersonAim::deceleration.store(settings.first_person_deceleration);
    FirstPersonAim::mouse_sensitivity.store(settings.first_person_mouse_sensitivity);
    FirstPersonAim::mouse_enabled.store(settings.first_person_mouse);
}

static void ApplyDifficultyModifiers(const DifficultySettings& settings) {
    Difficulty::damage_multiplier.store(settings.damage_multiplier);
    Difficulty::boss_damage_multiplier.store(settings.boss_damage_multiplier);
    Difficulty::weaker_enhanced_defense.store(settings.weaker_enhanced_defense);
    SwordDamage::weaker_gilded.store(settings.weaker_gilded_sword);
    SwordDamage::weaker_great_fairy.store(settings.weaker_great_fairy_sword);
    MagicConsumption::multiplier.store(settings.magic_consumption_multiplier);
    Difficulty::quick_spin_magic_units.store(settings.quick_spin_magic_units);
    RepeatChests::enabled.store(settings.limit_repeat_chest_rupees);
    Difficulty::special_rupee_drop_rate.store(settings.special_rupee_drop_rate);
    CuriosityShop::reduced.store(settings.reduce_curiosity_payouts);
    Difficulty::reduce_light_arrow_rewards.store(settings.reduce_light_arrow_rewards);
    const auto minigames = settings.harder_minigames.Active();
    DekuPlayground::enabled.store(minigames.deku_playground);
    HoneyDarling::enabled.store(minigames.honey_darling);
    KoumeTargets::enabled.store(minigames.koume_targets);
    TownShootingGallery::enabled.store(minigames.town_shooting_gallery);
    SwampShootingGallery::enabled.store(minigames.swamp_shooting_gallery);
    SpiritHouse::enabled.store(minigames.spirit_house);
    SwordsmanSchool::enabled.store(minigames.swordsman_school);
    DoggyRacetrack::enabled.store(minigames.doggy_racetrack);
    TreasureChestShop::enabled.store(minigames.treasure_chest_shop);
    RomaniRanch::enabled.store(minigames.romani_ranch);
    Fisherman::enabled.store(minigames.fisherman);
    BeaverRace::enabled.store(minigames.beaver_race);
    Difficulty::heart_drop_rate.store(settings.heart_drop_rate);
    Difficulty::rupee_drop_rate.store(settings.rupee_drop_rate);
    Difficulty::magic_drop_rate.store(settings.magic_drop_rate);
    Difficulty::ammo_drop_rate.store(settings.ammo_drop_rate);
    Difficulty::disable_fairy_drops.store(settings.disable_fairy_drops);
    BottleHealing::red_hearts.store(settings.red_potion_hearts);
    BottleHealing::blue_hearts.store(settings.blue_potion_hearts);
    BottleHealing::fairy_hearts.store(settings.bottled_fairy_hearts);
    BottleHealing::temple_fairy_hearts.store(settings.temple_fairy_hearts);
    DeathPenalties::lose_rupees.store(settings.lose_rupees_on_death);
    DeathPenalties::world_ends.store(settings.world_ends_on_death);
    DeathPenalties::hours_lost.store(settings.hours_lost_on_death);
    FastTime::enabled.store(settings.fast_time);
    FastTime::stop_in_dungeons.store(settings.stop_time_in_dungeons);
}

void ApplyLiveRestorations(const Settings& settings) {
    ClassicSaving::restoration_save_prompt = settings.restoration_save_prompt;
    ClassicSaving::enabled.store(settings.classic_saving);
    ClassicDoubleTime::enabled.store(settings.classic_double_time);
    ClassicKoume::enabled.store(settings.classic_koume_rewards);
    ClassicFairies::enabled.store(settings.classic_fairy_rewards);
    ClassicBossWarps::enabled.store(settings.classic_boss_warps);
    OwlSword::enabled.store(settings.sword_activate_owls);
    OwlIntro::disabled.store(settings.sword_activate_owls);
    BomberApproach::disabled.store(settings.disable_bomber_approach);
}

void ApplyPresentationSettings(const Settings& settings) {
    SubmenuHeader::ConfigureClock(settings.header_clock);
    const auto installed_header = InstalledSubmenuHeader();
    SubmenuHeader::Configure(installed_header,settings.live_submenu_header ? settings.submenu_header : installed_header);
    InterpolationRate::target = settings.target_fps;
    InterpolationRate::match_display = settings.match_refresh_rate;
    ApplyFrameInterpolation(settings.interpolation_60fps, settings.interpolation_cpu_vertices);
    ApplyHudLayout(settings);
    PlayerHud::ApplyRupeeKeys(settings.rupee_keys);
    PlayerHud::ApplyCarrots(settings.carrots);
    ItemShadow::ApplyCarrots(settings.carrot_shadow);
    PlayerHud::ApplyDpadPosition(settings.dpad_offset_x,settings.dpad_offset_y);
    PlayerHud::ApplyMagicHeight(settings.magic_bar_height);
    AudioCore::HLE::accuracy_mode.store(static_cast<AudioCore::HLE::AccuracyMode>(settings.hle_audio_accuracy));
    Music::muted.store(settings.mute_music);
    Music::disable_low_health_beep.store(settings.disable_low_health_beep);
    TatlReminders::disabled.store(settings.disable_tatl_reminders);
    SingleScreenText::enabled.store(settings.single_screen_text);
    Rumble::strength.store(settings.rumble_strength);
    Rumble::enabled.store(settings.controller_rumble);
    GameControls::Configure(settings.game_controls);
    ControlSwap::start_select=settings.swap_start_select;
    ControlSwap::shoulders=settings.swap_shoulders;
    StickControls::shoulder_fire = settings.shoulder_fire;
    StickControls::controller_deadzones_only = settings.controller_deadzones_only;
    ThirdPersonAim::enabled = settings.free_aim;
    ThirdPersonAim::disable_lock_on = settings.disable_aim_lock_on;
    MenuPageSwitch::right_stick_tabs = settings.right_stick_tabs;
    StickControls::Configure(settings.stick_click_controls);
    Fxaa::enabled = settings.fxaa;
    ColorGrading::current.store(settings.color_grading);
#if defined(ENABLE_MM3D_GAME_FOLDER) || defined(__ANDROID__)
    Bloom::sky_only = true;
#else
    Bloom::sky_only = settings.bloom_sky_only;
#endif
    Bloom::effective_intensity = settings.bloom ? settings.bloom_intensity : 0;
    ApplyHDText(settings);
    Fog::disabled.store(settings.disable_fog);
    DepthOfField::Apply(settings.depth_of_field);
    AmbientOcclusion::Apply(settings.ambient_occlusion);
    ApplyLiveRestorations(settings);
    PropDrawDistance::multiplier.store(ActorDrawDistance::Clamp(settings.prop_draw_distance));
    ActorDrawDistance::multiplier.store(ActorDrawDistance::Clamp(settings.actor_draw_distance));
    Prices::Initialize(settings.difficulty.double_prices, settings.difficulty.price_multiplier);
    ApplyDifficultyModifiers(settings.difficulty);
    TargetRecenter::enabled.store(settings.fast_target_recenter);
    InventoryMenu::Apply(settings.inventory_menu);
    NativeNotebook::Apply(settings.notebook_live);
    NativeFileSelect::Apply(settings.file_select);
    OcarinaPrompt::Apply(settings.ocarina_prompt);
    FileSelectPrompt::Apply(settings.file_select_prompt);
    MagicBorder::Apply(settings.magic_border);
    ItemShadow::Apply(settings.item_shadow);
    HudAppearance::Apply(settings.hearts);
    SongList::Apply(settings.song_list);
    OptionsMenu::Apply(settings.options_menu);
    DoubleTime::Apply(settings.double_time);
    SongReset::Apply(settings.song_reset);
    HudButtons::Apply(settings.hud_buttons);
    MinigameHud::Apply(settings.minigame_hud);
    Banners::Apply(settings.banners);
    BossTitles::scale=settings.boss_title_scale;
    DungeonMap::Apply(settings.dungeon_map);
    ItemsMapPrompt::ApplyReturn(settings.map_items_prompt);
    WorldMapPrompt::Apply(settings.world_map_zoom_prompt);
    WorldMapPrompt::ApplyNative(settings.world_map_native_zoom);
    WorldMapPrompt::ApplyBanner(settings.world_map_banner);
    WorldMapPrompt::ApplySelect(settings.soaring_native_select,settings.soaring_select_prompt);
    ShowPictograph::Apply(settings.show_pictograph,settings.show_pictograph_dimness,
                         settings.show_pictograph_fade_ms,settings.show_pictograph_move_ms,
                         settings.show_pictograph_speed,settings.show_pictograph_ease_out);
    NativeItemPresent::Apply(settings.item_present);
    NativeItemPresent::ApplyMask(settings.mask_present);
    NativeStartup::Apply(settings.startup);
    DialogueScale::fractional_text.store(settings.fractional_dialogue_text);
    DialogueScale::scale.store(settings.dialogue_scale);
    DialogueScale::y_offset.store(settings.dialogue_y);
    DialogueScale::background_width.store(settings.dialogue_background_width);
    TextboxIndicator::Set(settings.textbox_indicator);
    DialogueScale::indicator_x.store(settings.dialogue_indicator_x);
    DialogueScale::indicator_y.store(settings.dialogue_indicator_y);
    CameraLive::SetFov(settings.game_camera_fov);
    CameraDistance::multiplier.store(settings.camera_distance);
    for (unsigned i = 0; i < CameraDistance::Forms.size(); ++i)
        CameraDistance::form_percent[i].store(settings.form_camera_distance_percent[i]);
    FormCamera::use_c_stick_distance.store(settings.use_c_stick_distance);
    CameraDistance::smooth_pullback.store(settings.smooth_camera_pullback);
    CameraResponse::Apply(settings.camera_response);
    ApplyFirstPersonSettings(settings);
    CameraLive::SetCutsceneFov(settings.cutscene_camera_fov);
    ApplyMinimapParchment(settings.minimap_parchment);
    Minimap::enabled.store(settings.minimap);
    Minimap::scale.store(settings.minimap_scale);
    Minimap::opacity.store(settings.minimap_opacity);
    NativeMinimap::right_margin.store(settings.minimap_right_margin);
    NativeMinimap::bottom_margin.store(settings.minimap_bottom_margin);
    Widescreen::enabled.store(settings.widescreen);
    Widescreen::camera_zoom_out.store(settings.camera_zoom_out);
    {
        std::scoped_lock lock(WidescreenProbe::mutex);
        WidescreenProbe::saved_draws=settings.fullscreen_draws;
    }
}

struct PointerEvent { float x, y; int button; bool down; };
std::mutex input_mutex;
std::vector<PointerEvent> input;
std::vector<std::string> text_input;
std::vector<std::pair<int, bool>> key_input;
float wheel_x{}, wheel_y{};
ImVec2 panel_position{}, panel_size{};
ImVec2 editor_position{}, editor_size{};
std::array<bool, 2> pointer_held{}, panel_owned{};
double Now() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
void CheckResult(VkResult result) {
    if (result < 0) throw std::runtime_error("MM3D ImGui Vulkan operation failed");
}
}
bool Scroll(float x, float y, float horizontal, float vertical) {
    if (!Pointer(x, y)) return false;
    std::scoped_lock lock{input_mutex};
    wheel_x += horizontal;
    wheel_y += vertical;
    return true;
}
bool TextInput(const char* text) {
    if (!presentation_available.load() || !overlay_visible.load() || !text || !*text) return false;
    std::scoped_lock lock{input_mutex};
    text_input.emplace_back(text);
    return true;
}
void KeyInput(int key, bool down) {
    std::scoped_lock lock{input_mutex};
    if (key_input.size() < 256) key_input.emplace_back(key, down);
}
bool Pointer(float x, float y, int button, bool down) {
    std::scoped_lock lock{input_mutex};
    const bool visible = presentation_available.load() && overlay_visible.load();
    const auto hit=[&](ImVec2 position,ImVec2 size){return x>=position.x && y>=position.y && x<position.x+size.x && y<position.y+size.y;};
    const bool inside = visible && (hit(panel_position,panel_size) || hit(editor_position,editor_size));
    bool consumed = inside;
    if (button >= 0 && button < int(pointer_held.size())) {
        if (down) {
            pointer_held[button] = true;
            panel_owned[button] = inside;
        }
        consumed = pointer_held[button] && panel_owned[button];
        if (!down) pointer_held[button] = false;
    } else {
        for (unsigned i = 0; i < pointer_held.size(); ++i)
            if (pointer_held[i]) consumed = panel_owned[i];
    }
    if (visible && input.size() < 256 && (button < 0 || consumed))
        input.push_back({x, y, button, down});
    return consumed;
}
static void hover_help(const char* text, bool needs_restart = false) {
    if (!ImGui::IsItemHovered() || !ImGui::BeginTooltip()) return;
    ImGui::PushTextWrapPos(ImGui::GetFontSize()*32.f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (needs_restart) {
        ImGui::TextColored(ImVec4(1.f, .3f, .3f, 1.f), "Note:");
        ImGui::SameLine(0.f, ImGui::CalcTextSize(" ").x);
        ImGui::TextUnformatted("Needs restart to take effect");
    }
    ImGui::EndTooltip();
}

// Only convert a displayed offset back to an absolute position after the user edits it.
static bool RelativeValue(const char* label,float& value,float origin,LayoutUnit unit=LayoutUnit::Pixels,
                          float minimum=-LayoutLimit,float maximum=LayoutLimit, const char* restart_hint=nullptr) {
    const bool is_scale=unit==LayoutUnit::Scale;
    float display_delta=LayoutDelta(value,origin,unit);
    const char* format=is_scale || unit==LayoutUnit::ScreenPercent ? "%+.2f%%" :
                       unit==LayoutUnit::Model ? "%+.2f units" : "%+.2f px";
    const bool edited=ImGui::DragFloat(label,&display_delta,.1f,0,0,format);
    if(restart_hint)
        hover_help(restart_hint, true);
    else if(ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal))
        ImGui::SetTooltip("Zero restores your original layout. Ctrl-click to enter a value.");
    if(!edited || !std::isfinite(display_delta))return false;
    if(is_scale && minimum<0)minimum=HudAdjustments::MinScale;
    const float absolute_value=LayoutAbsolute(display_delta,origin,unit,minimum,maximum);
    if(absolute_value==value)return false;
    value=absolute_value;
    return true;
}

static bool EditTransform(Profiles::Profile& profile) {
    bool changed = RelativeValue("Scale",profile.scale,profile.layout_origin[2],LayoutUnit::Scale,HudAdjustments::MinScale,profile.presentation?LayoutLimit:2.f);
    changed |= RelativeValue("Position X",profile.x,profile.layout_origin[0],LayoutUnit::ScreenPercent,profile.presentation?-LayoutLimit:-1.f,profile.presentation?LayoutLimit:1.f);
    changed |= RelativeValue("Position Y",profile.y,profile.layout_origin[1],LayoutUnit::ScreenPercent,profile.presentation?-LayoutLimit:-1.f,profile.presentation?LayoutLimit:1.f);
    ImGui::TextWrapped(profile.presentation ? "Crop masks the copied layer, not the atlas thumbnail."
                                    : "Crop masks the transformed draw viewport.");
    if (ImGui::Button("Reset crop")) { profile.crop = {0,0,1,1}; changed = true; }
    changed |= ImGui::SliderFloat("Crop left", &profile.crop[0], 0.f, profile.crop[2]-.01f, "%.3f");
    changed |= ImGui::SliderFloat("Crop top", &profile.crop[1], 0.f, profile.crop[3]-.01f, "%.3f");
    changed |= ImGui::SliderFloat("Crop right", &profile.crop[2], profile.crop[0]+.01f, 1.f, "%.3f");
    changed |= ImGui::SliderFloat("Crop bottom", &profile.crop[3], profile.crop[1]+.01f, 1.f, "%.3f");
    return changed;
}
// Reuses captured GPU images; no extracted images are written to disk.
static void AtlasImage(ImTextureID texture, ImVec2 size, ImVec2 uv0, ImVec2 uv1) {
    const auto pos=ImGui::GetCursorScreenPos();
    auto* draw=ImGui::GetWindowDrawList();
    const auto clip_min=draw->GetClipRectMin(), clip_max=draw->GetClipRectMax();
    const float start_x=std::max(0.f,std::floor((clip_min.x-pos.x)/12.f)*12.f);
    const float start_y=std::max(0.f,std::floor((clip_min.y-pos.y)/12.f)*12.f);
    for(float y=start_y;y<std::min(size.y,clip_max.y-pos.y);y+=12)
        for(float x=start_x;x<std::min(size.x,clip_max.x-pos.x);x+=12)
        draw->AddRectFilled({pos.x+x,pos.y+y},{pos.x+std::min(x+12,size.x),pos.y+std::min(y+12,size.y)},
            ((int(x/12)+int(y/12))%2) ? IM_COL32(95,95,95,255) : IM_COL32(55,55,55,255));
    ImGui::Image(texture,size,uv0,uv1);
}
static void EditAtlasGrid(Profiles::Profile::AtlasGrid& grid, ImTextureID texture, float& zoom,
                          const Textures::Thumbnail& detail) {
    static int selection_mode=1;
    static ImVec2 rectangle_start;
    ImGui::Combo("Selection tool",&selection_mode,"Grid cells\0Custom rectangles\0Square\0");
    ImGui::TextUnformatted("Selections snap to source-texture pixels. Edge values below are pixels, not screen coordinates.");
    ImGui::TextWrapped("Custom rectangles: drag over the image to add a region; adjust its edges below. All regions belong to this group.");
    ImGui::BeginDisabled(selection_mode!=0);
    int columns=grid.columns, rows=grid.rows;
    bool changed=ImGui::InputInt("Columns", &columns);
    changed|=ImGui::InputInt("Rows", &rows);
    if(changed) {
        // Equal-sized cells must contain a whole number of source pixels.
        const auto count=[](int requested,int previous,unsigned extent) {
            int n=std::clamp(requested,1,std::min(64,int(extent)));
            const int step=requested>previous ? 1 : -1;
            while(n>1 && n< std::min(64,int(extent)) && extent%unsigned(n)!=0) n+=step;
            while(n>1 && extent%unsigned(n)!=0) --n;
            return n;
        };
        grid.columns=count(columns,grid.columns,grid.width); grid.rows=count(rows,grid.rows,grid.height);
        grid.cells.clear();
    }
    ImGui::TextUnformatted("Equal grid counts snap to divisors of the texture size so cell edges land on pixels.");
    ImGui::TextWrapped("Click cells to toggle selection. Changing the grid clears its selected cells.");
    if(ImGui::Button("Clear cells")) grid.cells.clear();
    ImGui::EndDisabled();
    ImGui::SliderFloat("Zoom",&zoom,.25f,32.f,"%.2fx");
    ImGui::SameLine();
    if(ImGui::Button("Fit width")) zoom=std::clamp((ImGui::GetContentRegionAvail().x+ImGui::GetCursorPosX()-40.f)/grid.width,.25f,32.f);
    ImGui::TextUnformatted("Scroll to explore the zoomed image; use the bottom scrollbar horizontally.");
    const float width=grid.width*zoom;
    const ImVec2 size{width,width*grid.height/grid.width};
    if(ImGui::BeginChild("Atlas canvas",{0,std::max(140.f,ImGui::GetContentRegionAvail().y-170.f)},
        ImGuiChildFlags_Borders,ImGuiWindowFlags_HorizontalScrollbar)) {
    const auto pos=ImGui::GetCursorScreenPos();
    AtlasImage(texture,size,{0,1},{1,0});
    ImGui::SetCursorScreenPos(pos);
    ImGui::InvisibleButton("Atlas selection surface",size);
    const auto mouse=ImGui::GetIO().MousePos;
    const auto snap=[](float value,unsigned extent){return float(int(std::clamp(value,0.f,1.f)*extent+.5f))/extent;};
    const ImVec2 uv{snap((mouse.x-pos.x)/size.x,grid.width),snap((mouse.y-pos.y)/size.y,grid.height)};
    if(selection_mode!=0 && ImGui::IsItemActivated()) rectangle_start=uv;
    auto* draw=ImGui::GetWindowDrawList();
    if(selection_mode!=0 && (ImGui::IsItemActive() || ImGui::IsItemDeactivated())) {
        ImVec2 end=uv;
        if(selection_mode==2) {
            const float dx=(uv.x-rectangle_start.x)*grid.width,dy=(uv.y-rectangle_start.y)*grid.height;
            const float limit_x=(dx<0 ? rectangle_start.x : 1-rectangle_start.x)*grid.width;
            const float limit_y=(dy<0 ? rectangle_start.y : 1-rectangle_start.y)*grid.height;
            const float side=float(int(std::min(std::max(std::abs(dx),std::abs(dy)),std::min(limit_x,limit_y))+.5f));
            end={rectangle_start.x+(dx<0 ? -side : side)/grid.width,
                rectangle_start.y+(dy<0 ? -side : side)/grid.height};
        }
        const std::array<float,4> r{std::min(end.x,rectangle_start.x),std::min(end.y,rectangle_start.y),
            std::max(end.x,rectangle_start.x),std::max(end.y,rectangle_start.y)};
        draw->AddRect({pos.x+r[0]*size.x,pos.y+r[1]*size.y},{pos.x+r[2]*size.x,pos.y+r[3]*size.y},IM_COL32(255,220,40,255));
        if(ImGui::IsItemDeactivated() && ImGui::IsMouseReleased(0) &&
            (r[2]-r[0])*grid.width>=1 && (r[3]-r[1])*grid.height>=1 && grid.rectangles.size()<1024)
            grid.rectangles.push_back(r);
    }
    if(selection_mode==0 && ImGui::IsItemActivated()) {
        const auto mouse=ImGui::GetIO().MousePos;
        const int col=std::clamp(int((mouse.x-pos.x)/size.x*grid.columns),0,grid.columns-1);
        const int row=std::clamp(int((mouse.y-pos.y)/size.y*grid.rows),0,grid.rows-1);
        const int cell=row*grid.columns+col;
        const auto it=std::find(grid.cells.begin(),grid.cells.end(),cell);
        if(it==grid.cells.end()) grid.cells.push_back(cell); else grid.cells.erase(it);
        std::sort(grid.cells.begin(),grid.cells.end());
    }
    for(const auto& r:grid.rectangles) {
        draw->AddRectFilled({pos.x+r[0]*size.x,pos.y+r[1]*size.y},{pos.x+r[2]*size.x,pos.y+r[3]*size.y},IM_COL32(40,230,90,65));
        draw->AddRect({pos.x+r[0]*size.x,pos.y+r[1]*size.y},{pos.x+r[2]*size.x,pos.y+r[3]*size.y},IM_COL32(40,230,90,255));
    }
    for(int cell:grid.cells) {
        const float x=float(cell%grid.columns)/grid.columns, y=float(cell/grid.columns)/grid.rows;
        draw->AddRectFilled({pos.x+x*size.x,pos.y+y*size.y},
            {pos.x+(x+1.f/grid.columns)*size.x,pos.y+(y+1.f/grid.rows)*size.y},IM_COL32(40,230,90,90));
    }
    for(int x=0;selection_mode==0 && x<=grid.columns;++x) draw->AddLine({pos.x+size.x*x/grid.columns,pos.y},
        {pos.x+size.x*x/grid.columns,pos.y+size.y},IM_COL32(220,220,220,160));
    for(int y=0;selection_mode==0 && y<=grid.rows;++y) draw->AddLine({pos.x,pos.y+size.y*y/grid.rows},
        {pos.x+size.x,pos.y+size.y*y/grid.rows},IM_COL32(220,220,220,160));
    }
    ImGui::EndChild();
    ImGui::Text("Selected cells: %u",unsigned(grid.cells.size()));
    if(ImGui::BeginChild("Selected cell thumbnails",{0,140},ImGuiChildFlags_Borders)) {
        for(size_t i=0;i<grid.rectangles.size();) {
            ImGui::PushID(int(i));
            auto& r=grid.rectangles[i];
            ImGui::Text("Region %u",unsigned(i+1));
            ImGui::BeginDisabled(detail.alpha.empty());
            if(ImGui::Button("Trim to visible pixels"))
                Textures::TrimVisible(detail.alpha,detail.width,detail.height,r);
            ImGui::EndDisabled();
            if(ImGui::IsItemHovered()) ImGui::SetTooltip("Includes every nonzero alpha pixel inside this region. Fully transparent selections stay unchanged.");
            const float w=(r[2]-r[0])*grid.width,h=(r[3]-r[1])*grid.height;
            const float s=80.f/std::max(w,h);
            AtlasImage(texture,{w*s,h*s},{r[0],1-r[1]},{r[2],1-r[3]});
            const int width=int(grid.width),height=int(grid.height);
            int left=std::clamp(int(r[0]*width+.5f),0,width-1),top=std::clamp(int(r[1]*height+.5f),0,height-1);
            int right=std::clamp(int(r[2]*width+.5f),left+1,width),bottom=std::clamp(int(r[3]*height+.5f),top+1,height);
            bool edited=ImGui::SliderInt("Left (px)",&left,0,right-1,"%d",ImGuiSliderFlags_AlwaysClamp);
            edited|=ImGui::SliderInt("Top (px)",&top,0,bottom-1,"%d",ImGuiSliderFlags_AlwaysClamp);
            edited|=ImGui::SliderInt("Right (px)",&right,left+1,width,"%d",ImGuiSliderFlags_AlwaysClamp);
            edited|=ImGui::SliderInt("Bottom (px)",&bottom,top+1,height,"%d",ImGuiSliderFlags_AlwaysClamp);
            if(edited) r={float(left)/width,float(top)/height,float(right)/width,float(bottom)/height};
            ImGui::Text("%d x %d pixels | Ctrl-click a slider to type an exact edge",right-left,bottom-top);
            if(ImGui::Button("Remove region")) grid.rectangles.erase(grid.rectangles.begin()+i); else ++i;
            ImGui::PopID();
        }
        unsigned index=0;
        for(int cell:grid.cells) {
            if(index++%4) ImGui::SameLine();
            ImGui::BeginGroup();
            const float u=float(cell%grid.columns)/grid.columns, v=float(cell/grid.columns)/grid.rows;
            const float w=float(grid.width)/grid.columns,h=float(grid.height)/grid.rows;
            const float scale=64.f/std::max(w,h);
            AtlasImage(texture,{w*scale,h*scale},{u,1-v},{u+1.f/grid.columns,1-v-1.f/grid.rows});
            ImGui::Text("R%d C%d",cell/grid.columns+1,cell%grid.columns+1);
            ImGui::EndGroup();
        }
    }
    ImGui::EndChild();
}
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
static bool PickSunPivot(ImTextureID texture, HudAdjustments::SunPivot& pivot, float angle) {
    constexpr float radius = HudAdjustments::SunPivot::Radius;
    const float side = std::min(300.f * ImGui::GetIO().FontGlobalScale, ImGui::GetContentRegionAvail().x);
    if (side < 1.f) return false;
    const ImVec2 pos = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##sun-pivot-canvas", {side, side});
    const ImVec2 center{pos.x + side / 2, pos.y + side / 2};
    // Even an extreme corner pivot keeps the farthest corner inside the canvas.
    const float scale = side / 38.f;
    const float c = std::cos(angle), s = std::sin(angle);
    const auto corner = [&](float x, float y) {
        x -= pivot.x;
        y -= pivot.y;
        return ImVec2{center.x + scale * (c*x - s*y), center.y + scale * (s*x + c*y)};
    };
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(pos, {pos.x + side, pos.y + side}, IM_COL32(40, 40, 40, 255));
    draw->AddImageQuad(texture, corner(-radius,-radius), corner(radius,-radius),
                       corner(radius,radius), corner(-radius,radius), {0,1}, {1,1}, {1,0}, {0,0});
    // Leave a small gap so the solar disc stays visible directly under the crosshair.
    for (int sign : {-1, 1}) {
        const auto color = IM_COL32(85, 230, 245, 255);
        draw->AddLine({center.x + sign*3, center.y}, {center.x + sign*12, center.y}, color);
        draw->AddLine({center.x, center.y + sign*3}, {center.x, center.y + sign*12}, color);
    }
    if (!ImGui::IsItemClicked()) return false;
    const ImVec2 mouse = ImGui::GetMousePos();
    const float dx = (mouse.x-center.x) / scale, dy = (mouse.y-center.y) / scale;
    const float x = pivot.x + c*dx + s*dy, y = pivot.y - s*dx + c*dy;
    if (std::abs(x) > radius || std::abs(y) > radius) return false;
    pivot = {std::round(x*100.f)/100.f, std::round(y*100.f)/100.f};
    return true;
}
#endif
struct Overlay::Impl {
    bool row_capture_pending = false;
    const Vulkan::Instance& instance;
    vk::RenderPass renderpass;
    ImGuiContext* context{};
    std::array<ImFont*, HDFont::TextScales.size()> keyboard_fonts{};
    N64Clock::Art clock_art;
    ImFont native_keyboard, pack_keyboard;
    int pack_keyboard_rect = -1;
    NameKeyboard::FontSheetsPtr uploaded_pack;
    ImFont* pack_fallback = nullptr;
    int native_keyboard_rect = -1;
    std::shared_ptr<const HDFont::NativeFont> uploaded_keyboard;
    ImFont* measured_keyboard_font=nullptr;
    unsigned measured_keyboard_language=0;
    Settings settings;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    std::optional<PlayerDefaultsDraft> defaults;
    unsigned preview_item{};
    bool repeat_preview{};
#endif
    ImGuiStyle base_style;
    bool resize_settings_window=false;
    float pending_settings_scale=1;
    bool editing_settings_size=false;
    Notebook::Settings notebook;
    Timing timing;
    QString directory;
    QString status;
#ifndef __ANDROID__
    std::shared_ptr<HudPreset::Dialog> hud_dialog;
    QString hud_preset_status;
    std::future<QString> clock_import;
#endif
    QString clock_status;
    QString active_profile;
    Profiles::Profile draft, last_preview;
    char group_name[64] = "";
    char notebook_source[512] = "";
    char notebook_output[512] = "";
    char fade_source[512] = "";
    int group_folder = 0;
    int atlas_index = -1;
    bool atlas_editor_open = false;
    std::optional<SongList::Options> song_draft;
    int song_profile=0;
    float atlas_zoom = 2.f;
    bool quit_black_drawn=false;
    int reticle_rect=-1;
    bool reticle_uploaded=false;
    AimReticle::Fade reticle_fade;
    int cursor_rect=-1;
    bool cursor_uploaded=false;
    double previous = Now();
    double startup_hint_start = -1;
    bool startup_hint_shown = false;
    bool backend_ready{};
    std::mutex* submit_mutex{};
    vk::Sampler nearest_sampler{};
    VkDescriptorSet nearest_font_set{};
    QString ClockDirectory() const {
        return directory + QString::fromLatin1(N64Clock::TextureFolder);
    }
    void LoadClock() {
        clock_art.Load(*ImGui::GetIO().Fonts, ClockDirectory());
    }
    bool UploadFonts() {
        // Rebuilding waits for prior draws and replaces the atlas image view.
        if(!ImGui_ImplVulkan_CreateFontsTexture())return false;
        if(nearest_font_set)ImGui_ImplVulkan_RemoveTexture(nearest_font_set);
        nearest_font_set=ImGui_ImplVulkan_AddTexture(nearest_sampler,ImGui_ImplVulkan_GetFontImageView(),
                                                     VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        return true;
    }
    std::vector<VkDescriptorSet> thumbnail_sets;
    std::vector<std::shared_ptr<Textures::Thumbnail>> thumbnails;
    std::shared_ptr<Textures::Thumbnail> atlas_detail;
    VkDescriptorSet atlas_detail_set{};
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    unsigned sun_request_id = 0;
    bool sun_picker_open = false, spin_sun = false;
    float sun_angle = 0.f;
    std::shared_ptr<Textures::Thumbnail> sun_art;
    VkDescriptorSet sun_set{};
    bool EditSun(HudAdjustments::SunPivot& pivot, float rpm) {
        if (ImGui::Button("Refresh artwork") || !sun_picker_open) {
            Textures::sun_request.store(++sun_request_id);
            if (inspection_paused.load()) step_requested.store(true);
        }
        sun_picker_open = true;
        const auto art = std::atomic_load(&Textures::sun_crop);
        if (art && art->key == sun_request_id && sun_art != art) {
            if (sun_set) {
                std::unique_lock<std::mutex> lock;
                if (submit_mutex) lock = std::unique_lock<std::mutex>(*submit_mutex);
                instance.GetDevice().waitIdle();
                ImGui_ImplVulkan_RemoveTexture(sun_set);
            }
            sun_art = art;
            sun_set = ImGui_ImplVulkan_AddTexture(nearest_sampler, art->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        constexpr float tau = 6.283185307f;
        constexpr std::array labels{"0°","90°","180°","270°"};
        for (unsigned i=0; i<labels.size(); ++i) {
            if (i) ImGui::SameLine();
            if (ImGui::RadioButton(labels[i], !spin_sun && sun_angle == i*tau/4)) {
                sun_angle = i*tau/4;
                spin_sun = false;
                if (inspection_paused.load()) step_requested.store(true);
            }
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("Spin", spin_sun)) spin_sun = true;
        if (spin_sun) {
            const float rate = SubmenuHeader::editor_clock_rate.load(std::memory_order_relaxed);
            sun_angle = std::fmod(sun_angle + ImGui::GetIO().DeltaTime*rpm*tau*rate/60.f, tau);
        }
        SubmenuHeader::editor_sun_angle.store(sun_angle);
        if (!sun_set || sun_art->key != sun_request_id) {
            ImGui::TextWrapped("Waiting for the gameplay HUD texture. Open the picker while the clock is visible.");
            return false;
        }
        ImGui::TextWrapped("Click the center of the sun's disc. Switch between 0° and 180° to check for movement against the crosshair.");
        return PickSunPivot((ImTextureID)sun_set, pivot, sun_angle);
    }
#endif
    QString camera_capture_path;
    QString link_pose_path;
    QString effect_capture_path;
    QString camera_writer_path;
    QString camera_capture_label;
    char camera_label[96] = "standing still";
    bool startup_trace = qEnvironmentVariableIsSet("MM3D_TRACE_INTRO");
    explicit Impl(const Vulkan::Instance& instance_) : instance(instance_) {}
    ~Impl() {
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        Textures::sun_request.store(0);
        SubmenuHeader::editor_sun_angle.store(-1.f);
        std::atomic_store(&Textures::sun_crop, std::shared_ptr<Textures::Thumbnail>{});
#endif
        Notebook::detail_preview.store(false);
        Notebook::transparent_copy.store(false);
        NotebookInspector::enabled.store(false);
        if (context) {
            ImGui::SetCurrentContext(context);
            if (backend_ready) {
                if(nearest_font_set)ImGui_ImplVulkan_RemoveTexture(nearest_font_set);
                for (auto set : thumbnail_sets) ImGui_ImplVulkan_RemoveTexture(set);
                if(atlas_detail_set) ImGui_ImplVulkan_RemoveTexture(atlas_detail_set);
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
                if(sun_set) ImGui_ImplVulkan_RemoveTexture(sun_set);
#endif
                ImGui_ImplVulkan_Shutdown();
            }
            ImGui::DestroyContext(context);
        }
        instance.GetDevice().destroySampler(nearest_sampler);
        Textures::Clear(); thumbnails.clear();
        instance.GetDevice().destroyRenderPass(renderpass);
    }
};
Overlay::Overlay(const Vulkan::Instance& instance, vk::Format format, unsigned image_count,
                 std::mutex* submit_mutex)
    : impl(std::make_unique<Impl>(instance)) {
    // Exactly one primary window owns this context/backend. Secondary windows never instantiate it.
    auto& state = *impl;
    state.submit_mutex = submit_mutex;
    const vk::AttachmentDescription attachment{{}, format, vk::SampleCountFlagBits::e1,
        vk::AttachmentLoadOp::eLoad, vk::AttachmentStoreOp::eStore,
        vk::AttachmentLoadOp::eDontCare, vk::AttachmentStoreOp::eDontCare,
        vk::ImageLayout::eTransferSrcOptimal, vk::ImageLayout::eTransferSrcOptimal};
    const vk::AttachmentReference reference{0, vk::ImageLayout::eGeneral};
    const vk::SubpassDescription subpass{{}, vk::PipelineBindPoint::eGraphics, 0, nullptr,
        1, &reference};
    const std::array dependencies{
        vk::SubpassDependency{VK_SUBPASS_EXTERNAL, 0,
            vk::PipelineStageFlagBits::eColorAttachmentOutput,
            vk::PipelineStageFlagBits::eColorAttachmentOutput,
            vk::AccessFlagBits::eColorAttachmentWrite,
            vk::AccessFlagBits::eColorAttachmentRead | vk::AccessFlagBits::eColorAttachmentWrite},
        vk::SubpassDependency{0, VK_SUBPASS_EXTERNAL,
            vk::PipelineStageFlagBits::eColorAttachmentOutput, vk::PipelineStageFlagBits::eTransfer,
            vk::AccessFlagBits::eColorAttachmentWrite, vk::AccessFlagBits::eTransferRead}};
    state.renderpass = instance.GetDevice().createRenderPass({.attachmentCount = 1, .pAttachments = &attachment,
        .subpassCount = 1, .pSubpasses = &subpass,
        .dependencyCount = static_cast<unsigned>(dependencies.size()), .pDependencies = dependencies.data()});
    state.context = ImGui::CreateContext();
    ImGui::SetCurrentContext(state.context);
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().LogFilename = nullptr;
    ImGui::GetIO().Fonts->AddFontDefault();
    const auto font_data=HDFont::RocknRollData();
    ImFontConfig font_config;
    font_config.FontDataOwnedByAtlas=false;
    static constexpr ImWchar keyboard_ranges[]{0x20,0xff,0x152,0x153,0x20ac,0x20ac,0};
    // Small OFL subset for the startup hint, kana keys and keyboard modifiers.
    static const auto jp_prompts = [] {
        QFile f(":/mm3d/japanese-prompts.ttf");
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray{};
    }();
    static constexpr ImWchar jp_ranges[]{0x3000,0x9fff,0};
    state.native_keyboard_rect = ImGui::GetIO().Fonts->AddCustomRectRegular(
        HDFont::NativeFont::Width, HDFont::NativeFont::Height);
    state.pack_keyboard_rect = ImGui::GetIO().Fonts->AddCustomRectRegular(
        NameKeyboard::PackColumns * NameKeyboard::PackCellWidth,
        NameKeyboard::PackRows * NameKeyboard::PackCellHeight);
    for (unsigned i = 0; i < state.keyboard_fonts.size(); ++i) {
        font_config.RasterizerDensity = HDFont::TextScales[i] / HDFont::Scale;
        state.keyboard_fonts[i] = ImGui::GetIO().Fonts->AddFontFromMemoryTTF(
            const_cast<std::uint8_t*>(font_data.data()),int(font_data.size()),64.f,&font_config,keyboard_ranges);
        if (FanText::Japanese() && !jp_prompts.isEmpty()) {
            auto merge = font_config;
            merge.MergeMode = true;
            ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<char*>(jp_prompts.constData()),
                int(jp_prompts.size()),64.f,&merge,jp_ranges);
        }
    }
    state.reticle_rect=ImGui::GetIO().Fonts->AddCustomRectRegular(AimReticle::Size,AimReticle::Size);
    state.cursor_rect=ImGui::GetIO().Fonts->AddCustomRectRegular(ItemCursorArt::Width,ItemCursorArt::Height);
    ImGui::StyleColorsDark();
    state.base_style=ImGui::GetStyle();
    const auto loader = [](const char* name, void* data) -> PFN_vkVoidFunction {
        return VULKAN_HPP_DEFAULT_DISPATCHER.vkGetInstanceProcAddr(
            static_cast<const Vulkan::Instance*>(data)->GetInstance(), name);
    };
    if (!ImGui_ImplVulkan_LoadFunctions(Vulkan::TargetVulkanApiVersion, loader,
                                       const_cast<Vulkan::Instance*>(&instance))) {
        throw std::runtime_error("MM3D ImGui Vulkan function loading failed");
    }
    ImGui_ImplVulkan_InitInfo info{};
    info.ApiVersion = Vulkan::TargetVulkanApiVersion;
    info.Instance = instance.GetInstance();
    info.PhysicalDevice = instance.GetPhysicalDevice();
    info.Device = instance.GetDevice();
    info.QueueFamily = instance.GetGraphicsQueueFamilyIndex();
    info.Queue = instance.GetGraphicsQueue();
    info.RenderPass = state.renderpass;
    info.MinImageCount = 2;
    info.ImageCount = std::max(2u, image_count);
    info.DescriptorPoolSize = Textures::Limit + 8;
    info.CheckVkResultFn = CheckResult;
    if (!ImGui_ImplVulkan_Init(&info)) throw std::runtime_error("MM3D ImGui initialization failed");
    state.backend_ready = true;
    state.nearest_sampler = instance.GetDevice().createSampler({
        .magFilter = vk::Filter::eNearest, .minFilter = vk::Filter::eNearest,
        .addressModeU = vk::SamplerAddressMode::eClampToEdge,
        .addressModeV = vk::SamplerAddressMode::eClampToEdge,
        .addressModeW = vk::SamplerAddressMode::eClampToEdge});
#ifdef ANDROID
    // FileUtil's Android paths are virtual; QFile/QDir need the physical path.
    state.directory = QString::fromStdString(AndroidUtils::TranslateFilePath(
        FileUtil::GetUserPath(FileUtil::UserPath::ConfigDir) + "mm3d-local/"));
#else
    state.directory = QString::fromStdString(FileUtil::GetUserPath(FileUtil::UserPath::ConfigDir)) + "mm3d-local/";
#endif
    state.LoadClock();
    if(!state.UploadFonts())state.clock_art.Invalidate();
    if(state.settings.Load(state.directory + "presentation.json")) {
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        const auto backup=SettingsBackupPath(state.directory,"startup");
        if(backup.isEmpty()||!QFile::copy(state.directory+"presentation.json",backup))
            state.status="Automatic settings backup FAILED";
#endif
    }
    HudAdjustments::minimap_visibility_request.store(-1);
    PhotoCapture::layout.store(0);
    ApplyPresentationSettings(state.settings);
    const auto inventory_restore=InventoryMenu::RestoreLegacy();
    if(!inventory_restore.isEmpty()) state.status=inventory_restore;
    Notebook::Load(state.notebook, (state.directory + "notebook.json").toStdString());
#ifdef ENABLE_MM3D_GAME_FOLDER
    state.notebook.output_archive.clear();
#endif
    if(!state.settings.banners_migrated){
        const auto restored=Notebook::RemoveTelopOverride();
        if(restored.ok){
            const auto& old=state.notebook;auto& p=state.settings.banners.parts[0];
            p.height=old.telop_scale;p.y=old.telop_y;p.text_scale=old.telop_text_scale;
            p.text_x=old.telop_x*(1+old.telop_text_scale-old.telop_scale);
            p.text_y=old.telop_text_y+66*(old.telop_text_scale-old.telop_scale);
            p.brightness=old.telop_brightness;state.settings.banners.parts[1].brightness=p.brightness;
            state.settings.banners_migrated=true;Banners::Apply(state.settings.banners);
            if(!state.settings.Save(state.directory+"presentation.json"))state.status="Banner migration save FAILED";
        }else state.status=QString::fromStdString(restored.message);
    }
    if(state.notebook.fade_source.empty()) state.notebook.fade_source=Notebook::DefaultFadeArchive();
    std::snprintf(state.fade_source,sizeof(state.fade_source),"%s",state.notebook.fade_source.c_str());
    if (state.notebook.source_archive.empty())
        state.notebook.source_archive = Notebook::DefaultSourceArchive();
    std::snprintf(state.notebook_source, sizeof(state.notebook_source), "%s",
                  state.notebook.source_archive.c_str());
    std::snprintf(state.notebook_output, sizeof(state.notebook_output), "%s",
                  state.notebook.output_archive.c_str());
#ifndef ENABLE_MM3D_GAME_FOLDER
    // Desktop releases use native layouts. Old editor draw profiles can override them.
    Profiles::Load(state.directory.toStdString());
#endif
    host_present_attempts.store(0);
    output_fps.store(0, std::memory_order_relaxed);
    overlay_visible.store(false);
    presentation_available.store(true);
    if (state.startup_trace) Trace::Start();
}
Overlay::~Overlay() {
    AimReticle::visible_frame.store(AimReticle::Hidden);
    N64Clock::enabled=false;
    N64Clock::Publish({});
    {std::scoped_lock lock(SongList::layout_mutex);SongList::preview.reset();}
    PauseQuit::prompt.Reset();
    NameKeyboard::ready=false;
    NameKeyboard::Reset();
    Fog::disabled.store(false);
    WidescreenProbe::Stop();
    Widescreen::enabled.store(false);
    Widescreen::supported_layout.store(false);
    draw_probe.selection.store(-1);
    Trace::Stop();
    CameraCapture::Stop();
    CameraWriter::Stop();
    CameraLive::enabled.store(false);
    CameraMidpoint::enabled.store(false);
    CameraMidpoint::present_60.store(false);
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    HoldUpPreview::Stop();
    HoldUpPreview::phase = HoldUpPreview::Phase::Idle;
#endif
    LinkPoseCapture::active=false;
    LinkPoseCapture::interpolate=false;LinkPoseCapture::interpolate_actors=false;++LinkPoseCapture::interpolation_generation;
    CameraLive::Stop();
    presentation_available.store(false);
    overlay_visible.store(false);
    impl.reset();
    std::scoped_lock lock{input_mutex};
    input.clear();
    text_input.clear(); key_input.clear(); text_input_active.store(false);
}
void Overlay::Draw(vk::CommandBuffer command, vk::Framebuffer framebuffer,
                   unsigned width, unsigned height, const Common::Rectangle<u32>& top,
                   const NameKeyboard::View& keyboard) {
    auto& state = *impl;
    if(const int hidden=HudAdjustments::minimap_visibility_request.exchange(-1);hidden>=0) {
        state.settings.player_hud.hide_minimap=hidden!=0;
        state.status=state.settings.Save(state.directory+"presentation.json")?"Minimap visibility saved":"Minimap visibility save FAILED";
    }
#ifndef __ANDROID__
    if (state.hud_dialog && state.hud_dialog->ready.load()) {
        const auto dialog = std::move(state.hud_dialog);
        if (!dialog->path.isEmpty()) {
            using Action = HudPreset::Action;
            if (dialog->action == Action::ImportClockFile || dialog->action == Action::ImportClockFolder) {
                state.clock_status = "Importing clock textures...";
                state.clock_import = std::async(std::launch::async, N64Clock::Import,
                                                dialog->path, state.ClockDirectory());
            } else if (dialog->action == HudPreset::Action::ImportHud) {
                const auto error = HudPreset::Import(state.settings, dialog->path,
                                                     state.directory + "presentation.json");
                if (error.isEmpty()) {
                    ApplyHudLayout(state.settings);
                    ApplyHDText(state.settings);
                    ApplyMinimapParchment(state.settings.minimap_parchment);
                    Minimap::opacity.store(state.settings.minimap_opacity);
                    if (inspection_paused.load()) step_requested.store(true);
                    state.hud_preset_status = "HUD settings imported and saved.";
                } else {
                    state.hud_preset_status = "Import failed. " + error;
                }
            } else if (QFileInfo(dialog->path) == QFileInfo(state.directory + "presentation.json")) {
                state.hud_preset_status = "Choose a different file to avoid replacing your player profile.";
            } else {
                const auto error = HudPreset::Export(state.settings, dialog->path);
                state.hud_preset_status = error.isEmpty() ? "HUD settings exported." : "Export failed. " + error;
            }
        }
    }
#endif
    ImGui::SetCurrentContext(state.context);
    auto& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
    const double now = Now();
    io.DeltaTime = static_cast<float>(std::clamp(now - state.previous, .00001, .25));
    state.previous = now;
    Settings* target = &state.settings;
    QJsonObject* frontend_defaults = nullptr;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    const auto view = overlay_view.load();
    const bool player_menu = view != OverlayView::Editor;
    const bool authoring = overlay_visible.load() && view == OverlayView::Defaults;
    if (authoring) {
        if (!state.defaults) state.defaults.emplace().Load();
        target = &state.defaults->presentation;
        frontend_defaults = &state.defaults->frontend;
    }
#else
    constexpr bool player_menu = true;
    constexpr bool authoring = false;
#endif
    auto& menu = *target;
    io.FontGlobalScale = menu.scale;
    // Always scale from the original style so repeated adjustments do not drift.
    ImGui::GetStyle()=state.base_style;
    ImGui::GetStyle().ScaleAllSizes(menu.scale);
    {
        std::scoped_lock lock{input_mutex};
        for (const auto& event : input) {
            io.AddMousePosEvent(event.x, event.y);
            if (event.button >= 0) io.AddMouseButtonEvent(event.button, event.down);
        }
        input.clear();
        editor_size={}; // Republished only if the editor is drawn this frame.
        io.AddMouseWheelEvent(wheel_x, wheel_y);
        wheel_x = wheel_y = 0;
        for (const auto& [key, down] : key_input) io.AddKeyEvent(ImGuiKey(key), down);
        key_input.clear();
        for (const auto& text : text_input) io.AddInputCharactersUTF8(text.c_str());
        text_input.clear();
    }
    if (!overlay_visible.load()) {
        io.AddMouseButtonEvent(0, false);
        io.ClearInputKeys();
    }
    auto* reticle=io.Fonts->GetCustomRectByIndex(state.reticle_rect);
    const bool add_reticle=!state.reticle_uploaded && AimReticle::ready.load();
    auto* cursor=io.Fonts->GetCustomRectByIndex(state.cursor_rect);
    const auto quit_prompt=PauseQuit::prompt.Snapshot();
    const bool add_cursor=keyboard.fade>0 && !state.cursor_uploaded && ItemCursorArt::available.load();
    const bool hd_keyboard = state.settings.hd_font && (state.settings.hd_text_types & HDFont::Keyboard);
    const auto pack = NameKeyboard::KeyboardTextures(::Settings::values.custom_textures.GetValue(),
                                                     hd_keyboard, state.settings.hd_custom_overrides);
    const auto native = (!hd_keyboard || pack) ? std::atomic_load(&HDFont::keyboard_source) : nullptr;
    const bool add_native = native && native != state.uploaded_keyboard;
    auto* fallback = hd_keyboard ? state.keyboard_fonts[HDFont::ScaleIndex(state.settings.hd_text_scale)]
                     : !FanText::Japanese() && native ? &state.native_keyboard
                                                     : state.keyboard_fonts.front();
    const bool add_pack = pack && native && fallback &&
                          (add_native || pack != state.uploaded_pack || fallback != state.pack_fallback);
    bool add_clock = false;
#ifndef __ANDROID__
    if (state.clock_import.valid() &&
        state.clock_import.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
        state.clock_status = state.clock_import.get();
        if (state.clock_status.isEmpty()) {
            state.LoadClock();
            add_clock = state.clock_art.ready;
            if (!add_clock)
                state.clock_status = "Clock saved. Restart the game to load the textures.";
        }
    }
#endif
    if (add_reticle || add_cursor || add_native || add_pack || add_clock) {
        unsigned char* atlas;
        int atlas_width,atlas_height;
        io.Fonts->GetTexDataAsRGBA32(&atlas,&atlas_width,&atlas_height);
        if (add_native) {
            NameKeyboard::FillNativeFont(state.native_keyboard, *io.Fonts, *io.Fonts->GetCustomRectByIndex(state.native_keyboard_rect),
                               atlas, *native);
            state.measured_keyboard_font = nullptr;
        }
        if (add_pack) {
            NameKeyboard::FillPackFont(state.pack_keyboard, *io.Fonts,
                *io.Fonts->GetCustomRectByIndex(state.pack_keyboard_rect), atlas, *native, *pack, *fallback);
            state.measured_keyboard_font = nullptr;
        }
        if (add_reticle) {
            for (unsigned y=0; y<AimReticle::Size; ++y) {
                auto* row=atlas+4*((reticle->Y+y)*atlas_width+reticle->X);
                for (unsigned x=0; x<AimReticle::Size; ++x) {
                    row[4*x]=row[4*x+1]=row[4*x+2]=255;
                    row[4*x+3]=AimReticle::alpha[y*AimReticle::Size+x];
                }
            }
        }
        if (add_cursor) for(unsigned y=0;y<ItemCursorArt::Height;++y)
            std::copy_n(ItemCursorArt::rgba.data()+4*y*ItemCursorArt::Width,4*ItemCursorArt::Width,
                        atlas+4*((cursor->Y+y)*atlas_width+cursor->X));
        std::unique_lock<std::mutex> queue_lock;
        if(state.submit_mutex) queue_lock=std::unique_lock(*state.submit_mutex);
        if(state.UploadFonts()) {
            if (add_native) {
                state.uploaded_keyboard = native;
                state.uploaded_pack.reset();
            }
            if (add_pack) {
                state.uploaded_pack = pack;
                state.pack_fallback = fallback;
            }
            state.cursor_uploaded|=add_cursor;
            state.reticle_uploaded|=add_reticle;
            if (add_clock) {
                state.clock_status = "Clock textures imported.";
                state.settings.player_hud.use_n64_clock = true;
                if (!state.settings.Save(state.directory + "presentation.json"))
                    state.clock_status = "Clock imported, but the setting could not be saved.";
            }
        } else if (add_clock) {
            state.clock_art.Invalidate();
            state.clock_status = "Clock saved. Restart the game to load the textures.";
        }
    }
    ImGui_ImplVulkan_NewFrame();
    ImGui::NewFrame();
    bool editing_songs=false;
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    bool editing_sun = false;
#endif
    auto* keyboard_font = fallback;
    if (native != state.uploaded_keyboard && fallback == &state.native_keyboard)
        keyboard_font = state.keyboard_fonts.front();
    if (pack && native && native == state.uploaded_keyboard &&
        pack == state.uploaded_pack && fallback == state.pack_fallback)
        keyboard_font = &state.pack_keyboard;
    const auto keyboard_language=PlayerSettings::boot_text_language.load();
    if(keyboard_font && (keyboard_font!=state.measured_keyboard_font || keyboard_language!=state.measured_keyboard_language)) {
        NameKeyboard::SetModifierLayout(NameKeyboard::MeasureModifiers(*keyboard_font,keyboard_language));
        state.measured_keyboard_font=keyboard_font;
        state.measured_keyboard_language=keyboard_language;
    }
    NameKeyboard::ready=keyboard_font && top.GetWidth() && top.GetHeight() &&
                        state.settings.file_select.enabled;
    const auto sight_frame=AimReticle::visible_frame.load();
    const bool show_sight=ThirdPersonAim::enabled.load() && sight_frame!=AimReticle::Hidden &&
        guest_frames.load()-sight_frame<=1 && top.GetWidth() && top.GetHeight() &&
        NativeMenuRate::scene.load()==NativeMenuRate::Scene::Other;
    const auto sight_alpha=state.reticle_fade.Update(show_sight,io.DeltaTime);
    if (sight_alpha && top.GetWidth() && top.GetHeight()) {
        const float cx=(top.left+top.right)*.5f, cy=(top.top+top.bottom)*.5f;
        const float radius=top.GetHeight()*(6.f/240.f);
        // Hookshot red is pure sRGB red (appears as #EA3323 in Display P3).
        const ImU32 tint=IM_COL32(255,0,0,sight_alpha);
        auto* draw=ImGui::GetBackgroundDrawList();
        if (state.reticle_uploaded) {
            ImVec2 uv0,uv1;
            io.Fonts->CalcCustomRectUV(reticle,&uv0,&uv1);
            // Only the outer quarters rock about the sight center. The
            // dot and ring keep their original screen position and UVs.
            const auto arcs=AimReticle::brackets.load();
            const float c=std::cos(arcs.angle), s=std::sin(arcs.angle);
            const auto tex=[&](float u) { return uv0.x+(uv1.x-uv0.x)*u; };
            const auto arc=[&](float left, float right, float shift) {
                const auto corner=[&](float u, float y) {
                    const float x=2.f*u-1.f+shift;
                    return ImVec2{cx+radius*(c*x-s*y),cy+radius*(s*x+c*y)};
                };
                draw->AddImageQuad(io.Fonts->TexID,corner(left,-1),corner(right,-1),
                                   corner(right,1),corner(left,1),
                                   {tex(left),uv0.y},{tex(right),uv0.y},
                                   {tex(right),uv1.y},{tex(left),uv1.y},tint);
            };
            arc(0.f,.25f,-arcs.offset);
            arc(.75f,1.f,arcs.offset);
            draw->AddImage(io.Fonts->TexID,{cx-radius*.5f,cy-radius},{cx+radius*.5f,cy+radius},
                           {tex(.25f),uv0.y},{tex(.75f),uv1.y},tint);
        } else {
            // Starting in Deku or Zora form can precede the first human archive load.
            draw->AddCircleFilled({cx,cy},radius*.16f,tint);
            draw->AddCircle({cx,cy},radius*.35f,tint,0,radius*.1f);
            const auto arcs=AimReticle::brackets.load();
            for (float side : {0.f, 3.14159265f}) {
                const float angle=side+arcs.angle;
                const float shift=radius*arcs.offset;
                draw->PathArcTo({cx+shift*std::cos(angle),cy+shift*std::sin(angle)},
                                radius*.9f,angle-.65f,angle+.65f);
                draw->PathStroke(tint,0,radius*.1f);
            }
        }
    }
    const auto* clock_tiles = state.clock_art.ready ? &state.clock_art.tiles : nullptr;
    const bool draw_clock=clock_tiles && N64Clock::enabled.load() && top.GetWidth() && top.GetHeight();
    if(draw_clock || (NameKeyboard::ready && keyboard.fade>0)) {
        const auto filtering=HudSampling::active.load(std::memory_order_relaxed);
        const bool nearest=filtering==HudSampling::Mode::Nearest || (filtering==HudSampling::Mode::GameDefault &&
            ::Settings::values.texture_sampling.GetValue()==::Settings::TextureSampling::NearestNeighbor);
        const ImTextureID font_texture=nearest && state.nearest_font_set ?
            (ImTextureID)state.nearest_font_set : io.Fonts->TexID;
        if(draw_clock && NativeMenuRate::scene.load()==NativeMenuRate::Scene::Other)
            N64Clock::Art::Draw(*clock_tiles,N64Clock::Snapshot(),top,font_texture);
        if(NameKeyboard::ready && keyboard.fade>0)
            NameKeyboard::Draw(keyboard,state.settings.file_select.keyboard,
                               state.settings.file_select.keyboard_caret_color,
                               state.settings.file_select.keyboard_line_color,top,*keyboard_font,
                               font_texture,state.cursor_uploaded?cursor:nullptr);
    }
#ifndef __ANDROID__
    if(PlayerSettings::startup_hint_requested.exchange(false) && !state.startup_hint_shown) {
        state.startup_hint_shown=true;
        if(state.settings.show_startup_settings_hint)state.startup_hint_start=now;
    }
    if(!state.settings.show_startup_settings_hint)state.startup_hint_start=-1;
    if(state.startup_hint_start>=0) {
        // Hold for two seconds, then fade smoothly over two more seconds.
        const float fade=std::clamp(float((now-state.startup_hint_start-2.0)/2.0),0.f,1.f);
        const float alpha=1.f-fade*fade*(3.f-2.f*fade);
        if(alpha>0) {
            constexpr PromptText::Entry hint{
                "Press F1 to access settings", "Appuyez sur F1 pour ouvrir les paramètres",
                "Pulsa F1 para abrir los ajustes", "Drücke F1, um die Einstellungen zu öffnen",
                "Premi F1 per aprire le impostazioni", {"F1で設定を開く"}};
            auto* hint_font = FanText::Japanese() ? keyboard_font : ImGui::GetFont();
            const char* label=PromptText::Translate(PlayerSettings::boot_text_language.load(),hint).data();
            const float scale=std::clamp(float(height)/720.f,.8f,3.f);
            const float font_size=18.f*scale,margin=16.f*scale,padding=8.f*scale;
            const auto size=hint_font->CalcTextSizeA(font_size,FLT_MAX,0,label);
            const ImVec2 pos{margin+padding,float(height)-margin-padding-size.y};
            auto* draw=ImGui::GetForegroundDrawList();
            draw->AddRectFilled({pos.x-padding,pos.y-padding},
                {pos.x+size.x+padding,pos.y+size.y+padding},IM_COL32(0,0,0,int(145*alpha)),5.f*scale);
            draw->AddText(hint_font,font_size,pos,IM_COL32(255,255,255,int(255*alpha)),label);
        } else state.startup_hint_start=-1;
    }
#endif
    if(player_menu&&menu.show_performance) {
        ImGui::SetNextWindowPos({8,8});
        ImGui::SetNextWindowBgAlpha(.6f);
        ImGui::Begin("Performance",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoInputs);
        ImGui::Text("%.1f FPS",state.timing.rendered_fps);ImGui::End();
    }
    #if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    if (state.settings.indicator&&!player_menu) {
        const auto label = std::string("MM3D DEV | #") +
            std::to_string(state.timing.host_frames + 1) + " | F1";
        const auto text_size = ImGui::CalcTextSize(label.c_str());
        ImGui::SetNextWindowPos({
            std::min(width * state.settings.x, std::max(0.f, width - text_size.x - 20.f)),
            std::min(height * state.settings.y, std::max(0.f, height - text_size.y - 20.f))});
        ImGui::SetNextWindowBgAlpha(state.settings.opacity);
        ImGui::Begin("MM3D developer indicator", nullptr, ImGuiWindowFlags_NoDecoration |
            ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs);
        ImGui::TextUnformatted(label.c_str());
        ImGui::End();
    }
    #endif
    if (overlay_visible.load()) {
        const auto installed_header=SubmenuHeader::InstalledPose();
        const auto reference=menu.LayoutOrigin(&installed_header);
        const auto& origin=*reference;
        const float ui_scale=menu.scale;
        const ImVec2 size{std::min(850.f*ui_scale,float(width)),std::min(680.f*ui_scale,float(height))};
        const auto sizing=state.resize_settings_window?ImGuiCond_Always:ImGuiCond_FirstUseEver;
        ImGui::SetNextWindowPos({std::min(20.f,std::max(0.f,float(width)-size.x)),
            std::min(80.f,std::max(0.f,float(height)-size.y))},sizing);
        ImGui::SetNextWindowSize(size,sizing);
        ImGui::SetNextWindowSizeConstraints({std::min(300.f*ui_scale,float(width)),
            std::min(200.f*ui_scale,float(height))},{float(width),float(height)});
        state.resize_settings_window=false;
#if defined(__ANDROID__)
        ImGui::Begin("Dekui settings");
#elif defined(ENABLE_MM3D_GAME_FOLDER)
        ImGui::Begin("Dekui settings (F1)");
#else
        ImGui::Begin(authoring ? "Dekui settings (F1)###Player defaults (F3)" : player_menu?"Dekui settings (F2)":"MM3D editor (F1)");
#endif
        {
            std::scoped_lock lock{input_mutex};
            panel_position = ImGui::GetWindowPos();
            panel_size = ImGui::GetWindowSize();
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (!authoring || state.defaults->ready)
#endif
        {
        QString draft_status;
        auto& menu_status = authoring ? draft_status : state.status;
        const auto edit_profile = [&] {
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
            if (authoring) state.defaults->ShowProfileActionHint();
#endif
            return !authoring;
        };
        const auto save_settings = [&] {
            return authoring || menu.Save(state.directory + "presentation.json");
        };
        const auto frontend_checkbox = [&](const char* label, const char* key,
                                           const std::atomic<int>& live, std::atomic<int>& request) {
            bool value = authoring ? frontend_defaults->value(key).toBool() : live.load() != 0;
            if (ImGui::Checkbox(label, &value)) {
                if (authoring) frontend_defaults->insert(key, value);
                else request.store(value);
            }
        };
        [[maybe_unused]] const auto settings_size_control=[&]() {
            if(!state.editing_settings_size)state.pending_settings_scale=menu.scale;
            RelativeValue("Settings size",state.pending_settings_scale,origin.scale,LayoutUnit::Scale,.5f,2.f);
            // Apply on release so the widget stays in place throughout the drag.
            state.editing_settings_size=ImGui::IsItemActive();
            bool apply=ImGui::IsItemDeactivatedAfterEdit();
            if(ImGui::IsItemHovered())ImGui::SetTooltip("Zero restores your original editor size. Release to apply.");
            ImGui::SameLine();
            if(ImGui::Button("Reset size")){state.pending_settings_scale=origin.scale;apply=true;}
            if(apply) {
                menu.scale=state.pending_settings_scale;
                state.resize_settings_window=true;
                menu_status=save_settings()?
                    "Settings size saved":"Settings size save FAILED";
            }
        };
        constexpr std::array<const char*,4> shoulder{"L","R","ZL","ZR"};
        const auto zl=shoulder[menu.swap_shoulders?0:2];
        const auto zr=shoulder[menu.swap_shoulders?1:3];
        const std::string minimap_help = menu.stick_click_controls ?
            "Click the left stick during gameplay to hide or show the minimap." :
            std::string("Hold ") + zr + " and press " +
                (menu.swap_start_select?"START":"SELECT") + " during gameplay to hide or show the minimap.";
        const auto restart_help=[&](const char* text) {
            hover_help(text, true);
        };
        const auto help_text=[&](const char* text) {
            if(!player_menu){ImGui::TextWrapped("%s",text);return;}
            hover_help(text);
        };
        const auto startup_hint_control=[&]() {
#ifndef __ANDROID__
            if(ImGui::Checkbox("Show F1 settings hint",&menu.show_startup_settings_hint))
                menu_status=save_settings()?"Settings hint saved":"Settings hint save FAILED";
#endif
        };
        const auto audio_accuracy_controls=[&]() {
            int audio_mode=menu.hle_audio_accuracy==2?1:0;
            if(ImGui::Combo("Audio mode",&audio_mode,"Balanced\0Accurate HLE\0")) {
                menu.hle_audio_accuracy=audio_mode+1;
                if (!authoring) AudioCore::HLE::accuracy_mode.store(static_cast<AudioCore::HLE::AccuracyMode>(menu.hle_audio_accuracy));
                menu_status=save_settings()?"Audio settings saved":"Audio settings save FAILED";
            }
            hover_help("Balanced keeps the usual audio processing, with accurate decoding and resampling for rupee pickup, counter and falling tones. Effects reusing those samples also receive the correction. Accurate HLE applies accurate decoding and resampling to all audio. Changes apply as each sound starts its next buffer.");
        };
        const auto mute_music_control=[&]() {
            if(ImGui::Checkbox("Mute music",&menu.mute_music)) {
                if (!authoring) Music::muted.store(menu.mute_music);
                menu_status=save_settings()?"Audio settings saved":"Audio settings save FAILED";
            }
            help_text("Mutes background and battle music. Keeps sound effects, short jingles and playable songs. Applies immediately.");
        };
        const auto interpolation_control=[&]() {
            ImGui::TextUnformatted("Frame rate");
            int method = !menu.interpolation_60fps ? 0 :
                menu.interpolation_cpu_vertices ? 1 : 2;
            bool changed = ImGui::RadioButton("Original", &method, 0);
            hover_help("Gameplay runs at 30 FPS. Items, Masks and Gear use the selected input rate. Bomber's Notebook updates and reads input at the selected rate. Gear previews and the Map run at a minimum of 60 FPS. Map input follows that rate too.");
            changed |= ImGui::RadioButton("CPU interpolation", &method, 1);
            hover_help("Recommended interpolation option to avoid stutter");
            changed |= ImGui::RadioButton("GPU interpolation", &method, 2);
            hover_help("Better performance but worse stuttering, not recommended.");
            changed |= ImGui::Checkbox("Match Refresh Rate",&menu.match_refresh_rate);
            ImGui::BeginDisabled(menu.match_refresh_rate);
            changed |= ImGui::SliderInt("Target FPS",&menu.target_fps,30,120,"%d FPS",ImGuiSliderFlags_AlwaysClamp);
            ImGui::EndDisabled();
            if (changed) {
                menu.interpolation_60fps = method != 0;
                if (method != 0) menu.interpolation_cpu_vertices = method == 1;
                if (authoring) {
                    if (method != 0) {
                        frontend_defaults->insert("Renderer/use_vsync", true);
                        frontend_defaults->insert("Renderer/use_hw_shader", method == 2);
                    }
                } else {
                    InterpolationRate::match_display = menu.match_refresh_rate;
                    InterpolationRate::target = menu.target_fps;
                    ApplyFrameInterpolation(menu.interpolation_60fps, menu.interpolation_cpu_vertices);
                }
                menu_status = save_settings()
                    ? "Frame rate saved" : "Frame rate save FAILED";
            }
        };
        const auto frame_rate_status = [&]() {
            ImGui::TextWrapped("Game: %.1f FPS | Presentation: %.1f FPS | Display: %.1f Hz",
                               state.timing.guest_fps, state.timing.rendered_fps,
                               InterpolationRate::display_hz.load());
        };
        const auto font_control = [&]() {
            auto& settings = menu;
            bool updated = ImGui::Checkbox("Enable HD text", &settings.hd_font);
            ImGui::BeginDisabled(!settings.hd_font);
            int resolution = HDFont::ScaleIndex(settings.hd_text_scale);
            ImGui::SetNextItemWidth(ImGui::GetFontSize() * 6.0f);
            if (ImGui::Combo("HD text resolution", &resolution, "1×\0" "1.5×\0" "2×\0" "3×\0" "4×\0")) {
                settings.hd_text_scale = HDFont::TextScales[resolution];
                updated = true;
            }
            updated |= ImGui::Checkbox("Allow custom textures to override HD text", &settings.hd_custom_overrides);
            ImGui::SeparatorText("Apply HD text to");
            ImGui::Indent();
            if (player_menu) {
                // CheckboxFlags shows a mixed state for profiles with different legacy choices.
                const auto group = [&](const char* label, unsigned mask, bool* extra = nullptr) {
                    constexpr unsigned extra_bit = 1u << 31;
                    static_assert(!(HDFont::AllTypes & extra_bit));
                    unsigned flags = settings.hd_text_types;
                    if (extra && *extra) flags |= extra_bit;
                    if (!ImGui::CheckboxFlags(label, &flags, extra ? mask | extra_bit : mask)) return false;
                    settings.hd_text_types = flags & ~extra_bit;
                    if (extra) *extra = (flags & extra_bit) != 0;
                    return true;
                };
                updated |= group("Standard game text", HDFont::Group::Standard, &settings.hd_file_name_outline);
                hover_help("Dialogue, the name keyboard, and outlined names and navigation labels.");
                updated |= group("Green banner text", HDFont::Group::Banner);
                hover_help("Titles, day labels, and time on green banners, including the Notebook and song screens.");
                updated |= group("Map and pictograph text", HDFont::Group::Map);
                hover_help("World map lettering, including No Map, and the pictograph's No Picture label.");
                updated |= group("Counters", HDFont::Group::Counts, &settings.ammo_numbers.fishing_pass_enabled);
                hover_help("Rupees, keys, Skulltulas, bank and prompt digits, and the Fishing Hole Pass count.");
                updated |= group("Action button prompts", HDFont::Group::Actions);
                hover_help("Action labels such as Attack and Shoot, and numbers on the action buttons.");
                updated |= ImGui::Checkbox("Item and ammo counts", &settings.ammo_numbers.enabled);
                hover_help("Item quantities on the HUD and in the inventory.");
                updated |= ImGui::Checkbox("Gameplay clock", &settings.hd_hud_clock);
                hover_help("The HUD clock and the yellow final-hours countdown.");
                updated |= ImGui::Checkbox("Dawn cards", &settings.dawn_cards.enabled);
                hover_help("Day-transition titles and hours remaining.");
#ifndef __ANDROID__
                updated |= group("Boss titles", HDFont::BossTitles);
                hover_help("Boss names and subtitles during introductions. Imported translations keep their lettering at 1× when off.");
#endif
                updated |= group("Minigame lettering", HDFont::MinigameLettering);
                hover_help("Countdown digits and the Go! and Perfect! messages.");
                updated |= group("File select", HDFont::Group::Files);
                hover_help("File timestamps, day labels, slot numbers, and the mask total.");
            } else {
                for (const auto& choice : HDFont::Choices) {
                    bool selected = (settings.hd_text_types & choice.type) != 0;
                    if (ImGui::Checkbox(choice.label, &selected)) {
                        if (selected) settings.hd_text_types |= choice.type;
                        else settings.hd_text_types &= ~choice.type;
                        updated = true;
                    }
                }
                updated |= ImGui::Checkbox("Outlined file names, locations and page-switch text", &settings.hd_file_name_outline);
                updated |= ImGui::Checkbox("Fishing Hole Pass count", &settings.ammo_numbers.fishing_pass_enabled);
                updated |= ImGui::Checkbox("Item and ammo counts", &settings.ammo_numbers.enabled);
                updated |= ImGui::Checkbox("Gameplay clock", &settings.hd_hud_clock);
                updated |= ImGui::Checkbox("Dawn cards", &settings.dawn_cards.enabled);
            }
            ImGui::Unindent();
            if (updated) {
                if (!authoring) {
                    ApplyHDText(settings);
                    ApplyHudLayout(settings);
                }
                menu_status = save_settings() ? "HD text saved" : "HD text save FAILED";
                if (!authoring && inspection_paused.load()) step_requested.store(true);
            }
            if (!player_menu && ImGui::TreeNode("Dawn card styling")) {
                auto& o=menu.dawn_cards;
                bool changed=false;
                ImGui::BeginDisabled(!o.enabled);
                const auto weight_slider=[](const char* label,int& weight,int low) {
                    int step=(weight-low)/25;
                    const std::string format=std::to_string(weight);
                    if (!ImGui::SliderInt(label,&step,0,12,format.c_str(),ImGuiSliderFlags_NoInput)) return false;
                    weight=low+step*25;
                    return true;
                };
                changed |= ImGui::Checkbox("Archivo Black day presets",&o.archivo_headings);
                ImGui::BeginDisabled(o.archivo_headings);
                changed |= ImGui::Combo("Heading font",&o.heading_face,"Nunito Sans\0Noto Sans\0");
                changed |= weight_slider("Heading weight",o.heading_weight,600);
                changed |= RelativeValue("Letter width",o.heading_width,origin.dawn_cards.heading_width,LayoutUnit::Scale,1,400);
                changed |= RelativeValue("Letter spacing",o.heading_spacing,origin.dawn_cards.heading_spacing,LayoutUnit::Pixels,-256,256);
                ImGui::EndDisabled();
                changed |= ImGui::Combo("Hours font",&o.hours_face,"STIX Two Text\0Alegreya\0");
                changed |= weight_slider("Hours weight",o.hours_weight,400);
                ImGui::EndDisabled();
                if (ImGui::Button("Restore dawn preset")) {o=DawnCards::Options{};changed=true;}
                if (changed) {
                    if (!authoring) DawnCards::Configure(o);
                    menu_status=save_settings()?
                        "Dawn card settings saved":"Dawn card settings save FAILED";
                    if (!authoring && inspection_paused.load()) step_requested.store(true);
                }
                ImGui::TreePop();
            }
            ImGui::EndDisabled();
        };
        const auto fog_control = [&]() {
            if (ImGui::Checkbox("Disable fog", &menu.disable_fog)) {
                if (!authoring) Fog::disabled.store(menu.disable_fog);
                menu_status = save_settings() ?
                    "Graphics settings saved" : "Graphics settings save FAILED";
                if (!authoring && inspection_paused.load()) step_requested.store(true);
            }
            hover_help("Removes distance fog. As fog is used for atmospheric effect, it is not recommended to disable it.");
        };
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        const auto depth_of_field_control = [&]() {
            auto& o=menu.depth_of_field;
            bool changed=ImGui::Checkbox("Depth of field",&o.enabled);
            hover_help("Softens distant scenery while keeping nearby objects and the HUD sharp. Requires Vulkan. May reduce performance, especially at high resolutions.");
            if(o.enabled) {
                changed|=ImGui::SliderFloat("Focus distance",&o.focus,50.f,4000.f,"%.0f");
                hover_help("Objects closer than this distance stay sharp. Larger values keep more of the scene in focus.");
                changed|=ImGui::SliderFloat("Focus transition",&o.transition,100.f,6000.f,"%.0f");
                hover_help("Distance over which the background gradually reaches full blur.");
                changed|=ImGui::SliderFloat("Blur strength",&o.strength,0.f,4.f,"%.2f");
                if(ImGui::Button("Reset depth of field")){o=DepthOfField::Options{};o.enabled=true;changed=true;}
            }
            if(changed) {
                DepthOfField::Apply(o);
                menu_status=save_settings()?
                    "Graphics settings saved":"Graphics settings save FAILED";
                if(!authoring && inspection_paused.load())step_requested.store(true);
            }
        };
        const auto ambient_occlusion_control = [&]() {
            auto& o=menu.ambient_occlusion;
            bool changed=ImGui::Checkbox("Ambient occlusion",&o.enabled);
            hover_help("Adds soft contact shading where visible surfaces meet. Requires Vulkan. May reduce performance; screen-space shading can change near screen edges.");
            if(o.enabled) {
                changed|=ImGui::SliderFloat("Occlusion strength",&o.strength,0.f,1.5f,"%.2f");
                changed|=ImGui::SliderFloat("Occlusion radius",&o.radius,5.f,150.f,"%.0f");
                hover_help("Size of the area around a surface that contributes contact shading.");
                if(ImGui::Button("Reset ambient occlusion")){o=AmbientOcclusion::Options{};o.enabled=true;changed=true;}
            }
            if(changed) {
                AmbientOcclusion::Apply(o);
                menu_status=save_settings()?
                    "Graphics settings saved":"Graphics settings save FAILED";
                if(!authoring && inspection_paused.load())step_requested.store(true);
            }
        };
#endif
        const auto scene_color_controls = [&]() {
            auto& settings=menu;
            bool changed = ImGui::Checkbox("Anti-aliasing (FXAA)", &settings.fxaa);
            hover_help("Smooths jagged edges in the 3D scene before the HUD is drawn. Requires Vulkan.");
            if (player_menu) {
                if (ImGui::Checkbox("Sky bloom", &settings.bloom)) {
                    settings.bloom_sky_only = true;
                    changed = true;
                }
                hover_help("Adds a soft glow to visible sky highlights, including the sun. Requires Vulkan.");
            } else {
                changed |= ImGui::Checkbox("Bloom", &settings.bloom);
                hover_help("Adds a soft glow around bright scenery before the HUD is drawn. Requires Vulkan.");
                if (settings.bloom) {
                    changed |= ImGui::Checkbox("Sky-only bloom", &settings.bloom_sky_only);
                    hover_help("Only visible sky highlights, including the sun, produce a glow.");
                    changed |= ImGui::SliderInt("Bloom intensity", &settings.bloom_intensity, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
                }
            }
            if (!player_menu && ImGui::CollapsingHeader("Color grading")) {
                ImGui::TextWrapped("Applies to the 3D world throughout the game. Requires Vulkan.");
                auto& grade = settings.color_grading;
                const auto slider = [&](const char* label, std::int8_t& value, const char* hint,
                                        int limit = ColorGrading::ToneLimit) {
                    int percent = value;
                    if (ImGui::SliderInt(label, &percent, -limit, limit, "%+d%%", ImGuiSliderFlags_AlwaysClamp)) {
                        value = ColorGrading::Bounded(percent, limit);
                        changed = true;
                    }
                    hover_help(hint);
                };
                slider("Shadows", grade.shadows, "Adjust the brightness of dark areas.");
                slider("Midtones", grade.midtones, "Adjust medium brightness while preserving deep shadows and bright highlights.");
                slider("Highlights", grade.highlights, "Adjust bright areas such as clouds and reflections.");
                slider("Temperature", grade.temperature, "Move left for cooler blue-green tones or right for warmer tones.",
                       ColorGrading::TemperatureLimit);
                if (ImGui::Button("Reset color grading")) {
                    grade = {};
                    changed = true;
                }
            }
            if(changed) {
                if (!authoring) {
                    ColorGrading::current.store(settings.color_grading);
                    Fxaa::enabled = settings.fxaa;
                    Bloom::sky_only = player_menu || settings.bloom_sky_only;
                    Bloom::effective_intensity=settings.bloom?settings.bloom_intensity:0;
                }
                menu_status=save_settings()?"Graphics settings saved":"Graphics settings save FAILED";
                if(!authoring && inspection_paused.load())step_requested.store(true);
            }
        };
        const auto apply_camera_zoom=[&]() {
            if (!authoring) CameraLive::SetFov(menu.game_camera_fov);
            // Avoid stacking the old projection zoom with the native camera FOV.
            menu.camera_zoom_out=1.f;
            if (!authoring) Widescreen::camera_zoom_out.store(1.f);
        };
        const auto game_control_choices=[&](bool camera_axes) {
            for(unsigned i=0;i<GameControls::Fields.size();++i) {
                const auto& f=GameControls::Fields[i];
                if (f.camera_axes != camera_axes) continue;
                int& preference=menu.game_controls[i];
                const int selected = preference;
                const char* preview = f.choices[selected];
                if(ImGui::BeginCombo(f.label,preview)) {
                    for(int choice=0;choice<f.count;++choice) {
                        if(ImGui::Selectable(f.choices[choice],choice==selected)) {
                            preference=choice;
                            if (!authoring) GameControls::Configure(menu.game_controls);
                            menu_status=save_settings()?"Controls saved":"Controls save FAILED";
                        }
                        if(choice==selected)ImGui::SetItemDefaultFocus();
                    }
                    ImGui::EndCombo();
                }
            }
        };
        const auto camera_controls=[&]() {
            bool changed=ImGui::SliderFloat("Gameplay FOV",&menu.game_camera_fov,
                45.f,70.f,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
            hover_help("45 degrees is the original camera FOV. Higher values show a wider view.");
            ImGui::SameLine();
            if(ImGui::Button("Reset gameplay FOV")){menu.game_camera_fov=65.f;changed=true;}
            if(changed){apply_camera_zoom();
                menu_status=save_settings()?"Camera zoom saved":"Camera zoom save FAILED";}
            if (!player_menu) {
                bool distance_changed = ImGui::SliderFloat("Camera distance", &menu.camera_distance,
                    CameraDistance::Minimum, CameraDistance::Maximum, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
                hover_help("Moves the gameplay camera closer to or farther from Link. Walls can bring it closer, and targeting can pull farther back to keep the target in view.");
                ImGui::SameLine();
                if (ImGui::Button("Reset distance")) {
                    menu.camera_distance = 1.f;
                    distance_changed = true;
                }
                if (distance_changed) {
                    if (!authoring) CameraDistance::multiplier.store(menu.camera_distance);
                    menu_status = save_settings() ?
                        "Camera distance saved" : "Camera distance save FAILED";
                }
                if (ImGui::TreeNode("Distance by form")) {
                    ImGui::TextWrapped("Adjust distance by a percentage of Auto in every gameplay view. Negative brings the camera closer.");
                    for (unsigned i : {4u, 3u, 1u, 2u, 0u}) {
                        const auto& form = CameraDistance::Forms[i];
                        int& saved = menu.form_camera_distance_percent[i];
                        int percent = saved;
                        ImGui::PushID(form.key);
                        bool edited = ImGui::SliderInt(form.label, &percent, -CameraDistance::MaxFormPercent,
                            CameraDistance::MaxFormPercent, saved ? "%+d%%" : "Auto", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::SameLine();
                        if (ImGui::Button("Reset")) { percent = 0; edited = true; }
                        if (edited) {
                            saved = percent;
                            if (!authoring) CameraDistance::form_percent[i].store(saved);
                            menu_status = save_settings() ? "Form distance saved" : "Form distance save FAILED";
                        }
                        ImGui::PopID();
                    }
                    ImGui::TreePop();
                }
            }
            bool cutscene_changed=ImGui::SliderFloat("Cutscene camera (FOV)",&menu.cutscene_camera_fov,
                45.f,70.f,"%.1f deg",ImGuiSliderFlags_AlwaysClamp);
            hover_help("45 degrees is the original game's FOV. Default: 49 degrees.\n\n"
                "NOTE: Higher values than default may reveal missing geometry and NPC's on standby");
            ImGui::SameLine();
            if(ImGui::Button("Reset cutscene camera")){menu.cutscene_camera_fov=49.f;cutscene_changed=true;}
            if(cutscene_changed) {
                if (!authoring) CameraLive::SetCutsceneFov(menu.cutscene_camera_fov);
                menu_status=save_settings()?
                    "Cutscene camera saved":"Cutscene camera save FAILED";
            }
            ImGui::Separator();
            ImGui::TextUnformatted("First-person view");
            ImGui::PushID("first-person");
            bool aim_changed = ImGui::SliderFloat("Stick sensitivity", &menu.first_person_sensitivity,
                CameraResponse::MinimumSensitivity, CameraResponse::MaximumSensitivity, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            aim_changed |= ImGui::SliderFloat("Stick acceleration smoothing", &menu.first_person_acceleration,
                0.f, 100.f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
            hover_help("50% is stock. Lower values respond sooner as you push either stick. Higher values ease into a turn.");
            aim_changed |= ImGui::SliderFloat("Stick deceleration smoothing", &menu.first_person_deceleration,
                0.f, 100.f, "%.0f%%", ImGuiSliderFlags_AlwaysClamp);
            hover_help("50% is stock. Lower values respond sooner as you release either stick. Higher values ease to a stop.");
#ifndef __ANDROID__
            aim_changed |= ImGui::Checkbox("Enable mouse aiming", &menu.first_person_mouse);
            hover_help("Enables relative mouse input in first person and Better 3rd person aiming. On Steam Deck, set Gyro Behavior to Gyro to Mouse in Steam Input.");
            if (menu.first_person_mouse)
                aim_changed |= ImGui::SliderFloat("Mouse sensitivity", &menu.first_person_mouse_sensitivity,
                    .05f, 4.f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
#endif
            if (ImGui::Button("Reset first-person sliders")) {
                menu.first_person_sensitivity = 1.f;
                menu.first_person_acceleration = FirstPersonAim::StockSmoothing;
                menu.first_person_deceleration = FirstPersonAim::StockSmoothing;
                menu.first_person_mouse_sensitivity = 1.f;
                aim_changed = true;
            }
            if (aim_changed) {
                if (!authoring) ApplyFirstPersonSettings(menu);
                menu_status = save_settings() ? "First-person settings saved" : "First-person settings save FAILED";
            }
            ImGui::PopID();
            ImGui::Separator();
            ImGui::TextUnformatted("Free camera");
            if (!player_menu) {
                if (ImGui::Checkbox("Use C-stick distance during follow", &menu.use_c_stick_distance)) {
                    if (!authoring) FormCamera::use_c_stick_distance.store(menu.use_c_stick_distance);
                    menu_status = save_settings() ? "Camera setting saved" : "Camera setting save FAILED";
                }
                hover_help("Keep each form at its C-stick camera distance while following Link.");
                if(ImGui::Checkbox("Smooth camera pullback",&menu.smooth_camera_pullback)) {
                    if (!authoring) CameraDistance::smooth_pullback.store(menu.smooth_camera_pullback);
                    menu_status=save_settings()?"Camera setting saved":"Camera setting save FAILED";
                }
                hover_help("Ease back to your free-camera distance after a wall pushes the camera closer.");
            }
            auto& response = menu.camera_response;
            bool response_changed = ImGui::SliderFloat("Sensitivity", &response.sensitivity,
                CameraResponse::MinimumSensitivity, CameraResponse::MaximumSensitivity, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
            hover_help("Maximum rotation speed at full stick tilt.");
            response_changed |= ImGui::SliderFloat("Acceleration time", &response.acceleration,
                0.f, 1.f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
            hover_help("Time to approach the requested speed when pushing the stick or reversing direction. Zero responds immediately.");
            response_changed |= ImGui::SliderFloat("Deceleration time", &response.deceleration,
                0.f, 1.f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
            hover_help("Time to slow down when easing off the stick. Zero stops immediately on release.");
            if (ImGui::Button("Reset camera response")) {
                response = {};
                response_changed = true;
            }
            if (response_changed) {
                if (!authoring) CameraResponse::Apply(response);
                menu_status = save_settings() ?
                    "Camera response saved" : "Camera response save FAILED";
            }
            ImGui::Separator();
            game_control_choices(true);
        };
        const auto parchment_controls=[&]() {
            if (player_menu)
                return ImGui::Checkbox("Show parchment behind minimap", &menu.minimap_parchment.enabled);
            bool changed=false;
            if (ImGui::TreeNode("Map parchment")) {
                auto& parchment=menu.minimap_parchment;
                const auto& initial=origin.minimap_parchment;
                changed |= ImGui::Checkbox("Show behind minimap",&parchment.enabled);
                changed |= ImGui::SliderFloat("Opacity",&parchment.opacity,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                changed |= ImGui::SliderFloat("Brightness",&parchment.brightness,0,2,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                changed |= ImGui::SliderFloat("Edge fade",&parchment.fade,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                changed |= RelativeValue("X offset",parchment.x,initial.x);
                changed |= RelativeValue("Y offset",parchment.y,initial.y);
                changed |= RelativeValue("Scale",parchment.scale,initial.scale,LayoutUnit::Scale);
                ImGui::TreePop();
            }
            return changed;
        };
        const auto reset_parchment=[&]() {
            if (player_menu) menu.minimap_parchment.enabled = origin.minimap_parchment.enabled;
            else menu.minimap_parchment = origin.minimap_parchment;
        };
        const auto final_hours_carrots=[&](float& offset) {
            const bool changed=ImGui::DragFloat("Final Hours Y offset",&offset,.1f,-240.f,240.f,
                                                "%+.2f px",ImGuiSliderFlags_AlwaysClamp);
            hover_help("MM3D clock only. Moves the carrots when they overlap the Final Hours moon. Negative values move them up.");
            return changed;
        };
        const auto hud_controls=[&]() {
            auto& hud=menu.player_hud;
            bool changed=false;
            auto& layout=player_menu?hud.player:hud.authored;
            const auto& initial=player_menu?origin.player_hud.player:origin.player_hud.authored;
            const auto reset_hearts=[&] {
                auto& hearts=menu.hearts;
                hearts={};
                for (unsigned i=0;i<hearts.layers.size();++i) {
                    auto& layer=hearts.layers[i];
                    const auto& base=origin.hearts.layers[i];
                    layer.x=base.x; layer.y=base.y; layer.width=base.width; layer.height=base.height;
                }
            };
            const auto reset_meter=[&] {
                auto& border=menu.magic_border;
                border={};
                border.x=origin.magic_border.x; border.y=origin.magic_border.y;
                border.shadow_x=origin.magic_border.shadow_x; border.shadow_y=origin.magic_border.shadow_y;
                MagicBorder::Apply(border);
            };
            const auto scale_control=[&](const char* label,float& factor,float base) {
                ImGui::PushID(label);
                changed|=RelativeValue(label,factor,base,LayoutUnit::Scale);
                ImGui::SameLine();
                if(ImGui::Button("Reset")){factor=base;changed=true;}
                ImGui::PopID();
            };
            const auto percent_control=[&](const char* label,float& value,float fallback,const char* help,
                                           float minimum=0.f,float maximum=100.f) {
                ImGui::PushID(label);
                float percent=value*100.f;
                if(ImGui::SliderFloat(label,&percent,minimum,maximum,"%.0f%%",ImGuiSliderFlags_AlwaysClamp)){value=percent/100.f;changed=true;}
                hover_help(help);
                ImGui::SameLine();
                if(ImGui::Button("Reset")){value=fallback;changed=true;}
                ImGui::PopID();
            };
            int filtering = int(hud.filtering);
            if (ImGui::Combo("HUD texture filtering", &filtering, "Game default\0Linear\0Nearest neighbor\0")) {
                hud.filtering = HudSampling::FromSetting(filtering);
                changed = true;
            }
            hover_help("Game default keeps the existing mix of filters. Linear smooths HUD and menu artwork, including Bomber's Notebook rows and portraits, the minimap and its markers, file-select keyboard lettering, textbox symbols and backgrounds, and day-transition titles. Nearest neighbor keeps individual pixels sharp.");
            if(!player_menu && ImGui::TreeNode("Item shadows")) {
                auto& shadow=menu.item_shadow;
                changed|=ImGui::Checkbox("Item shadows##enabled",&shadow.enabled);
                hover_help("Adds shadows to the bottom-left rupee, key and Skulltula token icons.");
                ImGui::BeginDisabled(!shadow.enabled);
                changed|=RelativeValue("Shadow X offset",shadow.x,origin.item_shadow.x);
                changed|=RelativeValue("Shadow Y offset",shadow.y,origin.item_shadow.y);
                changed|=ImGui::SliderFloat("Shadow blur",&shadow.blur,0,2,"%.2f px",ImGuiSliderFlags_AlwaysClamp);
                changed|=ImGui::SliderFloat("Shadow strength",&shadow.strength,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                ImGui::EndDisabled();
                if(ImGui::Button("Reset item shadows")){shadow={};shadow.x=origin.item_shadow.x;shadow.y=origin.item_shadow.y;changed=true;}
                ImGui::TreePop();
            }
            scale_control(player_menu?"Overall HUD scale":"Base HUD scale",layout.overall,initial.overall);
            percent_control("Overall HUD opacity",hud.opacity,1.f,"Adjusts all gameplay HUD elements, including the minimap. Combines with minimap opacity and the game's own fades.");
            if(!player_menu) {
                changed|=ImGui::Checkbox("Hide minimap",&hud.hide_minimap);
                help_text(minimap_help.c_str());
            }
            if(ImGui::BeginTabBar("HUD options")) {
                if(ImGui::BeginTabItem("Elements")) {
                    if(player_menu && ImGui::TreeNode("Textboxes")) {
                        scale_control("Scale",layout.textbox_scale,initial.textbox_scale);
                        changed|=RelativeValue("Y position",layout.textbox_y,initial.textbox_y);
                        if(ImGui::Button("Reset element")) {
                            layout.textbox_y=initial.textbox_y;
                            layout.textbox_scale=initial.textbox_scale;
                            changed=true;
                        }
                        ImGui::TreePop();
                    }
                    if (ImGui::TreeNode("Banners")) {
                        const float base = menu.banners.parts[1].brightness;
                        const float brightness = HudAdjustments::BannerBrightness(hud.banner_darkness, base);
                        int percent = int(std::lround(100.f * (1.f - brightness)));
                        if (ImGui::SliderInt("Darkness", &percent, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) {
                            hud.banner_darkness = percent / 100.f;
                            changed = true;
                        }
                        hover_help("Applies to both banners. 0% keeps the original MM3D color. "
                                   "100% makes both backgrounds black. Text and fades stay unchanged.");
                        ImGui::SameLine();
                        if (ImGui::Button("Reset##darkness")) {
                            hud.banner_darkness = HudAdjustments::UseBannerDefault;
                            changed = true;
                        }
                        ImGui::PushID("location_banner");
                        ImGui::SeparatorText("Location");
                        changed |= RelativeValue("Y position", layout.banner_y, initial.banner_y);
                        hover_help("Moves the location banner and its text vertically. 0 is the default placement.");
                        if (ImGui::Button("Reset location banner")) {
                            layout.banner_y = initial.banner_y;
                            changed = true;
                        }
                        ImGui::PopID();

                        ImGui::PushID("time_banner");
                        ImGui::SeparatorText("Day/night");
                        percent_control("Height", hud.time_banner_height, HudAdjustments::DefaultTimeBannerHeight,
                                        "Narrows the purple banner equally from the top and bottom.", 50, 100);
                        percent_control("Text scale", hud.time_banner_text_scale, HudAdjustments::DefaultTimeBannerTextScale,
                                        "Resizes both lines together around the center of the banner.", 50, 150);
                        if (ImGui::Button("Reset day/night banner")) {
                            hud.time_banner_height = HudAdjustments::DefaultTimeBannerHeight;
                            hud.time_banner_text_scale = HudAdjustments::DefaultTimeBannerTextScale;
                            changed = true;
                        }
                        ImGui::PopID();
                        ImGui::TreePop();
                    }
                    for(unsigned i=0;i<HudAdjustments::Count;++i) {
                        ImGui::PushID(int(i));
                        if(ImGui::TreeNode(HudAdjustments::Labels[i])) {
                            auto& pose=layout.parts[i];
                            const auto& initial_pose=initial.parts[i];
                            if(i==HudAdjustments::Buttons) {
                                changed|=ImGui::Checkbox("Mirror item button backgrounds",&hud.mirror_item_buttons);
                                hover_help("Mirrors the lower half of the X/Y/I/II backgrounds to hide the original B lettering. A and B stay unchanged.\n\nNOTE: May not look good with texture packs since button textures may not be vertically symmetrical.");
                            }
#ifndef __ANDROID__
                            if (i == HudAdjustments::Clock && !authoring) {
                                ImGui::BeginDisabled(bool(state.hud_dialog) || state.clock_import.valid());
                                if (ImGui::Button("Import clock textures..."))
                                    ImGui::OpenPopup("Clock texture source");
                                hover_help("Select a US Majora's Mask N64 ROM, ZIP, or PNG pack folder. "
                                           "A successful import replaces all 33 clock textures.\n"
                                           "For MM Reloaded, choose the full 2Ship or GLideN64 / rt64 Source PNG pack.");
                                if (ImGui::BeginPopup("Clock texture source")) {
                                    using Action = HudPreset::Action;
                                    if (ImGui::MenuItem("Choose file..."))
                                        state.hud_dialog = HudPreset::RequestDialog(Action::ImportClockFile);
                                    if (ImGui::MenuItem("Choose folder..."))
                                        state.hud_dialog = HudPreset::RequestDialog(Action::ImportClockFolder);
                                    ImGui::EndPopup();
                                }
                                ImGui::EndDisabled();
                                if (!state.clock_status.isEmpty())
                                    ImGui::TextWrapped("%s", state.clock_status.toUtf8().constData());
                                if (ImGui::Button("Open clock texture folder"))
                                    N64Clock::open_texture_folder = true;
                                hover_help("Opens the folder containing the imported clock PNGs. Restart after manual edits.");
                            }
#endif
                            if(i==HudAdjustments::Clock && (clock_tiles || hud.use_n64_clock || authoring)) {
                                changed|=ImGui::Checkbox("N64 clock",&hud.use_n64_clock);
                                hover_help("Uses the imported clock textures. Turn off to use the MM3D clock.");
                                if(hud.use_n64_clock) {
                                    auto& dial=layout.n64_clock;
                                    const auto& base=initial.n64_clock;
                                    ImGui::Indent();
                                    if(!clock_tiles && !authoring)
                                        ImGui::TextWrapped("Showing the MM3D clock until N64 clock textures are available.");
                                    scale_control("N64 clock scale",dial.scale,base.scale);
                                    changed|=RelativeValue("N64 X offset",dial.x,base.x);
                                    changed|=RelativeValue("N64 Y offset",dial.y,base.y);
                                    if(ImGui::Button("Reset N64 offsets")) {
                                        dial.x=base.x;
                                        dial.y=base.y;
                                        changed=true;
                                    }
                                    ImGui::Unindent();
                                }
                            }
                            if(i==HudAdjustments::Clock && player_menu) {
                                changed|=ImGui::Checkbox("Animate sun and moon",&hud.animate_clock);
                                hover_help("Rotates the sun clockwise and gently rocks the moon.");
                            }
                            if(i==HudAdjustments::Clock && !player_menu) {
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
                                if (ImGui::TreeNode("Pick sun pivot on texture")) {
                                    editing_sun = true;
                                    changed |= state.EditSun(hud.sun_pivot, menu.header_clock.sun_rpm);
                                    ImGui::TreePop();
                                }
#endif
                                constexpr float limit=HudAdjustments::SunPivot::Radius;
                                changed|=ImGui::SliderFloat("Sun pivot X",&hud.sun_pivot.x,-limit,limit,"%.2f px",ImGuiSliderFlags_AlwaysClamp);
                                hover_help("Moves the rotation center horizontally within the HUD sun. Positive moves right.");
                                changed|=ImGui::SliderFloat("Sun pivot Y",&hud.sun_pivot.y,-limit,limit,"%.2f px",ImGuiSliderFlags_AlwaysClamp);
                                hover_help("Moves the rotation center vertically within the HUD sun. Positive moves down.");
                                if(ImGui::Button("Reset sun pivot")){hud.sun_pivot={};changed=true;}
                            }
                            if(i==HudAdjustments::Minimap) changed |= parchment_controls();
                            scale_control(i==HudAdjustments::Clock ? "MM3D clock scale" : "Scale",
                                          pose.scale,initial_pose.scale);
                            if(i==HudAdjustments::Rupees) {
                                changed|=ImGui::Checkbox("Bounce rupee digits",&hud.bounce_rupees);
                                hover_help("Each digit hops when it rolls forward. Rapid gains keep the ones digit bouncing.");
                                if(!player_menu) {
                                    using Motion=HudAdjustments::RupeeBounceMotion;
                                    auto& motion=hud.rupee_motion;
                                    changed|=ImGui::SliderInt("Bounce duration",&motion.duration_ms,Motion::MinMs,Motion::MaxMs,"%d ms",ImGuiSliderFlags_AlwaysClamp);
                                    hover_help("Time for one complete hop, from takeoff to landing.");
                                    changed|=ImGui::SliderFloat("Bounce height",&motion.height_px,0.f,Motion::MaxHeight,"%.1f px",ImGuiSliderFlags_AlwaysClamp);
                                    hover_help("Peak lift in HUD pixels. Scales with the rupee digits.");
                                    if(ImGui::Button("Reset bounce motion")){motion={};changed=true;}
                                    changed|=ImGui::Checkbox("Show leading zeros",&menu.rupee_leading_zeros);
                                    hover_help("With 7 rupees, the kid wallet shows 07 and upgraded wallets show 007.");
                                }
                                changed|=RelativeValue("Row spacing",layout.rupee_key_spacing,initial.rupee_key_spacing);
                                hover_help("Positive values move the key row up. Negative values bring it closer to the rupees.");

                            }
                            if(i==HudAdjustments::Hearts) {
                                if(!player_menu) {
                                    auto& appearance=menu.hearts;
                                    changed|=ImGui::ColorEdit3("Heart color",appearance.pigment.data(),ImGuiColorEditFlags_NoOptions);
                                    changed|=ImGui::SliderFloat("Brightness",&appearance.brightness,0,2,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
                                    constexpr std::array labels{"Colored outline","Custom Double Defense hearts","Shadow contour"};
                                    for(auto n:{HudAppearance::Shadow,HudAppearance::Regular,HudAppearance::Defense}) {
                                        auto& layer=appearance.layers[n];
                                        ImGui::PushID(HudAppearance::Keys[n]);
                                        changed|=ImGui::Checkbox(labels[n],&layer.enabled);
                                        if(layer.enabled) {
                                            changed|=ImGui::ColorEdit3("Color",layer.color.data(),ImGuiColorEditFlags_NoOptions);
                                            changed|=RelativeValue("Width",layer.width,origin.hearts.layers[n].width,LayoutUnit::Pixels,0,3);
                                            changed|=RelativeValue("Height",layer.height,origin.hearts.layers[n].height,LayoutUnit::Pixels,0,3);
                                            changed|=RelativeValue("Horizontal offset",layer.x,origin.hearts.layers[n].x);
                                            changed|=RelativeValue("Vertical offset",layer.y,origin.hearts.layers[n].y);
                                            changed|=ImGui::SliderFloat("Softness",&layer.softness,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                                            changed|=ImGui::SliderFloat("Opacity",&layer.opacity,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                                        }
                                        ImGui::PopID();
                                    }
                                }
                                scale_control("Heart spacing",layout.heart_spacing,initial.heart_spacing);
                                hover_help("Adjusts the distance between heart centers while keeping the first heart in each row fixed.");
                            }
                            if(i==HudAdjustments::Minimap) {
                                percent_control("Opacity",menu.minimap_opacity,.75f,"Controls minimap transparency. Combines with overall HUD opacity.");
                            }
                            if(i==HudAdjustments::Magic) {
                                if(player_menu) {
                                    const float limit=MagicBorder::MaxThickness/std::max(1.f,menu.magic_border.thickness);
                                    changed|=ImGui::SliderFloat("Outer border thickness",&hud.magic_border_scale,0.f,limit,"%.2fx",ImGuiSliderFlags_AlwaysClamp);
                                    hover_help("1.00x keeps the default thickness. Set to zero to hide the outer border.");
                                    ImGui::SameLine();
                                    if(ImGui::Button("Reset##magic_border")){hud.magic_border_scale=1.f;changed=true;}
                                } else {
                                    auto& border=menu.magic_border;
                                    bool border_changed=ImGui::Checkbox("Custom magic border",&border.enabled);
                                    border_changed|=ImGui::SliderFloat("Outer border thickness",&border.thickness,0.f,MagicBorder::MaxThickness,"%.2f px",ImGuiSliderFlags_AlwaysClamp);
                                    border_changed|=ImGui::SliderFloat("Border softness",&border.softness,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                                    border_changed|=RelativeValue("Border X offset",border.x,origin.magic_border.x);
                                    border_changed|=RelativeValue("Border Y offset",border.y,origin.magic_border.y);
                                    border_changed|=ImGui::ColorEdit3("Magic border color",border.color.data());
                                    border_changed|=ImGui::SliderFloat("Corner roundness",&border.roundness,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                                    border_changed|=ImGui::SliderFloat("Border opacity",&border.opacity,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                                    if(ImGui::Button("White magic border")){border.color={1,1,1};border.enabled=true;border_changed=true;}
                                    border_changed|=ImGui::Checkbox("Magic bar drop shadow",&border.shadow_enabled);
                                    border_changed|=ImGui::SliderFloat("Shadow softness",&border.shadow_softness,0,12,"%.1f px",ImGuiSliderFlags_AlwaysClamp);
                                    border_changed|=RelativeValue("Shadow X offset",border.shadow_x,origin.magic_border.shadow_x);
                                    border_changed|=RelativeValue("Shadow Y offset",border.shadow_y,origin.magic_border.shadow_y);
                                    border_changed|=ImGui::SliderFloat("Magic shadow opacity",&border.shadow_opacity,0.f,1.f,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                                    if(border_changed){MagicBorder::Apply(border);menu_status=save_settings()?"Magic border saved":"Magic border save FAILED";}
                                    changed|=RelativeValue("One heart row Y offset",layout.magic_one_row_y,initial.magic_one_row_y);
                                    hover_help("Moves the meter vertically with up to 10 heart containers. The offset scales with the hearts.");
                                    changed|=RelativeValue("Two heart rows Y offset",layout.magic_two_row_y,initial.magic_two_row_y);
                                    hover_help("Moves the meter vertically with 11 or more heart containers, including empty ones.");
                                }
                                scale_control("Width",layout.magic_width,initial.magic_width);
                                scale_control("Height",layout.magic_height,initial.magic_height);
                            }
                            changed|=RelativeValue("X position",pose.x,initial_pose.x);
                            changed|=RelativeValue("Y position",pose.y,initial_pose.y);
                            if (i == HudAdjustments::Carrots) {
                                changed |= RelativeValue("N64 clock Y offset", layout.n64_carrots_y,
                                                         initial.n64_carrots_y);
                                if (!player_menu)
                                    changed |= final_hours_carrots(menu.carrots_final_hours_y);
                            }
                            if (ImGui::Button("Reset position")) {
                                pose.x = initial_pose.x;
                                pose.y = initial_pose.y;
                                if (i == HudAdjustments::Carrots)
                                    layout.n64_carrots_y = initial.n64_carrots_y;
                                changed = true;
                            }
                            ImGui::SameLine();
                            if(ImGui::Button("Reset element")){
                                pose=initial_pose;
                                if (i == HudAdjustments::Carrots) {
                                    layout.n64_carrots_y = initial.n64_carrots_y;
                                    if (!player_menu)
                                        menu.carrots_final_hours_y = origin.carrots_final_hours_y;
                                }
                                if(i==HudAdjustments::Clock) {
                                    layout.n64_clock=initial.n64_clock;
                                    hud.use_n64_clock=origin.player_hud.use_n64_clock;
                                    if(player_menu)hud.animate_clock=MM3D_PLAYER_ANIMATE_CLOCK;
                                    else hud.sun_pivot={};
                                }
                                if(i==HudAdjustments::Buttons){layout.button_x=initial.button_x;layout.button_y=initial.button_y;}
                                if(i==HudAdjustments::Rupees){
                                    layout.rupee_key_spacing=initial.rupee_key_spacing;layout.counter=initial.counter;layout.digit_spacing=initial.digit_spacing;
                                    hud.bounce_rupees=player_menu && MM3D_PLAYER_BOUNCE_RUPEES;
                                    if(!player_menu){hud.rupee_motion={};menu.rupee_leading_zeros=false;}
                                }
                                if(i==HudAdjustments::Hearts){
                                    layout.heart_spacing=initial.heart_spacing;
                                    if(!player_menu)reset_hearts();
                                }
                                if(i==HudAdjustments::Magic){
                                    layout.magic_one_row_y=initial.magic_one_row_y;layout.magic_two_row_y=initial.magic_two_row_y;
                                    layout.magic_height=initial.magic_height;layout.magic_width=initial.magic_width;
                                    if(player_menu)hud.magic_border_scale=1.f;
                                    else reset_meter();
                                }
                                if(i==HudAdjustments::Minimap) {
                                    menu.minimap_opacity=.75f;
                                    reset_parchment();
                                }
                                changed=true;
                            }
                            if(i==HudAdjustments::Buttons) {
                                for(unsigned b=0;b<6;++b)if(ImGui::TreeNode(HudAdjustments::ButtonLabels[b])) {
                                    const auto slot=StickControls::ItemLayoutIndex(b,2);
                                    changed|=RelativeValue("X position",layout.button_x[slot],initial.button_x[slot]);
                                    changed|=RelativeValue("Y position",layout.button_y[slot],initial.button_y[slot]);
                                    if(ImGui::Button("Reset button")){layout.button_x[slot]=initial.button_x[slot];layout.button_y[slot]=initial.button_y[slot];changed=true;}
                                    ImGui::TreePop();
                                }
                                if(ImGui::Button("Reset all button positions")){layout.button_x=initial.button_x;layout.button_y=initial.button_y;changed=true;}
                            }
                            ImGui::TreePop();
                        }
                        ImGui::PopID();
                    }
                    if (ImGui::TreeNode("HD Text")) {
                        font_control();
                        ImGui::TreePop();
                    }
                    ImGui::EndTabItem();
                }
                if(!player_menu && ImGui::BeginTabItem("HD Numbers")) {
                    ImGui::BeginDisabled(!menu.hd_font);
                    changed|=ImGui::SliderInt("Extra border thickness",&menu.hd_counter_extra_border,
                        0,CounterFont::MaxExtraBorder,"%d HD px",ImGuiSliderFlags_AlwaysClamp);
                    hover_help("Thickens the outlines on HD rupees, keys, item counts, and file counters.");
                    changed|=ImGui::SliderInt("Prompt and clock border thickness",&menu.hd_prompt_digit_border,
                        0,CounterFont::MaxStrokeRadius,"%d HD px",ImGuiSliderFlags_AlwaysClamp);
                    hover_help("Adjusts the bank amount, wager, code, lottery, Schedule, and Double Time digits. Zero removes their outline.");
                    auto& ammo=menu.ammo_numbers;
                    ImGui::BeginDisabled(!ammo.enabled && !ammo.fishing_pass_enabled);
                    const auto placement=[&](const char* label,CounterFont::Pose& pose) {
                        if(ImGui::TreeNode(label)) {
                            changed|=RelativeValue("Number scale",pose.scale,origin.ammo_numbers.menu.scale,LayoutUnit::Scale);
                            changed|=RelativeValue("X offset",pose.x,origin.ammo_numbers.menu.x);
                            changed|=RelativeValue("Y offset",pose.y,origin.ammo_numbers.menu.y);
                            ImGui::TreePop();
                        }
                    };
                    if(ImGui::TreeNode("HUD item counts")) {
                        scale_control("Number scale",layout.ammo.scale,initial.ammo.scale);
                        changed|=RelativeValue("X offset",layout.ammo.x,initial.ammo.x);
                        changed|=RelativeValue("Y offset",layout.ammo.y,initial.ammo.y);
                        changed|=RelativeValue("Digit spacing",layout.ammo_spacing,initial.ammo_spacing);
                        ImGui::TreePop();
                    }
                    placement("Items and Gear counts",ammo.menu);
                    changed|=RelativeValue("Items and Gear digit spacing",ammo.spacing,origin.ammo_numbers.spacing);
                    ImGui::EndDisabled();
                    if(ImGui::Button("Reset item numbers")) {ammo={};ammo.menu=origin.ammo_numbers.menu;ammo.spacing=origin.ammo_numbers.spacing;layout.ammo=initial.ammo;layout.ammo_spacing=initial.ammo_spacing;changed=true;}
                    ImGui::EndDisabled();
                    if(ImGui::TreeNode("Rupee, key and Skulltula numbers")) {
                        scale_control("Number scale",layout.counter.scale,initial.counter.scale);
                        changed|=RelativeValue("Number X offset",layout.counter.x,initial.counter.x);
                        changed|=RelativeValue("Number Y offset",layout.counter.y,initial.counter.y);
                        changed|=RelativeValue("Digit spacing",layout.digit_spacing,initial.digit_spacing);
                        hover_help("Applies to rupees, keys, Skulltulas and the minigame counter. Negative values bring digits closer together. The units digit stays in place.");
                        if(ImGui::Button("Reset number placement")){layout.counter=initial.counter;layout.digit_spacing=initial.digit_spacing;changed=true;}
                        ImGui::TreePop();
                    }
                    ImGui::EndTabItem();
                }
                if(ImGui::BeginTabItem("Padding")) {
                    changed |= RelativeValue("All padding", layout.padding_all, initial.padding_all);
                    help_text("Moves all four edges inward with positive values and outward with negative values. Keeps the individual adjustments below.");
                    changed|=RelativeValue("Top padding",layout.top,initial.top);
                    help_text("Moves the upper HUD down with positive values or up with negative values. 0 keeps the default placement.");
                    changed|=RelativeValue("Bottom padding",layout.bottom,initial.bottom);
                    help_text("Moves the lower HUD up with positive values or down with negative values. 0 keeps the default placement.");
                    changed|=RelativeValue("Left padding",layout.left,initial.left);
                    help_text("Moves the hearts, magic meter, D-pad and rupee/key counter. Positive moves right (inward); negative moves left (outward). 0 keeps the default placement.");
                    changed|=RelativeValue("Right padding",layout.right,initial.right);
                    help_text("Moves the buttons, minigame counter and minimap. Positive moves left (inward); negative moves right (outward). 0 keeps the default placement.");
                    if (ImGui::Button("Reset padding")) {
                        layout.padding_all = initial.padding_all;
                        layout.top = initial.top;
                        layout.bottom = initial.bottom;
                        layout.left = initial.left;
                        layout.right = initial.right;
                        changed = true;
                    }
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
            ImGui::Separator();
            if(ImGui::Button("Reset HUD layout")){
                layout=initial;
                hud.time_banner_height = HudAdjustments::DefaultTimeBannerHeight;
                hud.time_banner_text_scale = HudAdjustments::DefaultTimeBannerTextScale;
                if(!player_menu)menu.carrots_final_hours_y=origin.carrots_final_hours_y;
                if(player_menu)hud.magic_border_scale=1.f;
                changed=true;
            }
            ImGui::SameLine();
            if(ImGui::Button("Reset all HUD settings")){
                HudAdjustments::Reset(hud,player_menu);layout=initial;
                hud.use_n64_clock=origin.player_hud.use_n64_clock;
                if (player_menu) {
                    hud.filtering=HudSampling::FromSetting(MM3D_PLAYER_HUD_FILTER);
                    hud.animate_clock=MM3D_PLAYER_ANIMATE_CLOCK;
                    hud.bounce_rupees=MM3D_PLAYER_BOUNCE_RUPEES;
                }
                if (!player_menu) {
                    menu.rupee_leading_zeros=false;
                    menu.carrots_final_hours_y=origin.carrots_final_hours_y;
                    menu.item_shadow={};menu.item_shadow.x=origin.item_shadow.x;menu.item_shadow.y=origin.item_shadow.y;
                    menu.ammo_numbers={};menu.ammo_numbers.menu=origin.ammo_numbers.menu;menu.ammo_numbers.spacing=origin.ammo_numbers.spacing;
                    menu.hd_counter_extra_border=0;
                    menu.hd_prompt_digit_border=HDFont::BaseStrokeRadius;
                }
                menu.ammo_numbers.enabled=true;
                menu.ammo_numbers.fishing_pass_enabled=true;
                menu.hd_font=true;
                menu.hd_text_types=HDFont::AllTypes;
                menu.hd_custom_overrides=true;
                menu.hd_file_name_outline=true;
                menu.dawn_cards.enabled=true;
                menu.hd_text_scale=HDFont::Scale;
                menu.hd_hud_clock=true;
                if(!player_menu){
                    reset_hearts();reset_meter();
                }menu.minimap_opacity=.75f;reset_parchment();changed=true;}
            hover_help("Restores the latest default HUD layout, including size, spacing and positions. Map and Notebook layouts are unchanged.");
#ifndef __ANDROID__
            if (player_menu && !authoring) {
                const auto request_preset = [&](HudPreset::Action action) {
                    state.hud_preset_status.clear();
                    state.hud_dialog = HudPreset::RequestDialog(action);
                };
                ImGui::BeginDisabled(bool(state.hud_dialog));
                if (ImGui::Button("Import HUD settings...")) request_preset(HudPreset::Action::ImportHud);
                hover_help("Replace your player HUD layout and HD text settings with a DekUI HUD preset.");
                ImGui::SameLine();
                if (ImGui::Button("Export HUD settings...")) request_preset(HudPreset::Action::ExportHud);
                hover_help("Save your player HUD layout and HD text settings as a shareable JSON file.");
                ImGui::EndDisabled();
                if (!state.hud_preset_status.isEmpty())
                    ImGui::TextWrapped("%s", state.hud_preset_status.toUtf8().constData());
            }
#endif
            if(changed) {
                if (!authoring) {
                    ApplyHudLayout(menu);
                    ApplyHDText(menu);
                    if(inspection_paused.load())step_requested.store(true);
                    ItemShadow::Apply(menu.item_shadow);
                    if(!player_menu)HudAppearance::Apply(menu.hearts);
                    ApplyMinimapParchment(menu.minimap_parchment);
                    Minimap::opacity.store(menu.minimap_opacity);
                }
                menu_status=save_settings()?"HUD settings saved":"HUD settings save FAILED";
            }
        };
        const auto text_controls=[&]() {
            game_control_choices(false);
            ImGui::Spacing();
            const bool toggled = ImGui::Checkbox("Enable rumble", &menu.controller_rumble);
            if (toggled) {
                if (!authoring) {
                    Rumble::enabled.store(menu.controller_rumble);
                    if (!menu.controller_rumble) Rumble::Clear();
                }
            }
            ImGui::BeginDisabled(!menu.controller_rumble);
            if (ImGui::SliderInt("Rumble strength", &menu.rumble_strength, 0, 100,
                                 "%d%%", ImGuiSliderFlags_AlwaysClamp) && !authoring)
                Rumble::strength.store(menu.rumble_strength);
            const bool strength_edited = ImGui::IsItemDeactivatedAfterEdit();
            ImGui::EndDisabled();
            if (toggled || strength_edited)
                menu_status = save_settings() ? "Controls saved" : "Controls save FAILED";
            const bool swap_start = ImGui::Checkbox("Swap Start and Select", &menu.swap_start_select);
            hover_help("Exchanges Start and Select during gameplay and pause. The title screen and ocarina keep Start.");
            const bool swap_shoulders = ImGui::Checkbox("Swap L/R with ZL/ZR###swap_shoulders", &menu.swap_shoulders);
            if (swap_start || swap_shoulders) {
                if (!authoring) {
                    ControlSwap::start_select = menu.swap_start_select;
                    ControlSwap::shoulders = menu.swap_shoulders;
                }
                menu_status = save_settings() ? "Controls saved" : "Controls save FAILED";
            }
            if (ImGui::Checkbox("Use controller deadzones only", &menu.controller_deadzones_only)) {
                if (!authoring) StickControls::controller_deadzones_only = menu.controller_deadzones_only;
                menu_status = save_settings() ? "Controls saved" : "Controls save FAILED";
            }
            hover_help("Removes the game's extra deadzone from both sticks. Set each deadzone in Configure controller / keyboard. Increase it slightly if the stick drifts.");
            if(ImGui::Checkbox("Use stick-click controls",&menu.stick_click_controls)) {
                if (!authoring) StickControls::Configure(menu.stick_click_controls);
                menu_status=save_settings()?"Controls saved":"Controls save FAILED";
            }
            help_text((std::string(zl)+": Item I. "+zr+": Item II." + " Right stick click: first-person / pictograph. Left stick click: hide / show minimap. Bind stick clicks in the controller configuration.").c_str());
            const auto fire_label = std::string("Fire with ") + shoulder[menu.swap_shoulders ? 3 : 1] +
                                    " while aiming###shoulder_fire";
            if (ImGui::Checkbox(fire_label.c_str(), &menu.shoulder_fire)) {
                if (!authoring) StickControls::shoulder_fire = menu.shoulder_fire;
                menu_status = save_settings() ? "Controls saved" : "Controls save FAILED";
            }
            hover_help("Hold the firing shoulder to draw the equipped bow or Hookshot and release to fire. Press it to take a pictograph or throw readied Zora fins with Better 3rd person aiming. The other right shoulder keeps its item shortcuts while aiming.");
            if(ImGui::Checkbox("Switch pause tabs with right stick",&menu.right_stick_tabs)) {
                if (!authoring) MenuPageSwitch::right_stick_tabs = menu.right_stick_tabs;
                menu_status=save_settings()?"Controls saved":"Controls save FAILED";
            }
            hover_help("Flick left or right to move one tab. Return the stick toward center before the next flick.");
            if(ImGui::Checkbox("Hide item menu button prompts",&menu.player_hud.hide_menu_prompts)) {
                if (!authoring) HudAdjustments::hide_menu_prompts.store(menu.player_hud.hide_menu_prompts);
                menu_status=save_settings()?"Controls saved":"Controls save FAILED";
            }
            hover_help("Hides the bottom button hints on Items, Masks and Gear. Tabs and Items / Map navigation remain visible.");
            if(ImGui::Checkbox("Single-screen game instructions",&menu.single_screen_text)) {
                if (!authoring) SingleScreenText::enabled.store(menu.single_screen_text);
                menu_status=save_settings()?"Text setting saved":"Text setting save FAILED";
            }
            help_text("Updates game instructions for the selected controls and a single screen. Applies when a message is next opened.");
        };
        const auto brown_panel_darkness = [&]() {
            auto& darkness = menu.inventory_menu.background_darkness;
            float percent = darkness * 100.f;
            const bool changed = ImGui::SliderFloat("Brown panel darkness",&percent,0.f,100.f,"%.0f%%",ImGuiSliderFlags_AlwaysClamp);
            hover_help("Darkens the brown Majora panel on Items, Masks and Gear.");
            if (changed) darkness = percent / 100.f;
            return changed;
        };
        const auto general_controls=[&]() {
            if(!player_menu && ImGui::TreeNode("Pause menu")) {
                if (brown_panel_darkness()) {
                    if (!authoring) NativeInventory::background_darkness = menu.inventory_menu.background_darkness;
                    menu_status = save_settings() ? "Pause settings saved" : "Pause settings save FAILED";
                }
                if(ImGui::TreeNode("Bottom vignette")) {
                    auto& v=menu.inventory_menu.help.vignette;
                    bool changed=ImGui::Checkbox("Enabled",&v.enabled);
                    changed|=RelativeValue("Width",v.width,origin.inventory_menu.help.vignette.width,LayoutUnit::Scale,0,100);
                    changed|=RelativeValue("Height",v.height,origin.inventory_menu.help.vignette.height,LayoutUnit::Scale,1,240);
                    changed|=ImGui::SliderFloat("Opacity",&v.opacity,0,1,"%.2f",ImGuiSliderFlags_AlwaysClamp);
                    if(ImGui::Button("Reset vignette")){v={};v.width=origin.inventory_menu.help.vignette.width;v.height=origin.inventory_menu.help.vignette.height;changed=true;}
                    if(changed) {
                        if (!authoring) MenuHelp::ApplyVignette(v);
                        menu_status=save_settings()?"Pause settings saved":"Pause settings save FAILED";
                    }
                    ImGui::TreePop();
                }
                auto& duration=menu.inventory_menu.selection_grow_seconds;
                if(ImGui::SliderFloat("2D selection grow duration",&duration,0.f,1.f,"%.3f s",ImGuiSliderFlags_AlwaysClamp)) {
                    if (!authoring) PauseIconFocus::seconds=duration;
                    menu_status=save_settings()?"Pause settings saved":"Pause settings save FAILED";
                }
                hover_help("Time for a highlighted 2D icon on Items, Masks or Gear to grow or shrink. Zero restores native selection.");
                auto& speed=menu.inventory_menu.equip_speed;
                if(ImGui::SliderFloat("Item and mask equip speed",&speed,NativeMenuRate::MinEquipSpeed,NativeMenuRate::MaxEquipSpeed,"%.2fx",ImGuiSliderFlags_AlwaysClamp)) {
                    if (!authoring) NativeMenuRate::equip_speed=speed;
                    menu_status=save_settings()?"Pause settings saved":"Pause settings save FAILED";
                }
                hover_help("How fast an item or mask travels to its button. The cursor becomes available when the equip finishes. 1x uses the original speed.");
                ImGui::TreePop();
            }
            static QString shader_reset_error;
            if(ImGui::Button("Reset shader cache") && edit_profile()) {
                const auto error=ShaderCacheReset::Request(state.directory);
                shader_reset_error=error;
                menu_status=error.isEmpty()?"Shader cache reset scheduled.":error;
            }
            if (ImGui::IsItemHovered()) {
                if (ShaderCacheReset::Pending(state.directory))
                    restart_help("Shader cache reset scheduled. Shaders will rebuild as you play.");
                else if (ShaderCacheReset::completed.load())
                    hover_help("Shader cache reset complete. Shaders will rebuild as you play.");
                else
                    restart_help("Clears this game's shader and pipeline caches. Shaders will rebuild as you play, which may temporarily increase stuttering. Saves, settings and texture packs are kept.");
            }
            if(!shader_reset_error.isEmpty())
                ImGui::TextWrapped("%s",shader_reset_error.toUtf8().constData());
            startup_hint_control();
            if(ImGui::Checkbox("Show frame rate",&menu.show_performance))
                save_settings();
            settings_size_control();
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(ANDROID)
            if (Translation::PreviewActive()) {
                const auto language = FanText::mounted.load();
                ImGui::Text("Language preview: %s", language ? FanText::Names[language] : "English");
                ImGui::TextWrapped("Launch normally to return to your saved language and translation settings.");
                return;
            }
#endif
            constexpr int languages[]={1,2,5,3,4}; // Native CFG language IDs.
            const bool european = Region::active_title == Region::Europe;
            const bool translated = Region::active_title == Region::USA && Translation::active.load();
            int selected=0;
            for(int i=0;i<(european ? 5 : 3);++i)if(PlayerSettings::game_language.load()==languages[i])selected=i;
            if (Region::active_title == Region::Japan)
                ImGui::TextUnformatted("Game language: Japanese");
            else if(ImGui::Combo(translated ? "Saved game language" : "Game language",&selected,european ? "English\0Français\0Español\0Deutsch\0Italiano\0" : "English\0Français\0Español\0") && edit_profile()) {
                PlayerSettings::game_language.store(languages[selected]);
                PlayerSettings::game_language_status.store(1);
                PlayerSettings::set_game_language.store(languages[selected]);
            }
            if (Region::active_title != Region::Japan)
                restart_help("Choose the game's language. Settings menus remain in English.");
            if(PlayerSettings::game_language_status.load()==3)
                ImGui::TextWrapped("Could not save the game language. Try selecting it again.");
            if (Region::active_title != Region::USA) return;
            ImGui::SeparatorText("Fan translation");
#ifndef ANDROID
            if(ImGui::Button("Import translation folder...") && edit_profile()) Translation::import_requested.store(true);
            restart_help("Import a translation pack for the USA cartridge.");
#endif
            static Translation::LanguageChoice fan_language;
            static unsigned translation_revision=0;
            static bool translation_enabled=false, translation_installed=false;
            const auto revision=Translation::preferences_revision.load();
            const auto directory=state.directory.toStdString();
            if(translation_revision!=revision) {
                translation_enabled=Translation::Requested(directory);
                translation_installed=Translation::Installed(directory);
                fan_language=Translation::PreferredLanguage(directory);
                translation_revision=revision;
            }
            ImGui::BeginDisabled(!translation_installed && !translation_enabled);
            bool requested = translation_enabled;
            if(ImGui::Checkbox("Use imported translation",&requested) && edit_profile()) {
                translation_enabled = requested;
                if(Translation::SetEnabled(directory,translation_enabled))
                    menu_status="Translation preference saved.";
                else {
                    translation_enabled=Translation::Requested(directory);
                    menu_status="Translation could not be enabled. Import the folder again.";
                }
            }
            ImGui::EndDisabled();
            restart_help("Use the imported pack for game dialogue. Turn it off to return to your saved language.");
#ifndef ANDROID
            if (!translation_enabled || !translation_installed) return;
            static constexpr auto options = [] {
                std::array<const char*, FanText::Count + 1> names{"Auto-detect"};
                std::copy(FanText::Names.begin(), FanText::Names.end(), names.begin() + 1);
                return names;
            }();
            int next_language = fan_language.automatic ? 0 : int(fan_language.resolved) + 1;
            constexpr auto language_label = "Text, prompts, and artwork";
            const bool stack_label = ImGui::CalcItemWidth() + ImGui::GetStyle().ItemInnerSpacing.x +
                                     ImGui::CalcTextSize(language_label).x > ImGui::GetContentRegionAvail().x;
            if (stack_label) {
                ImGui::TextWrapped("%s", language_label);
                ImGui::SetNextItemWidth(-FLT_MIN);
            }
            if (ImGui::Combo(stack_label ? "##fan_language" : language_label, &next_language,
                             options.data(), int(options.size())) && edit_profile()) {
                std::optional<FanText::Language> manual;
                if (next_language) manual = static_cast<FanText::Language>(next_language - 1);
                if (Translation::SetLanguage(directory, manual)) {
                    fan_language=Translation::PreferredLanguage(directory);
                    menu_status="Translation saved.";
                } else menu_status="Could not save the translation language.";
            }
            restart_help("Choose the language for extra text, button prompts, and artwork. "
                         "Auto-detect matches the imported translation when possible and uses English otherwise.");
#endif
        };
        const auto session_controls = [&]() {
            ImGui::Separator();
            if(ImGui::Button("Resume"))ToggleOverlay();
            ImGui::SameLine();
            if(ImGui::Button("Quit game")) PlayerSettings::quit.store(true);
        };
        namespace PR = ProjectRestoration;
        const auto pack = Translation::active.load();
        const bool supported_title = authoring || Region::Supported(Region::active_title);
        const bool compatible_dialogue = supported_title && (!pack || FanText::mounted != FanText::Off);
        const bool popup_support = supported_title && (!pack || pack->SupportsNotebook());
        const auto project_toggle = [&](PR::Feature feature, const char* label, const char* help) {
            if (ImGui::Checkbox(label, &menu.project_restoration[feature]))
                save_settings();
            restart_help(help);
        };
        const auto dialogue_help = [](const char* description, const char* warning) {
            if (!ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled) || !ImGui::BeginTooltip())
                return;
            ImGui::PushTextWrapPos(ImGui::GetFontSize() * 32.f);
            ImGui::TextUnformatted(description);
            if (warning)
                ImGui::TextUnformatted(warning);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        };
        const auto qol_controls=[&]() {
            ImGui::SeparatorText("Controls");
            bool changed = ImGui::Checkbox("Better 3rd person aiming", &menu.free_aim);
            hover_help("Hold target without locking on to aim the bow, Hookshot or Deku bubbles. Aim with the right stick, gyro or mouse. Move with the left stick on foot. On horseback the left stick is inactive while aiming the bow. Third-person camera settings apply. As Zora Link, hold target and release B with the fins raised to stay in third person. B alone uses normal left-stick aiming. Press B again or use the firing shoulder if enabled to throw. Keep holding target through the catch to ready the fins again. Release target to lower them without throwing.");
            if (menu.free_aim) {
                ImGui::Indent();
                changed |= ImGui::Checkbox("Disable Z-targeting while aiming", &menu.disable_aim_lock_on);
                hover_help("Aim at the target once, then track it yourself with the right stick or gyro. "
                           "This also applies when you start aiming while already locked on.");
                ImGui::Unindent();
            }
            changed |= ImGui::Checkbox("Faster Z-target recenter", &menu.fast_target_recenter);
            hover_help("Press Z-target with no target to swing the camera behind Link at OoT3D speed.");

            ImGui::SeparatorText("Reminders and interruptions");
            changed |= ImGui::Checkbox("Disable low-heart beeping", &menu.disable_low_health_beep);
            changed |= ImGui::Checkbox("Disable Tatl reminders", &menu.disable_tatl_reminders);
            hover_help("Hide regular D-pad reminders. Forced dialogue and notebook alarms still appear. See Classic Tatl for extra 3DS hints.");

            // Show the override without changing the player's separate approach preference.
            ImGui::BeginDisabled(menu.disable_bomber_rumors);
            bool stop_approach = menu.disable_bomber_rumors || menu.disable_bomber_approach;
            if (ImGui::Checkbox("Bombers don't approach automatically", &stop_approach)) {
                menu.disable_bomber_approach = stop_approach;
                changed = true;
            }
            ImGui::EndDisabled();
            dialogue_help("Stops Bombers from running up to offer rumors. You can still talk to them yourself.",
                          menu.disable_bomber_rumors ? "Already covered by Bombers don't share rumors in Restoration." : nullptr);

            ImGui::SeparatorText("Project Restoration");
            ImGui::BeginDisabled(menu.classic_saving);
            changed |= ImGui::Checkbox("Save prompt after rewind", &menu.restoration_save_prompt);
            ImGui::EndDisabled();
            dialogue_help("You still confirm whether to return to the First Day. This adds a second question "
                          "after Link falls, asking whether to save. Turn it off to continue to dawn without "
                          "saving. Classic saving overrides this choice and saves automatically.", nullptr);
            if (menu.classic_saving)
                ImGui::TextDisabled("Classic saving automatically saves after the rewind.");
            project_toggle(PR::Elegy, "Faster Elegy of Emptiness *",
                           "After the first performance each session, the game skips the song replay. "
                           "Statues appear faster, and Stone Tower blocks start moving sooner and travel faster.");
            project_toggle(PR::Soaring, "Faster Song of Soaring *",
                           "The first performance each session plays in full. After that, the warp map opens "
                           "as soon as you finish the notes. You still choose your destination.");
            const bool classic_popups = menu.classic_notebook_popups && popup_support;
            ImGui::BeginDisabled(classic_popups);
            project_toggle(PR::Notebook, "Faster Notebook transitions *",
                           "Shortens the pauses when the Bomber's Notebook opens to show an update.");
            ImGui::EndDisabled();
            if (classic_popups)
                ImGui::TextDisabled("Classic pop-ups skip the Notebook animation.");
            project_toggle(PR::Hints, "Fewer distractions *",
                           "Pauses Bomber hints near the Rosa Sisters. Bombers can still approach you elsewhere.");

            ImGui::Separator();
            if (ImGui::Button("Reset to defaults")) {
                RestorationPresets::ResetQol(menu);
                changed = true;
            }
            hover_help("Restores only the options on this tab.");
            ImGui::TextUnformatted("* = Restart required");
            if (changed) {
                if (!authoring) {
                    ClassicSaving::restoration_save_prompt = menu.restoration_save_prompt;
                    ThirdPersonAim::enabled = menu.free_aim;
                    ThirdPersonAim::disable_lock_on = menu.disable_aim_lock_on;
                    TargetRecenter::enabled = menu.fast_target_recenter;
                    Music::disable_low_health_beep = menu.disable_low_health_beep;
                    TatlReminders::disabled = menu.disable_tatl_reminders;
                    BomberApproach::disabled = menu.disable_bomber_approach;
                }
                menu_status = save_settings() ? "QOL settings saved" : "QOL save FAILED";
            }
        };
        const auto difficulty_controls=[&]() {
            bool changed = false;
            auto& options = menu.difficulty;
            const auto* current = DifficultyPresets::Current(options);
            if (ImGui::BeginCombo("Preset##difficulty", current ? current->name : "Custom")) {
                for (const auto& preset : DifficultyPresets::Choices) {
                    const bool selected = current == &preset;
                    if (ImGui::Selectable(preset.name, selected)) {
                        options = preset.settings;
                        changed = true;
                    }
                    if (selected)
                        ImGui::SetItemDefaultFocus();
                    hover_help(preset.description);
                }
                ImGui::EndCombo();
            }
            hover_help("Replaces all settings on this tab. Changing individual settings can show Custom.");
            const unsigned prices = options.double_prices ? options.price_multiplier : 1;
            if (!authoring && prices != Prices::multiplier.load())
                ImGui::TextDisabled("Restart the game to apply price changes.");

            constexpr auto drop_help =
                "100% keeps normal drops, 50% gives each loose pickup a one-in-two chance to appear, and 0% disables it. "
                "Ammo includes arrows, bombs, Deku sticks and Deku nuts. Chests and direct rewards are unchanged.";
            const auto drop_slider = [&](const char* label, int& rate, const char* description = nullptr) {
                // Rates are tenths. Zero precision hides the leading zero at 0%.
                changed |= ImGui::SliderInt(label, &rate, 0, 10, "%.0d0%%", ImGuiSliderFlags_NoInput);
                if (description) help_text(description);
                else if (player_menu) hover_help(drop_help);
            };
            if (ImGui::CollapsingHeader("Damage")) {
                changed |= ImGui::SliderInt("General damage taken",&options.damage_multiplier,1,16,"%dx",ImGuiSliderFlags_AlwaysClamp);
                const auto inherited = "Same as general (" + std::to_string(options.damage_multiplier) + "x)";
                changed |= ImGui::SliderInt("Boss damage taken", &options.boss_damage_multiplier, 0, 16,
                                            options.boss_damage_multiplier ? "%dx" : inherited.c_str(),
                                            ImGuiSliderFlags_AlwaysClamp);
                help_text("Boss attacks use this value alone, including Goht's rocks and lightning and "
                          "Odolwa's fire ring and bugs. Regular enemies still use general damage. "
                          "Move fully left to use the general multiplier.");
                changed|=ImGui::Checkbox("Weaker enhanced defense",&options.weaker_enhanced_defense);
                hover_help("Once earned, enhanced defense reduces incoming damage by 25% instead of 50%. Damage rounds to the nearest health unit before the general or boss multiplier applies.");
                changed |= ImGui::Checkbox("Weaker Gilded Sword", &options.weaker_gilded_sword);
                hover_help("Reduces damage from 3× to 2× (same as the Razor Sword).");
                changed |= ImGui::Checkbox("Weaker Great Fairy's Sword", &options.weaker_great_fairy_sword);
                hover_help("Reduces damage from 4× to 3× (same as the unmodified Gilded Sword).");
            }
            if (ImGui::CollapsingHeader("Magic")) {
                constexpr const char* magic_labels[] = {"1.00x", "1.25x", "1.50x", "1.75x", "2.00x"};
                int quarters = MagicConsumption::Quarters(options.magic_consumption_multiplier);
                if (ImGui::SliderInt("Magic consumption multiplier", &quarters, 4, 8,
                                     magic_labels[quarters - 4], ImGuiSliderFlags_NoInput)) {
                    options.magic_consumption_multiplier = quarters / 4.f;
                    changed = true;
                }
                hover_help("Increases magic costs and continuous drain. Fractional costs carry over "
                           "between uses. Free actions, refills and unlimited magic are unaffected.");
                constexpr const char* spin_labels[] = {
                    "Off", "0.5x", "1x", "1.5x", "2x", "2.5x", "3x", "3.5x", "4x",
                };
                static_assert(std::size(spin_labels) == MagicConsumption::MaxQuickSpinUnits + 1);
                auto& spin_units = options.quick_spin_magic_units;
                changed |= ImGui::SliderInt("Quick spin magic cost", &spin_units, 0,
                                            MagicConsumption::MaxQuickSpinUnits, spin_labels[spin_units],
                                            ImGuiSliderFlags_NoInput);
                hover_help("Off keeps quick spins free. 1x costs the same as a charged spin. "
                           "The magic consumption multiplier also applies. "
                           "Without enough magic, you still perform a regular spin.");
            }
            if (ImGui::CollapsingHeader("Healing")) {
                const auto healing_slider = [&](const char* label, int& hearts, int minimum = 1) {
                    changed |= ImGui::SliderInt(label, &hearts, minimum, 20, hearts == 1 ? "%d heart" : "%d hearts",
                                                ImGuiSliderFlags_AlwaysClamp);
                };
                healing_slider("Red potion healing", options.red_potion_hearts);
                help_text("Hearts restored, up to your maximum health.");
                healing_slider("Blue potion healing", options.blue_potion_hearts);
                help_text("Hearts restored, up to your maximum health. Blue potions still refill magic.");
                healing_slider("Bottled fairy healing", options.bottled_fairy_hearts);
                help_text("Hearts restored, up to your maximum health, when a bottled fairy is released or revives you.");
                healing_slider("Temple fairy healing", options.temple_fairy_hearts, 0);
                help_text("Each Stray Fairy collected in a temple restores 3 hearts by default. "
                          "At 0, fairies still count toward the temple total.");
            }
            if (ImGui::CollapsingHeader("Drops")) {
                drop_slider("Ammo drop %", options.ammo_drop_rate);
                drop_slider("Heart drop %", options.heart_drop_rate);
                drop_slider("Magic drop %", options.magic_drop_rate);
                if (!player_menu) ImGui::TextWrapped("%s", drop_help);
                changed|=ImGui::Checkbox("Disable fairy drops",&options.disable_fairy_drops);
            }
            if (ImGui::CollapsingHeader("Time and death")) {
                const char* format = options.hours_lost_on_death == 0 ? "Off" :
                                     options.hours_lost_on_death == 1 ? "%d hour" : "%d hours";
                changed |= ImGui::SliderInt("Time lost on death", &options.hours_lost_on_death, 0,
                                            DeathPenalties::MaxHoursLost, format, ImGuiSliderFlags_AlwaysClamp);
                help_text("Advances the clock when you continue after dying. Reaching the final dawn ends "
                          "the world. Fairy revivals, falls into pits and deaths on the Moon are unaffected. "
                          "World ends on death takes priority.");
                changed|=ImGui::Checkbox("Fast time",&options.fast_time);
                help_text("Uses the first-cycle clock speed (50% faster than normal), including faster time with Inverted Song of Time. Song of Double Time is unchanged.");
                changed|=ImGui::Checkbox("Stop time in dungeons",&options.stop_time_in_dungeons);
                hover_help("Pauses the three-day clock inside the four main temples and their boss rooms. Time resumes when you leave.");
                changed|=ImGui::Checkbox("World ends on death",&options.world_ends_on_death);
            }
            if (ImGui::CollapsingHeader("Economy")) {
                drop_slider("Rupee drop %", options.rupee_drop_rate);
                drop_slider("Special rupee drop %", options.special_rupee_drop_rate,
                            "Applies to Light Arrow bonuses, Like Likes, Wallmasters, Floormasters, "
                            "the Takkuri and Dodongos in Termina Field, and ReDeads in Ikana Castle. "
                            "Each rupee gets one roll. Stolen pickups are always returned.");
                changed |= ImGui::Checkbox("Cap repeat chest rewards at 5 rupees", &options.limit_repeat_chest_rupees);
                help_text("Collect the full amount the first time. After a time reset, the same chest gives at most "
                          "5 rupees. Only chests opened with this option on are recorded.");
                changed |= ImGui::Checkbox("Reduce Curiosity Shop payouts", &options.reduce_curiosity_payouts);
                help_text("Water, bugs and fish sell for 5 rupees, potions, milk and fairies for 10, and Poes for 25. "
                          "Other offers stay the same.");
                changed |= ImGui::Checkbox("Reduce Light Arrow rewards", &options.reduce_light_arrow_rewards);
                help_text("When a Light Arrow kill would turn an enemy's drop into a purple rupee (50), "
                          "it drops a blue rupee (5) instead. Special rupee drop % applies to both amounts.");
                changed|=ImGui::Checkbox("Lose rupees on death",&options.lose_rupees_on_death);
                help_text("Lose all carried rupees when you die. Bank savings are unaffected.");
                changed|=ImGui::Checkbox("Increase purchase prices and fees",&options.double_prices);
                restart_help("Multiplies purchase prices and fees by the selected amount.");
                ImGui::BeginDisabled(!options.double_prices);
                changed|=ImGui::SliderInt("Price multiplier",&options.price_multiplier,2,3,"%dx",ImGuiSliderFlags_AlwaysClamp);
                restart_help("All-Night Mask, Biggest Bomb Bag upgrade and Chateau Romani cost at most 500 rupees.");
                ImGui::EndDisabled();
            }
            if (ImGui::CollapsingHeader("Harder minigames")) {
                auto& minigames = options.harder_minigames;
                bool enabled = minigames.enabled;
                if (ImGui::Checkbox("Enabled##harder_minigames", &enabled)) {
                    minigames.SetEnabled(enabled);
                    changed = true;
                }
                hover_help("Turn off harder minigames without losing your selections.");
                ImGui::Separator();
                ImGui::BeginDisabled(!minigames.enabled);
                changed |= ImGui::Checkbox("Deku Playground", &minigames.deku_playground);
                help_text("Finish in under 45 seconds on Day 1, 40 on Day 2, and 35 on Day 3. "
                          "Platforms move 25% faster and are 15% narrower in both directions. "
                          "Re-enter the playground to apply size changes.");
                changed |= ImGui::Checkbox("Honey & Darling", &minigames.honey_darling);
                help_text("Starting next round, you get 30 seconds for Bombchu Gallery (Day 1), 25 for Basket Bomb (Day 2), and 17 for Target Shooting (Day 3).");
                changed |= ImGui::Checkbox("Koume's Boat Cruise", &minigames.koume_targets);
                help_text("Score at least 30 hits and beat your record to win. "
                          "Targets circle Koume, swing in a semicircle, or teleport once per second. "
                          "Circling targets have a 50% chance of moving 15% faster. "
                          "Hidden targets can't be hit. The round ends on the tenth hit on Koume.");
                changed |= ImGui::Checkbox("Town Shooting Gallery", &minigames.town_shooting_gallery);
                help_text("Each game shuffles the 15 waves and keeps their original Octorok positions. "
                      "Octoroks dive one second sooner, giving you 60 seconds before penalties.");
                changed |= ImGui::Checkbox("Swamp Shooting Gallery", &minigames.swamp_shooting_gallery);
                help_text("Starting next round, you get 72 seconds instead of 100. Scoring and prize requirements stay the same.");
                changed |= ImGui::Checkbox("Spirit House", &minigames.spirit_house);
                help_text("Starting next round, defeat the four Poe Sisters in 2 minutes instead of 3.");
                changed |= ImGui::Checkbox("Swordsman's School", &minigames.swordsman_school);
                help_text("On the expert course, each pair of logs stays up for 4 seconds instead of 6. Applies from the next pair.");
                changed |= ImGui::Checkbox("Doggy Racetrack", &minigames.doggy_racetrack);
                help_text("Each race shuffles the dogs' speeds. Third place refunds your bet. Fourth or worse loses it. "
                          "Finish first and win at least 150 Rupees for the bonus prize.");
                changed |= ImGui::Checkbox("Treasure Chest Shop", &minigames.treasure_chest_shop);
                help_text("Starting next round, you get 35 seconds instead of 45 to open the chest.");
                changed |= ImGui::Checkbox("Romani Ranch", &minigames.romani_ranch);
                help_text("Aliens move toward the barn 75% faster and no longer appear on the minimap. The Inverted Song of Time still slows them down.");
                changed |= ImGui::Checkbox("Fisherman's Jumping Game", &minigames.fisherman);
                help_text("Score 22 points in 60 seconds. The flame has a 20% chance to move midair after "
                          "you jump off a torch island and a separate 50% chance when you land in the center. "
                          "Neither switch sends it back to the island you just left.");
                changed |= ImGui::Checkbox("Beaver Race", &minigames.beaver_race);
                help_text("The 20-ring race starts with 31 seconds (29 on rematches). "
                          "The 25-ring race starts with 25 seconds (21 on rematches). Each ring adds 3 seconds.");
                ImGui::EndDisabled();
            }
            if (changed) {
                if (!authoring)
                    ApplyDifficultyModifiers(options);
                menu_status = save_settings() ? "Difficulty saved" : "Difficulty save FAILED";
            }
        };
        const auto cheats_controls=[&] {
#ifndef __ANDROID__
            ImGui::TextWrapped("NOTE: Some cheats may not work with DekUI");
            if(ImGui::Button("Open Azahar cheats"))PlayerSettings::open_cheats.store(true);
            ImGui::Separator();
#endif
            using namespace SimpleCheats;
            const bool available=ready.load();
            ImGui::TextWrapped("Buttons apply once. Infinite cheats last for this session. Changes to your inventory can be saved with the game.");
            if(!available)ImGui::TextWrapped("Load a save in the supported Restoration build to use cheats.");
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
            if (!player_menu) {
                bool poe = PoePreview::enabled.load();
                const bool supported = PoePreview::ready.load();
                ImGui::BeginDisabled(!supported);
                if (ImGui::Checkbox("Spawn a Poe at the Laundry Pool", &poe))
                    PoePreview::enabled = poe;
                ImGui::EndDisabled();
                if (!supported)
                    ImGui::TextWrapped("Poe preview unavailable for this room version.");
                else if (poe)
                    ImGui::TextWrapped("Enter from South Clock Town. Re-enter to respawn it. "
                                       "Session only. Changes take effect on entry.");
            }
#endif
            ImGui::BeginDisabled(!available);
            for(unsigned i=0;i<Count;++i) {
                if (player_menu && (i == ForgetLullaby || i == ResetOwlStatues))
                    continue;
                if(i==0)ImGui::SeparatorText("Health, magic and rupees");
                if(i==Masks)ImGui::SeparatorText("Inventory and gear");
                if(i==DungeonKeys)ImGui::SeparatorText("Dungeon inventory");
                const bool current_dungeon=i==RemoveDungeonMap||i==RemoveDungeonCompass;
                const bool needs_bombers = i == ResetBomberMembership &&
                                           ClassicBombers::status != ClassicBombers::Status::On;
                if (i == CleanSwamp)
                    ImGui::SeparatorText("Koume and graveyard rewards");
                if (i == ResetBomberMembership) {
                    ImGui::SeparatorText("Bombers");
                    bool one_catch = one_bomber.load();
                    if (ImGui::Checkbox("Catch one Bomber to win", &one_catch))
                        one_bomber = one_catch;
                    hover_help("Your next catch wins hide-and-seek as human or Deku Link. "
                               "Works with or without Classic Bombers Quest. Session only.");
                    if (needs_bombers)
                        ImGui::TextWrapped("To reset membership, enable Classic Bombers Quest and restart the game.");
                }
                ImGui::BeginDisabled((current_dungeon && !dungeon_ready.load()) || needs_bombers);
                if(ImGui::Button(Labels[i]))Queue(Action(i));
                ImGui::EndDisabled();
                hover_help(Help[i]);
            }
            ImGui::EndDisabled();
            bool cruise = one_koume_hit.load();
            ImGui::BeginDisabled(!available && !cruise);
            if (ImGui::Checkbox("Win Koume's boat game with one hit", &cruise))
                one_koume_hit = cruise;
            hover_help("Hit the hanging target once to finish the cruise with a winning score. "
                       "Session only. Saving keeps your score and prize.");
            ImGui::EndDisabled();
            bool chest = reveal_grave_chest.load();
            ImGui::BeginDisabled(!available && !chest);
            if (ImGui::Checkbox("Reveal Dampe's Big Poe chest", &chest))
                reveal_grave_chest = chest;
            hover_help("Enable before entering the grave on the Final Night. Open the chest without "
                       "digging or fighting the Big Poe. Session only. Saving keeps the prize.");
            ImGui::EndDisabled();
            if (cruise || chest)
                ImGui::TextWrapped("To test the swap, enable Classic Koume and graveyard rewards "
                                   "on a file where neither prize has been collected.");
            if (!player_menu) {
                ImGui::SeparatorText("Bomber's Notebook");
                const bool testing = NotebookRows::Now() < NotebookRows::replay_until.load();
                ImGui::BeginDisabled(testing || !NativeNotebook::enabled || !NotebookRows::enabled);
                if (ImGui::Button("Stress test Event Notes rows (15 seconds)")) {
                    NotebookRows::StartCapture(true);
                    state.row_capture_pending = true;
                }
                ImGui::EndDisabled();
                ImGui::TextWrapped("Scroll down in expanded Event Notes until the first heading is offscreen. "
                                   "Start the test, close F1 and leave the cursor still. Reopen F1 after "
                                   "15 seconds to save notebook-row-capture.txt.");
                if (NotebookRows::replay_until.load())
                    ImGui::Text("%s — %u row refreshes", testing ? "Recording" : "Finished",
                                NotebookRows::replay_count.load());
            }
            ImGui::SeparatorText("Deku Shrine");
            bool butler = always_deku_butler.load();
            ImGui::BeginDisabled(!available && !butler);
            if (ImGui::Checkbox("Deku Butler always available", &butler))
                always_deku_butler = butler;
            hover_help("Enable before entering the shrine. Leave and re-enter to race again. "
                       "Session only. Saving keeps earned rewards.");
            ImGui::EndDisabled();
            ImGui::SeparatorText("Town Shooting Gallery");
            bool one_hit = one_town_hit.load();
            ImGui::BeginDisabled(!available && !one_hit);
            if (ImGui::Checkbox("Hit one red Octorok to win", &one_hit))
                one_town_hit = one_hit;
            hover_help("The next red hit ends the game with a perfect score of 50. Blue hits still cost time. "
                       "Session only. Saving keeps your score and any rewards.");
            ImGui::EndDisabled();
            ImGui::SeparatorText("Spider Houses");
            bool one_token = one_skulltula.load();
            ImGui::BeginDisabled(!available && !one_token);
            if (ImGui::Checkbox("One Gold Skulltula token gives all 30", &one_token))
                one_skulltula = one_token;
            hover_help("Pick up a token in the Swamp or Oceanside Spider House to reach 30 in that house. "
                       "Talk to the owner for the normal reward. Session only. Saving keeps the count.");
            ImGui::EndDisabled();
            ImGui::SeparatorText("Movement");
            bool moon=moon_jump.load();
            ImGui::BeginDisabled(!available&&!moon);
            if(ImGui::Checkbox("Moon jump (hold L + A)",&moon))moon_jump=moon;
            hover_help("Hold L + A to rise; release to fall normally. Session only. Inactive during pause, locked actions and cutscenes.");
            ImGui::EndDisabled();
            ImGui::SeparatorText("Infinite resources");
            for(unsigned i=0;i<9;++i) {
                const U32 bit=1u<<i;
                bool on=(continuous.load()&bit)!=0;
                // Enabled cheats can always be turned off, even on the title screen.
                ImGui::BeginDisabled(!available&&!on);
                const char* label=i<7?Ammunition[i].label:i==7?"Infinite health":"Infinite magic";
                if(ImGui::Checkbox(label,&on)) {
                    if(on)continuous.fetch_or(bit);else continuous.fetch_and(~bit);
                }
                hover_help(i<7?"Keeps this ammo stocked while you own the item. Turning it off stops refills.":
                    "Refills to your current capacity. Turning it off stops refills.");
                ImGui::EndDisabled();
            }
            if(ImGui::Button("Turn off all infinite cheats"))continuous=0;
            if(pending.load())ImGui::TextUnformatted("Queued — resume the game to apply.");
            else if(result.load()==1)ImGui::TextUnformatted("Cheat applied.");
            else if(result.load()==-1)ImGui::TextUnformatted("Not applied: load a supported game save first.");
            else if(result.load()==-2)ImGui::TextUnformatted("Not applied: enter a temple first.");
        };
        const auto restoration_controls=[&] {
            namespace Presets = RestorationPresets;
            using Style = Presets::Style;
            const bool unsupported =
                !authoring && ClassicBombers::status == ClassicBombers::Status::Unsupported;
            const auto fairy_status = ClassicFairies::status.load();
            const bool unavailable = !authoring && fairy_status == ClassicFairies::Status::Unsupported;
            const Presets::Availability support{compatible_dialogue, !unsupported, !unavailable, popup_support};
            const char* language_help = pack && !compatible_dialogue && supported_title
                ? "Select the pack's language in the Fan translation settings, then restart."
                : nullptr;
            const auto apply_preset = [&](Style style) {
                Presets::Apply(menu, style, support);
                if (!authoring)
                    ApplyLiveRestorations(menu);
                menu_status = save_settings() ? "Restoration settings saved" : "Restoration save FAILED";
            };
            const auto current = Presets::Current(menu, support);
            constexpr const char* labels[] = {"MM3D style", "Project Restoration", "Restoration+",
                                              "Classic", "Custom"};
            if (ImGui::BeginCombo("Preset *", labels[static_cast<unsigned>(current)])) {
                for (auto style : {Style::MM3D, Style::Project, Style::Plus, Style::Classic}) {
                    if (ImGui::Selectable(labels[static_cast<unsigned>(style)], current == style))
                        apply_preset(style);
                    if (current == style)
                        ImGui::SetItemDefaultFocus();
                    if (style == Style::Classic)
                        hover_help("Enables all available N64 restorations.\n"
                                   "Some restorations undo quality-of-life improvements introduced in the remake. "
                                   "Adjust individual settings to suit your preferences.");
                    else if (style == Style::Plus)
                        hover_help("Adds more restorations while keeping QOL features from MM3D");
                    else if (style == Style::Project)
                        hover_help("Enables Project Restoration by leoetlino and turns off all Classic options. "
                                   "Recommended for first-time players.");
                    else
                        hover_help("Restores vanilla MM3D gameplay while keeping some quality-of-life features "
                                   "from Project Restoration, such as D-pad shortcuts for masks and the ocarina.");
                }
                ImGui::EndCombo();
            }
            hover_help("Presets also set the Project Restoration options and Bombers don't approach "
                       "automatically in QOL. Restart the game to apply starred changes.");
            ImGui::PushTextWrapPos(0.f);
            ImGui::TextDisabled("Additional Project Restoration options are available under QOL.");
            ImGui::PopTextWrapPos();
            if (!authoring && PR::incompatible)
                ImGui::TextWrapped("Project Restoration settings could not be applied to this game version.");
            if (ImGui::CollapsingHeader("Project Restoration")) {
                ImGui::Indent();

                ImGui::SeparatorText("Saving");
                if (ImGui::Checkbox("Activate owl statues with a sword or stick", &menu.sword_activate_owls)) {
                    if (!authoring)
                        ApplyLiveRestorations(menu);
                    save_settings();
                }
                hover_help("Check a closed owl to read its inscription. Strike it with a sword or Deku Stick to activate it. "
                           "Then use Talk to save, including on your first visit. Turn this off to use Talk "
                           "for both activation and saving. Quill statues ignore strikes.");

                ImGui::SeparatorText("Movement and transformations");
                project_toggle(PR::Deku, "Deku hopping *",
                               "Deku Link reaches running speed more quickly. You need less of a running start "
                               "to carry speed into your first hop across water.");
                project_toggle(PR::Goron, "Goron rolling *",
                               "Hold A and move to roll, then release A to stop. You can still tap A to start "
                               "rolling and tap it again to stop.");
                project_toggle(PR::Zora, "Zora swimming *",
                               "Hold A to swim fast without using magic.");

                ImGui::SeparatorText("Songs");
                project_toggle(PR::Inverted, "Inverted Song of Time *",
                               "The song slows the clock to one-third of normal speed. MM3D uses half speed. "
                               "A few timed events keep half speed so characters stay on schedule.");

                ImGui::SeparatorText("Gameplay");
                project_toggle(PR::Platforms, "Moving platforms *",
                               "Platforms in Deku Palace and Woodfall Temple start moving before you land on "
                               "them. Watch their paths to time your flight.");
                project_toggle(PR::Ice, "Ice Arrows *",
                               "Freeze more water surfaces in Great Bay Temple and some outdoor areas. "
                               "Hides target sparkles and the blue tint that marks which Octoroks you can freeze.");
                project_toggle(PR::Glitches, "Classic glitches *",
                               "Brings back two optional tricks. The Infinite Sword Glitch keeps the sword's hitbox "
                               "active between swings. Ocarina diving lets you sink underwater by pulling out the ocarina.");

                ImGui::SeparatorText("Audio");
                project_toggle(PR::HeartSound, "Heart Piece sound *",
                               "Plays the Heart Container sound when a fourth Piece of Heart completes a new heart. "
                               "You gain the same amount of health either way.");

                ImGui::SeparatorText("Bosses");
                project_toggle(PR::Odolwa, "Odolwa *",
                               "Removes the giant eye and makes Odolwa attack more often. He spends less time "
                               "blocking, and hits can land during more of his attacks. "
                               "Only the center Deku Flower remains. Deku Nuts stun him for 2 seconds. "
                               "Below 8 HP, he has a 75% chance to spin when eligible.");
                project_toggle(PR::Goht, "Goht *",
                               "Removes the giant eye and its cutscene. When Goht falls, you can keep attacking "
                               "his body without stopping to aim at a separate target.");
                project_toggle(PR::Gyorg, "Gyorg *",
                               "Removes the giant eye and the first stun cutscene. The camera stops turning "
                               "automatically during the fight. Also fixes cases where Link could get stuck after an attack.");
                project_toggle(PR::Twinmold, "Twinmold *",
                               "Hits toward stunning Red Twinmold carry over when it burrows. Throws deal more "
                               "damage, and Giant Link moves faster, so the fight takes fewer repetitions.");
                project_toggle(PR::Keeta, "Captain Keeta *",
                               "Captain Keeta moves 50% faster during the chase, leaving you less time to catch up.");
                ImGui::Unindent();
            }

            ImGui::SeparatorText("Bomber's Notebook");
            ImGui::BeginDisabled(unsupported && !menu.classic_bombers);
            if (ImGui::Checkbox("Classic Bombers Quest *", &menu.classic_bombers))
                save_settings();
            ImGui::EndDisabled();
            hover_help("Restores the original way to obtain the Bombers' Notebook.");
            if (unsupported)
                ImGui::TextWrapped("Classic Bombers Quest requires compatible game dialogue.");
            if (ImGui::Checkbox("Classic Bomber locations *", &menu.classic_bomber_locations))
                save_settings();
            hover_help("Restores the Bombers' original hiding places.");
            if (!authoring && menu.classic_bomber_locations && ClassicBomberLocations::requested &&
                !ClassicBomberLocations::enabled)
                ImGui::TextWrapped("This setting requires compatible Clock Town scenes.");
            ImGui::BeginDisabled(unsupported && !menu.disable_bomber_rumors);
            if (ImGui::Checkbox("Bombers don't share rumors *", &menu.disable_bomber_rumors))
                save_settings();
            ImGui::EndDisabled();
            dialogue_help("Stops Bombers from running up to share rumors. Talk to them to hear their "
                          "usual greetings and learn about the Bombers. Jim still offers hide-and-seek.",
                          unsupported ? "This setting requires compatible Bomber dialogue." : nullptr);
            ImGui::BeginDisabled(!popup_support && !menu.classic_notebook_popups);
            if (ImGui::Checkbox("Classic Bomber's Notebook pop-ups *", &menu.classic_notebook_popups))
                save_settings();
            ImGui::EndDisabled();
            dialogue_help("Shows rumors, events, and people you meet in a textbox "
                          "without opening the Notebook.",
                          pack && !popup_support ? "This translation uses incompatible Notebook messages." : nullptr);

            ImGui::SeparatorText("Clock Town");
            if (ImGui::Checkbox("Classic bank location *", &menu.classic_bank))
                save_settings();
            hover_help("Moves the bank back to West Clock Town and restores the rear wall of the Clock Tower.");
            if (!authoring && menu.classic_bank && ClassicBank::requested && !ClassicBank::enabled)
                ImGui::TextWrapped("Classic bank location could not verify the game files. The bank remains in South Clock Town.");

            ImGui::SeparatorText("Time and saving");
            if(ImGui::Checkbox("Classic saving",&menu.classic_saving)) {
                if (!authoring) ClassicSaving::enabled=menu.classic_saving;
                save_settings();
            }
            hover_help("Automatically saves when Song of Time starts a new cycle. Owl statues create a temporary save; resuming consumes it while your permanent cycle save remains. Saving at an owl statue only returns you to the title screen if a save from a Song of Time reset already exists. Feather statues disappear when the area reloads. When disabled, use Save prompt after rewind in QOL to choose whether to save.");
            const auto saving_status=ClassicSaving::Status();
            if(!saving_status.empty())ImGui::TextWrapped("%s",saving_status.c_str());
            if (ImGui::Checkbox("Classic Song of Soaring *", &menu.classic_soaring))
                save_settings();
            hover_help("Restores where and how you learn the Song of Soaring.");
            if (!authoring && menu.classic_soaring && ClassicSoaring::requested && !ClassicSoaring::enabled)
                ImGui::TextWrapped("Classic Song of Soaring requires compatible game scenes.");
            if(ImGui::Checkbox("Classic Song of Double Time",&menu.classic_double_time)) {
                if (!authoring) ClassicDoubleTime::enabled=menu.classic_double_time;
                save_settings();
            }
            hover_help("Replace the time selector with a Yes/No question to advance to the next dawn (6 AM) or night (6 PM). On the final night, time cannot advance further.");

            ImGui::BeginDisabled(!compatible_dialogue && !menu.classic_tatl);
            if (ImGui::Checkbox("Classic Tatl *", &menu.classic_tatl))
                save_settings();
            ImGui::EndDisabled();
            dialogue_help("Removes Tatl's extra hints and tutorial added in MM3D.", language_help);
            if (!authoring && menu.classic_tatl && ClassicTatl::requested &&
                !ClassicTatl::enabled && compatible_dialogue)
                ImGui::TextWrapped("Classic Tatl requires compatible dialogue.");

            ImGui::SeparatorText("Dungeons");
            if (ImGui::Checkbox("Classic Boss Warps", &menu.classic_boss_warps)) {
                if (!authoring)
                    ClassicBossWarps::enabled = menu.classic_boss_warps;
                save_settings();
            }
            hover_help("You must defeat the boss to unlock the warp at the temple entrance. "
                       "It stays unlocked across cycles. Re-enter the entrance room to apply changes.");
            if (ImGui::Checkbox("Classic Stray Fairies *", &menu.classic_stray_fairies))
                save_settings();
            hover_help("Restores the original locations of 2 Stray Fairies in Woodfall Temple and 1 in Snowhead Temple.");
            if (!authoring && menu.classic_stray_fairies && ClassicStrayFairies::requested &&
                !ClassicStrayFairies::enabled)
                ImGui::TextWrapped("Classic Stray Fairies requires compatible temple scenes.");


            if (ImGui::Checkbox("Classic Deku Palace *", &menu.classic_deku_palace))
                save_settings();
            hover_help("Removes the shortcut added in MM3D and restores the original route through Deku Palace.");
            if (!authoring && menu.classic_deku_palace && ClassicDekuPalace::requested &&
                !ClassicDekuPalace::enabled)
                ImGui::TextWrapped("Classic Deku Palace requires compatible game scenes.");

            if (ImGui::Checkbox("Classic Deku Shrine *", &menu.classic_deku_shrine))
                save_settings();
            hover_help("Replaces the metal gates in the Deku Butler's maze with walls of fire and hides the minimap throughout the shrine.");
            if (!authoring && menu.classic_deku_shrine && ClassicDekuShrine::requested &&
                !ClassicDekuShrine::enabled)
                ImGui::TextWrapped("Classic Deku Shrine requires compatible game files and CPU JIT.");

            if (ImGui::Checkbox("Classic Beneath the Well *", &menu.classic_well))
                save_settings();
            hover_help("Restores the original trade requirements.");
            if (!authoring && menu.classic_well && ClassicWell::requested && !ClassicWell::enabled)
                ImGui::TextWrapped("Classic Beneath the Well requires a compatible game version.");

            ImGui::SeparatorText("Rewards");
            if (ImGui::Checkbox("Classic Goron Elder *", &menu.classic_goron_elder))
                save_settings();
            hover_help("Restores the Goron Elder's original location for each day.");
            if (!authoring && menu.classic_goron_elder && ClassicGoronElder::requested &&
                !ClassicGoronElder::enabled)
                ImGui::TextWrapped("Classic Goron Elder requires compatible winter scenes.");

            if (ImGui::Checkbox("Classic Anju and Kafei *", &menu.classic_anju_kafei))
                save_settings();
            hover_help("Restores schedule and requirements for Anju and Kafei.");
            if (!authoring && menu.classic_anju_kafei && ClassicAnjuKafei::requested) {
                if (!ClassicAnjuKafei::room_key)
                    ImGui::TextWrapped("The room key change requires compatible game scripts and dialogue.");
                if (!ClassicAnjuKafei::handoff)
                    ImGui::TextWrapped("The Final Day change requires compatible game scripts and Notebook data.");
            }
            if (ImGui::Checkbox("Classic Oceanside Spider House *", &menu.classic_spider_house))
                save_settings();
            hover_help("Restores the original reward conditions.");
            ImGui::BeginDisabled(!compatible_dialogue && !menu.classic_stone_mask);
            if (ImGui::Checkbox("Classic Stone Mask *", &menu.classic_stone_mask))
                save_settings();
            ImGui::EndDisabled();
            dialogue_help("Restores Shiro's original location.", language_help);
            if (!authoring && menu.classic_stone_mask && ClassicStoneMask::requested &&
                !ClassicStoneMask::enabled && compatible_dialogue)
                ImGui::TextWrapped("Classic Stone Mask requires compatible game scenes and dialogue.");

            if (ImGui::Checkbox("Classic Koume and graveyard rewards", &menu.classic_koume_rewards)) {
                if (!authoring)
                    ClassicKoume::enabled = menu.classic_koume_rewards;
                save_settings();
            }
            hover_help("Restores the original rewards. "
                       "Each save keeps its reward order after the first prize.");

            // Always let the player clear a preference saved with a different language.
            ImGui::BeginDisabled(unavailable && !menu.classic_fairy_rewards);
            if (ImGui::Checkbox("Classic Great Fairy rewards", &menu.classic_fairy_rewards)) {
                if (!authoring)
                    ClassicFairies::enabled = menu.classic_fairy_rewards;
                save_settings();
            }
            ImGui::EndDisabled();
            hover_help("Restores the original Great Fairy rewards. Changes apply outside the fountain. "
                       "An upgraded meter may be partially filled after reloading.");
            if (unavailable) {
                ImGui::TextWrapped("Classic Great Fairy rewards are unavailable for this game or language.");
            } else if (!authoring && fairy_status == ClassicFairies::Status::Pending) {
                ImGui::TextWrapped("Fairy rewards will update when you resume normal play outside the fountain.");
            }

            ImGui::Separator();
            if (ImGui::Button("Reset to defaults"))
                apply_preset(Style::Project);
            hover_help("Restores defaults here and under QOL > Project Restoration. Turns off Classic options.");
            ImGui::TextUnformatted("* = Restart required");
        };
        const auto actor_distance_control=[&] {
            if(ImGui::SliderFloat("Enemy / NPC draw distance",&menu.actor_draw_distance,1.f,3.f,"%.2fx",ImGuiSliderFlags_AlwaysClamp)) {
                if (!authoring) ActorDrawDistance::multiplier.store(ActorDrawDistance::Clamp(menu.actor_draw_distance));
                save_settings();
            }
            hover_help("Extends the native visibility distance for loaded enemies and NPCs. 1x is original; up to 3x. Keeps native fades and room rules. Does not load actors from other rooms or change attack ranges. May reduce performance; some actors have their own distance limits.");
            if(ImGui::SliderFloat("Vegetation / prop draw distance",&menu.prop_draw_distance,1.f,3.f,"%.2fx",ImGuiSliderFlags_AlwaysClamp)) {
                if (!authoring) PropDrawDistance::multiplier.store(ActorDrawDistance::Clamp(menu.prop_draw_distance));
                save_settings();
            }
            hover_help("Extends draw distance for Stray Fairies and their bubbles, chests, owl and feather statues, beehives, lily pads, palms, bushes, grouped vegetation, Deku flowers, wooden signs, Gossip Stones, liftable rocks and bombable boulders. 1x is original. Higher values may reduce performance. Room and dense vegetation limits still apply.");
        };
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        const auto keyboard_controls=[&]() {
            auto& o=menu.file_select;
            bool changed=false;
            if(ImGui::TreeNode("Name keyboard")) {
                auto& pose=o.keyboard;
                changed|=RelativeValue("X",pose.x,origin.file_select.keyboard.x);
                changed|=RelativeValue("Y",pose.y,origin.file_select.keyboard.y);
                changed|=RelativeValue("Scale",pose.scale,origin.file_select.keyboard.scale,LayoutUnit::Scale);
                changed|=RelativeValue("Cursor X offset",pose.cursor_x,origin.file_select.keyboard.cursor_x);
                changed|=RelativeValue("Cursor Y offset",pose.cursor_y,origin.file_select.keyboard.cursor_y);
                changed|=ImGui::ColorEdit3("Shadow color",o.keyboard_shadow_color.data());
                changed|=ImGui::ColorEdit3("Name caret color",o.keyboard_caret_color.data());
                changed|=ImGui::ColorEdit3("Name field lines color",o.keyboard_line_color.data());
                if(ImGui::Button("Reset keyboard and cursor placement")) {pose=origin.file_select.keyboard;changed=true;}
                ImGui::TreePop();
            }
            return changed;
        };
#endif
        if(player_menu) {
        using namespace PlayerSettings;
        if(ImGui::BeginTabBar("Settings")) {
            if(ImGui::BeginTabItem("General")) {
                general_controls();
                session_controls();
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Graphics")) {
                interpolation_control();
                actor_distance_control();
                int factor = authoring ? frontend_defaults->value("Renderer/resolution_factor").toInt() : resolution.load();
                if(ImGui::SliderInt("Internal resolution",&factor,1,9,"%dx")) {
                    if (authoring) frontend_defaults->insert("Renderer/resolution_factor", factor);
                    else set_resolution.store(factor);
                }
                scene_color_controls();
                fog_control();
                frontend_checkbox("VSync", "Renderer/use_vsync", vsync, set_vsync);
                frontend_checkbox("Remember compiled shaders", "Renderer/use_disk_shader_cache", cache, set_cache);
                restart_help("Saves compiled shaders for future sessions.");
                ImGui::BeginDisabled(menu.interpolation_60fps);
                frontend_checkbox("Hardware shaders", "Renderer/use_hw_shader", hardware_shaders, set_hardware_shaders);
                ImGui::EndDisabled();
                help_text(menu.interpolation_60fps
                    ? "Controlled by the selected 60 FPS method. Choose GPU or CPU above."
                    : "Runs vertex shaders on the GPU. Leave off to remove stuttering at cost of higher performance demands.");
                frontend_checkbox("Async shader compilation", "Renderer/async_shader_compilation", async_shaders, set_async_shaders);
                restart_help("Compiles shaders in the background. Some graphics may be missing while shaders compile.");
                frontend_checkbox("Use custom textures", "Utility/custom_textures", textures, set_textures);
                hover_help("Load a compatible texture pack from your texture folder.");
#ifndef __ANDROID__
                if(ImGui::Button("Open texture folder"))open_textures.store(true);
                restart_help("Install or replace texture pack files in this folder.");
                if(ImGui::Button("Toggle fullscreen"))fullscreen.store(true);
#endif
                frame_rate_status();
                ImGui::EndTabItem();
            }
            if(ImGui::BeginTabItem("Camera")){camera_controls();ImGui::EndTabItem();}
            if(ImGui::BeginTabItem("HUD")){hud_controls();ImGui::EndTabItem();}
            if(ImGui::BeginTabItem("Difficulty")){difficulty_controls();ImGui::EndTabItem();}
            if(ImGui::BeginTabItem("Restoration")){restoration_controls();ImGui::EndTabItem();}
            if(ImGui::BeginTabItem("QOL")){qol_controls();ImGui::EndTabItem();}
#ifndef __ANDROID__
            // Opt-in support tools for packaged builds. Never persist this flag in
            // presentation.json or expose the editor's game-modifying controls.
            static const bool diagnostics_enabled =
                qEnvironmentVariable("DEKUI_DIAGNOSTICS") == QStringLiteral("1");
            if(diagnostics_enabled && ImGui::BeginTabItem("Diagnostics")) {
                ImGui::TextWrapped("Build: %s", Common::g_scm_rev);
                const bool capturing = InterpolationPerformance::pending.load();
                ImGui::BeginDisabled(capturing);
                if(ImGui::Button("Capture performance (30 seconds)")) {
                    LOG_INFO(Render_Vulkan,
                        "Interpolation diagnostic configuration build={} mode={} resolution={}x "
                        "hardware_shaders={} async_shaders={} vsync={} "
                        "actor_distance={} prop_distance={}",
                        Common::g_scm_rev,
                        !menu.interpolation_60fps ? "original" :
                            menu.interpolation_cpu_vertices ? "cpu" : "gpu",
                        resolution.load(), hardware_shaders.load(), async_shaders.load(),
                        vsync.load(),
                        menu.actor_draw_distance, menu.prop_draw_distance);
                    InterpolationPerformance::Start(CameraMidpoint::enabled.load(),
                                                    CameraMidpoint::present_60.load());
                }
                ImGui::EndDisabled();
                ImGui::TextWrapped(capturing ? "Capture pending or active." : "Ready to capture.");
                ImGui::TextWrapped("Starts after 3 seconds. Close F1 and reproduce the slowdown for 30 seconds. Keep graphics settings unchanged during each capture. Repeat in Original and CPU interpolation at the same resolution and scene.");
                ImGui::TextWrapped("The log includes display refresh rate, requested and effective FPS, skipped interpolation frames, repeated frames and Vulkan presentation rate.");
                ImGui::TextWrapped("Also records CPU work, replay batching, waits and supported GPU timestamps. Timings include diagnostic overhead and do not measure display latency. No game files or screenshots are captured. Nothing is uploaded.");
                const auto logs = FileUtil::GetUserPath(FileUtil::UserPath::LogDir);
                ImGui::TextWrapped("After capturing, quit the game and copy azahar_log.txt from:\n%s\nCopy it before launching again. Multiple captures in one launch share this log.", logs.c_str());
                ImGui::EndTabItem();
            }
#endif
            if (ImGui::BeginTabItem("Audio")) {
                audio_accuracy_controls();
                int level = authoring
                                ? qRound(100 * frontend_defaults->value("Audio/volume").toDouble())
                                : volume.load();
                if (ImGui::SliderInt("Volume", &level, 0, 100, "%d%%")) {
                    if (authoring)
                        frontend_defaults->insert("Audio/volume", level / 100.0);
                    else
                        set_volume.store(level);
                }
                mute_music_control();
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("Controls")) {
                text_controls();
                if (ImGui::Button("Configure controller / keyboard") && edit_profile())
                    PlayerSettings::controls.store(true);
#ifndef __ANDROID__
                if (ImGui::Button("Fullscreen shortcut...") && edit_profile())
                    PlayerSettings::fullscreen_shortcut.store(true);
                if (ImGui::Button("Custom textures shortcut...") && edit_profile())
                    PlayerSettings::textures_shortcut.store(true);
#endif
                help_text((minimap_help + " Game touchscreen input is disabled.").c_str());
                ImGui::EndTabItem();
            }
            if (ImGui::BeginTabItem("About")) {
                ImGui::TextUnformatted("DekUI " DEKUI_RELEASE_VERSION);
                ImGui::TextWrapped(
                    "Dekui uses Azahar and Project Restoration. It is not affiliated with Nintendo.");
#ifndef __ANDROID__
                if (ImGui::Button("Licenses and credits"))
                    about.store(true);
#endif
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }

        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        else {
            if (state.row_capture_pending &&
                NotebookRows::Now() >= NotebookRows::capture_until.load()) {
                QByteArray bytes;
                {
                    std::scoped_lock lock(NotebookRows::capture_mutex);
                    for (const auto& line : NotebookRows::capture_lines) {
                        bytes += QByteArray::fromStdString(line);
                        bytes += '\n';
                    }
                }
                if (bytes.isEmpty())
                    bytes = "No row hook observations during capture.\n";
                QSaveFile file(state.directory + "notebook-row-capture.txt");
                const bool ok = file.open(QIODevice::WriteOnly) &&
                                file.write(bytes) == bytes.size() && file.commit();
                state.status =
                    ok ? "Saved notebook-row-capture.txt" : "Row capture save FAILED";
                state.row_capture_pending = false;
            }
            if (ImGui::BeginTabBar("Editor settings")) {
                if (ImGui::BeginTabItem("General")) {
                    general_controls();
                    ImGui::Text("Running cartridge: %s",
                                Region::active_title == Region::Japan    ? "Japan"
                                : Region::active_title == Region::Europe ? "PAL (Europe)"
                                                                         : "USA");
                    int boot = static_cast<int>(dev_boot.load());
                    if (ImGui::Combo("Test region on next launch", &boot,
                                     "Normal startup\0USA\0PAL (Europe)\0Japan\0"))
                        dev_boot_request.store(boot);
                    restart_help(
                        "Boot the selected cartridge with your current editor settings and controls. Each prepared game keeps its own saves and language. Opening a specific cartridge overrides this selection.");
                    session_controls();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Graphics")) {
                    interpolation_control();
                    actor_distance_control();
                    fog_control();
                    if (ImGui::CollapsingHeader("HD Fonts")) {
                        font_control();
                    }
                    scene_color_controls();
                    depth_of_field_control();
                    ambient_occlusion_control();
                    frame_rate_status();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Camera")) {
                    camera_controls();
                    if (ImGui::CollapsingHeader("Experimental projection settings")) {
                        if (ImGui::Checkbox("16:9 camera / preserve HUD proportions (experimental)",
                                            &state.settings.widescreen)) {
                            Widescreen::enabled.store(state.settings.widescreen);
                            const bool saved =
                                QDir().mkpath(state.directory) &&
                                state.settings.Save(state.directory + "presentation.json");
                            state.status = saved ? "Widescreen setting saved"
                                                 : "Widescreen changed; settings save FAILED";
                        }
                        if (state.settings.widescreen) {
                            ImGui::Text("Top-screen draws corrected last frame: %u",
                                        Widescreen::corrected_draws.load());
                            if (!Widescreen::supported_layout.load())
                                ImGui::TextWrapped(
                                    "Requires a landscape top screen with stereoscopic 3D disabled.");
                            ImGui::TextWrapped(
                                "Keeps HUD and text centered at their original proportions. Check scene edges, menus and transitions; some full-screen effects may need exceptions.");
                        }
                        bool zoom_changed = ImGui::SliderFloat(
                            "Camera zoom out (experimental)", &state.settings.camera_zoom_out, 1.f,
                            1.5f, "%.2fx", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::SameLine();
                        if (ImGui::Button("Reset projection zoom")) {
                            state.settings.camera_zoom_out = 1.f;
                            zoom_changed = true;
                        }
                        if (zoom_changed) {
                            Widescreen::camera_zoom_out.store(state.settings.camera_zoom_out);
                            const bool saved =
                                QDir().mkpath(state.directory) &&
                                state.settings.Save(state.directory + "presentation.json");
                            state.status = saved ? "Camera zoom saved"
                                                 : "Camera zoom changed; settings save FAILED";
                        }
                        if (state.settings.camera_zoom_out > 1.f) {
                            ImGui::TextWrapped(
                                "Widens the world view; 1.00x restores the original FOV. Experimental depth-based filtering may miss effects or affect some UI. Objects may disappear near the edges.");
                            if (!Widescreen::supported_layout.load())
                                ImGui::TextWrapped(
                                    "Requires a landscape top screen with stereoscopic 3D disabled.");
                        }
                    }
                    if (ImGui::CollapsingHeader("Live game camera")) {
                        bool inspect = CameraLive::enabled.load();
                        if (ImGui::Checkbox("Inspect game camera", &inspect)) {
                            CameraLive::enabled.store(inspect);
                        }
                        const auto camera = CameraLive::GetSnapshot();
                        ImGui::TextWrapped("%s", camera.status);
                        if (camera.valid) {
                            ImGui::Text("Camera: %08X | FOV: %.2f deg | auxiliary: %.2f deg",
                                        camera.base, camera.fov, camera.auxiliary_fov);
                            ImGui::Text("Projection FOV: %.2f deg | near/far: %.2f / %.2f",
                                        camera.matrix_fov, camera.near_plane, camera.far_plane);
                            ImGui::Text("Eye: %.2f, %.2f, %.2f", camera.eye[0], camera.eye[1],
                                        camera.eye[2]);
                            ImGui::Text("Target: %.2f, %.2f, %.2f", camera.target[0],
                                        camera.target[1], camera.target[2]);
                        }
                    }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
                    if (ImGui::CollapsingHeader("Item pickup preview")) {
                        namespace Preview = HoldUpPreview;
                        using Phase = Preview::Phase;
                        const auto phase = Preview::phase.load();
                        const bool busy = phase == Phase::Pending || phase == Phase::Playing ||
                                          phase == Phase::Stopping;
                        ImGui::TextWrapped("Stand still as human Link. Preview closes F1 and opens the pickup "
                                           "textbox without granting the item. Dismiss the text to finish.");
                        ImGui::BeginDisabled(busy);
                        auto& selected = state.preview_item;
                        if (ImGui::BeginCombo("Item", Preview::Items[selected].name)) {
                            for (unsigned i = 0; i < std::size(Preview::Items); ++i) {
                                if (ImGui::Selectable(Preview::Items[i].name, selected == i))
                                    selected = i;
                                if (selected == i) ImGui::SetItemDefaultFocus();
                            }
                            ImGui::EndCombo();
                        }
                        ImGui::Checkbox("Repeat after dismissal", &state.repeat_preview);
                        const bool preview = ImGui::Button("Preview");
                        ImGui::SameLine();
                        const bool can_capture = LinkPoseCapture::interpolate_actors &&
                            !LinkPoseCapture::active && state.link_pose_path.isEmpty();
                        ImGui::BeginDisabled(!can_capture);
                        const bool capture = ImGui::Button("Preview and capture");
                        ImGui::EndDisabled();
                        ImGui::EndDisabled();
                        if (preview || capture) {
                            if (capture) {
                                state.link_pose_path = state.directory + "link-pose-" +
                                    QString::number(QDateTime::currentMSecsSinceEpoch()) + ".json";
                                LinkPoseCapture::Start(0);
                            }
                            Preview::Request(selected, state.repeat_preview, guest_frames.load());
                            overlay_visible = false;
                        }
                        if (phase == Phase::Pending || (phase == Phase::Playing && Preview::repeat)) {
                            ImGui::SameLine();
                            if (ImGui::Button(phase == Phase::Pending ? "Cancel" : "Stop repeating"))
                                Preview::Stop();
                        }
                        if (!LinkPoseCapture::interpolate_actors)
                            ImGui::TextWrapped("Enable actor interpolation under Camera midpoint prototype to capture.");
                        if (phase == Phase::Blocked)
                            ImGui::TextWrapped("Preview unavailable. Check that Link is idle and the game build is supported.");
                        if (phase == Phase::NoModel)
                            ImGui::TextWrapped("The pickup animation ran, but the item model wasn't ready to draw.");
                        if (!state.link_pose_path.isEmpty())
                            ImGui::TextWrapped("Recording actor skeletons to %s", state.link_pose_path.toUtf8().constData());
                    }
#endif
                    if (ImGui::CollapsingHeader("Camera midpoint prototype")) {
                        ImGui::BeginDisabled(!state.effect_capture_path.isEmpty());
                        if (ImGui::Button("Capture song effect (20 seconds)")) {
                            state.effect_capture_path =
                                state.directory + "song-effect-" +
                                QString::number(QDateTime::currentMSecsSinceEpoch()) + ".json";
                            EffectCapture::Start();
                        }
                        ImGui::EndDisabled();
                        ImGui::TextWrapped(
                            "Close F1, then play one song after the 3-second delay. Records shader values, texture references, draw state and geometry references. Repeat once per song.");
                        ImGui::Text("Effect draws: %u%s", EffectCapture::count.load(),
                                    EffectCapture::active.load() ? " (capture pending/active)"
                                                                 : "");
                        bool feedback = CameraMidpoint::suppress_transform_feedback.load();
                        if (ImGui::Checkbox("Disable transformation feedback (diagnostic)",
                                            &feedback))
                            CameraMidpoint::suppress_transform_feedback = feedback;
                        ImGui::TextWrapped(
                            "Temporary test: removes the captured scene-feedback effect from both native and intermediate frames while 60 FPS is enabled. Defaults off; not saved.");
                        bool enabled = CameraMidpoint::enabled.load();
                        if (ImGui::Checkbox("Show camera midpoint preview", &enabled)) {
                            CameraMidpoint::enabled = enabled;
                            ++CameraMidpoint::generation;
                        }
                        ImGui::BeginDisabled(LinkPoseCapture::active.load() ||
                                             !state.link_pose_path.isEmpty());
                        if (ImGui::Button("Capture actor skeletons (10 seconds)")) {
                            state.link_pose_path =
                                state.directory + "link-pose-" +
                                QString::number(QDateTime::currentMSecsSinceEpoch()) + ".json";
                            LinkPoseCapture::Start();
                        }
                        ImGui::EndDisabled();
                        ImGui::Text("Link poses: %u | sampled draws: %u",
                                    LinkPoseCapture::pose_count.load(),
                                    LinkPoseCapture::draw_count.load());
                        bool link = LinkPoseCapture::interpolate.load();
                        if (ImGui::Checkbox("Experimental human Link interpolation", &link)) {
                            LinkPoseCapture::interpolate = link;
                            ++LinkPoseCapture::interpolation_generation;
                            LinkPoseCapture::replaced_draws = 0;
                            LinkPoseCapture::replaced_bones = 0;
                        }
                        bool actors = LinkPoseCapture::interpolate_actors.load();
                        if (ImGui::Checkbox("Experimental NPC/enemy skeleton interpolation",
                                            &actors)) {
                            LinkPoseCapture::interpolate_actors = actors;
                            ++LinkPoseCapture::interpolation_generation;
                            LinkPoseCapture::replaced_draws = 0;
                            LinkPoseCapture::replaced_bones = 0;
                        }
                        ImGui::TextWrapped(
                            "Shared skeleton prototype: NPCs, enemies and other supported models. Ambiguous draws remain native. Not saved.");
                        ImGui::Text("Skeleton interpolated draws: %u | bone slots: %u",
                                    LinkPoseCapture::replaced_draws.load(),
                                    LinkPoseCapture::replaced_bones.load());
                        ImGui::TextWrapped(
                            "Requires midpoint preview or 60 Hz presentation. Human form only; matched body/skin transforms on intermediate frames. Unmatched equipment/effects stay native. Not saved.");
                        ImGui::TextWrapped(
                            "Read-only capture: starts after 3 seconds. Close F1 and keep the actor being tested visible for 10 seconds. Records Link and supported NPC skeletons plus draw palettes; NPC capture requires NPC/enemy interpolation enabled.");
                        bool present = CameraMidpoint::present_60.load();
                        if (ImGui::Checkbox("Experimental 60 Hz camera presentation", &present)) {
                            CameraMidpoint::present_60 = present;
                            ++CameraMidpoint::generation;
                            if (present) {
                                CameraMidpoint::enabled = true;
                                CameraMidpoint::native_preview = false;
                            }
                        }
                        ImGui::TextWrapped(
                            "Requires VSync. Camera interpolation with extra buffering latency; human Link has a separate toggle. Unknown draws, transitions and native 60 Hz menus fall back to normal rendering. Not saved.");
                        if (ImGui::Button("Capture rendered frame pair (3 second delay)"))
                            CameraMidpoint::capture_pair_at_us = InputLatency::Now() + 3000000;
                        ImGui::TextWrapped(
                            "Close F1 and keep rotating the camera. Saves midpoint/native images to the log folder; may briefly hitch during readback.");
                        if (ImGui::Button("Capture moving menu frame pair")) {
                            CameraMidpoint::capture_menu_motion_frame = 0;
                            CameraMidpoint::capture_menu_pair_at_us = InputLatency::Now() + 3000000;
                        }
                        ImGui::TextWrapped(
                            "Close F1, wait 3 seconds, then open Gear. Waits up to 20 seconds for horizontal menu motion and saves one midpoint/native image pair in the log folder. Readback may briefly hitch; use these images to inspect geometry, not frame pacing.");
                        if (CameraMidpoint::capture_menu_pair_at_us.load())
                            ImGui::TextUnformatted("Waiting for menu motion...");
                        ImGui::Text("Presented frame pairs: %u",
                                    CameraMidpoint::presented_pairs.load());
                        ImGui::TextWrapped("%s", CameraMidpoint::StatusText(
                                                     CameraMidpoint::presentation_status.load()));
                        bool native = CameraMidpoint::native_preview.load();
                        if (ImGui::Checkbox("Use current camera for comparison", &native))
                            CameraMidpoint::native_preview = native;
                        ImGui::Text("Copied draws: %u | rejected candidates: %u",
                                    CameraMidpoint::copied_draws.load(),
                                    CameraMidpoint::rejected_draws.load());
                        ImGui::Text("Using native camera: %u draws",
                                    CameraMidpoint::fallback_draws.load());
                        ImGui::TextWrapped(
                            "Developer preview in the upper right. Requires Hardware shaders. Replays supported world geometry at the midpoint camera; actors remain at their current animation pose. The inset omits HUD and unsupported draws. The 60 Hz toggle replaces the main scene on intermediate frames and replays supported HUD separately. Gameplay timing stays native. Not saved across restarts.");
                    }
                    if (ImGui::CollapsingHeader("Camera investigation")) {
                        ImGui::TextUnformatted("Form camera capture (Link/Goron/Zora/Deku)");
                        ImGui::TextWrapped(
                            "Start before reproducing a camera issue, then stop afterward. For Deku, include burrowing, flight, C-stick movement, petal release and landing.");
                        if (!MM3D::FormCamera::diagnostics.load()) {
                            if (ImGui::Button("Start form camera capture"))
                                MM3D::FormCamera::diagnostics.store(true);
                        } else {
                            if (ImGui::Button("Stop form camera capture"))
                                MM3D::FormCamera::diagnostics.store(false);
                            ImGui::SameLine();
                            ImGui::TextUnformatted("Recording until stopped");
                        }
                        ImGui::TextWrapped(
                            "Capture A while standing still, then B after moving only the camera or switching to first-person. Each capture waits 3 seconds so you can close F1, then records 10 guest frames. Keep the scene and Link's position the same. Reset camera zoom to 1.00x first.");
                        ImGui::InputText("Camera state note", state.camera_label,
                                         sizeof(state.camera_label));
                        ImGui::BeginDisabled(
                            CameraCapture::active.load() || !state.camera_capture_path.isEmpty() ||
                            CameraWriter::active.load() || !state.camera_writer_path.isEmpty());
                        for (const char* slot : {"A", "B"}) {
                            if (slot[0] == 'B')
                                ImGui::SameLine();
                            const std::string button = std::string("Capture ") + slot;
                            if (ImGui::Button(button.c_str())) {
                                state.camera_capture_label = QString::fromUtf8(state.camera_label);
                                state.camera_capture_path =
                                    state.directory + "camera-" + slot + "-" +
                                    QString::number(QDateTime::currentMSecsSinceEpoch()) + ".json";
                                CameraCapture::Start();
                            }
                        }
                        if (ImGui::Button("Capture camera orbit (20 seconds)")) {
                            state.camera_capture_label = QString::fromUtf8(state.camera_label);
                            state.camera_capture_path =
                                state.directory + "interpolation-" +
                                QString::number(QDateTime::currentMSecsSinceEpoch()) + ".json";
                            CameraCapture::StartInterpolation();
                        }
                        ImGui::TextWrapped(
                            "Wait 3 seconds after clicking, then rotate the camera for up to 20 seconds. Records timestamped game-camera readings and rendering candidates. Hardware shaders must be on to compare rendering matrices. Does not enable 60 FPS or alter game speed.");
                        if (ImGui::Button("Trace projection uploads")) {
                            state.camera_capture_label = QString::fromUtf8(state.camera_label);
                            state.camera_capture_path =
                                state.directory + "camera-uploads-" +
                                QString::number(QDateTime::currentMSecsSinceEpoch()) + ".json";
                            CameraCapture::Start(3, true);
                        }
                        if (ImGui::Button("Trace CPU camera writers")) {
                            state.camera_writer_path =
                                state.directory + "camera-writers-" +
                                QString::number(QDateTime::currentMSecsSinceEpoch()) + ".json";
                            CameraWriter::Start();
                        }
                        ImGui::EndDisabled();
                        ImGui::TextWrapped(
                            "CPU writer trace: close F1 within 3 seconds. Gameplay will slow for up to 10 seconds, then normal execution resumes. Finds writes matching the captured 45-degree projection, not a verified camera setter.");
                        if (CameraWriter::active.load() && ImGui::Button("Stop CPU writer trace"))
                            CameraWriter::Stop();
                        ImGui::TextWrapped("%s", CameraWriter::Status().toUtf8().constData());
                        ImGui::TextWrapped(
                            "Projection upload trace records command-buffer addresses for slots 0–3. It may briefly slow rendering. These addresses are not the CPU writer or camera object.");
                        if (CameraCapture::active.load() && ImGui::Button("Stop capture"))
                            CameraCapture::Stop();
                        ImGui::TextWrapped("%s", CameraCapture::Status().toUtf8().constData());
                        ImGui::TextWrapped(
                            "Exports automatically to %s. Captures contain shader constants, not verified camera addresses.",
                            state.directory.toUtf8().constData());
                    }
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("HUD")) {
                    hud_controls();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Difficulty")) {
                    difficulty_controls();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Controls")) {
                    text_controls();
                    if (ImGui::Button("Configure controller / keyboard"))
                        PlayerSettings::controls.store(true);
#ifndef __ANDROID__
                    if (ImGui::Button("Fullscreen shortcut..."))
                        PlayerSettings::fullscreen_shortcut.store(true);
                    if (ImGui::Button("Custom textures shortcut..."))
                        PlayerSettings::textures_shortcut.store(true);
#endif
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Restoration")) {
                    restoration_controls();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("QOL")) {
                    qol_controls();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Cheats")) {
                    cheats_controls();
                    ImGui::EndTabItem();
                }
                if (ImGui::BeginTabItem("Editor")) {
                    ImGui::TextUnformatted("MM3D presentation editor");
                    if (ImGui::CollapsingHeader("Settings backups")) {
                        if (ImGui::Button("Back Up Settings")) {
                            const auto backup = SettingsBackupPath(state.directory, "manual");
                            state.status = !backup.isEmpty() && state.settings.Save(backup)
                                               ? "Settings backed up to " + backup
                                               : "Settings backup FAILED";
                        }
                        static QString selected_backup;
                        const auto folder = state.directory + "settings-backups/";
                        const auto files = QDir(folder).entryList({"*.json"}, QDir::Files,
                                                                  QDir::Name | QDir::Reversed);
                        if (ImGui::BeginCombo("Backup",
                                              selected_backup.isEmpty()
                                                  ? "Choose a backup"
                                                  : selected_backup.toUtf8().constData())) {
                            for (const auto& name : files)
                                if (ImGui::Selectable(name.toUtf8().constData(),
                                                      name == selected_backup))
                                    selected_backup = name;
                            ImGui::EndCombo();
                        }
                        ImGui::BeginDisabled(selected_backup.isEmpty());
                        if (ImGui::Button("Restore Backup")) {
                            Settings restored;
                            const auto current = state.directory + "presentation.json";
                            const auto safety =
                                SettingsBackupPath(state.directory, "before-restore");
                            if (!restored.Load(folder + selected_backup))
                                state.status = "Invalid backup; nothing restored";
                            else if (safety.isEmpty() ||
                                     (QFile::exists(current) && !QFile::copy(current, safety)))
                                state.status =
                                    "Could not preserve current settings; nothing restored";
                            else if (!restored.Save(current))
                                state.status = "Restore FAILED";
                            else {
                                state.settings = restored;
                                ApplyPresentationSettings(state.settings);
                                state.status =
                                    "Settings restored. Reapply archive-based HUD changes from their sections if needed.";
                            }
                        }
                        ImGui::EndDisabled();
                        ImGui::TextWrapped(
                            "Dated backups are made after successful startup loads. Restore applies live settings and preserves the previous file first. Covers presentation settings; installed layout archives and separate notebook/profile files are not included.");
                    }

                    if (ImGui::CollapsingHeader("Minimap")) {
                        bool changed = ImGui::Checkbox("Show minimap", &state.settings.minimap);
                        changed |= RelativeValue("Minimap size", state.settings.minimap_scale,
                                                 origin.minimap_scale, LayoutUnit::Scale);
                        changed |= ImGui::SliderFloat(
                            "Minimap opacity", &state.settings.minimap_opacity, 0.f, 1.f, "%.2f");
                        changed |=
                            RelativeValue("Right margin", state.settings.minimap_right_margin,
                                          origin.minimap_right_margin);
                        changed |=
                            RelativeValue("Bottom margin", state.settings.minimap_bottom_margin,
                                          origin.minimap_bottom_margin);
                        changed |= parchment_controls();
                        if (changed) {
                            ApplyMinimapParchment(state.settings.minimap_parchment);
                            Minimap::enabled.store(state.settings.minimap);
                            Minimap::scale.store(state.settings.minimap_scale);
                            Minimap::opacity.store(state.settings.minimap_opacity);
                            NativeMinimap::right_margin.store(state.settings.minimap_right_margin);
                            NativeMinimap::bottom_margin.store(
                                state.settings.minimap_bottom_margin);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Minimap saved"
                                    : "Minimap settings save FAILED";
                        }
                        ImGui::TextWrapped(
                            "Moves the gameplay map to the top screen. Size, opacity and margins update immediately. Smaller margins move the map closer to the edge.");
                        ImGui::Text("Native map: %s | quads: %u",
                                    NativeMinimap::status.load() == 2   ? "active"
                                    : NativeMinimap::status.load() == 3 ? "guarded / no map"
                                                                        : "waiting",
                                    NativeMinimap::moved_quads.load());
                    }
                    if (ImGui::CollapsingHeader("Textboxes")) {
                        bool changed =
                            RelativeValue("Dialogue textbox scale", state.settings.dialogue_scale,
                                          origin.dialogue_scale, LayoutUnit::Scale);
                        changed |= ImGui::Checkbox("Fractional dialogue lettering",
                                                   &state.settings.fractional_dialogue_text);
                        hover_help(
                            "Keeps dialogue letters and their shadows at fractional pixel positions as the textbox scales.");
                        changed |= RelativeValue("Textbox Y", state.settings.dialogue_y,
                                                 origin.dialogue_y);
                        changed |=
                            RelativeValue("Textbox background width (shared)",
                                          state.settings.dialogue_background_width,
                                          origin.dialogue_background_width, LayoutUnit::Scale);
                        changed |=
                            RelativeValue("Advance icon X", state.settings.dialogue_indicator_x,
                                          origin.dialogue_indicator_x);
                        changed |=
                            RelativeValue("Advance icon Y", state.settings.dialogue_indicator_y,
                                          origin.dialogue_indicator_y);
                        auto& icon = state.settings.textbox_indicator;
                        if (Region::active_title == Region::Japan) {
                            changed |= ImGui::SliderFloat("Japanese advance icon Y offset",
                                                          &icon.japanese_y_offset, -64.f, 64.f,
                                                          "%+.1f px", ImGuiSliderFlags_AlwaysClamp);
                            hover_help(
                                "Adds to Advance icon Y for Japanese textboxes only. Set to zero to use the shared position.");
                        }
                        changed |= RelativeValue("Advance icon scale", icon.scale,
                                                 origin.textbox_indicator.scale, LayoutUnit::Scale);
                        changed |= ImGui::Checkbox("Stable textbox indicator", &icon.stable);
                        ImGui::BeginDisabled(!icon.stable);
                        changed |= RelativeValue("Stable indicator Y offset", icon.stable_y,
                                                 origin.textbox_indicator.stable_y);
                        ImGui::EndDisabled();
                        changed |= ImGui::Checkbox("Spring when advancing text", &icon.spring);
                        ImGui::BeginDisabled(!icon.spring);
                        changed |= ImGui::SliderFloat("Small size", &icon.small, .2f, 1.f, "%.2fx",
                                                      ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::SliderFloat("Spring height", &icon.big, 1.f, 1.8f,
                                                      "%.2fx", ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::SliderFloat("Spring speed", &icon.speed, .25f, 3.f,
                                                      "%.2fx", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::EndDisabled();
                        if (ImGui::Button("Reset textbox Y")) {
                            state.settings.dialogue_y = origin.dialogue_y;
                            changed = true;
                        }
                        if (ImGui::Button("Reset textbox scale")) {
                            state.settings.dialogue_scale = origin.dialogue_scale;
                            changed = true;
                        }
                        if (changed) {
                            DialogueScale::fractional_text.store(
                                state.settings.fractional_dialogue_text);
                            DialogueScale::scale.store(state.settings.dialogue_scale);
                            DialogueScale::y_offset.store(state.settings.dialogue_y);
                            DialogueScale::background_width.store(
                                state.settings.dialogue_background_width);
                            TextboxIndicator::Set(icon);
                            DialogueScale::indicator_x.store(state.settings.dialogue_indicator_x);
                            DialogueScale::indicator_y.store(state.settings.dialogue_indicator_y);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Textbox settings saved"
                                    : "Textbox settings save FAILED";
                        }
                        ImGui::TextWrapped(
                            "Background width applies to dialogue and menu descriptions, including Gear, Items, Masks, Maps, and item-giving screens. Scale and Y here affect dialogue; text wrapping is unchanged.");
                    }
                    if (ImGui::CollapsingHeader("Title screen")) {
                        bool changed = false;
                        const std::array<const char*, 4> names{"Logo", "Copyright", "Press Start",
                                                               "Loading icon"};
                        const std::array<GearMenu::Pose*, 4> poses{
                            &state.settings.startup.logo, &state.settings.startup.copyright,
                            &state.settings.startup.press_start,
                            &state.settings.startup.loading_icon};
                        const std::array<const GearMenu::Pose*, 4> original_poses{
                            &origin.startup.logo, &origin.startup.copyright,
                            &origin.startup.press_start, &origin.startup.loading_icon};
                        for (unsigned i = 0; i < poses.size(); ++i) {
                            if (ImGui::TreeNode(names[i])) {
                                auto& p = *poses[i];
                                changed |=
                                    RelativeValue("X", p.x, original_poses[i]->x,
                                                  i < 2 ? LayoutUnit::Model : LayoutUnit::Pixels);
                                changed |=
                                    RelativeValue("Y", p.y, original_poses[i]->y,
                                                  i < 2 ? LayoutUnit::Model : LayoutUnit::Pixels);
                                changed |= RelativeValue("Scale", p.scale, original_poses[i]->scale,
                                                         LayoutUnit::Scale);
                                if (i == 2) {
                                    changed |= ImGui::ColorEdit3(
                                        "Text color", state.settings.startup.press_color.data());
                                    changed |=
                                        ImGui::SliderInt("Pressed glow scale",
                                                         &state.settings.startup.press_glow_percent,
                                                         0, CounterFont::MaxPressGlowPercent,
                                                         "%d%%", ImGuiSliderFlags_AlwaysClamp);
                                }
                                if (ImGui::Button("Reset")) {
                                    p = *original_poses[i];
                                    if (i == 2) {
                                        state.settings.startup.press_color =
                                            origin.startup.press_color;
                                        state.settings.startup.press_glow_percent =
                                            origin.startup.press_glow_percent;
                                    }
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                        }
                        if (changed) {
                            NativeStartup::Apply(state.settings.startup);
                            if (inspection_paused.load())
                                step_requested.store(true);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Title screen settings saved"
                                    : "Title screen settings save FAILED";
                        }
                        ImGui::Text("Press Start: %s", NativeStartup::press_status.load() == 2
                                                           ? "routed to top"
                                                           : "waiting for title layout");
                        constexpr std::array<const char*, 3> states{"waiting for title model",
                                                                    "title model detected",
                                                                    "title model adjusted"};
                        ImGui::Text("Native hook: %s",
                                    states[std::min(NativeStartup::status.load(), 2u)]);
                        ImGui::TextWrapped(
                            "Positive X moves right; positive Y moves down. Logo and copyright offsets use model units (10 = 1 unit). Press Start offsets use native screen pixels from top-screen center X=200, Y=190. Loading icon offsets use native screen pixels from its original position.");
                    }
                    if (ImGui::CollapsingHeader("Shared brown backgrounds")) {
                        auto& o = state.settings.inventory_menu;
                        auto& give = state.settings.item_present;
                        ImGui::TextWrapped(
                            "Background Y, scale and shadow apply to all panels. The Items / Masks / Gear Y offset moves only those three backgrounds. Positive values move them down.");
                        bool changed = RelativeValue("Background Y", o.background.y,
                                                     origin.inventory_menu.background.y);
                        changed |= RelativeValue("Background scale", o.background.scale,
                                                 origin.inventory_menu.background.scale,
                                                 LayoutUnit::Scale);
                        changed |= RelativeValue("Shadow width", o.shadow_width,
                                                 origin.inventory_menu.shadow_width,
                                                 LayoutUnit::Scale, 0, LayoutLimit);
                        changed |= ImGui::SliderFloat("Shadow opacity", &o.shadow_opacity, 0.f, 1.f,
                                                      "%.2f", ImGuiSliderFlags_AlwaysClamp);
                        changed |= brown_panel_darkness();
                        changed |=
                            RelativeValue("Items / Masks / Gear background X", o.background.x,
                                          origin.inventory_menu.background.x);
                        changed |= RelativeValue("Items / Masks / Gear background Y offset",
                                                 o.background_y_offset, origin.inventory_menu.background_y_offset,
                                                 LayoutUnit::Pixels, -240.f, 240.f);
                        changed |= RelativeValue(
                            "Give Item background X", give.poses[NativeItemPresent::Background].x,
                            origin.item_present.poses[NativeItemPresent::Background].x);
                        if (ImGui::Button("Reset shared appearance")) {
                            o.background.y = origin.inventory_menu.background.y;
                            o.background_y_offset = origin.inventory_menu.background_y_offset;
                            o.background.scale = origin.inventory_menu.background.scale;
                            o.background_darkness = 0;
                            o.shadow_width = origin.inventory_menu.shadow_width;
                            o.shadow_opacity = 1;
                            changed = true;
                        }
                        if (changed) {
                            InventoryMenu::Apply(o);
                            NativeItemPresent::Apply(give);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Background settings saved"
                                    : "Background settings save FAILED";
                        }
                    }
                    if (ImGui::CollapsingHeader("Show Pictograph")) {
                        ImGui::PushID("show_pictograph");
                        constexpr std::array names{"Photo", "Confirm", "Return"};
                        bool changed =
                            ImGui::SliderInt("Dimness", &state.settings.show_pictograph_dimness, 0,
                                             100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::SliderInt(
                            "Fade duration", &state.settings.show_pictograph_fade_ms, 0,
                            ShowPictograph::MaxDurationMs, "%d ms", ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::SliderInt(
                            "Animation speed", &state.settings.show_pictograph_speed,
                            ShowPictograph::MinSpeed, ShowPictograph::MaxSpeed, "%d%%",
                            ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::SliderInt("Movement ease-out",
                                                    &state.settings.show_pictograph_ease_out, 0,
                                                    100, "%d%%", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::SetItemTooltip(
                            "Applies when opening or confirming. Return always moves at a constant speed.");
                        changed |= ImGui::SliderInt(
                            "Movement duration", &state.settings.show_pictograph_move_ms, 0,
                            ShowPictograph::MaxDurationMs, "%d ms", ImGuiSliderFlags_AlwaysClamp);
                        for (unsigned i = 0; i < names.size(); ++i) {
                            if (!ImGui::TreeNode(names[i]))
                                continue;
                            auto& pose = state.settings.show_pictograph[i];
                            changed |= RelativeValue("X", pose.x, origin.show_pictograph[i].x);
                            changed |= RelativeValue("Y", pose.y, origin.show_pictograph[i].y);
                            changed |=
                                RelativeValue("Scale", pose.scale, origin.show_pictograph[i].scale,
                                              LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                pose = origin.show_pictograph[i];
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (changed) {
                            ShowPictograph::Apply(state.settings.show_pictograph,
                                                  state.settings.show_pictograph_dimness,
                                                  state.settings.show_pictograph_fade_ms,
                                                  state.settings.show_pictograph_move_ms,
                                                  state.settings.show_pictograph_speed,
                                                  state.settings.show_pictograph_ease_out);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Show Pictograph settings saved"
                                    : "Show Pictograph settings save FAILED";
                        }
                        ImGui::PopID();
                    }
                    for (bool masks : {false, true})
                        if (ImGui::CollapsingHeader(masks ? "Select Mask" : "Give an item")) {
                            ImGui::PushID(masks ? "select_mask" : "give_item");
                            auto& o =
                                masks ? state.settings.mask_present : state.settings.item_present;
                            bool changed = ImGui::Checkbox(masks ? "Select Mask on top screen"
                                                                 : "Give an item on top screen",
                                                           &o.enabled);
                            if (ImGui::TreeNode("Button prompts")) {
                                changed |= RelativeValue(
                                    "Group X", o.help_pose.x,
                                    (masks ? origin.mask_present : origin.item_present)
                                        .help_pose.x);
                                changed |= RelativeValue(
                                    "Group Y", o.help_pose.y,
                                    (masks ? origin.mask_present : origin.item_present)
                                        .help_pose.y);
                                changed |= RelativeValue(
                                    "Group scale", o.help_pose.scale,
                                    (masks ? origin.mask_present : origin.item_present)
                                        .help_pose.scale,
                                    LayoutUnit::Scale);
                                changed |= RelativeValue(
                                    "Spacing", o.help_spacing,
                                    (masks ? origin.mask_present : origin.item_present)
                                        .help_spacing);
                                if (ImGui::Button("Reset prompts")) {
                                    const auto& base =
                                        masks ? origin.mask_present : origin.item_present;
                                    o.help_pose = base.help_pose;
                                    o.help_spacing = base.help_spacing;
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            const std::array<const char*, NativeItemPresent::Count> names{
                                "Background",
                                masks ? "Mask panel and icons" : "Item panel and icons",
                                "Right panel",
                                masks ? "Select Mask prompt" : "Select Item prompt",
                                "Return button",
                                "Confirm button",
                                "Description box"};
                            for (unsigned i = 0; i < NativeItemPresent::Count; ++i) {
                                if (i == NativeItemPresent::Background ||
                                    (masks && i == NativeItemPresent::Right))
                                    continue;
                                ImGui::PushID(int(i) + 1500);
                                if (ImGui::TreeNode(names[i])) {
                                    auto& p = o.poses[i];

                                    if (i == NativeItemPresent::Right)
                                        changed |= ImGui::Checkbox("Horizontal four-item panel",
                                                                   &o.horizontal);
                                    changed |= RelativeValue(
                                        "X", p.x,
                                        (masks ? origin.mask_present : origin.item_present)
                                            .poses[i]
                                            .x);
                                    changed |= RelativeValue(
                                        "Y", p.y,
                                        (masks ? origin.mask_present : origin.item_present)
                                            .poses[i]
                                            .y);
                                    changed |= RelativeValue(
                                        "Scale", p.scale,
                                        (masks ? origin.mask_present : origin.item_present)
                                            .poses[i]
                                            .scale,
                                        LayoutUnit::Scale);
                                    if (ImGui::Button("Reset")) {
                                        p = (masks ? origin.mask_present : origin.item_present)
                                                .poses[i];
                                        if (i == NativeItemPresent::Right)
                                            o.horizontal = false;
                                        changed = true;
                                    }
                                    ImGui::TreePop();
                                }
                                ImGui::PopID();
                            }
                            if (changed) {
                                if (masks)
                                    NativeItemPresent::ApplyMask(o);
                                else
                                    NativeItemPresent::Apply(o);
                                const bool saved =
                                    state.settings.Save(state.directory + "presentation.json");
                                state.status = saved
                                                   ? (masks ? "Select Mask settings saved"
                                                            : "Give an item settings saved")
                                                   : (masks ? "Select Mask settings save FAILED"
                                                            : "Give an item settings save FAILED");
                            }
                            ImGui::TextWrapped(
                                "Position and scale each part independently. Selection highlights and shadows follow their panel.");
                            ImGui::PopID();
                        }
                    if (ImGui::CollapsingHeader("Boss titles")) {
                        ImGui::PushID("boss_titles");
                        auto& scale = state.settings.boss_title_scale;
                        bool changed = RelativeValue("Scale", scale, origin.boss_title_scale,
                                                     LayoutUnit::Scale, .1f, 3.f);
                        if (ImGui::Button("Reset")) {
                            scale = origin.boss_title_scale;
                            changed = true;
                        }
                        if (changed) {
                            BossTitles::scale = scale;
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Boss title scale saved"
                                    : "Boss title scale save FAILED";
                        }
                        ImGui::PopID();
                    }
                    if (ImGui::CollapsingHeader("Banners")) {
                        constexpr const char* names[]{"New location banner", "Day / night banner"};
                        for (unsigned i = 0; i < 2; ++i) {
                            ImGui::PushID(int(i) + 1800);
                            if (ImGui::TreeNode(names[i])) {
                                auto& p = state.settings.banners.parts[i];
                                bool changed = false;
                                if (i == 0)
                                    changed |= ImGui::Checkbox(
                                        "Skip text entrance movement",
                                        &state.settings.banners.settled_location_text);
                                changed |= RelativeValue("Banner height", p.height,
                                                         origin.banners.parts[i].height,
                                                         LayoutUnit::Scale);
                                changed |=
                                    RelativeValue("Banner Y", p.y, origin.banners.parts[i].y);
                                changed |= ImGui::SliderFloat("Background brightness",
                                                              &p.brightness, 0, 1, "%.2f");
                                changed |= RelativeValue("Text scale", p.text_scale,
                                                         origin.banners.parts[i].text_scale,
                                                         LayoutUnit::Scale);
                                changed |= RelativeValue("Text X", p.text_x,
                                                         origin.banners.parts[i].text_x);
                                changed |= RelativeValue("Text Y offset", p.text_y,
                                                         origin.banners.parts[i].text_y);
                                if (ImGui::Button("Reset")) {
                                    p = origin.banners.parts[i];
                                    p.brightness = Banners::DefaultBrightness;
                                    if (i == 0)
                                        state.settings.banners.settled_location_text =
                                            origin.banners.settled_location_text;
                                    changed = true;
                                }
                                if (changed) {
                                    Banners::Apply(state.settings.banners);
                                    state.status =
                                        state.settings.Save(state.directory + "presentation.json")
                                            ? "Banner settings saved"
                                            : "Banner settings save FAILED";
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        ImGui::TextWrapped(
                            "Both backgrounds fill the widescreen width. Adjustments apply live; the original fades are preserved.");
                    }
                    if (ImGui::CollapsingHeader("Top-right item buttons")) {
                        auto& o = state.settings.hud_buttons;
                        bool changed = false;
                        changed |= RelativeValue("All button scale", o.scale,
                                                 origin.hud_buttons.scale, LayoutUnit::Scale);
                        changed |=
                            RelativeValue("A/B flip peak size", o.flip_peak,
                                          origin.hud_buttons.flip_peak, LayoutUnit::Scale, 1, 1.2f);
                        changed |= ImGui::Checkbox("Arrange X / Y / I / II in a diamond",
                                                   &o.diamond.enabled);
                        if (o.diamond.enabled) {
                            changed |= RelativeValue("Diamond center X", o.diamond.x,
                                                     origin.hud_buttons.diamond.x);
                            changed |= RelativeValue("Diamond center Y", o.diamond.y,
                                                     origin.hud_buttons.diamond.y);
                            changed |= RelativeValue("Diamond spacing", o.diamond.spacing,
                                                     origin.hud_buttons.diamond.spacing);
                            changed |= ImGui::SliderFloat("Diamond rotation", &o.diamond.rotation,
                                                          -180, 180, "%.1f degrees");
                            ImGui::TextWrapped(
                                "Spacing 0 stacks all four at the center. Button size is independent. Turn diamond off to restore individual positions.");
                        }
                        const std::array<std::string, 6> names{
                            "A button",
                            "X button",
                            "Y button",
                            "B button",
                            std::string("Item I (") +
                                (state.settings.stick_click_controls ? zl : zr) +
                                (state.settings.stick_click_controls ? ")" : " + X)") + "###item_i",
                            std::string("Item II (") + zr +
                                (state.settings.stick_click_controls ? ")" : " + Y)") +
                                "###item_ii"};
                        for (unsigned i = 0; i < HudButtons::Count; ++i) {
                            if (o.diamond.enabled && i != 0 && i != 3)
                                continue;
                            ImGui::PushID(int(i) + 2300);
                            if (ImGui::TreeNode(names[i].c_str())) {
                                const auto slot = StickControls::ItemLayoutIndex(i, 4);
                                auto& p = o.buttons[slot];
                                changed |= RelativeValue("X offset", p.x,
                                                         origin.hud_buttons.buttons[slot].x);
                                changed |= RelativeValue("Y offset", p.y,
                                                         origin.hud_buttons.buttons[slot].y);
                                if (ImGui::Button("Reset button")) {
                                    p = origin.hud_buttons.buttons[slot];
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        for (unsigned i = 0; i < 3; ++i) {
                            ImGui::PushID(int(i) + 2400);
                            ImGui::Text("Layout %u%s", i + 1, o.saved[i] ? "" : " (empty)");
                            ImGui::SameLine();
                            if (ImGui::Button("Save")) {
                                HudButtons::SaveSlot(o, i);
                                changed = true;
                            }
                            ImGui::SameLine();
                            ImGui::BeginDisabled(!o.saved[i]);
                            if (ImGui::Button("Load"))
                                changed |= HudButtons::LoadSlot(o, i);
                            ImGui::EndDisabled();
                            ImGui::PopID();
                        }
                        if (changed) {
                            HudButtons::Apply(o);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Item button layout saved"
                                    : "Item button layout save FAILED";
                        }
                        ImGui::TextWrapped(
                            "Changes apply live. Layout slots save only these six buttons. Offsets and scale are relative to their normal HUD positions.");
                    }
                    if (ImGui::CollapsingHeader("Song of Time reset items")) {
                        auto& o = state.settings.song_reset;
                        bool changed = ImGui::Checkbox("Reset items on top screen", &o.enabled);
                        changed |= RelativeValue("Reset background X", o.background_x,
                                                 origin.song_reset.background_x);
                        auto& brown = state.settings.inventory_menu;
                        bool brown_changed =
                            RelativeValue("Reset background Y (shared)", brown.background.y,
                                          origin.inventory_menu.background.y);
                        brown_changed |= RelativeValue(
                            "Reset background scale (shared)", brown.background.scale,
                            origin.inventory_menu.background.scale, LayoutUnit::Scale);
                        brown_changed |= RelativeValue(
                            "Reset shadow width (shared)", brown.shadow_width,
                            origin.inventory_menu.shadow_width, LayoutUnit::Scale, 0, LayoutLimit);
                        brown_changed |= ImGui::SliderFloat("Reset shadow opacity (shared)",
                                                            &brown.shadow_opacity, 0, 1, "%.2f",
                                                            ImGuiSliderFlags_AlwaysClamp);
                        if (brown_changed) {
                            InventoryMenu::Apply(brown);
                            changed = true;
                        }
                        ImGui::TextWrapped(
                            "Two vertically stacked brown panels with a right shadow. X is specific to this screen; Y, scale and shadow are shared with the other brown backgrounds.");
                        constexpr const char* names[]{"Main item panel", "Right item panel",
                                                      "Bottom item panel", "Reset textbox"};
                        for (unsigned i = 0; i < SongReset::Count; ++i) {
                            ImGui::PushID(int(i) + 1900);
                            if (ImGui::TreeNode(names[i])) {
                                auto& p = o.poses[i];
                                changed |= RelativeValue("X", p.x, origin.song_reset.poses[i].x);
                                changed |= RelativeValue("Y", p.y, origin.song_reset.poses[i].y);
                                changed |= RelativeValue("Scale", p.scale,
                                                         origin.song_reset.poses[i].scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Reset")) {
                                    p = origin.song_reset.poses[i];
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        if (changed) {
                            SongReset::Apply(o);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Reset item settings saved"
                                    : "Reset item settings save FAILED";
                        }
                    }
                    if (ImGui::CollapsingHeader("Song of Double Time")) {
                        auto& o = state.settings.double_time;
                        bool changed = ImGui::Checkbox("Double Time on top screen", &o.enabled);
                        changed |= ImGui::Checkbox("Only show current day", &o.current_day_only);
                        constexpr const char* names[]{"Background panel", "Skip ahead prompt",
                                                      "Timeline / cursor / Link", "Instructions",
                                                      "Skip / Cancel buttons"};
                        for (unsigned i = 0; i < DoubleTime::Count; ++i) {
                            ImGui::PushID(int(i) + 1700);
                            if (ImGui::TreeNode(names[i])) {
                                auto& p = o.poses[i];
                                changed |= RelativeValue("X", p.x, origin.double_time.poses[i].x);
                                changed |= RelativeValue("Y", p.y, origin.double_time.poses[i].y);
                                changed |= RelativeValue("Scale", p.scale,
                                                         origin.double_time.poses[i].scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Reset")) {
                                    p = origin.double_time.poses[i];
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        if (changed) {
                            DoubleTime::Apply(o);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Double Time settings saved"
                                    : "Double Time settings save FAILED";
                        }
                    }
                    if (ImGui::CollapsingHeader("Ocarina song list")) {
                        editing_songs = true;
                        if (!state.song_draft) {
                            state.song_draft = state.settings.song_list;
                            state.song_profile = SongList::current_has_scarecrow ? 1 : 0;
                        }
                        if (ImGui::Checkbox("Song list on top screen",
                                            &state.settings.song_list.enabled)) {
                            SongList::Apply(state.settings.song_list);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Song list saved"
                                    : "Song list save FAILED";
                        }
                        ImGui::Combo("Layout", &state.song_profile,
                                     "Without Scarecrow's Song\0With Scarecrow's Song\0");
                        const bool learned = state.song_profile == 1;
                        auto& o = state.song_draft->For(learned);
                        const auto& baseline = origin.song_list.For(learned);
                        bool changed = false;
                        changed |=
                            RelativeValue("Song panel left X", o.panel_left, baseline.panel_left,
                                          LayoutUnit::Pixels, -LayoutLimit, o.panel_right - 16);
                        changed |=
                            RelativeValue("Song panel right X", o.panel_right, baseline.panel_right,
                                          LayoutUnit::Pixels, o.panel_left + 16, LayoutLimit);
                        changed |= RelativeValue("Song grid X", o.songs.x, baseline.songs.x);
                        changed |= RelativeValue("Song grid Y", o.songs.y, baseline.songs.y);
                        float header_gap =
                            o.songs.y - (o.banner.y + o.banner_height * o.banner.scale);
                        if (RelativeValue("Header-to-grid gap", header_gap,
                                          (baseline.songs.y - baseline.banner.y -
                                           baseline.banner_height * baseline.banner.scale))) {
                            o.songs.y = o.banner.y + o.banner_height * o.banner.scale + header_gap;
                            changed = true;
                        }
                        changed |= ImGui::SliderFloat("Song panel darkness", &o.panel_darkness, 0,
                                                      1, "%.2f");
                        changed |=
                            ImGui::ColorEdit3("Song panel overlay color", o.panel_color.data());
                        float color_opacity = o.panel_color_opacity * 100.f;
                        if (ImGui::SliderFloat("Song panel color opacity", &color_opacity, 0, 100,
                                               "%.0f%%", ImGuiSliderFlags_AlwaysClamp)) {
                            o.panel_color_opacity = color_opacity * .01f;
                            changed = true;
                        }
                        hover_help(
                            "Adds color over the sidebar background only. 0% hides the color; 100% makes it solid. Song stones, text and the black edges keep their colors.");
                        changed |= RelativeValue("Song button scale", o.songs.scale,
                                                 baseline.songs.scale, LayoutUnit::Scale);
                        changed |= ImGui::SliderFloat("Song stone darkness", &o.stone_darkness, 0,
                                                      1, "%.2f");
                        changed |= RelativeValue("Song row spacing", o.spacing, baseline.spacing);
                        changed |= RelativeValue("Song column spacing", o.column_spacing,
                                                 baseline.column_spacing);
                        changed |= RelativeValue("Songs banner X", o.banner.x, baseline.banner.x);
                        changed |= RelativeValue("Songs banner Y", o.banner.y, baseline.banner.y);
                        changed |= RelativeValue("Songs banner scale", o.banner.scale,
                                                 baseline.banner.scale, LayoutUnit::Scale);
                        if (ImGui::Button("Reset Songs banner")) {
                            const auto& defaults = baseline;
                            o.banner = defaults.banner;
                            o.banner_width = defaults.banner_width;
                            o.banner_height = defaults.banner_height;
                            changed = true;
                        }
                        changed |=
                            RelativeValue("Song name / notes X", o.staff.x, baseline.staff.x);
                        changed |=
                            RelativeValue("Song name / notes Y", o.staff.y, baseline.staff.y);
                        changed |= RelativeValue("Song name / notes scale", o.staff.scale,
                                                 baseline.staff.scale, LayoutUnit::Scale);
                        if (ImGui::Button("Reset song list")) {
                            o = baseline;
                            const SongList::Options defaults;
                            o.stone_darkness = defaults.stone_darkness;
                            o.panel_color = defaults.panel_color;
                            o.panel_color_opacity = defaults.panel_color_opacity;
                            o.panel_darkness = defaults.panel_darkness;
                            changed = true;
                        }
                        if (ImGui::Button("Save song layout")) {
                            state.settings.song_list.For(learned) = o;
                            SongList::Apply(state.settings.song_list);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Song layout saved"
                                    : "Song layout save FAILED";
                        }
                        {
                            std::scoped_lock lock(SongList::layout_mutex);
                            if (changed || !SongList::preview ||
                                SongList::preview->learned != learned)
                                SongList::preview = SongList::Preview{learned, o};
                        }
                    }
                    if (ImGui::CollapsingHeader("Ocarina prompts")) {
                        auto& o = state.settings.ocarina_prompt;
                        bool changed =
                            ImGui::Checkbox("Show Songs / Cancel / Back prompts", &o.enabled);
                        changed |= RelativeValue("Ocarina prompts X", o.x, origin.ocarina_prompt.x);
                        changed |= RelativeValue("Ocarina prompts Y", o.y, origin.ocarina_prompt.y);
                        changed |= RelativeValue("Ocarina prompts scale", o.scale,
                                                 origin.ocarina_prompt.scale, LayoutUnit::Scale);
                        changed |= RelativeValue("Vertical spacing", o.spacing,
                                                 origin.ocarina_prompt.spacing);
                        changed |=
                            RelativeValue("Ocarina button icon scale", o.icon_scale,
                                          origin.ocarina_prompt.icon_scale, LayoutUnit::Scale);
                        if (ImGui::Button("Reset ocarina prompts")) {
                            o = origin.ocarina_prompt;
                            o.enabled = true;
                            changed = true;
                        }
                        if (changed) {
                            OcarinaPrompt::Apply(o);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Ocarina prompts saved"
                                    : "Ocarina prompts save FAILED";
                        }
                        ImGui::Text("Prompt status: %u", OcarinaPrompt::status.load());
                    }
                    if (ImGui::CollapsingHeader("File select prompts")) {
                        auto& o = state.settings.file_select_prompt;
                        bool changed = ImGui::Checkbox("Show Select / Back prompts", &o.enabled);
                        changed |= RelativeValue("File select prompts X", o.x,
                                                 origin.file_select_prompt.x);
                        changed |= RelativeValue("File select prompts Y", o.y,
                                                 origin.file_select_prompt.y);
                        changed |=
                            RelativeValue("File select prompts scale", o.scale,
                                          origin.file_select_prompt.scale, LayoutUnit::Scale);
                        changed |= RelativeValue("Vertical spacing", o.spacing,
                                                 origin.file_select_prompt.spacing);
                        changed |=
                            RelativeValue("File select button icon scale", o.icon_scale,
                                          origin.file_select_prompt.icon_scale, LayoutUnit::Scale);
                        if (ImGui::Button("Reset file select prompts")) {
                            o = origin.file_select_prompt;
                            o.enabled = true;
                            changed = true;
                        }
                        if (changed) {
                            FileSelectPrompt::Apply(o);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "File select prompts saved"
                                    : "File select prompts save FAILED";
                        }
                    }
                    if (ImGui::CollapsingHeader("File select")) {
                        auto& o = state.settings.file_select;
                        bool changed = ImGui::Checkbox("File select on top screen", &o.enabled);
                        changed |= keyboard_controls();
                        auto& shading = o.shading;
                        changed |= ImGui::SliderFloat("Stone and button shadow opacity",
                                                      &shading.shadow_opacity, 0, 1, "%.2f",
                                                      ImGuiSliderFlags_AlwaysClamp);
                        if (ImGui::TreeNode("Corner vignette")) {
                            changed |= ImGui::Checkbox("Enabled", &shading.vignette);
                            changed |= ImGui::SliderFloat("Top corners and bottom-left strength",
                                                          &shading.strength, 0, 1, "%.2f",
                                                          ImGuiSliderFlags_AlwaysClamp);
                            changed |=
                                ImGui::SliderFloat("Bottom-right strength", &shading.bottom_right,
                                                   0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            changed |= RelativeValue("Width", shading.width,
                                                     origin.file_select.shading.width,
                                                     LayoutUnit::Scale, 0.05, 1);
                            changed |= RelativeValue("Height", shading.height,
                                                     origin.file_select.shading.height,
                                                     LayoutUnit::Scale, 0.05, 1);
                            changed |= ImGui::SliderFloat("Softness", &shading.softness, .05f, 1,
                                                          "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            if (ImGui::Button("Reset vignette")) {
                                const float shadow = shading.shadow_opacity;
                                shading = {};
                                shading.width = origin.file_select.shading.width;
                                shading.height = origin.file_select.shading.height;
                                shading.shadow_opacity = shadow;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Kokiri particles")) {
                            const auto controls = [&](FileParticles::Settings& p,
                                                      const FileParticles::Settings& base,
                                                      const FileParticles::Settings& defaults) {
                                changed |= ImGui::Checkbox("Enabled", &p.enabled);
                                changed |=
                                    ImGui::Checkbox("Custom particle color", &p.custom_color);
                                if (p.custom_color)
                                    changed |= ImGui::ColorEdit3("Particle color", p.color.data());
                                changed |= ImGui::SliderInt("Density", &p.density, 0, 64);
                                changed |= ImGui::SliderFloat("Opacity", &p.opacity, 0, 1, "%.2f",
                                                              ImGuiSliderFlags_AlwaysClamp);
                                changed |= ImGui::SliderFloat("Glow strength", &p.glow, 0, 2,
                                                              "%.2f", ImGuiSliderFlags_AlwaysClamp);
                                changed |= ImGui::SliderFloat("Background light strength",
                                                              &p.light_strength, 0, 1, "%.2f",
                                                              ImGuiSliderFlags_AlwaysClamp);
                                changed |=
                                    RelativeValue("Background light radius", p.light_radius,
                                                  base.light_radius, LayoutUnit::Scale, 0.25, 3);
                                changed |= RelativeValue("Size", p.size, base.size,
                                                         LayoutUnit::Scale, 0.25, 3);
                                changed |= ImGui::SliderFloat("Drift speed", &p.speed, 0, 3, "%.2f",
                                                              ImGuiSliderFlags_AlwaysClamp);
                                changed |= ImGui::SliderFloat("Spin speed", &p.spin, 0, 3, "%.2fx",
                                                              ImGuiSliderFlags_AlwaysClamp);
                                changed |= ImGui::Checkbox("Varied particles", &p.variations);
                                if (ImGui::Button("Reset particles")) {
                                    p = defaults;
                                    p.size = base.size;
                                    p.light_radius = base.light_radius;
                                    changed = true;
                                }
                            };
                            controls(o.particles, origin.file_select.particles, {});
                            if (ImGui::TreeNode("Second layer")) {
                                controls(o.secondary_particles,
                                         origin.file_select.secondary_particles,
                                         FileParticles::SecondaryDefaults);
                                ImGui::TreePop();
                            }
                            ImGui::TreePop();
                        }
                        changed |= RelativeValue("Highlighted size increase", o.focus_growth,
                                                 origin.file_select.focus_growth,
                                                 LayoutUnit::ScreenPercent, 0, .5f);
                        changed |=
                            ImGui::SliderFloat("Selection transition time", &o.focus_seconds, 0.f,
                                               .3f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::TextWrapped(
                            "File stones and Start, Copy, Erase and Options grow on selection. Zero seconds makes the change instant.");
                        changed |=
                            ImGui::SliderFloat("File and action slide ease-out", &o.detail_ease,
                                               1.f, 4.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::Checkbox("Brown Majora panels", &o.brown_panels);
                        if (o.brown_panels) {
                            changed |=
                                ImGui::SliderFloat("Left panel darkness", &o.panel_darkness[0], 0.f,
                                                   1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            changed |=
                                ImGui::SliderFloat("Right panel darkness", &o.panel_darkness[1],
                                                   0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                        }
                        if (ImGui::TreeNode("Green header background")) {
                            auto& p = o.header;
                            changed |= RelativeValue("X", p.x, origin.file_select.header.x);
                            changed |= RelativeValue("Y", p.y, origin.file_select.header.y);
                            changed |=
                                RelativeValue("Scale X", p.scale_x,
                                              origin.file_select.header.scale_x, LayoutUnit::Scale);
                            changed |=
                                RelativeValue("Scale Y", p.scale_y,
                                              origin.file_select.header.scale_y, LayoutUnit::Scale);
                            if (ImGui::Button("Reset header background")) {
                                p = origin.file_select.header;
                                changed = true;
                            }
                            ImGui::TextWrapped(
                                "Moves the green strip and its shadow on file select. Move Y upward to take the strip offscreen.");
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Select file title")) {
                            auto& t = o.title;
                            changed |= RelativeValue("X", t.x, origin.file_select.title.x);
                            changed |= RelativeValue("Y", t.y, origin.file_select.title.y);
                            changed |=
                                RelativeValue("Scale", t.scale, origin.file_select.title.scale,
                                              LayoutUnit::Scale);
                            if (ImGui::Button("Reset select file title")) {
                                t = origin.file_select.title;
                                changed = true;
                            }
                            ImGui::TextWrapped(
                                "Moves and scales the Select file title with the header by default. These controls add an independent adjustment.");
                            ImGui::TreePop();
                        }
                        constexpr std::array<const char*, NativeFileSelect::Count> names{
                            "Save summary panel", "File stones", "Prompt box",
                            "Start / Copy / Erase / Options", "Confirmation popup"};
                        for (unsigned i = 0; i < NativeFileSelect::Count; ++i) {
                            ImGui::PushID(int(i) + 1100);
                            if (ImGui::TreeNode(names[i])) {
                                auto& p = o.poses[i];
                                if (i == NativeFileSelect::Files)
                                    changed |= RelativeValue("Extra spacing", o.stone_spacing,
                                                             origin.file_select.stone_spacing);
                                if (i == NativeFileSelect::Files) {
                                    changed |= ImGui::SliderFloat(
                                        "Entrance ease-out", &o.entrance_ease, 1.f, 3.f, "%.2f",
                                        ImGuiSliderFlags_AlwaysClamp);
                                    ImGui::TextWrapped(
                                        "1 is linear. Higher values slow the blocks more as they approach their destination. Applies when entering file select.");
                                }
                                changed |= RelativeValue("X", p.x, origin.file_select.poses[i].x);
                                changed |= RelativeValue("Y", p.y, origin.file_select.poses[i].y);
                                changed |= RelativeValue("Scale", p.scale,
                                                         origin.file_select.poses[i].scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Reset")) {
                                    p = origin.file_select.poses[i];
                                    if (i == NativeFileSelect::Files) {
                                        o.stone_spacing = origin.file_select.stone_spacing;
                                        o.entrance_ease = 2;
                                    }
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        if (changed) {
                            NativeFileSelect::Apply(o);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "File select settings saved"
                                    : "File select settings save FAILED";
                        }
                        ImGui::TextWrapped(
                            "Choosing a file slides the stones out and eases the summary and action buttons into their configured positions. Back returns to the stones. Selection highlights follow them. Back remains on the bottom; touch targets retain their original positions.");
                    }
                    if (ImGui::CollapsingHeader("Bomber's Notebook")) {
                        auto& o = state.settings.notebook_live;
                        bool changed = ImGui::Checkbox("Native notebook controls", &o.enabled);
                        changed |=
                            ImGui::SliderFloat("Background darkness", &o.background_darkness, 0.f,
                                               1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::Checkbox("Hide event row colors", &o.hide_event_colors);
                        changed |= ImGui::Checkbox("Extend last event color to bottom",
                                                   &o.extend_last_event_color);
                        changed |=
                            ImGui::Checkbox("Fade below last event", &o.fade_last_event_color);
                        if (o.fade_last_event_color) {
                            changed |=
                                ImGui::SliderFloat("Fade length", &o.event_fade_rows, 0.f, 4.f,
                                                   "%.2f rows", ImGuiSliderFlags_AlwaysClamp);
                            ImGui::TextDisabled(
                                "The fade replaces the solid extension while event row colors are visible.");
                        }
                        if (ImGui::Button("Capture event rows (15 seconds)")) {
                            NotebookRows::StartCapture();
                            state.row_capture_pending = true;
                            state.status =
                                "Capturing rows: close F1, close and reopen Event Notes, then close it again. Reopen F1 after 15 seconds to save.";
                        }
                        changed |= ImGui::Checkbox("Expand Event Notes list", &o.expanded_rows);
                        ImGui::TextWrapped(
                            "Enlarges the description on Event Notes and Schedule. Reopen the notebook after changing the layout.");
                        ImGui::BeginDisabled(!o.expanded_rows);
                        changed |= ImGui::Checkbox("Show tenth event row", &o.show_tenth_event_row);
                        ImGui::EndDisabled();
                        changed |= ImGui::SliderFloat("Event and Schedule row selection transition",
                                                      &o.event_focus_seconds, 0.f, .30f, "%.2f s",
                                                      ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::Checkbox("Smooth event list scrolling", &o.smooth_scroll);
                        ImGui::BeginDisabled(!o.smooth_scroll);
                        changed |=
                            ImGui::SliderFloat("Event list scroll duration", &o.scroll_seconds, 0.f,
                                               .3f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::EndDisabled();
                        changed |= ImGui::Checkbox("Enlarge selected Schedule row",
                                                   &o.enlarge_schedule_row);
                        changed |=
                            ImGui::Checkbox("Smooth Schedule scrolling", &o.smooth_schedule_scroll);
                        ImGui::BeginDisabled(!o.smooth_schedule_scroll);
                        changed |= ImGui::SliderFloat("Schedule scroll duration",
                                                      &o.schedule_scroll_seconds, 0.f, .3f,
                                                      "%.2f s", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::EndDisabled();
                        changed |= ImGui::Checkbox("Start event rows moving immediately on close",
                                                   &o.immediate_event_exit);
                        constexpr std::array<const char*, NativeNotebook::Count> names{
                            "Event list",
                            "Event details panel",
                            "Legacy character icon bar",
                            "Schedule grid",
                            "Schedule caption + portrait",
                            "Event Notes arrows",
                            "Legacy down arrow",
                            "Event Notes scrollbar",
                            "Schedule scrollbar",
                            "Schedule arrows",
                            "Alarm popup",
                            "Event map popup",
                            "Set Alarm card",
                            "Schedule timeline card"};
                        for (unsigned i = 0; i < NativeNotebook::Count; ++i) {
                            if (i == 2 || i == 4 || i == 6 || i == 7)
                                continue; // Shared description and scrollbar controls.
                            ImGui::PushID(int(i) + 900);
                            if (ImGui::TreeNode(i == 1   ? "Notebook description panel"
                                                : i == 8 ? "Notebook scrollbars"
                                                         : names[i])) {
                                auto& p = o.poses[i];
                                changed |= RelativeValue("X", p.x, origin.notebook_live.poses[i].x);
                                changed |= RelativeValue("Y", p.y, origin.notebook_live.poses[i].y);
                                if (i < 5 || i >= 10)
                                    changed |= RelativeValue("Scale", p.scale,
                                                             origin.notebook_live.poses[i].scale,
                                                             LayoutUnit::Scale);
                                if (i == NativeNotebook::AlarmCard) {
                                    changed |= ImGui::SliderFloat("Animation speed", &o.alarm_speed,
                                                                  .25f, 4.f, "%.2f×",
                                                                  ImGuiSliderFlags_AlwaysClamp);
                                    changed |= ImGui::SliderFloat("Ease-in time", &o.alarm_ease_in,
                                                                  0.f, .5f, "%.2f s",
                                                                  ImGuiSliderFlags_AlwaysClamp);
                                    changed |= ImGui::SliderFloat(
                                        "Ease-out time", &o.alarm_ease_out, 0.f, .5f, "%.2f s",
                                        ImGuiSliderFlags_AlwaysClamp);
                                }
                                if (i == 10) {
                                    changed |= RelativeValue("Box width", o.popup_width,
                                                             origin.notebook_live.popup_width,
                                                             LayoutUnit::Scale);
                                    changed |= RelativeValue("Box height", o.popup_height,
                                                             origin.notebook_live.popup_height,
                                                             LayoutUnit::Scale);
                                }
                                if (ImGui::Button("Reset")) {
                                    const auto& base = origin.notebook_live;
                                    p = base.poses[i];
                                    if (i == 10) {
                                        o.popup_width = base.popup_width;
                                        o.popup_height = base.popup_height;
                                    }
                                    if (i == NativeNotebook::AlarmCard) {
                                        o.alarm_speed = base.alarm_speed;
                                        o.alarm_ease_in = base.alarm_ease_in;
                                        o.alarm_ease_out = base.alarm_ease_out;
                                    }
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        if (ImGui::TreeNode("Event note buttons")) {
                            changed |= RelativeValue("X offset", o.prompt_x,
                                                     origin.notebook_live.prompt_x);
                            changed |=
                                RelativeValue("Scale", o.prompt_scale,
                                              origin.notebook_live.prompt_scale, LayoutUnit::Scale);
                            changed |= RelativeValue("Button icon scale", o.prompt_icon_scale,
                                                     origin.notebook_live.prompt_icon_scale,
                                                     LayoutUnit::Scale);
                            ImGui::TextUnformatted(
                                "Button icons share a column on both notebook pages. Labels extend to the left.");
                            changed |= ImGui::Checkbox("A — Schedule details", &o.event_prompt);
                            changed |= RelativeValue("Schedule details Y", o.prompt_y,
                                                     origin.notebook_live.prompt_y);
                            changed |= ImGui::Checkbox("X — View Map", &o.map_prompt);
                            changed |= RelativeValue("View Map Y", o.map_prompt_y,
                                                     origin.notebook_live.map_prompt_y);
                            changed |= ImGui::Checkbox("R — View schedule", &o.schedule_prompt);
                            changed |= RelativeValue("View schedule Y", o.schedule_prompt_y,
                                                     origin.notebook_live.schedule_prompt_y);
                            if (ImGui::Button("Reset event note buttons")) {
                                o.event_prompt = o.map_prompt = o.schedule_prompt = true;
                                o.prompt_x = origin.notebook_live.prompt_x;
                                o.prompt_scale = origin.notebook_live.prompt_scale;
                                o.prompt_icon_scale = origin.notebook_live.prompt_icon_scale;
                                o.prompt_y = origin.notebook_live.prompt_y;
                                o.map_prompt_y = origin.notebook_live.map_prompt_y;
                                o.schedule_prompt_y = origin.notebook_live.schedule_prompt_y;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (changed) {
                            NativeNotebook::Apply(o);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Notebook settings saved"
                                    : "Notebook settings save FAILED";
                        }
                        const auto schedule_state = NativeNotebook::schedule_status.load();
                        constexpr std::array<const char*, 6> schedule_states{
                            "waiting for Schedule",     "schedule grid not submitted",
                            "checking schedule",        "caption layout guard failed",
                            "grid layout guard failed", "active"};
                        ImGui::Text("Schedule: %s", schedule_states[std::min(schedule_state, 5u)]);
                        ImGui::TextWrapped(
                            "Live native event-list, description and character-bar transforms. Touch targets retain their original positions.");
                    }
                    if (ImGui::CollapsingHeader("Map menu")) {
                        auto& o = state.settings.dungeon_map;
                        bool changed = ImGui::Checkbox("Dungeon map on top screen", &o.enabled);
                        if (ImGui::TreeNode("L - Items prompt")) {
                            ImGui::TextUnformatted("Whole prompt");
                            ImGui::TextWrapped(
                                "World and dungeon maps. Positive X moves right. Uses the map and item-selection prompt opacity.");
                            auto& b = state.settings.map_items_prompt.pose;
                            changed |= RelativeValue("X", b.x, origin.map_items_prompt.pose.x);
                            changed |= RelativeValue("Y", b.y, origin.map_items_prompt.pose.y);
                            changed |=
                                RelativeValue("Scale", b.scale, origin.map_items_prompt.pose.scale,
                                              LayoutUnit::Scale);
                            if (ImGui::Button("Reset global pose")) {
                                b = origin.map_items_prompt.pose;
                                changed = true;
                            }
                            const char* labels[] = {"L button", "Red arrow", "Items text"};
                            for (unsigned i = 0; i < 3; ++i) {
                                if (ImGui::TreeNode(labels[i])) {
                                    auto& p = state.settings.map_items_prompt.elements[i];
                                    changed |= RelativeValue("X", p.x,
                                                             origin.map_items_prompt.elements[i].x);
                                    changed |= RelativeValue("Y", p.y,
                                                             origin.map_items_prompt.elements[i].y);
                                    changed |= RelativeValue(
                                        "Scale", p.scale, origin.map_items_prompt.elements[i].scale,
                                        LayoutUnit::Scale);
                                    if (ImGui::Button("Reset")) {
                                        p = origin.map_items_prompt.elements[i];
                                        changed = true;
                                    }
                                    ImGui::TreePop();
                                }
                            }
                            if (ImGui::Button("Reset entire Items prompt")) {
                                b = origin.map_items_prompt.pose;
                                state.settings.map_items_prompt.elements =
                                    origin.map_items_prompt.elements;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Song of Soaring")) {
                            if (ImGui::TreeNode("Original Select text and icon")) {
                                auto& p = state.settings.soaring_native_select;
                                changed |= RelativeValue("X", p.x, origin.soaring_native_select.x);
                                changed |= RelativeValue("Y", p.y, origin.soaring_native_select.y);
                                changed |= RelativeValue("Scale", p.scale,
                                                         origin.soaring_native_select.scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Original position")) {
                                    p = {};
                                    changed = true;
                                }
                                ImGui::SameLine();
                                if (ImGui::Button("Move offscreen")) {
                                    p.y = 400;
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            if (ImGui::TreeNode("Circle Pad Select prompt")) {
                                auto& p = state.settings.soaring_select_prompt;
                                changed |= RelativeValue("X", p.x, origin.soaring_select_prompt.x);
                                changed |= RelativeValue("Y", p.y, origin.soaring_select_prompt.y);
                                changed |= RelativeValue("Scale", p.scale,
                                                         origin.soaring_select_prompt.scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Reset")) {
                                    p = origin.soaring_select_prompt;
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("No Map label")) {
                            auto& p = o.no_map_label;
                            const auto base = origin.dungeon_map.no_map_label;
                            changed |= RelativeValue("X", p.x, base.x);
                            changed |= RelativeValue("Y", p.y, base.y);
                            changed |=
                                RelativeValue("Scale", p.scale, base.scale, LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                p = base;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("World map parchment banner")) {
                            auto& p = state.settings.world_map_banner;
                            changed |= RelativeValue("X", p.x, origin.world_map_banner.x);
                            changed |= RelativeValue("Y", p.y, origin.world_map_banner.y);
                            changed |= RelativeValue(
                                "Scale", p.scale, origin.world_map_banner.scale, LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                p = origin.world_map_banner;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("World map original Zoom texture")) {
                            auto& p = state.settings.world_map_native_zoom;
                            changed |= RelativeValue("X", p.x, origin.world_map_native_zoom.x);
                            changed |= RelativeValue("Y", p.y, origin.world_map_native_zoom.y);
                            changed |=
                                RelativeValue("Scale", p.scale, origin.world_map_native_zoom.scale,
                                              LayoutUnit::Scale);
                            if (ImGui::Button("Move offscreen")) {
                                p.y = 400;
                                changed = true;
                            }
                            ImGui::SameLine();
                            if (ImGui::Button("Reset")) {
                                p = origin.world_map_native_zoom;
                                changed = true;
                            }
                            ImGui::TextWrapped(
                                "Moves both original Zoom In and Zoom Out artwork. The new X/text prompt is independent.");
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("World map X Zoom prompt")) {
                            auto& p = state.settings.world_map_zoom_prompt;
                            changed |= RelativeValue("X", p.x, origin.world_map_zoom_prompt.x);
                            changed |= RelativeValue("Y", p.y, origin.world_map_zoom_prompt.y);
                            changed |=
                                RelativeValue("Scale", p.scale, origin.world_map_zoom_prompt.scale,
                                              LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                p = origin.world_map_zoom_prompt;
                                changed = true;
                            }
                            ImGui::TextWrapped(
                                "Switches between Zoom in and Zoom out with the map. Uses the map and item-selection prompt opacity.");
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Dungeon map buttons")) {
                            auto& p = o.prompts;
                            changed |= RelativeValue("X offset", p.x, origin.dungeon_map.prompts.x);
                            changed |= RelativeValue("Y offset", p.y, origin.dungeon_map.prompts.y);
                            changed |=
                                RelativeValue("Scale", p.scale, origin.dungeon_map.prompts.scale,
                                              LayoutUnit::Scale);
                            changed |= RelativeValue("Button icon scale", p.icon_scale,
                                                     origin.dungeon_map.prompts.icon_scale,
                                                     LayoutUnit::Scale);
                            changed |= RelativeValue("Spacing", p.spacing,
                                                     origin.dungeon_map.prompts.spacing);
                            if (ImGui::Button("Reset dungeon map buttons")) {
                                p = origin.dungeon_map.prompts;
                                o.prompt_group = origin.dungeon_map.prompt_group;
                                changed = true;
                            }
                            ImGui::TextWrapped(
                                "One layout for Move map, A Zoom, Move cursor and B Return. All rows share the same text size, icon size and alignment. Move map fades without shifting the other rows.");
                            ImGui::TreePop();
                        }
                        changed |= ImGui::SliderFloat("Extend item and floor shadows upward",
                                                      &o.item_floor_shadow_up, 0.f, 240.f,
                                                      "%.1f px", ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::SliderFloat("Extend outer map shadows upward",
                                                      &o.shadow_extension_up, 0.f, 240.f, "%.1f px",
                                                      ImGuiSliderFlags_AlwaysClamp);
                        changed |=
                            ImGui::SliderFloat("Top map strip blend", &o.top_blend, 0.f, 64.f,
                                               "%.1f px", ImGuiSliderFlags_AlwaysClamp);
                        changed |= ImGui::SliderFloat("Room edge fade", &o.edge_fade, 0.f, 64.f,
                                                      "%.1f px", ImGuiSliderFlags_AlwaysClamp);
                        if (ImGui::TreeNode("Dungeon map arrows")) {
                            changed |=
                                RelativeValue("Scale (all four)", o.arrow_scale,
                                              origin.dungeon_map.arrow_scale, LayoutUnit::Scale);
                            constexpr std::array<const char*, 4> labels{
                                "Up arrow", "Down arrow", "Left arrow", "Right arrow"};
                            for (unsigned i = 0; i < 4; ++i)
                                if (ImGui::TreeNode(labels[i])) {
                                    changed |=
                                        RelativeValue("X", o.arrow_offsets[i][0],
                                                      origin.dungeon_map.arrow_offsets[i][0]);
                                    changed |=
                                        RelativeValue("Y", o.arrow_offsets[i][1],
                                                      origin.dungeon_map.arrow_offsets[i][1]);
                                    if (ImGui::Button("Reset position")) {
                                        o.arrow_offsets[i] = origin.dungeon_map.arrow_offsets[i];
                                        changed = true;
                                    }
                                    ImGui::TreePop();
                                }
                            if (ImGui::Button("Reset all arrows")) {
                                o.arrow_scale = origin.dungeon_map.arrow_scale;
                                o.arrow_offsets = origin.dungeon_map.arrow_offsets;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Dungeon side panels")) {
                            changed |= ImGui::Checkbox("Show brown side panels", &o.side_panels);
                            float darkness = o.panel_darkness * 100;
                            if (ImGui::SliderFloat("Darkness", &darkness, 0, 100, "%.0f%%",
                                                   ImGuiSliderFlags_AlwaysClamp)) {
                                o.panel_darkness = darkness / 100;
                                changed = true;
                            }
                            for (unsigned i = 0; i < 2; ++i)
                                if (ImGui::TreeNode(i ? "Right panel" : "Left panel")) {
                                    auto& p = o.panels[i];
                                    changed |=
                                        RelativeValue("X", p.x, origin.dungeon_map.panels[i].x);
                                    changed |=
                                        RelativeValue("Y", p.y, origin.dungeon_map.panels[i].y);
                                    changed |= RelativeValue("Scale", p.scale,
                                                             origin.dungeon_map.panels[i].scale,
                                                             LayoutUnit::Scale);
                                    if (ImGui::Button("Reset")) {
                                        p = origin.dungeon_map.panels[i];
                                        changed = true;
                                    }
                                    ImGui::TreePop();
                                }
                            if (ImGui::Button("Reset side panels")) {
                                o.side_panels = true;
                                o.panel_darkness = 0;
                                o.panels = origin.dungeon_map.panels;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Dungeon top brown strip")) {
                            changed |= ImGui::Checkbox("Show top strip", &o.top_strip);
                            ImGui::TextWrapped(
                                "Four full panels joined horizontally. Uses the side panels' Darkness setting.");
                            auto& p = o.top_panel;
                            changed |= RelativeValue("X", p.x, origin.dungeon_map.top_panel.x);
                            changed |= RelativeValue("Y", p.y, origin.dungeon_map.top_panel.y);
                            changed |=
                                RelativeValue("Scale", p.scale, origin.dungeon_map.top_panel.scale,
                                              LayoutUnit::Scale);
                            if (ImGui::Button("Reset strip")) {
                                o.top_strip = true;
                                p = origin.dungeon_map.top_panel;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        constexpr std::array<const char*, DungeonMap::Count> labels{
                            "Map, markers and magnifying cursor",
                            "Map background",
                            "Dungeon items and counts",
                            "Floor selector",
                            "Location name",
                            "B Return button",
                            "A Zoom button",
                            "Item preview model",
                            "Item description box",
                            "Magnifying glass"};
                        for (unsigned i = 0; i < DungeonMap::Count; ++i) {
                            ImGui::PushID(int(i) + 1800);
                            if (i != DungeonMap::Zoom && ImGui::TreeNode(labels[i])) {
                                auto& p = o.poses[i];
                                const bool model = i == DungeonMap::Model;
                                changed |=
                                    RelativeValue("X", p.x, origin.dungeon_map.poses[i].x,
                                                  model ? LayoutUnit::Model : LayoutUnit::Pixels);
                                changed |=
                                    RelativeValue("Y", p.y, origin.dungeon_map.poses[i].y,
                                                  model ? LayoutUnit::Model : LayoutUnit::Pixels);
                                changed |= RelativeValue("Scale", p.scale,
                                                         origin.dungeon_map.poses[i].scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Reset")) {
                                    p = origin.dungeon_map.poses[i];
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        ImGui::TextWrapped(
                            "Outside dungeons, shows only the world map and disables A map zoom. X world-map zoom stays native. Soaring is unchanged. Touch targets retain their original positions.");
                        ImGui::Text("Map mode: %s", DungeonMap::status.load() == 2 ? "dungeon"
                                                    : DungeonMap::status.load() == 1
                                                        ? "world"
                                                        : "waiting / guarded");
                        if (changed) {
                            DungeonMap::Apply(o);
                            ItemsMapPrompt::ApplyReturn(state.settings.map_items_prompt);
                            WorldMapPrompt::Apply(state.settings.world_map_zoom_prompt);
                            WorldMapPrompt::ApplyNative(state.settings.world_map_native_zoom);
                            WorldMapPrompt::ApplyBanner(state.settings.world_map_banner);
                            WorldMapPrompt::ApplySelect(state.settings.soaring_native_select,
                                                        state.settings.soaring_select_prompt);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Map settings saved"
                                    : "Map settings save FAILED";
                        }
                    }
                    if (ImGui::CollapsingHeader("Gear menu")) {
                        auto& options = state.settings.inventory_menu.gear;
                        bool changed =
                            ImGui::Checkbox("Gear panels on top screen", &options.enabled);
                        constexpr std::array<const char*, GearMenu::Count> labels{
                            "Main panel and gear", "Right-hand strip",
                            "Brown background",    "Buttons",
                            "Rotating model",      "Description",
                            "Photo and border"};
                        for (unsigned i = 0; i < GearMenu::Count; ++i) {
                            if (i == GearMenu::Background || i == GearMenu::Model ||
                                i == GearMenu::Description)
                                continue;
                            ImGui::PushID(int(i) + 700);
                            if (ImGui::TreeNode(labels[i])) {
                                auto& p = options.poses[i];
                                if (i == GearMenu::Right) {
                                    changed |=
                                        ImGui::Checkbox("Horizontal strip", &options.horizontal);
                                    if (ImGui::Button("Place above main panel")) {
                                        options.horizontal = true;
                                        p.x = options.poses[GearMenu::Panel].x - 260.f;
                                        p.y =
                                            options.poses[GearMenu::Panel].y - 56.f * p.scale - 4.f;
                                        changed = true;
                                    }
                                }
                                changed |=
                                    RelativeValue("X", p.x, origin.inventory_menu.gear.poses[i].x);
                                changed |=
                                    RelativeValue("Y", p.y, origin.inventory_menu.gear.poses[i].y);
                                changed |= RelativeValue("Scale", p.scale,
                                                         origin.inventory_menu.gear.poses[i].scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Reset")) {
                                    p = origin.inventory_menu.gear.poses[i];
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        ImGui::TextWrapped(
                            "Model and description X/Y/scale are shared with Items and Masks under Inventory item menu. Panel contents and selection cursor move together. Touch targets retain their original positions.");
                        if (changed) {
                            GearMenu::Apply(options);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Gear settings saved"
                                    : "Gear settings save FAILED";
                        }
                    }
                    if (ImGui::CollapsingHeader("Inventory item menu")) {
                        auto& options = state.settings.inventory_menu;
                        bool changed = ImGui::Checkbox("Item grid on top screen", &options.enabled);
                        changed |= RelativeValue("Panel X", options.x, origin.inventory_menu.x);
                        changed |= RelativeValue("Panel Y", options.y, origin.inventory_menu.y);
                        changed |= RelativeValue("Panel scale", options.scale,
                                                 origin.inventory_menu.scale, LayoutUnit::Scale);
                        if (ImGui::Button("Reset inventory panel")) {
                            options.x = origin.inventory_menu.x;
                            options.y = origin.inventory_menu.y;
                            options.scale = origin.inventory_menu.scale;
                            changed = true;
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Native grid size")) {
                            options.scale = 1.f;
                            changed = true;
                        }
                        if (ImGui::TreeNode("Masks grid adjustments")) {
                            ImGui::TextWrapped(
                                "Offsets from the shared panel position; scale multiplies the shared panel scale.");
                            changed |= RelativeValue("Masks X offset", options.masks_x,
                                                     origin.inventory_menu.masks_x);
                            changed |= RelativeValue("Masks Y offset", options.masks_y,
                                                     origin.inventory_menu.masks_y);
                            changed |=
                                RelativeValue("Masks scale multiplier", options.masks_scale,
                                              origin.inventory_menu.masks_scale, LayoutUnit::Scale);
                            if (ImGui::Button("Reset Masks adjustments")) {
                                options.masks_x = origin.inventory_menu.masks_x;
                                options.masks_y = origin.inventory_menu.masks_y;
                                options.masks_scale = origin.inventory_menu.masks_scale;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        ImGui::Separator();
                        changed |= ImGui::Checkbox("High-resolution pause background",
                                                   &options.high_res_pause);
                        ImGui::TextWrapped(
                            "Reopen the menu after enabling to capture a fresh background.");
                        ImGui::Text("Pause capture: %ux | %u textures",
                                    PauseCapture::captured_scale.load(),
                                    PauseCapture::bound_textures.load());
                        changed |= ImGui::Checkbox("Animate Items / Masks panel and equipped bar",
                                                   &options.shared_slide);
                        ImGui::TextWrapped(
                            "With the horizontal bar enabled, the vertically stacked brown backgrounds and grid slide left; the equipped strip and top bar slide upward together. Opening and closing move at constant speed.");
                        changed |=
                            ImGui::Checkbox("Horizontal equipped-item bar", &options.bar_enabled);
                        changed |=
                            RelativeValue("Bar X", options.bar_x, origin.inventory_menu.bar_x);
                        changed |=
                            RelativeValue("Bar Y", options.bar_y, origin.inventory_menu.bar_y);
                        changed |=
                            RelativeValue("Bar scale", options.bar_scale,
                                          origin.inventory_menu.bar_scale, LayoutUnit::Scale);
                        changed |= RelativeValue("Slot spacing", options.bar_spacing,
                                                 origin.inventory_menu.bar_spacing);
                        changed |= ImGui::Checkbox("Header shadow on equipped-item bar",
                                                   &options.bar_header_shadow);
                        hover_help("Shades the top bar behind the buttons on Items, Masks and horizontal Gear.");
                        if (options.bar_header_shadow) {
                            changed |= ImGui::SliderFloat("Bar shadow depth", &options.bar_shadow_depth,
                                                          .5f, 24.f, "%.1f px", ImGuiSliderFlags_AlwaysClamp);
                            changed |= ImGui::SliderFloat("Bar shadow opacity", &options.bar_shadow_opacity,
                                                          0.f, 1.f, "%.2f", ImGuiSliderFlags_AlwaysClamp);
                            if (ImGui::Button("Reset bar shadow")) {
                                options.bar_shadow_depth = InventoryMenu::Options{}.bar_shadow_depth;
                                options.bar_shadow_opacity = InventoryMenu::Options{}.bar_shadow_opacity;
                                changed = true;
                            }
                        }
                        const auto bar_content = [&](const char* label,
                                                     NativeInventory::ButtonPose& pose,
                                                     const NativeInventory::ButtonPose& initial) {
                            if (!ImGui::TreeNode(label))
                                return;
                            changed |= RelativeValue("X offset", pose.x, initial.x);
                            changed |= RelativeValue("Y offset", pose.y, initial.y);
                            changed |= RelativeValue("Scale", pose.scale, initial.scale,
                                                     LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                pose = initial;
                                changed = true;
                            }
                            ImGui::TreePop();
                        };
                        bar_content("Button letters (I, X, Y, II)", options.bar_letters,
                                    origin.inventory_menu.bar_letters);
                        bar_content("Equipped item icons", options.bar_items,
                                    origin.inventory_menu.bar_items);
                        if (ImGui::Button("Place bar above grid")) {
                            options.bar_x = options.x;
                            options.bar_y = options.y - 64.f * options.bar_scale - 4.f;
                            changed = true;
                        }
                        ImGui::Separator();
                        ImGui::TextUnformatted("Description — Items / Masks / Gear");
                        changed |= RelativeValue("Description X", options.description_x,
                                                 origin.inventory_menu.description_x);
                        changed |= RelativeValue("Description Y", options.description_y,
                                                 origin.inventory_menu.description_y);
                        changed |= RelativeValue("Description scale", options.description_scale,
                                                 origin.inventory_menu.description_scale,
                                                 LayoutUnit::Scale);
                        if (ImGui::Button("Reset item description")) {
                            options.description_x = origin.inventory_menu.description_x;
                            options.description_y = origin.inventory_menu.description_y;
                            options.description_scale = origin.inventory_menu.description_scale;
                            changed = true;
                        }
                        ImGui::Separator();
                        ImGui::TextUnformatted("Rotating model — Items / Masks / Gear");
                        changed |= RelativeValue("Model X", options.model_x,
                                                 origin.inventory_menu.model_x, LayoutUnit::Model);
                        changed |= RelativeValue("Model Y", options.model_y,
                                                 origin.inventory_menu.model_y, LayoutUnit::Model);
                        changed |=
                            RelativeValue("Model scale", options.model_scale,
                                          origin.inventory_menu.model_scale, LayoutUnit::Scale);
                        if (ImGui::Button("Reset item model")) {
                            options.model_x = origin.inventory_menu.model_x;
                            options.model_y = origin.inventory_menu.model_y;
                            options.model_scale = origin.inventory_menu.model_scale;
                            changed = true;
                        }
                        ImGui::TextWrapped(
                            "Live offsets from the original positions. Model offsets use 3D units; small adjustments are best. Positive X moves right; positive Y moves down.");
                        ImGui::Separator();
                        changed |=
                            ImGui::Checkbox("Menu buttons on top screen", &options.buttons_enabled);
                        const char* button_names[] = {"Back button", "Gear button", "Masks button",
                                                      "Items button"};
                        for (unsigned i = 0; i < 4; ++i) {
                            ImGui::PushID(button_names[i]);
                            if (ImGui::TreeNode(button_names[i])) {
                                auto& b =
                                    i == 1 ? options.gear_button : options.buttons[i ? i - 1 : 0];
                                const auto& initial =
                                    i == 1 ? origin.inventory_menu.gear_button
                                           : origin.inventory_menu.buttons[i ? i - 1 : 0];
                                changed |= RelativeValue("X", b.x, initial.x);
                                changed |= RelativeValue("Y", b.y, initial.y);
                                changed |= RelativeValue("Scale", b.scale, initial.scale,
                                                         LayoutUnit::Scale);
                                if (ImGui::Button("Reset")) {
                                    b = initial;
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            ImGui::PopID();
                        }
                        if (ImGui::TreeNode("Menu button prompts")) {
                            auto& h = options.help;
                            changed |= ImGui::Checkbox("Show prompts", &h.enabled);
                            float opacity = h.opacity * 100;
                            if (ImGui::SliderFloat("Map and item-selection prompt opacity",
                                                   &opacity, 0, 100, "%.0f%%",
                                                   ImGuiSliderFlags_AlwaysClamp)) {
                                h.opacity = opacity / 100;
                                changed = true;
                            }
                            hover_help(
                                "Applies to the Items / Map and world map zoom prompts, and to Choose / Cancel when giving an item or mask.");
                            int arrangement = h.horizontal ? 1 : 0;
                            if (ImGui::Combo("Arrangement", &arrangement,
                                             "Vertical\0Horizontal\0")) {
                                h.horizontal = arrangement == 1;
                                changed = true;
                            }
                            changed |= RelativeValue("Prompt spacing", h.spacing,
                                                     origin.inventory_menu.help.spacing);
                            changed |= RelativeValue("Button / text spacing", h.button_gap,
                                                     origin.inventory_menu.help.button_gap);
                            changed |= RelativeValue("Button size", h.button_scale,
                                                     origin.inventory_menu.help.button_scale,
                                                     LayoutUnit::Scale);
                            changed |= RelativeValue("Text size", h.text_scale,
                                                     origin.inventory_menu.help.text_scale,
                                                     LayoutUnit::Scale);
                            if (!h.horizontal)
                                changed |= RelativeValue("Group X", h.pose.x,
                                                         origin.inventory_menu.help.pose.x);
                            changed |= RelativeValue("Group Y", h.pose.y,
                                                     origin.inventory_menu.help.pose.y);
                            changed |= RelativeValue("Group scale", h.pose.scale,
                                                     origin.inventory_menu.help.pose.scale,
                                                     LayoutUnit::Scale);
                            if (ImGui::Button("Reset prompts")) {
                                h = origin.inventory_menu.help;
                                h.enabled = true;
                                h.horizontal = false;
                                h.opacity = 1;
                                h.vignette.enabled = true;
                                h.vignette.opacity = MenuHelp::BottomVignette{}.opacity;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("R - Map prompt")) {
                            ImGui::TextUnformatted("Whole prompt");
                            ImGui::TextWrapped("Edit L / Items separately under Map menu.");
                            auto& b = options.map_prompt;
                            changed |= RelativeValue("X", b.x, origin.inventory_menu.map_prompt.x);
                            changed |= RelativeValue("Y", b.y, origin.inventory_menu.map_prompt.y);
                            changed |= RelativeValue("Scale", b.scale,
                                                     origin.inventory_menu.map_prompt.scale,
                                                     LayoutUnit::Scale);
                            if (ImGui::Button("Reset global pose")) {
                                b = origin.inventory_menu.map_prompt;
                                changed = true;
                            }
                            const char* labels[] = {"R button", "Red arrow", "Map text"};
                            for (unsigned i = 0; i < 3; ++i) {
                                if (ImGui::TreeNode(labels[i])) {
                                    auto& p = options.map_prompt_elements[i];
                                    changed |= RelativeValue(
                                        "X", p.x, origin.inventory_menu.map_prompt_elements[i].x);
                                    changed |= RelativeValue(
                                        "Y", p.y, origin.inventory_menu.map_prompt_elements[i].y);
                                    changed |= RelativeValue(
                                        "Scale", p.scale,
                                        origin.inventory_menu.map_prompt_elements[i].scale,
                                        LayoutUnit::Scale);
                                    if (ImGui::Button("Reset")) {
                                        p = origin.inventory_menu.map_prompt_elements[i];
                                        changed = true;
                                    }
                                    ImGui::TreePop();
                                }
                            }
                            if (ImGui::Button("Reset entire Map prompt")) {
                                b = origin.inventory_menu.map_prompt;
                                options.map_prompt_elements =
                                    origin.inventory_menu.map_prompt_elements;
                                changed = true;
                            }
                            ImGui::TreePop();
                        }
                        ImGui::TextWrapped(
                            "Button offsets are relative to their original positions. Scaling keeps each button anchored. Requires Item grid on top screen; touch targets retain their original positions.");
                        ImGui::Separator();
                        changed |= ImGui::Checkbox("Brown background on top screen",
                                                   &options.background_enabled);
                        ImGui::TextWrapped(
                            "Background placement and shadow: see Shared brown backgrounds.");
                        if (changed) {
                            InventoryMenu::Apply(options);
                            if (inspection_paused.load())
                                step_requested.store(true);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Inventory settings saved"
                                    : "Inventory settings save FAILED";
                        }
                        ImGui::TextWrapped(
                            "Live position and scale for the Items grid, icons and quantities. Negative Y moves upward. The horizontal bar keeps slot frames, labels and icons upright. Navigation and touch input retain their original arrangement.");
                        ImGui::Text("Native inventory: %s | separate icons: %u",
                                    NativeInventory::status.load() == 2 ? "active"
                                    : NativeInventory::status.load() >= 3
                                        ? "guarded / unsupported layout"
                                        : "waiting for Items menu",
                                    NativeInventory::routed_icons.load());
                    }
                    if (ImGui::CollapsingHeader("Submenu headers")) {
                        const auto base = SubmenuHeader::InstalledPose();
                        auto options = state.settings.live_submenu_header
                                           ? state.settings.submenu_header
                                           : base;
                        const auto& original_header = origin.submenu_header;
                        bool changed = false;
                        for (const auto& field : SubmenuHeader::Fields)
                            changed |= RelativeValue(
                                field.label, options.*field.member, original_header.*field.member,
                                field.lo > 0 ? LayoutUnit::Scale : LayoutUnit::Pixels);
                        if (ImGui::Button("Widescreen header preset")) {
                            options = SubmenuHeader::Widescreen();
                            changed = true;
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Background-only test")) {
                            options = SubmenuHeader::Options{};
                            changed = true;
                        }
                        if (ImGui::Button("Restore installed header")) {
                            options = base;
                            changed = true;
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Restore original header")) {
                            options = SubmenuHeader::Original();
                            changed = true;
                        }
                        auto& clock = state.settings.header_clock;
                        bool motion_changed =
                            ImGui::Checkbox("Rotate banner sun clockwise", &clock.rotate_sun);
                        ImGui::BeginDisabled(!clock.rotate_sun);
                        motion_changed |=
                            ImGui::SliderFloat("Sun rotation speed", &clock.sun_rpm, .5f, 60.f,
                                               "%.1f RPM", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::EndDisabled();
                        motion_changed |= ImGui::Checkbox("Rock banner moon", &clock.rock_moon);
                        ImGui::BeginDisabled(!clock.rock_moon);
                        motion_changed |=
                            ImGui::SliderFloat("Moon tilt each way", &clock.moon_degrees, 0.f, 30.f,
                                               "%.1f degrees", ImGuiSliderFlags_AlwaysClamp);
                        motion_changed |=
                            ImGui::SliderFloat("Moon sway cycle", &clock.moon_seconds, 1.f, 30.f,
                                               "%.1f s", ImGuiSliderFlags_AlwaysClamp);
                        ImGui::EndDisabled();
                        if (motion_changed)
                            SubmenuHeader::ConfigureClock(clock);
                        if (changed) {
                            state.settings.live_submenu_header = true;
                            state.settings.submenu_header = options;
                            SubmenuHeader::Configure(base, options);
                        }
                        if (changed || motion_changed) {
                            if (inspection_paused.load())
                                step_requested.store(true);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Header settings saved"
                                    : "Header settings save FAILED";
                        }
                    }
                    if (ImGui::CollapsingHeader("Audio")) {
                        audio_accuracy_controls();
                        mute_music_control();
                    }
                    if (ImGui::CollapsingHeader("Audio diagnostics")) {
                        static bool pending = false;
                        if (!pending && ImGui::Button("Capture rupee audio (10 seconds)")) {
                            AudioCapture::Start();
                            pending = true;
                        }
                        if (pending && AudioCapture::Running())
                            ImGui::TextUnformatted(
                                "Capturing: close F1, collect one rupee, then return here.");
                        if (pending && !AudioCapture::Running()) {
                            std::scoped_lock lock(AudioCapture::mutex);
                            const QString path =
                                state.directory + "audio-capture-" +
                                QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz") +
                                ".bin";
                            QSaveFile file(path);
                            const auto& b = AudioCapture::bytes;
                            const bool ok = file.open(QIODevice::WriteOnly) &&
                                            file.write(reinterpret_cast<const char*>(b.data()),
                                                       qint64(b.size())) == qint64(b.size()) &&
                                            file.commit();
                            state.status =
                                ok ? ("Audio capture saved: " + path +
                                      (AudioCapture::truncated ? " (size limit reached)" : ""))
                                   : "Audio capture save FAILED";
                            AudioCapture::bytes.clear();
                            pending = false;
                        }
                        ImGui::TextWrapped(
                            "HLE only. Captures individual voices and playback settings for 10 seconds. Reopen this section afterward to save the capture.");
                    }
                    if (ImGui::CollapsingHeader("Restoration HUD")) {
                        if (ImGui::TreeNode("D-pad position")) {
                            auto& x = state.settings.dpad_offset_x;
                            auto& y = state.settings.dpad_offset_y;
                            bool changed = RelativeValue("X", x, origin.dpad_offset_x);
                            changed |= RelativeValue("Y", y, origin.dpad_offset_y);
                            if (ImGui::Button("Reset")) {
                                x = origin.dpad_offset_x;
                                y = origin.dpad_offset_y;
                                changed = true;
                            }
                            if (changed) {
                                PlayerHud::ApplyDpadPosition(x, y);
                                state.status =
                                    state.settings.Save(state.directory + "presentation.json")
                                        ? "D-pad position saved"
                                        : "D-pad position save FAILED";
                            }
                            ImGui::TextWrapped(
                                "Moves the D-pad and its Tatl prompt live. User-facing HUD offsets apply on top. No restart required.");
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Rupees / Keys")) {
                            auto& p = state.settings.rupee_keys;
                            bool changed = RelativeValue("X", p.x, origin.rupee_keys.x);
                            changed |= RelativeValue("Y", p.y, origin.rupee_keys.y);
                            changed |= RelativeValue("Scale", p.scale, origin.rupee_keys.scale,
                                                     LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                p = origin.rupee_keys;
                                changed = true;
                            }
                            if (changed) {
                                PlayerHud::ApplyRupeeKeys(p);
                                state.status =
                                    state.settings.Save(state.directory + "presentation.json")
                                        ? "Rupees / keys saved"
                                        : "Rupees / keys save FAILED";
                            }
                            ImGui::TextWrapped(
                                "Live default position and size for both counters, including icons and numbers. User-facing HUD adjustments apply on top.");
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Epona carrots")) {
                            auto& p = state.settings.carrots;
                            bool changed = RelativeValue("X", p.x, origin.carrots.x);
                            changed |= RelativeValue("Y", p.y, origin.carrots.y);
                            auto& n64_y = state.settings.player_hud.authored.n64_carrots_y;
                            changed |= RelativeValue("N64 clock Y offset", n64_y,
                                                     origin.player_hud.authored.n64_carrots_y);
                            changed |= final_hours_carrots(state.settings.carrots_final_hours_y);
                            changed |= RelativeValue("Scale", p.scale, origin.carrots.scale,
                                                     LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                p = origin.carrots;
                                n64_y = origin.player_hud.authored.n64_carrots_y;
                                state.settings.carrots_final_hours_y = origin.carrots_final_hours_y;
                                changed = true;
                            }
                            auto& shadow = state.settings.carrot_shadow;
                            if (ImGui::TreeNode("Hard shadow")) {
                                changed |= ImGui::Checkbox("Enabled", &shadow.enabled);
                                changed |=
                                    ImGui::SliderFloat("Horizontal offset", &shadow.x, -12.f, 12.f,
                                                       "%.1f px", ImGuiSliderFlags_AlwaysClamp);
                                changed |=
                                    ImGui::SliderFloat("Vertical offset", &shadow.y, -12.f, 12.f,
                                                       "%.1f px", ImGuiSliderFlags_AlwaysClamp);
                                changed |= ImGui::SliderFloat("Opacity", &shadow.opacity, 0.f, 1.f,
                                                              "%.2f", ImGuiSliderFlags_AlwaysClamp);
                                if (ImGui::Button("Reset shadow")) {
                                    shadow = {};
                                    changed = true;
                                }
                                ImGui::TreePop();
                            }
                            if (changed) {
                                PlayerHud::ApplyCarrots(p);
                                ApplyHudLayout(state.settings);
                                ItemShadow::ApplyCarrots(shadow);
                                if (inspection_paused.load())
                                    step_requested.store(true);
                                state.status =
                                    state.settings.Save(state.directory + "presentation.json")
                                        ? "Epona carrots saved"
                                        : "Epona carrots save FAILED";
                            }
                            ImGui::TextWrapped(
                                "Moves all six carrots together and scales around their center. User HUD adjustments apply on top.");
                            ImGui::TreePop();
                        }
                        if (ImGui::TreeNode("Minigame score counter")) {
                            auto& o = state.settings.minigame_hud;
                            ImGui::PushID("minigame_hud");
                            bool changed = RelativeValue("X", o.x, origin.minigame_hud.x);
                            changed |= RelativeValue("Y", o.y, origin.minigame_hud.y);
                            changed |= RelativeValue("Scale", o.scale, origin.minigame_hud.scale,
                                                     LayoutUnit::Scale);
                            if (ImGui::Button("Reset")) {
                                o = origin.minigame_hud;
                                changed = true;
                            }
                            if (changed) {
                                MinigameHud::Apply(o);
                                state.status =
                                    state.settings.Save(state.directory + "presentation.json")
                                        ? "Minigame counter saved"
                                        : "Minigame counter save FAILED";
                            }
                            ImGui::TextWrapped(
                                "Moves and scales the minigame icon and score together, including logs and Zora hoops. Changes apply live. Negative Y moves upward.");
                            ImGui::PopID();
                            ImGui::TreePop();
                        }
                        RelativeValue(
                            "HUD scale", state.settings.restoration_hud_scale,
                            origin.restoration_hud_scale, LayoutUnit::Scale, -LayoutLimit,
                            LayoutLimit,
                            "Scales the Restoration HUD. Zero restores the original scale.");
                        bool apply = ImGui::IsItemDeactivatedAfterEdit();
                        RelativeValue(
                            "Magic bar Y", state.settings.magic_bar_y, origin.magic_bar_y,
                            LayoutUnit::Pixels, -LayoutLimit, LayoutLimit,
                            "Moves only the magic meter. The HUD groups stay anchored and the clock stays centered.");
                        apply |= ImGui::IsItemDeactivatedAfterEdit();
                        if (RelativeValue("Magic bar height", state.settings.magic_bar_height,
                                          origin.magic_bar_height, LayoutUnit::Scale))
                            PlayerHud::ApplyMagicHeight(state.settings.magic_bar_height);
                        if (ImGui::IsItemDeactivatedAfterEdit())
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Magic bar height saved (applied live)"
                                    : "Magic bar height save FAILED";
                        auto& width = state.settings.player_hud.authored.magic_width;
                        const auto initial_width = origin.player_hud.authored.magic_width;
                        bool width_changed = RelativeValue("Magic bar width", width, initial_width,
                                                           LayoutUnit::Scale);
                        hover_help("Shares the Width control in F1 HUD → Magic meter.");
                        ImGui::SameLine();
                        if (ImGui::Button("Reset magic bar width")) {
                            width = initial_width;
                            width_changed = true;
                        }
                        if (width_changed) {
                            ApplyHudLayout(state.settings);
                            state.status =
                                state.settings.Save(state.directory + "presentation.json")
                                    ? "Magic bar width saved"
                                    : "Magic bar width save FAILED";
                        }
                        RelativeValue("D-pad Y", state.settings.dpad_y, origin.dpad_y,
                                      LayoutUnit::Pixels, -LayoutLimit, LayoutLimit,
                                      "Moves the D-pad vertically in the Restoration HUD.");
                        apply |= ImGui::IsItemDeactivatedAfterEdit();
                        ImGui::SameLine();
                        if (ImGui::Button("Reset HUD scale")) {
                            state.settings.restoration_hud_scale = origin.restoration_hud_scale;
                            apply = true;
                        }
                        restart_help("Restore the original HUD scale.");
                        if (ImGui::Button("Reset magic bar Y")) {
                            state.settings.magic_bar_y = origin.magic_bar_y;
                            apply = true;
                        }
                        restart_help("Restore the original magic meter position.");
                        if (apply) {
                            const auto error = RestorationHud::Install(
                                state.settings.restoration_hud_scale, state.settings.magic_bar_y,
                                state.settings.magic_bar_height, state.settings.dpad_y);
                            if (!error.isEmpty())
                                state.status = error;
                            else {
                                const bool saved =
                                    state.settings.Save(state.directory + "presentation.json");
                                state.status = saved ? "HUD layout saved"
                                                     : "HUD layout updated. Settings save FAILED.";
                            }
                        }
                    }
                    bool picker_tab = false, advanced_tab = false;
                    if (ImGui::BeginTabBar("Presentation tabs")) {
                        if (ImGui::BeginTabItem("Groups")) {
                            if (ImGui::CollapsingHeader("Create panel copy")) {
                                static char panel_name[64] = "panel", panel_folder[64] = "menus";
                                ImGui::InputText("New group name", panel_name, sizeof(panel_name));
                                ImGui::InputText("Folder", panel_folder, sizeof(panel_folder));
                                const auto create_panel = [&](bool import_notebook) {
                                    Profiles::Profile p;
                                    p.name = panel_name;
                                    p.id = std::string(panel_folder) + "/" + panel_name + ".json";
                                    p.panel_copy = true;
                                    p.presentation = true;
                                    p.enabled = false;
                                    p.scale = .5f;
                                    p.x = .05f;
                                    p.y = .3f;
                                    if (import_notebook) {
                                        p.scale = Notebook::detail_scale.load();
                                        p.x = Notebook::detail_x.load();
                                        p.y = Notebook::detail_y.load();
                                        p.crop = {0.f, Notebook::detail_top.load() / 240.f, 1.f,
                                                  Notebook::detail_bottom.load() / 240.f};
                                        p.required_context = "notebook/notebook_open_signal.json";
                                        std::lock_guard lock(Notebook::exclusions_mutex);
                                        p.exclusions = Notebook::exclusions;
                                    }
                                    for (const auto& existing : Profiles::List())
                                        if (existing.id == p.id) {
                                            state.status = "Name already exists; choose a new name";
                                            return;
                                        }
                                    p.layout_origin = {p.x, p.y, p.scale};
                                    const auto result = Profiles::Save(p);
                                    state.status = QString::fromStdString(result);
                                    if (result.starts_with("Saved")) {
                                        state.active_profile = QString::fromStdString(p.id);
                                        if (import_notebook)
                                            Notebook::detail_preview.store(false);
                                    }
                                };
                                if (ImGui::Button("Create saved panel group"))
                                    create_panel(false);
                                ImGui::TextWrapped(
                                    "Created disabled. Select source, crop and visibility below, then enable and save. No texture capture needed except for background exclusions.");
                            }
                            const auto profiles = Profiles::List();
                            ImGui::TextWrapped("%s", Profiles::Status().c_str());
                            if (Profiles::guest_conflicts.load())
                                ImGui::TextWrapped(
                                    "Overlapping guest profiles detected: first filename wins. Disable unwanted duplicate groups.");
                            if (ImGui::BeginTable("Profile browser", 2,
                                                  ImGuiTableFlags_Resizable)) {
                                ImGui::TableNextColumn();
                                QSet<QString> folders{"title-screen", "file-select", "hud",
                                                      "menus"};
                                for (const auto& p : profiles)
                                    folders.insert(QString::fromStdString(p.id).section('/', 0, 0));
                                auto sorted_folders = folders.values();
                                std::sort(sorted_folders.begin(), sorted_folders.end());
                                for (const auto& folder_name : sorted_folders) {
                                    const auto folder = folder_name.toStdString();
                                    if (ImGui::TreeNode(folder.c_str())) {
                                        for (const auto& p : profiles) {
                                            if (!p.id.starts_with(std::string(folder) + "/"))
                                                continue;
                                            const auto label =
                                                p.name +
                                                (p.panel_copy     ? " [Panel copy]"
                                                 : p.presentation ? " [Copy to top]"
                                                                  : " [Adjust original]") +
                                                (p.enabled ? "" : " [Disabled]");
                                            if (ImGui::Selectable(
                                                    label.c_str(),
                                                    state.active_profile.toStdString() == p.id))
                                                state.active_profile = QString::fromStdString(p.id);
                                        }
                                        ImGui::TreePop();
                                    }
                                }
                                if (ImGui::Button("Deselect profile"))
                                    state.active_profile.clear();
                                ImGui::TableNextColumn();
                                for (auto p : profiles) {
                                    if (state.active_profile.toStdString() != p.id)
                                        continue;
                                    ImGui::TextUnformatted(p.name.c_str());
                                    ImGui::TextUnformatted(p.presentation
                                                               ? "Copy to top screen"
                                                               : "Adjust in original screen");
                                    ImGui::Text("Identity rules: %u", unsigned(p.rules.size()));
                                    if (p.atlas_selection) {
                                        unsigned cells = 0, rectangles = 0;
                                        for (const auto& g : p.atlas_grids) {
                                            cells += g.cells.size();
                                            rectangles += g.rectangles.size();
                                        }
                                        ImGui::Text("Atlas: %u cells, %u rectangles", cells,
                                                    rectangles);
                                    }
                                    if (p.rules.empty() && !p.panel_copy)
                                        ImGui::TextWrapped(
                                            "Needs recapture: select the textures, then Add selected to active profile.");
                                    bool changed = ImGui::Checkbox("Enabled", &p.enabled);
                                    if (!p.panel_copy)
                                        changed |= ImGui::Checkbox("Observe only (no transform)",
                                                                   &p.signal_only);
                                    int render_mode = p.panel_copy ? 2 : p.presentation ? 1 : 0;
                                    if (ImGui::Combo(
                                            "Placement", &render_mode,
                                            "Adjust original\0Copy to top screen\0Panel copy\0")) {
                                        p.presentation = render_mode != 0;
                                        p.panel_copy = render_mode == 2;
                                        if (p.panel_copy) {
                                            p.atlas_selection = false;
                                            p.atlas_grids.clear();
                                        }
                                        changed = true;
                                    }
                                    if (p.presentation) {
                                        int source_screen = p.source_top ? 0 : 1;
                                        if (ImGui::Combo("Presentation source", &source_screen,
                                                         "Top screen\0Bottom screen\0")) {
                                            p.source_top = source_screen == 0;
                                            changed = true;
                                        }
                                    }
                                    std::vector<const char*> context_items{"None"};
                                    std::vector<std::string> context_ids{""};
                                    for (const auto& candidate : profiles) {
                                        if (candidate.id == p.id || candidate.rules.empty() ||
                                            candidate.panel_copy)
                                            continue;
                                        context_ids.push_back(candidate.id);
                                    }
                                    context_items.reserve(context_ids.size());
                                    if (!p.required_context.empty() &&
                                        std::find(context_ids.begin(), context_ids.end(),
                                                  p.required_context) == context_ids.end())
                                        context_ids.push_back(p.required_context);
                                    for (size_t i = 1; i < context_ids.size(); ++i)
                                        context_items.push_back(context_ids[i].c_str());
                                    int context_index = 0;
                                    for (int i = 1; i < int(context_ids.size()); ++i)
                                        if (context_ids[i] == p.required_context)
                                            context_index = i;
                                    if (ImGui::Combo("Visible when", &context_index,
                                                     context_items.data(),
                                                     int(context_items.size()))) {
                                        p.required_context = context_ids[context_index];
                                        changed = true;
                                    }
                                    ImGui::TextWrapped(
                                        "Presentation appears only while this context profile matches.");
                                    if (ImGui::TreeNode("Fade source and diagnostics")) {
                                        std::vector<std::string> fade_ids{""};
                                        for (const auto& candidate : profiles)
                                            if (candidate.id != p.id && !candidate.panel_copy &&
                                                !candidate.rules.empty())
                                                fade_ids.push_back(candidate.id);
                                        if (!p.fade_source.empty() &&
                                            std::find(fade_ids.begin(), fade_ids.end(),
                                                      p.fade_source) == fade_ids.end())
                                            fade_ids.push_back(p.fade_source);
                                        std::vector<const char*> labels{"None"};
                                        int selected = 0;
                                        for (size_t i = 1; i < fade_ids.size(); ++i) {
                                            labels.push_back(fade_ids[i].c_str());
                                            if (fade_ids[i] == p.fade_source)
                                                selected = int(i);
                                        }
                                        if (ImGui::Combo("Fade source group", &selected,
                                                         labels.data(), int(labels.size()))) {
                                            p.fade_source = fade_ids[selected];
                                            p.follow_fade = false;
                                            changed = true;
                                        }
                                        const auto probe = Profiles::LastFadeProbe(
                                            p.fade_source.empty() ? p.id : p.fade_source);
                                        ImGui::Text("Source matched draws last frame: %u",
                                                    probe.draws);
                                        for (int i = 0; i < 7; ++i)
                                            ImGui::Text("%s %d alpha: %.3f .. %.3f",
                                                        i == 6 ? "Blend" : "TEV", i == 6 ? 0 : i,
                                                        probe.minimum[i], probe.maximum[i]);
                                        changed |= ImGui::Combo(
                                            "Alpha channel", &p.fade_channel,
                                            "TEV 0\0TEV 1\0TEV 2\0TEV 3\0TEV 4\0TEV 5\0Blend constant\0");
                                        ImGui::BeginDisabled(!p.presentation ||
                                                             p.fade_source.empty() ||
                                                             p.signal_only);
                                        changed |= ImGui::Checkbox("Follow verified alpha channel",
                                                                   &p.follow_fade);
                                        ImGui::EndDisabled();
                                        ImGui::TextWrapped(
                                            "Raw alpha constants, not measured final opacity. Open/close the menu and verify a channel follows its fade before enabling. Absent or conflicting source draws hide the copy. Applies to copies only; does not stop source scrolling or replace its own fade.");
                                        ImGui::TreePop();
                                    }
                                    if (p.panel_copy) {
                                        changed |=
                                            RelativeValue("Panel width", p.scale,
                                                          p.layout_origin[2], LayoutUnit::Scale);
                                        changed |= RelativeValue("Panel X", p.x, p.layout_origin[0],
                                                                 LayoutUnit::ScreenPercent);
                                        changed |= RelativeValue("Panel Y", p.y, p.layout_origin[1],
                                                                 LayoutUnit::ScreenPercent);
                                        const int w = p.source_top ? 400 : 320;
                                        int l = int(std::lround(p.crop[0] * w)),
                                            t = int(std::lround(p.crop[1] * 240));
                                        int r = int(std::lround(p.crop[2] * w)),
                                            b = int(std::lround(p.crop[3] * 240));
                                        bool crop =
                                            ImGui::SliderInt("Source left (pixels)", &l, 0, r - 1);
                                        crop |=
                                            ImGui::SliderInt("Source top (pixels)", &t, 0, b - 1);
                                        crop |=
                                            ImGui::SliderInt("Source right (pixels)", &r, l + 1, w);
                                        crop |= ImGui::SliderInt("Source bottom (pixels)", &b,
                                                                 t + 1, 240);
                                        if (crop) {
                                            p.crop = {float(l) / w, float(t) / 240, float(r) / w,
                                                      float(b) / 240};
                                            changed = true;
                                        }
                                        ImGui::Text("Excluded draw rules: %u",
                                                    unsigned(p.exclusions.size()));
                                        if (ImGui::Button("Clear background exclusions")) {
                                            p.exclusions.clear();
                                            changed = true;
                                        }
                                        ImGui::TextWrapped(
                                            "To exclude a background: keep this group selected, capture/select its texture in Select, then Exclude selected from panel copy. Return here to Save group. Original screen remains intact. Unsupported draws may be missing.");
                                    } else
                                        changed |= EditTransform(p);
                                    ImGui::TextUnformatted(
                                        "Transition: instant. Fade / freeze / move are not implemented.");
                                    if (changed) {
                                        Profiles::Update(p);
                                        if (inspection_paused.load())
                                            step_requested.store(true);
                                    }
                                    if (ImGui::Button("Save group"))
                                        state.status = QString::fromStdString(Profiles::Save(p));
                                    if (!p.panel_copy &&
                                        ImGui::Button("Edit selection in Select tab")) {
                                        const auto keys = Profiles::CapturedKeys(p);
                                        if (keys.empty())
                                            state.status =
                                                "Capture textures while this group is visible first";
                                        else {
                                            Textures::SetSelection(keys);
                                            state.draft = p;
                                            state.atlas_index = -1;
                                            const auto folder = p.id.substr(0, p.id.find('/'));
                                            const char* names[] = {"title-screen", "file-select",
                                                                   "hud", "menus", "notebook"};
                                            for (int n = 0; n < 5; ++n)
                                                if (folder == names[n])
                                                    state.group_folder = n;
                                            std::snprintf(state.group_name,
                                                          sizeof(state.group_name), "%s",
                                                          p.name.c_str());
                                            state.status = "Group selected; open Select";
                                        }
                                    }
                                }
                                ImGui::EndTable();
                            }
                            ImGui::EndTabItem();
                        }
                        if (ImGui::BeginTabItem("Select")) {
                            picker_tab = true;
                            ImGui::EndTabItem();
                        }
                        if (ImGui::BeginTabItem("Advanced")) {
                            advanced_tab = true;
                            ImGui::TextUnformatted("Azahar-derived application | developer slice");
                            ImGui::TextUnformatted(
                                "MM3D semantic mode: INACTIVE (cartridge revision unverified)");
                            ImGui::Text("Host FPS (present submissions): %.2f",
                                        state.timing.host_fps);
                            ImGui::Text("Guest FPS (GSP submissions): %.2f",
                                        state.timing.guest_fps);
                            ImGui::Text("Host frame: %llu | Guest frame: %llu",
                                        static_cast<unsigned long long>(state.timing.host_frames),
                                        static_cast<unsigned long long>(guest_frames.load()));
                            ImGui::Text("CPU present interval: %.3f ms | max: %.3f ms",
                                        state.timing.interval_ms, state.timing.max_interval_ms);
                            ImGui::TextWrapped(
                                "GSP submissions are not verified simulation ticks. These timings do not measure GPU completion or input-to-photon latency.");
                            ImGui::BeginDisabled(InterpolationPerformance::pending.load());
                            if (ImGui::Button("Capture interpolation performance (30 seconds)"))
                                InterpolationPerformance::Start(CameraMidpoint::enabled.load(),
                                                                CameraMidpoint::present_60.load());
                            ImGui::EndDisabled();
                            ImGui::TextWrapped(
                                "Starts after 3 seconds. Close settings and stay in the same scene. Capture once with interpolation off, then again with it on, using the same resolution and draw distances. CPU timings and completed GPU submission timings go to the emulator log. GPU timestamps require device support; these are not display latency measurements. Avoid other diagnostic captures during this comparison.");
                            if (InterpolationPerformance::pending.load())
                                ImGui::TextUnformatted("Performance capture pending or active.");
                            if (ImGui::Button("Trace input timing (30 seconds)"))
                                InputLatency::Start();
                            ImGui::TextWrapped(
                                "Close F1, then press and release a keyboard key mapped to A several times, about one second apart. Then repeat with the controller. Timing is written to the emulator log; it does not identify the first visibly responding frame.");
                            ImGui::TextWrapped(
                                "For pause opening timing, return to gameplay from Items or Masks before starting the trace. Close F1, open the menu with %s, close it, and repeat. The log records the HUD skip, backdrop draw, first panel submission and first panel in view. To also measure cursor response, tap toward a neighboring slot.",
                                state.settings.swap_start_select ? "Start" : "Select");
                            if (InputLatency::Active())
                                ImGui::TextUnformatted("Input timing capture active.");
                            ImGui::Separator();
                            ImGui::TextUnformatted(
                                "Scene/room, camera matrices, draw identity: unavailable");
                            ImGui::TextUnformatted(
                                "Interpolation resets / unsupported draws: not instrumented");
                            ImGui::EndTabItem();
                        }
                        if (ImGui::BeginTabItem("Overrides")) {
                            if (ImGui::CollapsingHeader("Live widescreen fade test")) {
                                ImGui::TextWrapped(
                                    "Capture, trigger a transition, then choose a candidate. Test removes widescreen compression for matching draws for 30 seconds. Other UI sharing that draw signature can also change.");
                                if (ImGui::Button("Capture transition draws (30 s)"))
                                    WidescreenProbe::Capture();
                                ImGui::SameLine();
                                if (ImGui::Button("Stop / reset live test"))
                                    WidescreenProbe::Stop();
                                std::scoped_lock probe_lock(WidescreenProbe::mutex);
                                ImGui::Text("Capture: %s | candidates: %u",
                                            WidescreenProbe::Now() < WidescreenProbe::capture_until
                                                ? "running"
                                                : "stopped",
                                            unsigned(WidescreenProbe::candidates.size()));
                                if (ImGui::Button("Export widescreen draw report")) {
                                    QJsonArray draws;
                                    for (const auto& c : WidescreenProbe::candidates) {
                                        const auto& d = c.draw;
                                        QJsonArray scissor;
                                        for (int v : c.scissor)
                                            scissor.append(v);
                                        draws.append(
                                            QJsonObject{{"shader", QString::number(d.shader, 16)},
                                                        {"swizzle", QString::number(d.swizzle, 16)},
                                                        {"vertices", int(d.vertices)},
                                                        {"width", int(d.width)},
                                                        {"height", int(d.height)},
                                                        {"textures", int(d.textures)},
                                                        {"blend", int(d.blend)},
                                                        {"depth", int(d.depth)},
                                                        {"observations", int(c.observations)},
                                                        {"scissor", scissor}});
                                    }
                                    QSaveFile file(state.directory + "widescreen-draws.json");
                                    const auto data =
                                        QJsonDocument(QJsonObject{{"draws", draws}}).toJson();
                                    const bool saved = file.open(QIODevice::WriteOnly) &&
                                                       file.write(data) == data.size() &&
                                                       file.commit();
                                    state.status = saved ? "Widescreen draw report saved"
                                                         : "Widescreen draw report save FAILED";
                                }
                                if (ImGui::BeginListBox("Candidate draw", ImVec2(-1, 140))) {
                                    for (int i = 0; i < int(WidescreenProbe::candidates.size());
                                         ++i) {
                                        const auto& c = WidescreenProbe::candidates[i];
                                        char label[160];
                                        std::snprintf(
                                            label, sizeof(label),
                                            "#%d %s | %u vertices | shader %016llx | %u sightings",
                                            i, c.draw.textures ? "Textured" : "Untextured",
                                            c.draw.vertices,
                                            static_cast<unsigned long long>(c.draw.shader),
                                            c.observations);
                                        if (ImGui::Selectable(label,
                                                              WidescreenProbe::selected == i)) {
                                            WidescreenProbe::selected = i;
                                            WidescreenProbe::test_until = 0;
                                        }
                                    }
                                    ImGui::EndListBox();
                                }
                                ImGui::BeginDisabled(WidescreenProbe::selected < 0);
                                if (ImGui::Button("Test selected: fill widescreen (30 s)")) {
                                    WidescreenProbe::bypassed = 0;
                                    WidescreenProbe::test_until = WidescreenProbe::Now() + 30000;
                                }
                                ImGui::EndDisabled();
                                ImGui::BeginDisabled(WidescreenProbe::selected < 0);
                                if (ImGui::Button("Add selected to saved fullscreen effects")) {
                                    auto next = state.settings;
                                    const auto draw =
                                        WidescreenProbe::candidates[WidescreenProbe::selected].draw;
                                    if (draw != WidescreenProbe::TransitionOverlay &&
                                        std::find(next.fullscreen_draws.begin(),
                                                  next.fullscreen_draws.end(),
                                                  draw) == next.fullscreen_draws.end())
                                        next.fullscreen_draws.push_back(draw);
                                    if (QDir().mkpath(state.directory) &&
                                        next.Save(state.directory + "presentation.json")) {
                                        state.settings = next;
                                        WidescreenProbe::saved_draws = next.fullscreen_draws;
                                        WidescreenProbe::test_until = 0;
                                    } else
                                        state.status = "Fullscreen draw save FAILED";
                                }
                                ImGui::EndDisabled();
                                ImGui::TextUnformatted(
                                    "Scene-transition fix: built in and always retained.");
                                ImGui::Text("Saved fullscreen effects: %u",
                                            unsigned(state.settings.fullscreen_draws.size()));
                                for (unsigned i = 0; i < state.settings.fullscreen_draws.size();
                                     ++i) {
                                    const auto& d = state.settings.fullscreen_draws[i];
                                    ImGui::PushID(int(i) + 2100);
                                    ImGui::Text(
                                        "%u: %u vertices | textures %u | blend %u | depth %u",
                                        i + 1, d.vertices, d.textures, d.blend, d.depth);
                                    ImGui::SameLine();
                                    bool removed = false;
                                    if (ImGui::Button("Remove this effect")) {
                                        auto next = state.settings;
                                        next.fullscreen_draws.erase(next.fullscreen_draws.begin() +
                                                                    i);
                                        if (next.Save(state.directory + "presentation.json")) {
                                            state.settings = next;
                                            WidescreenProbe::saved_draws = next.fullscreen_draws;
                                            WidescreenProbe::test_until = 0;
                                            removed = true;
                                        } else
                                            state.status = "Fullscreen effect removal FAILED";
                                    }
                                    ImGui::PopID();
                                    if (removed)
                                        break;
                                }
                                ImGui::Text("Test: %s | draws bypassed: %u",
                                            WidescreenProbe::Now() < WidescreenProbe::test_until
                                                ? "active"
                                                : "off",
                                            WidescreenProbe::bypassed);
                                if (WidescreenProbe::selected >= 0) {
                                    const auto& s =
                                        WidescreenProbe::candidates[WidescreenProbe::selected]
                                            .scissor;
                                    ImGui::Text("Last draw scissor L/T/R/B: %d / %d / %d / %d",
                                                s[0], s[1], s[2], s[3]);
                                }
                                ImGui::TextWrapped(
                                    "Candidates are small top-screen draws without depth writes. Start with untextured candidates; no match does not prove there is no fade. This live test changes no archive and expires automatically.");
                            }
                            ImGui::SeparatorText("Scene transition FadeMask");
                            ImGui::InputText("FadeMask source GAR", state.fade_source,
                                             sizeof(state.fade_source));
                            state.notebook.fade_source = state.fade_source;
                            RelativeValue("FadeMask width", state.notebook.fade_width,
                                          state.notebook.fade_width_origin, LayoutUnit::Scale, 400,
                                          1600);
                            if (ImGui::Button("800 test width"))
                                state.notebook.fade_width = 800.f;
                            ImGui::SameLine();
                            if (ImGui::Button("16:9 candidate width"))
                                state.notebook.fade_width = 400.f * 16.f / 15.f;
                            ImGui::SameLine();
                            if (ImGui::Button("400 original width"))
                                state.notebook.fade_width = 400.f;
                            ImGui::TextWrapped(
                                "Changes only the 400x240 FadeMask pane width. 800 is a coverage test; 426.667 is the candidate for our 16:9 correction. Original dump remains untouched.");
                            if (ImGui::Button("Install FadeMask override")) {
                                const auto result = Notebook::InstallFadeOverride(
                                    state.notebook.fade_source, state.notebook.fade_width);
                                state.status = QString::fromStdString(result.message);
                                if (result.ok &&
                                    !(QDir().mkpath(state.directory) &&
                                      Notebook::Save(
                                          state.notebook,
                                          (state.directory + "notebook.json").toStdString())))
                                    state.status += "; settings save FAILED";
                            }
                            restart_help("Install the selected width for scene transitions.");
                            ImGui::SameLine();
                            if (ImGui::Button("Restore original FadeMask"))
                                state.status =
                                    QString::fromStdString(Notebook::RemoveFadeOverride().message);
                            restart_help("Remove the scene transition override.");
                            ImGui::TextUnformatted(
                                QFileInfo(QString::fromStdString(Notebook::FadeOverridePath()))
                                        .isFile()
                                    ? "FadeMask override installed"
                                    : "No FadeMask override installed");
                            ImGui::TextWrapped("%s", state.status.toUtf8().constData());
                            ImGui::EndTabItem();
                        }
                        ImGui::EndTabBar();
                    }
                    if (advanced_tab)
                        ImGui::Text("Layer draws: matched %u | copied %u | unsupported %u",
                                    prompt_matches.load(), prompt_replays.load(),
                                    prompt_unsupported.load());
                    if (picker_tab) {
                        ImGui::TextUnformatted(
                            "Select textures or atlas regions, adjust, then save a group.");
                        if (ImGui::Button("Exclude selected from panel copy")) {
                            const auto selected = Profiles::Selection(Textures::SelectedKeys());
                            bool saved_panel = false;
                            for (auto p : Profiles::List())
                                if (p.id == state.active_profile.toStdString() && p.panel_copy) {
                                    saved_panel = true;
                                    for (const auto& r : selected.rules)
                                        if (std::find(p.exclusions.begin(), p.exclusions.end(),
                                                      r) == p.exclusions.end())
                                            p.exclusions.push_back(r);
                                    Profiles::Update(p);
                                    state.status =
                                        selected.rules.empty()
                                            ? "Capture/select the background first"
                                            : "Exclusions updated; return to Groups and Save group";
                                }
                            if (!saved_panel) {
                                std::lock_guard lock(Notebook::exclusions_mutex);
                                Notebook::exclusions = selected.rules;
                                Notebook::excluded_draws.store(0);
                                state.status =
                                    selected.rules.empty()
                                        ? "Capture/select the background first"
                                        : "Background excluded from transparent panel copy (session only)";
                            }
                        }
                        if (ImGui::Button("Clear panel exclusions")) {
                            bool saved_panel = false;
                            for (auto p : Profiles::List())
                                if (p.id == state.active_profile.toStdString() && p.panel_copy) {
                                    p.exclusions.clear();
                                    Profiles::Update(p);
                                    saved_panel = true;
                                    state.status =
                                        "Exclusions cleared; return to Groups and Save group";
                                }
                            if (!saved_panel) {
                                std::lock_guard lock(Notebook::exclusions_mutex);
                                Notebook::exclusions.clear();
                            }
                        }
                        if (ImGui::Button("Capture textures"))
                            Textures::Start();
                        ImGui::SameLine();
                        if (ImGui::Button("Restore draws")) {
                            Textures::Restore();
                        }
                        ImGui::SameLine();
                        if (ImGui::Button("Clear captures")) {
                            Textures::Clear();
                            // Previous submitted frames may still sample these descriptors.
                            std::unique_lock<std::mutex> lock;
                            if (state.submit_mutex)
                                lock = std::unique_lock<std::mutex>(*state.submit_mutex);
                            state.instance.GetDevice().waitIdle();
                            for (auto set : state.thumbnail_sets)
                                ImGui_ImplVulkan_RemoveTexture(set);
                            state.thumbnail_sets.clear();
                            state.thumbnails.clear();
                            state.atlas_index = -1;
                        }
                        const auto captured = Textures::Snapshot();
                        while (state.thumbnails.size() < captured.size()) {
                            const auto& thumbnail = captured[state.thumbnails.size()];
                            state.thumbnail_sets.push_back(ImGui_ImplVulkan_AddTexture(
                                state.nearest_sampler, thumbnail->view,
                                VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL));
                            state.thumbnails.push_back(thumbnail);
                        }
                        ImGui::Text("Textures: %u / %u | hidden draws: %u",
                                    unsigned(state.thumbnails.size()), Textures::Limit,
                                    Textures::hidden.load());
                        ImGui::SameLine();
                        ImGui::TextUnformatted(DrawProbe::Now() < Textures::capture_until.load()
                                                   ? "Capturing (C)"
                                                   : "C: capture");
                        ImGui::TextWrapped(
                            "Click thumbnails to select/deselect whole textures. Use Edit grid to select atlas cells. Save group stores metadata only.");
                        if (ImGui::Checkbox("Atlas region selection",
                                            &state.draft.atlas_selection)) {
                            if (!state.draft.atlas_selection)
                                state.draft.atlas_grids.clear();
                        }

                        if (ImGui::BeginChild("Texture thumbnails", {0, 235},
                                              ImGuiChildFlags_Borders)) {
                            static ImGuiID preview_id = 0;
                            static double preview_started = 0.0;
                            for (unsigned i = 0; i < state.thumbnails.size(); ++i) {
                                const auto& thumbnail = state.thumbnails[i];
                                ImGui::PushID(int(i));
                                if (i % 3)
                                    ImGui::SameLine();
                                ImGui::BeginGroup();
                                const float scale =
                                    112.f / std::max(thumbnail->width, thumbnail->height);
                                const bool selected = Textures::IsSelected(thumbnail->key);
                                if (selected)
                                    ImGui::PushStyleColor(ImGuiCol_Button,
                                                          ImVec4{.15f, .55f, .3f, 1.f});
                                if (ImGui::ImageButton(
                                        "texture", (ImTextureID)state.thumbnail_sets[i],
                                        {thumbnail->width * scale, thumbnail->height * scale},
                                        {0, 1}, {1, 0}, {0.25f, 0.25f, 0.25f, 1})) {
                                    Textures::ToggleSelection(thumbnail->key);
                                }
                                if (selected)
                                    ImGui::PopStyleColor();
                                if (ImGui::IsItemHovered()) {
                                    const ImGuiID id = ImGui::GetItemID();
                                    if (preview_id != id) {
                                        preview_id = id;
                                        preview_started = ImGui::GetTime();
                                    }
                                    if (ImGui::GetTime() - preview_started >= 2.0) {
                                        ImGui::BeginTooltip();
                                        const float preview_scale =
                                            320.f / std::max(thumbnail->width, thumbnail->height);
                                        ImGui::Image((ImTextureID)state.thumbnail_sets[i],
                                                     {thumbnail->width * preview_scale,
                                                      thumbnail->height * preview_scale},
                                                     {0, 1}, {1, 0});
                                        ImGui::Text("Texture #%u | %ux%u", i, thumbnail->width,
                                                    thumbnail->height);
                                        ImGui::EndTooltip();
                                    }
                                } else if (preview_id == ImGui::GetItemID()) {
                                    preview_id = 0;
                                }
                                ImGui::Text("#%u %ux%u%s", i, thumbnail->width, thumbnail->height,
                                            Textures::IsSelected(thumbnail->key) ? " *" : "");
                                if (ImGui::Button("Edit grid")) {
                                    state.atlas_index = int(i);
                                    state.atlas_editor_open = true;
                                    state.draft.atlas_selection = true;
                                    if (!Textures::IsSelected(thumbnail->key))
                                        Textures::ToggleSelection(thumbnail->key);
                                }
                                ImGui::EndGroup();
                                ImGui::PopID();
                            }
                        }
                        ImGui::EndChild();
                        if (state.draft.atlas_selection) {
                            ImGui::TextWrapped(
                                "Atlas regions: scale on the original screen, or copy lower-screen draws to the top with Presentation layer. Up to 64 regions per draw; unsupported paths stay original.");
                            if (state.atlas_index >= 0 &&
                                size_t(state.atlas_index) < state.thumbnails.size()) {
                                if (ImGui::Button("Open atlas editor"))
                                    state.atlas_editor_open = true;
                                ImGui::SetNextWindowSize({850, 750}, ImGuiCond_FirstUseEver);
                                if (state.atlas_editor_open) {
                                    if (ImGui::Begin("Atlas grid editor",
                                                     &state.atlas_editor_open)) {
                                        {
                                            std::scoped_lock lock{input_mutex};
                                            editor_position = ImGui::GetWindowPos();
                                            editor_size = ImGui::GetWindowSize();
                                        }
                                        const auto& t = state.thumbnails[state.atlas_index];
                                        const auto identity = Profiles::Selection({t->key});
                                        if (identity.rules.empty())
                                            ImGui::TextWrapped(
                                                "Capture this texture again to obtain its content identity.");
                                        else {
                                            auto& grids = state.draft.atlas_grids;
                                            auto it = std::find_if(
                                                grids.begin(), grids.end(), [&](const auto& g) {
                                                    return g.hash == identity.rules[0].hash &&
                                                           g.width == t->width &&
                                                           g.height == t->height;
                                                });
                                            if (it == grids.end()) {
                                                Profiles::Profile::AtlasGrid g;
                                                g.hash = identity.rules[0].hash;
                                                g.width = t->width;
                                                g.height = t->height;
                                                grids.push_back(g);
                                                it = std::prev(grids.end());
                                            }
                                            ImGui::Text("Editing atlas #%d", state.atlas_index);
                                            Textures::RequestDetail(t->key, identity.rules[0].hash);
                                            const auto detail = Textures::Detail();
                                            if (detail != state.atlas_detail) {
                                                if (state.atlas_detail_set) {
                                                    // Presentations can overlap. Finish readers before
                                                    // freeing the descriptor and its captured image.
                                                    std::unique_lock<std::mutex> lock;
                                                    if (state.submit_mutex)
                                                        lock = std::unique_lock<std::mutex>(
                                                            *state.submit_mutex);
                                                    state.instance.GetDevice().waitIdle();
                                                    ImGui_ImplVulkan_RemoveTexture(
                                                        state.atlas_detail_set);
                                                }
                                                state.atlas_detail_set = {};
                                                state.atlas_detail = detail;
                                                if (detail)
                                                    state.atlas_detail_set =
                                                        ImGui_ImplVulkan_AddTexture(
                                                            state.nearest_sampler, detail->view,
                                                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                                            }
                                            if (detail) {
                                                ImGui::Text("Full-resolution capture: %u x %u",
                                                            detail->width, detail->height);
                                                EditAtlasGrid(*it,
                                                              (ImTextureID)state.atlas_detail_set,
                                                              state.atlas_zoom, *detail);
                                            } else {
                                                ImGui::TextWrapped(
                                                    "Waiting for full-resolution capture. The texture must be drawn again; resume or advance while it is visible.");
                                                if (inspection_paused.load() &&
                                                    ImGui::Button("Advance 2 frames for detail"))
                                                    step_requested.store(true);
                                            }
                                        }
                                    }
                                    ImGui::End();
                                }
                            } else
                                ImGui::TextUnformatted("Choose Edit grid beneath a texture.");
                        }
                        ImGui::Text("Selected: %u", Textures::SelectionCount());
                        ImGui::Text("Bloom texture bindings corrected: %u",
                                    BloomSampling::bindings.load());
                        static bool hide_dynamic_buffers = false;
                        ImGui::Checkbox("Hide by address (animated effects)",
                                        &hide_dynamic_buffers);
                        if (hide_dynamic_buffers)
                            ImGui::TextWrapped(
                                "Temporary diagnostic: hides draws using the selected address, size and format, even when pixels change. Restore draws cancels it. Recapture after changing scenes.");
                        if (ImGui::CollapsingHeader("Advanced capture diagnostics")) {
                            static int recording_phase = 0;
                            ImGui::Combo("Recording phase", &recording_phase, "Intro\0Return\0");
                            if (ImGui::Button("Record selected draws")) {
                                QDir().mkpath(state.directory);
                                const std::string phase = recording_phase == 0 ? "intro" : "return";
                                Textures::StartRecording(
                                    (state.directory +
                                     QString::fromStdString("logo-" + phase + ".log"))
                                        .toStdString(),
                                    phase);
                            }
                            ImGui::TextWrapped("%s", Textures::RecordingStatus().c_str());
                            ImGui::TextWrapped(
                                "Records 5 running seconds. Resume to record; GPU synchronization may briefly stutter.");
                        }
                        ImGui::BeginDisabled(Textures::SelectionCount() == 0 ||
                                             state.draft.atlas_selection);
                        if (ImGui::Button(inspection_paused.load()
                                              ? "Hide selected + advance 2 frames"
                                              : "Hide selected textures for 5 seconds")) {
                            if (hide_dynamic_buffers) {
                                QDir().mkpath(state.directory);
                                Textures::StartRecording(
                                    (state.directory + "effect-hide.log").toStdString(),
                                    "effect-hide");
                            }
                            Textures::HideSelected(hide_dynamic_buffers);
                            // Human-readable record of requested suppression, not visual confirmation.
                            QByteArray entry =
                                (QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs) +
                                 (hide_dynamic_buffers
                                      ? " Address hide requested (selection below; disappearance not automatically verified)\n"
                                      : " Content hide requested (selection below; disappearance not automatically verified)\n"))
                                    .toUtf8();
                            for (unsigned i = 0; i < state.thumbnails.size(); ++i) {
                                const auto& texture = state.thumbnails[i];
                                if (!Textures::IsSelected(texture->key))
                                    continue;
                                entry += QString("Hidden: texture #%1 | %2x%3 | key=0x%4\n")
                                             .arg(i)
                                             .arg(texture->width)
                                             .arg(texture->height)
                                             .arg(qulonglong(texture->key), 0, 16)
                                             .toUtf8();
                            }
                            entry += '\n';
                            QFile log(state.directory + "hidden-textures.log");
                            const bool saved = QDir().mkpath(state.directory) &&
                                               log.open(QIODevice::WriteOnly | QIODevice::Append) &&
                                               log.write(entry) == entry.size() && log.flush();
                            state.status = saved ? "Saved hidden-textures.log"
                                                 : "Could not write hidden-textures.log";
                        }
                        ImGui::EndDisabled();
                        if (!state.draft.atlas_selection)
                            ImGui::TextUnformatted(
                                "Selection and transform changes preview automatically. Save group to keep them.");
                        auto& draft = state.draft;
                        int mode = draft.presentation ? 1 : 0;
                        if (ImGui::Combo("Placement", &mode,
                                         "Adjust original\0Copy to top screen\0"))
                            draft.presentation = mode == 1;
                        EditTransform(draft);
                        auto keys = Textures::SelectedKeys();
                        std::sort(keys.begin(), keys.end());
                        const auto identity = Profiles::Selection(keys);
                        draft.keys = keys;
                        draft.rules = identity.rules;
                        if (draft.atlas_selection) {
                            // Only selected atlases with chosen cells belong to this draft.
                            std::erase_if(draft.atlas_grids, [&](const auto& g) {
                                return std::none_of(
                                    draft.rules.begin(), draft.rules.end(), [&](const auto& r) {
                                        return r.hash == g.hash && r.width == g.width &&
                                               r.height == g.height;
                                    });
                            });
                        }
                        draft.enabled = true;
                        draft.id = "@preview";
                        if (!(draft == state.last_preview)) {
                            const bool had_preview = !state.last_preview.rules.empty();
                            Profiles::Preview(draft);
                            state.last_preview = draft;
                            if (inspection_paused.load() && (had_preview || !draft.rules.empty()))
                                step_requested.store(true);
                        }
                        ImGui::Text("Captured identity rules: %u", unsigned(draft.rules.size()));
                        if (!keys.empty() && draft.rules.empty())
                            ImGui::TextWrapped(
                                "Identity unavailable. Capture again while these textures are visible; no address fallback is applied.");
                        const char* folders[] = {"title-screen", "file-select", "hud", "menus",
                                                 "notebook"};
                        ImGui::InputText("Group name", state.group_name, sizeof(state.group_name));
                        ImGui::Combo("Folder", &state.group_folder, folders, IM_ARRAYSIZE(folders));
                        if (ImGui::Button("Save group")) {
                            auto p = draft;
                            p.name = state.group_name;
                            p.id =
                                std::string(folders[state.group_folder]) + "/" + p.name + ".json";
                            for (const auto& existing : Profiles::List())
                                if (existing.id == p.id)
                                    p.enabled = existing.enabled;
                            state.status = QString::fromStdString(Profiles::Save(p));
                        }
                        bool compatible_profile = false;
                        for (const auto& p : Profiles::List())
                            if (p.id == state.active_profile.toStdString())
                                compatible_profile = p.atlas_selection == draft.atlas_selection;
                        ImGui::BeginDisabled(state.active_profile.isEmpty() ||
                                             draft.rules.empty() || !compatible_profile);
                        if (ImGui::Button("Add selected to active profile")) {
                            for (auto p : Profiles::List()) {
                                if (p.id != state.active_profile.toStdString())
                                    continue;
                                for (const auto& r : draft.rules)
                                    if (std::find(p.rules.begin(), p.rules.end(), r) ==
                                        p.rules.end())
                                        p.rules.push_back(r);
                                for (auto k : draft.keys)
                                    if (std::find(p.keys.begin(), p.keys.end(), k) == p.keys.end())
                                        p.keys.push_back(k);
                                for (const auto& grid : draft.atlas_grids) {
                                    auto it = std::find_if(p.atlas_grids.begin(),
                                                           p.atlas_grids.end(), [&](const auto& g) {
                                                               return g.hash == grid.hash &&
                                                                      g.width == grid.width &&
                                                                      g.height == grid.height &&
                                                                      g.columns == grid.columns &&
                                                                      g.rows == grid.rows;
                                                           });
                                    if (it == p.atlas_grids.end())
                                        p.atlas_grids.push_back(grid);
                                    else {
                                        for (int cell : grid.cells)
                                            if (std::find(it->cells.begin(), it->cells.end(),
                                                          cell) == it->cells.end())
                                                it->cells.push_back(cell);
                                        for (const auto& r : grid.rectangles)
                                            if (std::find(it->rectangles.begin(),
                                                          it->rectangles.end(),
                                                          r) == it->rectangles.end())
                                                it->rectangles.push_back(r);
                                    }
                                }
                                state.status = QString::fromStdString(Profiles::Save(p));
                            }
                        }
                        ImGui::EndDisabled();
                        if (inspection_paused.load()) {
                            ImGui::TextUnformatted(
                                "Paused: GUI stays live. Hide timer starts when you resume.");
                            if (ImGui::Button("Advance 2 frames"))
                                step_requested.store(true);
                        }
                    }
                    ImGui::Separator();
                    if (advanced_tab) {
                        ImGui::Checkbox("Developer indicator", &state.settings.indicator);
                        ImGui::SliderFloat("Opacity", &state.settings.opacity, .2f, 1.f);
                        RelativeValue("Indicator X", state.settings.x, origin.x,
                                      LayoutUnit::ScreenPercent);
                        RelativeValue("Indicator Y", state.settings.y, origin.y,
                                      LayoutUnit::ScreenPercent);
                        ImGui::TextUnformatted(
                            "Settings apply live unless marked as requiring a restart.");
                        ImGui::Separator();
                        if (ImGui::Button("Save local settings")) {
                            const bool ok =
                                QDir().mkpath(state.directory) &&
                                state.settings.Save(state.directory + "presentation.json");
                            state.status = ok ? "Settings saved" : "Settings save FAILED";
                        }
                        if (ImGui::Button("Export non-ROM diagnostics")) {
                            const auto json =
                                QJsonDocument(
                                    QJsonObject{
                                        {"schema", 1},
                                        {"mm3d_semantic_mode", false},
                                        {"host_fps", state.timing.host_fps},
                                        {"guest_gsp_fps", state.timing.guest_fps},
                                        {"host_frames", double(state.timing.host_frames)},
                                        {"guest_gsp_frames", double(guest_frames.load())},
                                        {"present_interval_ms", state.timing.interval_ms},
                                        {"max_present_interval_ms", state.timing.max_interval_ms},
                                        {"width", int(width)},
                                        {"height", int(height)}})
                                    .toJson();
                            QDir().mkpath(state.directory);
                            QSaveFile file(state.directory + "diagnostics.json");
                            const bool ok = file.open(QIODevice::WriteOnly) &&
                                            file.write(json) == json.size() && file.commit();
                            state.status =
                                ok ? "Exported to " + state.directory + "diagnostics.json"
                                   : "Export FAILED";
                        }
                    }
                    ImGui::TextWrapped("%s", state.status.toUtf8().constData());
                    ImGui::EndTabItem();
                }
                ImGui::EndTabBar();
            }
        }
#endif
        }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        // Keep authoring tools outside the player window, including its scrollable area.
        const auto settings_position = ImGui::GetWindowPos();
#endif
        ImGui::End();
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
        if (authoring) {
            if (settings_position.y >= ImGui::GetFrameHeight() * 3.f)
                ImGui::SetNextWindowPos({settings_position.x, 0.f}, ImGuiCond_FirstUseEver);
            else
                ImGui::SetNextWindowPos({float(width), float(height)}, ImGuiCond_FirstUseEver,
                                        {1.f, 1.f});
            ImGui::SetNextWindowSizeConstraints({0.f, 0.f}, {float(width), float(height)});
            if (ImGui::Begin("Defaults for new players (F3)", nullptr,
                             ImGuiWindowFlags_AlwaysAutoResize))
                state.defaults->DrawActions(state.settings);
            {
                std::scoped_lock lock{input_mutex};
                editor_position = ImGui::GetWindowPos();
                editor_size = ImGui::GetWindowSize();
            }
            ImGui::End();
        }
#endif
    }
    if (!state.camera_writer_path.isEmpty()) {
        CameraWriter::Status();
        if (!CameraWriter::active.load()) {
            const bool ok =
                QDir().mkpath(state.directory) && CameraWriter::Export(state.camera_writer_path);
            state.status = ok ? "CPU writer trace exported to " + state.camera_writer_path
                              : "CPU writer export FAILED: " + state.camera_writer_path;
            state.camera_writer_path.clear();
        }
    }
    if (!state.effect_capture_path.isEmpty()) {
        EffectCapture::Poll();
        if (!EffectCapture::active.load()) {
            const bool ok = QDir().mkpath(state.directory) &&
                            EffectCapture::Export(state.effect_capture_path.toStdString());
            state.status = ok ? "Effect capture exported to " + state.effect_capture_path
                              : "Effect capture FAILED: " + state.effect_capture_path;
            state.effect_capture_path.clear();
        }
    }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    HoldUpPreview::Poll(guest_frames.load());
#endif
    if (!state.link_pose_path.isEmpty()) {
        LinkPoseCapture::Poll();
        if (!LinkPoseCapture::active.load()) {
            const bool ok = QDir().mkpath(state.directory) &&
                            LinkPoseCapture::Export(state.link_pose_path.toStdString());
            state.status = ok ? "Link capture exported to " + state.link_pose_path
                              : "Link capture FAILED: " + state.link_pose_path;
            state.link_pose_path.clear();
        }
    }
    if (!state.camera_capture_path.isEmpty()) {
        CameraCapture::Status(); // Also enforce timeout while F1 is closed or the guest is paused.
        if (!CameraCapture::active.load()) {
            const bool ok =
                QDir().mkpath(state.directory) &&
                CameraCapture::Export(state.camera_capture_path, state.camera_capture_label);
            state.status = ok ? "Camera capture exported to " + state.camera_capture_path
                              : "Camera export FAILED: " + state.camera_capture_path;
            state.camera_capture_path.clear();
        }
    }
    if (state.startup_trace) {
        Trace::Status();
        if (!Trace::active.load()) {
            QDir().mkpath(state.directory);
            Trace::Export(state.directory + "intro-trace.json");
            state.startup_trace = false;
        }
    }
    // Classic owl confirmation remains part of the game image while the
    // entire image fades. Acknowledge black before the guest exits gameplay.
    {
        using ClassicSaving::ExitFade;
        static ExitFade previous = ExitFade::Idle;
        static float alpha = 0, elapsed = 0;
        const auto phase = ClassicSaving::exit_fade.load();
        if (phase != previous) {
            elapsed = 0;
            previous = phase;
        }
        const float delta = std::clamp(io.DeltaTime, 0.f, 0.1f);
        if (phase != ExitFade::In)
            elapsed += delta;
        if (phase == ExitFade::Idle)
            alpha = 0;
        if (phase == ExitFade::Out)
            alpha = std::min(1.f, elapsed / 0.8f);
        if (phase == ExitFade::Black)
            alpha = 1;
        if (phase == ExitFade::In) {
            alpha = ClassicSaving::TitleHandoffAlpha(elapsed, delta,
                                                     ClassicSaving::exit_title_ready.load());
            if (alpha == 0)
                ClassicSaving::exit_fade = ExitFade::Idle;
        }
        // Gameplay fade is a native black pane BELOW the retained textbox.
        // After exiting gameplay, use the host overlay for the title handoff.
        ClassicSaving::exit_world_alpha =
            (phase == ExitFade::Out || phase == ExitFade::Black) ? alpha : 0.f;
        Music::transition_gain = 1.f - alpha;
        if (alpha > 0 && phase == ExitFade::In)
            ImGui::GetForegroundDrawList()->AddRectFilled(ImVec2(0, 0), io.DisplaySize,
                                                          IM_COL32(0, 0, 0, int(alpha * 255)));
        ClassicSaving::exit_black_rendered =
            (phase == ExitFade::Out && alpha == 1 &&
             ClassicSaving::exit_world_black_drawn.exchange(false));
    }
    const float quit_fade =
        quit_prompt.phase == PauseQuit::Phase::Black ? 1.f
        : quit_prompt.phase == PauseQuit::Phase::Fading
            ? quit_prompt.Progress(PauseQuit::Clock::now(), PauseQuit::FadeSeconds)
            : 0.f;
    if (quit_fade > 0)
        ImGui::GetForegroundDrawList()->AddRectFilled({0, 0}, io.DisplaySize,
                                                      IM_COL32(0, 0, 0, int(255 * quit_fade)));
    state.quit_black_drawn = quit_fade == 1;
    if (!editing_songs && state.song_draft) {
        state.song_draft.reset();
        std::scoped_lock lock(SongList::layout_mutex);
        SongList::preview.reset();
    }
#if !defined(ENABLE_MM3D_GAME_FOLDER) && !defined(__ANDROID__)
    if (!editing_sun && state.sun_picker_open) {
        state.sun_picker_open = false;
        Textures::sun_request.store(0);
        SubmenuHeader::editor_sun_angle.store(-1.f);
        if (inspection_paused.load())
            step_requested.store(true);
    }
#endif
    // Publish after the controls, before requesting a paused inspection step.
    const bool use_clock =
        state.settings.player_hud.use_n64_clock && clock_tiles && top.GetWidth() && top.GetHeight();
    if (use_clock != N64Clock::enabled.load()) {
        N64Clock::Publish({});
        N64Clock::enabled = use_clock;
        if (inspection_paused.load())
            step_requested.store(true);
    }
    ImGui::Render();
    text_input_active.store(overlay_visible.load() && io.WantTextInput);
    const vk::RenderPassBeginInfo begin{.renderPass = state.renderpass,
                                        .framebuffer = framebuffer,
                                        .renderArea = {{0, 0}, {width, height}}};
    command.beginRenderPass(begin, vk::SubpassContents::eInline);
    ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), command);
    command.endRenderPass();
}
void Overlay::Presented(bool new_output) {
    if (impl->quit_black_drawn)
        PauseQuit::prompt.PresentedBlack();
    if (ClassicSaving::exit_black_rendered.exchange(false)) {
        auto expected = ClassicSaving::ExitFade::Out;
        ClassicSaving::exit_fade.compare_exchange_strong(expected, ClassicSaving::ExitFade::Black);
    }
    impl->timing.Present(Now(), guest_frames.load(), new_output);
    output_fps.store(impl->timing.rendered_fps, std::memory_order_relaxed);
    host_present_attempts.fetch_add(1);
}
} // namespace MM3D
